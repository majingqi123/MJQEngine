#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/Math.h>
#include <MJQ/Debug/DebugContext.h>
#include <MJQ/Debug/DebugDrawTypes.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceManager.h>
#include <MJQ/Scene/SceneTypes.h>
#include <MJQ/Scene/SceneWorld.h>

#include <cstdint>

#include "SceneInternal.h"

namespace MJQ::Scene
{
namespace
{
[[nodiscard]] Core::Math::Mat4 MakeCameraView(const Core::Math::Mat4& worldMatrix) noexcept
{
    Core::Math::Mat4 inverse = Core::Math::Mat4::Identity();
    if (!worldMatrix.TryInverse(inverse))
    {
        return Core::Math::Mat4::Identity();
    }
    return inverse;
}

void DrawLightMarker(Debug::DebugContext& debugContext, const LightEntry& entry, bool depthTest) noexcept
{
    Debug::DebugDrawOptions options{};
    options.depthTest = depthTest;
    const Core::Math::Vec3 origin = entry.worldPosition;
    const Core::Math::Vec3 forward =
        Core::Math::Normalize(entry.worldMatrix.TransformVector(Core::Math::Vec3::UnitZ()));
    if (entry.light.type == LightType::Directional)
    {
        options.colorRgba8 = Debug::PackColorRgba8(255U, 220U, 64U);
        debugContext.DrawRay(origin, forward, 1.0F, options);
        return;
    }
    if (entry.light.type == LightType::Point)
    {
        options.colorRgba8 = Debug::PackColorRgba8(255U, 180U, 64U);
        debugContext.DrawSphere(origin, entry.light.range > 0.0F ? entry.light.range : 0.25F, 12U, options);
        return;
    }
    options.colorRgba8 = Debug::PackColorRgba8(255U, 140U, 64U);
    debugContext.DrawRay(origin, forward, entry.light.range > 0.0F ? entry.light.range : 1.0F, options);
}

void DrawCameraFrustum(Debug::DebugContext& debugContext, const CameraEntry& entry,
                       const SceneDebugDrawOptions& options) noexcept
{
    const float aspect = entry.camera.aspectRatio > 0.0F ? entry.camera.aspectRatio : options.fallbackAspectRatio;
    Core::Math::Mat4 projection = Core::Math::Mat4::Identity();
    if (entry.camera.projection == CameraProjection::Perspective)
    {
        projection = Core::Math::Mat4::Perspective(entry.camera.verticalFovRadians, aspect, entry.camera.nearPlane,
                                                   entry.camera.farPlane, options.frustumDepthMode);
    }
    else
    {
        const float halfHeight = entry.camera.orthoHalfHeight;
        const float halfWidth = halfHeight * aspect;
        projection =
            Core::Math::Mat4::Orthographic(-halfWidth, halfWidth, -halfHeight, halfHeight, entry.camera.nearPlane,
                                           entry.camera.farPlane, options.frustumDepthMode);
    }
    const Core::Math::Mat4 view = MakeCameraView(entry.worldMatrix);
    const Core::Math::Mat4 viewProjection = projection * view;
    Core::Math::Mat4 inverseViewProjection = Core::Math::Mat4::Identity();
    if (!viewProjection.TryInverse(inverseViewProjection))
    {
        return;
    }
    Debug::DebugDrawOptions drawOptions{};
    drawOptions.depthTest = options.depthTest;
    drawOptions.colorRgba8 = Debug::PackColorRgba8(80U, 180U, 255U);
    debugContext.DrawFrustum(inverseViewProjection, options.frustumDepthMode, drawOptions);
}

void DrawModelBounds(Debug::DebugContext& debugContext, const ModelEntry& entry,
                     const Resource::ResourceManager& resourceManager, bool depthTest) noexcept
{
    const Core::Result<Resource::ModelView> viewResult = resourceManager.GetModel(entry.model.model);
    if (viewResult.HasError())
    {
        return;
    }
    const Resource::ModelView& view = viewResult.Value();
    Debug::DebugDrawOptions options{};
    options.depthTest = depthTest;
    options.colorRgba8 = Debug::PackColorRgba8(120U, 220U, 120U);
    if (entry.model.nodeIndex == kAllModelNodes)
    {
        if (view.bounds.IsValid())
        {
            debugContext.DrawAabb(view.bounds.Transform(entry.worldMatrix), options);
        }
        return;
    }
    if (entry.model.nodeIndex >= view.nodeCount || view.nodes == nullptr || view.primitives == nullptr)
    {
        return;
    }
    const Resource::ModelNodeView& node = view.nodes[entry.model.nodeIndex];
    for (std::uint32_t i = 0U; i < node.primitiveCount; ++i)
    {
        const std::uint32_t primitiveIndex = node.firstPrimitive + i;
        if (primitiveIndex >= view.primitiveCount)
        {
            break;
        }
        const Resource::MeshPrimitiveView& primitive = view.primitives[primitiveIndex];
        if (primitive.localBounds.IsValid())
        {
            debugContext.DrawAabb(primitive.localBounds.Transform(entry.worldMatrix), options);
        }
    }
}
} // namespace

void SceneWorld::SubmitDebugDraw(const SceneDebugDrawOptions& options,
                                 const Resource::ResourceManager* resourceManager) const noexcept
{
    if (m_impl == nullptr || m_impl->debugContext == nullptr)
    {
        return;
    }
    Debug::DebugContext& debugContext = *m_impl->debugContext;
    if (options.drawAxes)
    {
        for (std::uint32_t i = 0U; i < m_impl->config.maxEntityCount; ++i)
        {
            const EntitySlot& slot = m_impl->slots[i];
            if (!slot.alive || !slot.activeInHierarchy)
            {
                continue;
            }
            debugContext.DrawAxes(slot.world.worldMatrix, options.axesLength, 0.0F, options.depthTest);
        }
    }
    if (options.drawCameraFrustums)
    {
        for (std::uint32_t i = 0U; i < m_impl->cameraCount; ++i)
        {
            const CameraEntry& entry = m_impl->cameraDense[i];
            if (!entry.activeInHierarchy || !entry.camera.enabled)
            {
                continue;
            }
            DrawCameraFrustum(debugContext, entry, options);
        }
    }
    if (options.drawLightMarkers)
    {
        for (std::uint32_t i = 0U; i < m_impl->lightCount; ++i)
        {
            const LightEntry& entry = m_impl->lightDense[i];
            if (!entry.activeInHierarchy || !entry.light.enabled)
            {
                continue;
            }
            DrawLightMarker(debugContext, entry, options.depthTest);
        }
    }
    if (options.drawModelBounds && resourceManager != nullptr)
    {
        for (std::uint32_t i = 0U; i < m_impl->modelCount; ++i)
        {
            const ModelEntry& entry = m_impl->modelDense[i];
            if (!entry.activeInHierarchy || !entry.model.visible)
            {
                continue;
            }
            DrawModelBounds(debugContext, entry, *resourceManager, options.depthTest);
        }
    }
}
} // namespace MJQ::Scene
