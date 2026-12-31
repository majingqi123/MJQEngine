#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Renderer/RendererTypes.h>
#include <MJQ/Runtime/RuntimeError.h>
#include <MJQ/Scene/SceneComponents.h>
#include <MJQ/Scene/SceneViews.h>

#include <cstdint>
#include <cstring>

#include "RuntimeInternal.h"

namespace MJQ::Runtime
{
namespace
{
[[nodiscard]] Renderer::RenderCameraProjection MapCameraProjection(Scene::CameraProjection projection) noexcept
{
    switch (projection)
    {
        case Scene::CameraProjection::Orthographic:
            return Renderer::RenderCameraProjection::Orthographic;
        case Scene::CameraProjection::Perspective:
        default:
            return Renderer::RenderCameraProjection::Perspective;
    }
}

[[nodiscard]] Renderer::RenderSkyboxMode MapSkyboxMode(Scene::SkyboxMode mode) noexcept
{
    switch (mode)
    {
        case Scene::SkyboxMode::None:
            return Renderer::RenderSkyboxMode::None;
        case Scene::SkyboxMode::Cubemap:
            return Renderer::RenderSkyboxMode::Cubemap;
        case Scene::SkyboxMode::SolidColor:
        default:
            return Renderer::RenderSkyboxMode::SolidColor;
    }
}

[[nodiscard]] Core::Math::Vec3 ExtractForwardDirection(const Core::Math::Mat4& worldMatrix) noexcept
{
    const Core::Math::Vec3 rawForward{worldMatrix.columns[2].x, worldMatrix.columns[2].y, worldMatrix.columns[2].z};
    return Core::Math::Normalize(rawForward);
}

[[nodiscard]] bool IsZeroVector(const Core::Math::Vec3& value) noexcept
{
    return value.x == 0.0F && value.y == 0.0F && value.z == 0.0F;
}

[[nodiscard]] const Scene::CameraEntry* FindCameraEntry(const Scene::CameraEntryView& cameras,
                                                        Scene::Entity entity) noexcept
{
    if (!entity.IsValid() || cameras.data == nullptr)
    {
        return nullptr;
    }
    for (std::size_t i = 0U; i < cameras.count; ++i)
    {
        if (cameras.data[i].entity == entity)
        {
            return &cameras.data[i];
        }
    }
    return nullptr;
}
} // namespace

SceneFrameExtractor::~SceneFrameExtractor() noexcept
{
    Release();
}

Core::Result<void> SceneFrameExtractor::Initialize(Core::Allocator* allocator, std::uint32_t maxDrawItems) noexcept
{
    if (allocator == nullptr)
    {
        return MakeRuntimeError(RuntimeError::InvalidConfig);
    }

    Release();

    const std::uint32_t capacity = maxDrawItems > 0U ? maxDrawItems : 1U;
    void* drawMem = allocator->Allocate(sizeof(Renderer::RenderDrawItem) * capacity, alignof(Renderer::RenderDrawItem));
    void* dirMem = allocator->Allocate(sizeof(Renderer::RenderDirectionalLight) * Renderer::kMaxDirectionalLights,
                                       alignof(Renderer::RenderDirectionalLight));
    void* punctualMem = allocator->Allocate(sizeof(Renderer::RenderPunctualLight) * Renderer::kMaxPunctualLights,
                                            alignof(Renderer::RenderPunctualLight));

    if (drawMem == nullptr || dirMem == nullptr || punctualMem == nullptr)
    {
        if (drawMem != nullptr)
        {
            allocator->Deallocate(drawMem, sizeof(Renderer::RenderDrawItem) * capacity,
                                  alignof(Renderer::RenderDrawItem));
        }
        if (dirMem != nullptr)
        {
            allocator->Deallocate(dirMem, sizeof(Renderer::RenderDirectionalLight) * Renderer::kMaxDirectionalLights,
                                  alignof(Renderer::RenderDirectionalLight));
        }
        if (punctualMem != nullptr)
        {
            allocator->Deallocate(punctualMem, sizeof(Renderer::RenderPunctualLight) * Renderer::kMaxPunctualLights,
                                  alignof(Renderer::RenderPunctualLight));
        }
        return MakeRuntimeError(RuntimeError::OutOfMemory);
    }

    m_allocator = allocator;
    m_drawItemCapacity = capacity;
    m_drawItems = static_cast<Renderer::RenderDrawItem*>(drawMem);
    m_directionalLights = static_cast<Renderer::RenderDirectionalLight*>(dirMem);
    m_punctualLights = static_cast<Renderer::RenderPunctualLight*>(punctualMem);
    m_warnedNoMainCamera = false;
    return Core::Result<void>::Ok();
}

void SceneFrameExtractor::Release() noexcept
{
    if (m_allocator != nullptr)
    {
        if (m_drawItems != nullptr)
        {
            m_allocator->Deallocate(m_drawItems, sizeof(Renderer::RenderDrawItem) * m_drawItemCapacity,
                                    alignof(Renderer::RenderDrawItem));
        }
        if (m_directionalLights != nullptr)
        {
            m_allocator->Deallocate(m_directionalLights,
                                    sizeof(Renderer::RenderDirectionalLight) * Renderer::kMaxDirectionalLights,
                                    alignof(Renderer::RenderDirectionalLight));
        }
        if (m_punctualLights != nullptr)
        {
            m_allocator->Deallocate(m_punctualLights,
                                    sizeof(Renderer::RenderPunctualLight) * Renderer::kMaxPunctualLights,
                                    alignof(Renderer::RenderPunctualLight));
        }
    }

    m_allocator = nullptr;
    m_drawItems = nullptr;
    m_directionalLights = nullptr;
    m_punctualLights = nullptr;
    m_drawItemCapacity = 0U;
    m_warnedNoMainCamera = false;
}

void SceneFrameExtractor::Extract(const Scene::SceneWorld& scene, Debug::DebugContext& debug,
                                  const Renderer::RenderTargetDesc& target, float exposure,
                                  Renderer::ToneMapMode toneMapMode, Core::Logger* logger,
                                  Renderer::RenderSceneView& outView, RuntimeStats& inOutStats) noexcept
{
    outView = Renderer::RenderSceneView{};
    outView.target = target;

    inOutStats.extractedDrawItemCount = 0U;
    inOutStats.extractedDirectionalLightCount = 0U;
    inOutStats.extractedPunctualLightCount = 0U;
    inOutStats.clippedDrawItemCount = 0U;
    inOutStats.clippedLightCount = 0U;
    inOutStats.usedFallbackCamera = false;

    const Scene::Entity mainCameraEntity = scene.GetMainCamera();
    const Scene::CameraEntryView cameras = scene.GetCameras();
    const Scene::CameraEntry* cameraEntry = FindCameraEntry(cameras, mainCameraEntity);

    Core::Result<Core::Math::Mat4> viewMatrixResult = MakeRuntimeError(RuntimeError::NotInitialized);
    if (cameraEntry != nullptr)
    {
        viewMatrixResult = Renderer::MakeViewMatrixFromWorld(cameraEntry->worldMatrix);
    }

    if (cameraEntry == nullptr || viewMatrixResult.HasError())
    {
        inOutStats.usedFallbackCamera = true;
        outView.camera = Renderer::RenderCameraView{};
        outView.camera.viewMatrix = Core::Math::Mat4::Identity();
        outView.camera.position = Core::Math::Vec3{0.0F, 0.0F, 0.0F};
        outView.camera.projection = Renderer::RenderCameraProjection::Perspective;
        outView.camera.verticalFovRadians = Core::Math::Radians(60.0F);
        outView.camera.nearPlane = 0.1F;
        outView.camera.farPlane = 1000.0F;
        outView.camera.clearColor = Core::Math::Vec4{0.1F, 0.1F, 0.1F, 1.0F};
        outView.environment.skyboxMode = Renderer::RenderSkyboxMode::None;
        outView.environment.exposure = exposure;
        outView.environment.toneMapMode = toneMapMode;
        outView.debugDraw = debug.ExtractDrawSnapshot();

        if (!m_warnedNoMainCamera)
        {
            MJQ_LOG_WARNING(logger, "Runtime", "No valid active main camera found; clearing with fallback camera");
            m_warnedNoMainCamera = true;
        }
        return;
    }

    m_warnedNoMainCamera = false;

    const Scene::CameraComponent& cam = cameraEntry->camera;
    outView.camera.viewMatrix = viewMatrixResult.Value();
    outView.camera.position = cameraEntry->worldPosition;
    outView.camera.projection = MapCameraProjection(cam.projection);
    outView.camera.verticalFovRadians = cam.verticalFovRadians;
    outView.camera.orthoHalfHeight = cam.orthoHalfHeight;
    if (cam.aspectRatio > 0.0F)
    {
        outView.camera.aspectRatio = cam.aspectRatio;
    }
    else if (target.height > 0U)
    {
        outView.camera.aspectRatio = static_cast<float>(target.width) / static_cast<float>(target.height);
    }
    else
    {
        outView.camera.aspectRatio = 1.0F;
    }
    outView.camera.nearPlane = cam.nearPlane;
    outView.camera.farPlane = cam.farPlane;
    outView.camera.clearColor = cam.clearColor;

    std::uint32_t drawCount = 0U;
    std::uint32_t clippedDrawCount = 0U;
    const Scene::ModelEntryView models = scene.GetModels();
    if (models.data != nullptr)
    {
        for (std::size_t i = 0U; i < models.count; ++i)
        {
            const Scene::ModelEntry& entry = models.data[i];
            if (!entry.activeInHierarchy || !entry.model.visible || !entry.model.model.IsValid())
            {
                continue;
            }
            if (m_drawItems == nullptr || drawCount >= m_drawItemCapacity)
            {
                ++clippedDrawCount;
                continue;
            }

            Renderer::RenderDrawItem item{};
            item.model = entry.model.model;
            item.mesh = Renderer::MeshHandle::Invalid();
            item.nodeIndex = entry.model.nodeIndex;
            item.materialOverride = Renderer::MaterialHandle::Invalid();
            item.worldMatrix = entry.worldMatrix;
            item.tintColor = entry.model.tintColor;
            item.worldNegativeScale = entry.worldNegativeScale;
            m_drawItems[drawCount++] = item;
        }
    }

    std::uint32_t directionalCount = 0U;
    std::uint32_t punctualCount = 0U;
    std::uint32_t clippedLightCount = 0U;
    const Scene::LightEntryView lights = scene.GetLights();
    if (lights.data != nullptr)
    {
        for (std::size_t i = 0U; i < lights.count; ++i)
        {
            const Scene::LightEntry& entry = lights.data[i];
            if (!entry.activeInHierarchy || !entry.light.enabled)
            {
                continue;
            }

            if (entry.light.type == Scene::LightType::Directional)
            {
                if (m_directionalLights == nullptr || directionalCount >= Renderer::kMaxDirectionalLights)
                {
                    ++clippedLightCount;
                    continue;
                }
                const Core::Math::Vec3 dir = ExtractForwardDirection(entry.worldMatrix);
                if (IsZeroVector(dir))
                {
                    ++clippedLightCount;
                    continue;
                }
                Renderer::RenderDirectionalLight light{};
                light.direction = dir;
                light.intensity = entry.light.intensity;
                light.color = entry.light.color;
                light.reserved = 0.0F;
                m_directionalLights[directionalCount++] = light;
            }
            else
            {
                if (m_punctualLights == nullptr || punctualCount >= Renderer::kMaxPunctualLights)
                {
                    ++clippedLightCount;
                    continue;
                }

                Renderer::RenderPunctualLight light{};
                light.position = entry.worldPosition;
                light.range = entry.light.range;
                light.color = entry.light.color;
                light.intensity = entry.light.intensity;
                light.innerConeAngleRadians = entry.light.innerConeAngleRadians;
                light.outerConeAngleRadians = entry.light.outerConeAngleRadians;

                if (entry.light.type == Scene::LightType::Spot)
                {
                    const Core::Math::Vec3 dir = ExtractForwardDirection(entry.worldMatrix);
                    if (IsZeroVector(dir))
                    {
                        ++clippedLightCount;
                        continue;
                    }
                    light.type = Renderer::RenderLightType::Spot;
                    light.direction = dir;
                }
                else
                {
                    light.type = Renderer::RenderLightType::Point;
                    light.direction = Core::Math::Vec3{0.0F, 0.0F, 1.0F};
                }
                m_punctualLights[punctualCount++] = light;
            }
        }
    }

    const Scene::SceneEnvironment env = scene.GetEnvironment();
    outView.environment.skyboxMode = MapSkyboxMode(env.skyboxMode);
    outView.environment.solidBackgroundColor = env.solidBackgroundColor;
    std::memcpy(outView.environment.skyboxFaces, env.skyboxFaces, sizeof(outView.environment.skyboxFaces));
    outView.environment.ambientColor = env.ambientColor;
    outView.environment.ambientIntensity = env.ambientIntensity;
    outView.environment.skyboxExposure = env.skyboxExposure;
    outView.environment.exposure = exposure;
    outView.environment.toneMapMode = toneMapMode;

    outView.drawItems = m_drawItems;
    outView.drawItemCount = drawCount;
    outView.directionalLights = m_directionalLights;
    outView.directionalLightCount = directionalCount;
    outView.punctualLights = m_punctualLights;
    outView.punctualLightCount = punctualCount;
    outView.debugDraw = debug.ExtractDrawSnapshot();

    inOutStats.extractedDrawItemCount = drawCount;
    inOutStats.extractedDirectionalLightCount = directionalCount;
    inOutStats.extractedPunctualLightCount = punctualCount;
    inOutStats.clippedDrawItemCount = clippedDrawCount;
    inOutStats.clippedLightCount = clippedLightCount;
}
} // namespace MJQ::Runtime
