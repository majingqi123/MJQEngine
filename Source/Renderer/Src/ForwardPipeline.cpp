#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Debug/DebugContext.h>
#include <MJQ/RHI/CommandList.h>
#include <MJQ/RHI/Device.h>
#include <MJQ/RHI/RenderPass.h>
#include <MJQ/Renderer/RendererError.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

#include "RendererInternal.h"

namespace MJQ::Renderer
{
namespace
{
[[nodiscard]] bool IsFiniteFloat(float value) noexcept
{
    return std::isfinite(value);
}

[[nodiscard]] bool IsFiniteVec4(const Core::Math::Vec4& value) noexcept
{
    return IsFiniteFloat(value.x) && IsFiniteFloat(value.y) && IsFiniteFloat(value.z) && IsFiniteFloat(value.w);
}

[[nodiscard]] RHI::CompareOp DepthCompareOp(Core::Math::ClipDepthMode mode) noexcept
{
    return mode == Core::Math::ClipDepthMode::ReversedZeroToOne ? RHI::CompareOp::GreaterEqual
                                                                : RHI::CompareOp::LessEqual;
}

[[nodiscard]] float DepthClearValue(Core::Math::ClipDepthMode mode) noexcept
{
    return mode == Core::Math::ClipDepthMode::ReversedZeroToOne ? 0.0F : 1.0F;
}

[[nodiscard]] float FarPlaneDepth(Core::Math::ClipDepthMode mode) noexcept
{
    if (mode == Core::Math::ClipDepthMode::ReversedZeroToOne)
    {
        return 0.0F;
    }
    return 1.0F;
}

[[nodiscard]] std::uint32_t PsoVariant(bool doubleSided, bool effectiveNeg) noexcept
{
    return (doubleSided ? 1U : 0U) | (effectiveNeg ? 2U : 0U);
}

[[nodiscard]] std::uint64_t MakeOpaqueSortKey(std::uint32_t psoVariant, std::uint64_t materialKey,
                                              std::uint64_t meshKey) noexcept
{
    return (static_cast<std::uint64_t>(psoVariant) << 60U) | ((materialKey & 0x0FFFFFFFULL) << 32U) |
           (meshKey & 0xFFFFFFFFULL);
}

void StableMergeSort(std::uint32_t* indices, std::uint32_t* scratch, std::uint32_t count, const ExpandedDraw* draws,
                     bool byDepth) noexcept
{
    if (count <= 1U)
    {
        return;
    }
    for (std::uint32_t width = 1U; width < count; width *= 2U)
    {
        for (std::uint32_t left = 0U; left < count; left += width * 2U)
        {
            const std::uint32_t mid = left + width < count ? left + width : count;
            const std::uint32_t right = left + (width * 2U) < count ? left + (width * 2U) : count;
            std::uint32_t i = left;
            std::uint32_t j = mid;
            std::uint32_t k = left;
            while (i < mid && j < right)
            {
                const ExpandedDraw& a = draws[indices[i]];
                const ExpandedDraw& b = draws[indices[j]];
                bool takeLeft = true;
                if (byDepth)
                {
                    takeLeft =
                        a.sortDepth > b.sortDepth || (a.sortDepth == b.sortDepth && a.originalOrder <= b.originalOrder);
                }
                else
                {
                    takeLeft = a.sortKey < b.sortKey || (a.sortKey == b.sortKey && a.originalOrder <= b.originalOrder);
                }
                scratch[k++] = takeLeft ? indices[i++] : indices[j++];
            }
            while (i < mid)
            {
                scratch[k++] = indices[i++];
            }
            while (j < right)
            {
                scratch[k++] = indices[j++];
            }
        }
        std::memcpy(indices, scratch, sizeof(std::uint32_t) * count);
        if (width > (count / 2U))
        {
            break;
        }
    }
}

void EncodeClearColor(const Core::Math::Vec4& linear, TargetColorSpace colorSpace, RHI::ClearColor& outClear) noexcept
{
    outClear.r = linear.x;
    outClear.g = linear.y;
    outClear.b = linear.z;
    outClear.a = linear.w;
    if (colorSpace == TargetColorSpace::ManualSrgb)
    {
        outClear.r = LinearToSrgbChannel(linear.x);
        outClear.g = LinearToSrgbChannel(linear.y);
        outClear.b = LinearToSrgbChannel(linear.z);
    }
}

[[nodiscard]] bool ValidateCamera(const RenderCameraView& camera, float aspect) noexcept
{
    if (!IsFiniteMat4(camera.viewMatrix) || !IsFiniteVec3(camera.position) || !IsFiniteFloat(camera.nearPlane) ||
        !IsFiniteFloat(camera.farPlane) || !IsFiniteFloat(aspect) || aspect <= 0.0F || camera.nearPlane <= 0.0F ||
        camera.farPlane <= camera.nearPlane)
    {
        return false;
    }
    const float det3 = ExtractLinearMat3(camera.viewMatrix).Determinant();
    if (!IsFiniteFloat(det3) || Core::Math::Abs(det3) <= Core::Math::kEpsilon)
    {
        return false;
    }
    if (camera.projection == RenderCameraProjection::Perspective)
    {
        return IsFiniteFloat(camera.verticalFovRadians) && camera.verticalFovRadians > 0.0F &&
               camera.verticalFovRadians < Core::Math::kPi;
    }
    if (camera.projection == RenderCameraProjection::Orthographic)
    {
        return IsFiniteFloat(camera.orthoHalfHeight) && camera.orthoHalfHeight > 0.0F;
    }
    return false;
}

[[nodiscard]] Core::Math::Mat4 MakeProjection(const RenderCameraView& camera, float aspect,
                                              Core::Math::ClipDepthMode clipDepthMode) noexcept
{
    if (camera.projection == RenderCameraProjection::Orthographic)
    {
        const float halfH = camera.orthoHalfHeight;
        const float halfW = halfH * aspect;
        return Core::Math::Mat4::Orthographic(-halfW, halfW, -halfH, halfH, camera.nearPlane, camera.farPlane,
                                              clipDepthMode);
    }
    return Core::Math::Mat4::Perspective(camera.verticalFovRadians, aspect, camera.nearPlane, camera.farPlane,
                                         clipDepthMode);
}
} // namespace

Core::Result<void> RenderSystem::Impl::RenderForwardFrame(const RenderSceneView& view) noexcept
{
    stats.drawCallCount = 0U;
    stats.triangleCount = 0U;
    stats.debugLineCount = 0U;
    stats.skippedDrawItemCount = 0U;
    stats.skippedLightCount = 0U;
    stats.clippedLightCount = 0U;
    stats.clippedDebugVertexCount = 0U;
    stats.drainedResourceEventCount = 0U;
    stats.pipelineSwitchCount = 0U;
    stats.materialBindCount = 0U;

    auto events = cache.ProcessResourceEvents(stats);
    if (!events)
    {
        return events.GetError();
    }
    ++cache.frameCounter;

    const RenderTargetDesc& target = view.target;
    const bool hasSwapChain = target.swapChain.IsValid();
    const bool hasColorTexture = target.colorTexture.IsValid();
    if (hasSwapChain == hasColorTexture)
    {
        return MakeRendererError(RendererError::InvalidRenderTarget);
    }
    if (!IsSupportedColorFormat(target.colorFormat) || !IsSupportedDepthFormat(target.depthStencilFormat))
    {
        return MakeRendererError(RendererError::InvalidRenderTarget);
    }
    if (hasSwapChain && target.width == 0U && target.height == 0U)
    {
        return Core::Result<void>::Ok();
    }
    if (target.width == 0U || target.height == 0U)
    {
        return MakeRendererError(RendererError::InvalidRenderTarget);
    }
    const bool hasDepth = target.depthStencilFormat != RHI::Format::Undefined;
    if (hasColorTexture)
    {
        if (hasDepth != target.depthStencilTexture.IsValid())
        {
            return MakeRendererError(RendererError::InvalidRenderTarget);
        }
    }

    float aspect = view.camera.aspectRatio;
    if (aspect <= 0.0F)
    {
        aspect = static_cast<float>(target.width) / static_cast<float>(target.height);
    }
    if (!ValidateCamera(view.camera, aspect) || !IsFiniteVec4(view.camera.clearColor))
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    const Core::Math::Mat4 projection = MakeProjection(view.camera, aspect, clipDepthMode);
    if (view.camera.projection == RenderCameraProjection::Perspective)
    {
        if (projection.At(3U, 2U) != 1.0F)
        {
            return MakeRendererError(RendererError::InvalidArgument);
        }
    }
    else if (projection.At(0U, 0U) == 0.0F || projection.At(1U, 1U) == 0.0F)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    const Core::Math::Mat4 viewProjection = projection * view.camera.viewMatrix;
    const float viewDet = ExtractLinearMat3(view.camera.viewMatrix).Determinant();
    const bool cameraMirrored = viewDet < 0.0F;
    const TargetColorSpace colorSpace = ColorSpaceFromFormat(target.colorFormat);
    const RHI::CompareOp depthCompare = DepthCompareOp(clipDepthMode);

    bool warnedDraw = false;
    bool warnedLight = false;
    bool warnedClipDraw = false;
    auto skipDraw = [&]() noexcept
    {
        ++stats.skippedDrawItemCount;
        if (!warnedDraw)
        {
            MJQ_LOG_WARNING(logger, "Renderer", "Skipped invalid draw item");
            warnedDraw = true;
        }
    };
    auto clipDraw = [&]() noexcept
    {
        ++stats.skippedDrawItemCount;
        if (!warnedClipDraw)
        {
            MJQ_LOG_WARNING(logger, "Renderer", "Clipped expanded draw items at maxExpandedDrawsPerFrame");
            warnedClipDraw = true;
        }
    };
    auto skipLight = [&]() noexcept
    {
        ++stats.skippedLightCount;
        if (!warnedLight)
        {
            MJQ_LOG_WARNING(logger, "Renderer", "Skipped invalid light");
            warnedLight = true;
        }
    };

    PerFrameStd140 perFrame{};
    StoreMat4(view.camera.viewMatrix, perFrame.view);
    StoreMat4(projection, perFrame.projection);
    StoreMat4(viewProjection, perFrame.viewProjection);
    perFrame.cameraPosition[0] = view.camera.position.x;
    perFrame.cameraPosition[1] = view.camera.position.y;
    perFrame.cameraPosition[2] = view.camera.position.z;
    perFrame.cameraPosition[3] = 1.0F;
    perFrame.ambientColorIntensity[0] = view.environment.ambientColor.x;
    perFrame.ambientColorIntensity[1] = view.environment.ambientColor.y;
    perFrame.ambientColorIntensity[2] = view.environment.ambientColor.z;
    perFrame.ambientColorIntensity[3] = view.environment.ambientIntensity;
    perFrame.exposureParams[0] = view.environment.exposure;
    perFrame.exposureParams[1] = view.environment.skyboxExposure;
    perFrame.exposureParams[2] = static_cast<float>(view.environment.toneMapMode);
    perFrame.frameFlags[0] = device->GetCapabilities().uvOriginBottomLeft ? 1.0F : 0.0F;
    perFrame.frameFlags[1] = FarPlaneDepth(clipDepthMode);
    perFrame.frameCounts[2] = static_cast<std::uint32_t>(colorSpace);

    std::uint32_t directionalCount = 0U;
    const std::size_t directionalInput = view.directionalLightCount;
    for (std::size_t i = 0U; i < directionalInput; ++i)
    {
        if (view.directionalLights == nullptr)
        {
            skipLight();
            break;
        }
        if (directionalCount >= kMaxDirectionalLights)
        {
            stats.clippedLightCount += static_cast<std::uint32_t>(directionalInput - i);
            break;
        }
        const RenderDirectionalLight& light = view.directionalLights[i];
        if (!IsFiniteVec3(light.direction) || !IsFiniteVec3(light.color) || !IsFiniteFloat(light.intensity))
        {
            skipLight();
            continue;
        }
        DirectionalLightStd140& dst = perFrame.directionalLights[directionalCount++];
        dst.directionIntensity[0] = light.direction.x;
        dst.directionIntensity[1] = light.direction.y;
        dst.directionIntensity[2] = light.direction.z;
        dst.directionIntensity[3] = light.intensity;
        dst.color[0] = light.color.x;
        dst.color[1] = light.color.y;
        dst.color[2] = light.color.z;
        dst.color[3] = 1.0F;
    }

    std::uint32_t punctualCount = 0U;
    const std::size_t punctualInput = view.punctualLightCount;
    for (std::size_t i = 0U; i < punctualInput; ++i)
    {
        if (view.punctualLights == nullptr)
        {
            skipLight();
            break;
        }
        if (punctualCount >= kMaxPunctualLights)
        {
            stats.clippedLightCount += static_cast<std::uint32_t>(punctualInput - i);
            break;
        }
        const RenderPunctualLight& light = view.punctualLights[i];
        if (!IsFiniteVec3(light.position) || !IsFiniteVec3(light.direction) || !IsFiniteVec3(light.color) ||
            !IsFiniteFloat(light.range) || !IsFiniteFloat(light.intensity) ||
            !IsFiniteFloat(light.innerConeAngleRadians) || !IsFiniteFloat(light.outerConeAngleRadians) ||
            (light.type != RenderLightType::Point && light.type != RenderLightType::Spot))
        {
            skipLight();
            continue;
        }
        PunctualLightStd140& dst = perFrame.punctualLights[punctualCount++];
        dst.positionType[0] = light.position.x;
        dst.positionType[1] = light.position.y;
        dst.positionType[2] = light.position.z;
        dst.positionType[3] = static_cast<float>(light.type);
        dst.directionRange[0] = light.direction.x;
        dst.directionRange[1] = light.direction.y;
        dst.directionRange[2] = light.direction.z;
        dst.directionRange[3] = light.range;
        dst.colorIntensity[0] = light.color.x;
        dst.colorIntensity[1] = light.color.y;
        dst.colorIntensity[2] = light.color.z;
        dst.colorIntensity[3] = light.intensity;
        dst.coneAngles[0] = light.innerConeAngleRadians;
        dst.coneAngles[1] = light.outerConeAngleRadians;
    }
    perFrame.frameCounts[0] = directionalCount;
    perFrame.frameCounts[1] = punctualCount;

    std::uint32_t expandedCount = 0U;
    const std::uint32_t drawCapacity = config.maxExpandedDrawsPerFrame;
    auto appendDraw = [&](ExpandedDraw& draw) noexcept -> bool
    {
        if (expandedCount >= drawCapacity)
        {
            clipDraw();
            return false;
        }
        draw.originalOrder = expandedCount;
        expandedDraws[expandedCount++] = draw;
        return true;
    };

    if (view.drawItemCount > 0U && view.drawItems == nullptr)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    for (std::size_t itemIndex = 0U; itemIndex < view.drawItemCount; ++itemIndex)
    {
        const RenderDrawItem& item = view.drawItems[itemIndex];
        const bool hasModel = item.model.IsValid();
        const bool hasMesh = item.mesh.IsValid();
        if (hasModel == hasMesh || !IsFiniteMat4(item.worldMatrix) || !IsFiniteVec4(item.tintColor))
        {
            skipDraw();
            continue;
        }
        const float itemDet = ExtractLinearMat3(item.worldMatrix).Determinant();
        if (!IsFiniteFloat(itemDet) || Core::Math::Abs(itemDet) <= Core::Math::kEpsilon)
        {
            skipDraw();
            continue;
        }

        if (hasMesh)
        {
            MeshSlot* mesh = cache.TryGetMesh(item.mesh);
            if (mesh == nullptr)
            {
                skipDraw();
                continue;
            }
            MaterialSlot* materialSlot = &cache.defaultMaterialSlot;
            if (item.materialOverride.IsValid())
            {
                materialSlot = cache.TryGetMaterial(item.materialOverride);
                if (materialSlot == nullptr)
                {
                    skipDraw();
                    continue;
                }
            }
            if (!cache.EnsureMaterialBindGroup(*materialSlot))
            {
                skipDraw();
                continue;
            }
            ExpandedDraw draw{};
            draw.vertexBuffer = mesh->vertexBuffer;
            draw.indexBuffer = mesh->indexBuffer;
            draw.materialBindGroup = materialSlot->bindGroup;
            draw.firstIndex = 0U;
            draw.indexCount = mesh->indexCount;
            draw.vertexOffset = 0;
            draw.doubleSided = materialSlot->desc.doubleSided;
            draw.geomNeg = item.worldNegativeScale;
            draw.useDerivativeTangents = mesh->useDerivativeTangents;
            draw.alphaMode = materialSlot->desc.alphaMode;
            draw.world = item.worldMatrix;
            draw.tintColor = item.tintColor;
            const Core::Math::Aabb worldBounds = mesh->localBounds.Transform(draw.world);
            const Core::Math::Vec3 center =
                worldBounds.IsValid() ? worldBounds.Center() : draw.world.TransformPoint(Core::Math::Vec3{});
            draw.sortDepth = view.camera.viewMatrix.TransformPoint(center).z;
            const bool effectiveNeg = cameraMirrored != draw.geomNeg;
            draw.sortKey = MakeOpaqueSortKey(PsoVariant(draw.doubleSided, effectiveNeg), materialSlot->bindGroup.raw,
                                             mesh->vertexBuffer.raw);
            if (!appendDraw(draw))
            {
                continue;
            }
            continue;
        }

        auto modelResult = cache.EnsureModel(item.model);
        if (!modelResult)
        {
            skipDraw();
            continue;
        }
        CachedModel* model = modelResult.Value();
        const bool drawAll = item.nodeIndex == kAllModelNodes;
        if (!drawAll && item.nodeIndex >= model->nodeCount)
        {
            skipDraw();
            continue;
        }
        const std::uint32_t nodeBegin = drawAll ? 0U : item.nodeIndex;
        const std::uint32_t nodeEnd = drawAll ? model->nodeCount : (item.nodeIndex + 1U);
        bool appendedAny = false;
        for (std::uint32_t nodeIndex = nodeBegin; nodeIndex < nodeEnd; ++nodeIndex)
        {
            const GpuNode& node = model->nodes[nodeIndex];
            if (node.primitiveCount == 0U)
            {
                continue;
            }
            const Core::Math::Mat4 world = item.worldMatrix * node.accumulatedTransform;
            const float worldDet = ExtractLinearMat3(world).Determinant();
            if (!IsFiniteMat4(world) || !IsFiniteFloat(worldDet) || Core::Math::Abs(worldDet) <= Core::Math::kEpsilon)
            {
                continue;
            }
            const bool geomNeg = item.worldNegativeScale != node.accumulatedNegativeScale;
            for (std::uint32_t p = 0U; p < node.primitiveCount; ++p)
            {
                const std::uint32_t primitiveIndex = node.firstPrimitive + p;
                if (primitiveIndex >= model->primitiveCount)
                {
                    continue;
                }
                const GpuPrimitive& primitive = model->primitives[primitiveIndex];
                MaterialSlot* overrideSlot = nullptr;
                RHI::BindGroupHandle materialBind{};
                Resource::AlphaMode alphaMode = Resource::AlphaMode::Opaque;
                bool doubleSided = false;
                if (item.materialOverride.IsValid())
                {
                    overrideSlot = cache.TryGetMaterial(item.materialOverride);
                    if (overrideSlot == nullptr || !cache.EnsureMaterialBindGroup(*overrideSlot))
                    {
                        continue;
                    }
                    materialBind = overrideSlot->bindGroup;
                    alphaMode = overrideSlot->desc.alphaMode;
                    doubleSided = overrideSlot->desc.doubleSided;
                }
                else if (primitive.materialIndex < 0)
                {
                    if (!cache.EnsureMaterialBindGroup(cache.defaultMaterialSlot))
                    {
                        continue;
                    }
                    materialBind = cache.defaultMaterialSlot.bindGroup;
                    alphaMode = cache.defaultMaterial.alphaMode;
                    doubleSided = cache.defaultMaterial.doubleSided;
                }
                else
                {
                    const std::uint32_t materialIndex = static_cast<std::uint32_t>(primitive.materialIndex);
                    if (materialIndex >= model->materialCount ||
                        !cache.EnsureModelMaterialBindGroup(*model, materialIndex))
                    {
                        if (!cache.EnsureMaterialBindGroup(cache.defaultMaterialSlot))
                        {
                            continue;
                        }
                        materialBind = cache.defaultMaterialSlot.bindGroup;
                        alphaMode = cache.defaultMaterial.alphaMode;
                        doubleSided = cache.defaultMaterial.doubleSided;
                    }
                    else
                    {
                        materialBind = model->materialBindGroups[materialIndex];
                        alphaMode = model->materials[materialIndex].alphaMode;
                        doubleSided = model->materials[materialIndex].doubleSided;
                    }
                }

                ExpandedDraw draw{};
                draw.vertexBuffer = model->vertexBuffer;
                draw.indexBuffer = model->indexBuffer;
                draw.materialBindGroup = materialBind;
                draw.firstIndex = primitive.firstIndex;
                draw.indexCount = primitive.indexCount;
                draw.vertexOffset = primitive.vertexOffset;
                draw.doubleSided = doubleSided;
                draw.geomNeg = geomNeg;
                draw.useDerivativeTangents = primitive.useDerivativeTangents;
                draw.alphaMode = alphaMode;
                draw.world = world;
                draw.tintColor = item.tintColor;
                const Core::Math::Aabb worldBounds = primitive.localBounds.Transform(world);
                const Core::Math::Vec3 center =
                    worldBounds.IsValid() ? worldBounds.Center() : world.TransformPoint(Core::Math::Vec3{});
                draw.sortDepth = view.camera.viewMatrix.TransformPoint(center).z;
                const bool effectiveNeg = cameraMirrored != geomNeg;
                draw.sortKey =
                    MakeOpaqueSortKey(PsoVariant(doubleSided, effectiveNeg), materialBind.raw, model->vertexBuffer.raw);
                if (!appendDraw(draw))
                {
                    continue;
                }
                appendedAny = true;
            }
        }
        if (!appendedAny && expandedCount < drawCapacity)
        {
            skipDraw();
        }
    }

    std::uint32_t opaqueCount = 0U;
    std::uint32_t blendCount = 0U;
    for (std::uint32_t i = 0U; i < expandedCount; ++i)
    {
        if (expandedDraws[i].alphaMode == Resource::AlphaMode::Blend)
        {
            sortIndices[drawCapacity - 1U - blendCount] = i;
            ++blendCount;
        }
        else
        {
            sortIndices[opaqueCount++] = i;
        }
    }
    std::uint32_t* blendIndices = sortIndices + (drawCapacity - blendCount);
    StableMergeSort(sortIndices, sortScratch, opaqueCount, expandedDraws, false);
    StableMergeSort(blendIndices, sortScratch, blendCount, expandedDraws, true);

    std::memset(perDrawStaging, 0, perDrawStagingBytes);
    auto writePerDraw = [&](std::uint32_t slot, const ExpandedDraw& draw) noexcept
    {
        PerDrawStd140 uniforms{};
        StoreMat4(draw.world, uniforms.world);
        StoreMat4(MakeNormalMatrix(draw.world), uniforms.normalMatrix);
        uniforms.tintColor[0] = draw.tintColor.x;
        uniforms.tintColor[1] = draw.tintColor.y;
        uniforms.tintColor[2] = draw.tintColor.z;
        uniforms.tintColor[3] = draw.tintColor.w;
        uniforms.drawFlags[0] = draw.useDerivativeTangents ? 1U : 0U;
        uniforms.drawFlags[1] = draw.geomNeg ? 1U : 0U;
        std::memcpy(perDrawStaging + (static_cast<std::size_t>(slot) * cache.perDrawStride), &uniforms,
                    sizeof(PerDrawStd140));
    };
    for (std::uint32_t i = 0U; i < opaqueCount; ++i)
    {
        writePerDraw(i, expandedDraws[sortIndices[i]]);
    }
    for (std::uint32_t i = 0U; i < blendCount; ++i)
    {
        writePerDraw(opaqueCount + i, expandedDraws[blendIndices[i]]);
    }

    auto uploadedFrame = device->UpdateBuffer(
        cache.perFrameBuffer, 0U,
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(&perFrame), sizeof(PerFrameStd140)));
    if (!uploadedFrame)
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }
    if (expandedCount > 0U)
    {
        const std::size_t uploadBytes = static_cast<std::size_t>(expandedCount) * cache.perDrawStride;
        auto uploadedDraws =
            device->UpdateBuffer(cache.perDrawBuffer, 0U, std::span<const std::byte>(perDrawStaging, uploadBytes));
        if (!uploadedDraws)
        {
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
    }

    std::uint32_t depthTestedVertices = 0U;
    std::uint32_t overlayVertices = 0U;
    const std::uint32_t maxDebugVertices = config.maxDebugLineVerticesPerFrame;
    auto copyDebug = [&](const Debug::DebugLineVertex* src, std::size_t count, std::uint32_t& written) noexcept
    {
        if (src == nullptr || count == 0U)
        {
            return;
        }
        std::uint32_t available = maxDebugVertices - (depthTestedVertices + overlayVertices);
        std::uint32_t take = static_cast<std::uint32_t>(count);
        if (take > available)
        {
            stats.clippedDebugVertexCount += take - available;
            take = available;
        }
        if ((take % 2U) != 0U)
        {
            ++stats.clippedDebugVertexCount;
            --take;
        }
        if (take == 0U)
        {
            return;
        }
        std::memcpy(debugStaging + depthTestedVertices + overlayVertices, src,
                    static_cast<std::size_t>(take) * sizeof(Debug::DebugLineVertex));
        written = take;
    };
    copyDebug(view.debugDraw.depthTestedVertices, view.debugDraw.depthTestedVertexCount, depthTestedVertices);
    copyDebug(view.debugDraw.overlayVertices, view.debugDraw.overlayVertexCount, overlayVertices);
    const std::uint32_t debugVertexCount = depthTestedVertices + overlayVertices;
    if (debugVertexCount > 0U)
    {
        auto uploadedDebug = device->UpdateBuffer(
            cache.debugLineBuffer, 0U,
            std::span<const std::byte>(reinterpret_cast<const std::byte*>(debugStaging),
                                       static_cast<std::size_t>(debugVertexCount) * sizeof(Debug::DebugLineVertex)));
        if (!uploadedDebug)
        {
            return MakeRendererError(RendererError::GpuResourceCreationFailed);
        }
    }

    renderGraph.Reset();
    RgAccess passAccesses[2]{};
    std::uint32_t passAccessCount = 0U;
    if (hasSwapChain)
    {
        auto importedSwapChain = renderGraph.ImportSwapChain(target.swapChain);
        if (!importedSwapChain)
        {
            return importedSwapChain.GetError();
        }
        passAccesses[passAccessCount++] = RgAccess{.resource = importedSwapChain.Value(),
                                                   .state = RHI::ResourceState::ColorAttachment,
                                                   .isWrite = true,
                                                   .readsPrevious = false};
    }
    else
    {
        RHI::TextureDesc colorDesc{};
        colorDesc.width = target.width;
        colorDesc.height = target.height;
        colorDesc.mipLevels = 1U;
        colorDesc.dimension = RHI::TextureDimension::Tex2D;
        colorDesc.format = target.colorFormat;
        colorDesc.usage = RHI::TextureUsage::RenderAttachment;
        // initialState = Undefined assumes ForwardMainPass begins with LoadOp::Clear; update if LoadOp::Load is added.
        auto importedColor = renderGraph.ImportTexture(target.colorTexture, colorDesc, RHI::ResourceState::Undefined,
                                                       false, RHI::ResourceState::Undefined);
        if (!importedColor)
        {
            return importedColor.GetError();
        }
        passAccesses[passAccessCount++] = RgAccess{.resource = importedColor.Value(),
                                                   .state = RHI::ResourceState::ColorAttachment,
                                                   .isWrite = true,
                                                   .readsPrevious = false};
        if (hasDepth)
        {
            RHI::TextureDesc depthDesc{};
            depthDesc.width = target.width;
            depthDesc.height = target.height;
            depthDesc.mipLevels = 1U;
            depthDesc.dimension = RHI::TextureDimension::Tex2D;
            depthDesc.format = target.depthStencilFormat;
            depthDesc.usage = RHI::TextureUsage::RenderAttachment;
            auto importedDepth =
                renderGraph.ImportTexture(target.depthStencilTexture, depthDesc, RHI::ResourceState::Undefined, false,
                                          RHI::ResourceState::Undefined);
            if (!importedDepth)
            {
                return importedDepth.GetError();
            }
            passAccesses[passAccessCount++] = RgAccess{.resource = importedDepth.Value(),
                                                       .state = RHI::ResourceState::DepthStencilWrite,
                                                       .isWrite = true,
                                                       .readsPrevious = false};
        }
    }

    Core::Math::Vec4 clearLinear = view.camera.clearColor;
    if (view.environment.skyboxMode == RenderSkyboxMode::SolidColor)
    {
        clearLinear = view.environment.solidBackgroundColor;
    }
    RHI::ClearColor clearColor{};
    EncodeClearColor(clearLinear, colorSpace, clearColor);

    struct ForwardPassData
    {
        RenderSystem::Impl* self = nullptr;
        const RenderSceneView* view = nullptr;
        const RenderTargetDesc* target = nullptr;
        RHI::ClearColor clearColor{};
        bool hasSwapChain = false;
        bool hasDepth = false;
        bool cameraMirrored = false;
        RHI::CompareOp depthCompare = RHI::CompareOp::LessEqual;
        std::uint32_t opaqueCount = 0U;
        std::uint32_t blendCount = 0U;
        const std::uint32_t* blendIndices = nullptr;
        std::uint32_t depthTestedVertices = 0U;
        std::uint32_t overlayVertices = 0U;
        std::uint32_t debugVertexCount = 0U;
        bool* warnedDraw = nullptr;
    };

    ForwardPassData passData{.self = this,
                             .view = &view,
                             .target = &target,
                             .clearColor = clearColor,
                             .hasSwapChain = hasSwapChain,
                             .hasDepth = hasDepth,
                             .cameraMirrored = cameraMirrored,
                             .depthCompare = depthCompare,
                             .opaqueCount = opaqueCount,
                             .blendCount = blendCount,
                             .blendIndices = blendIndices,
                             .depthTestedVertices = depthTestedVertices,
                             .overlayVertices = overlayVertices,
                             .debugVertexCount = debugVertexCount,
                             .warnedDraw = &warnedDraw};

    auto executeForwardPass = [](void* userData, RHI::CommandList& cmd,
                                 const RgPassResources&) noexcept -> Core::Result<void>
    {
        auto& data = *static_cast<ForwardPassData*>(userData);
        RenderSystem::Impl& self = *data.self;
        const RenderSceneView& sceneView = *data.view;
        const RenderTargetDesc& rt = *data.target;
        bool& warned = *data.warnedDraw;

        RHI::RenderPassBeginDesc pass{};
        if (data.hasSwapChain)
        {
            pass.swapChain = rt.swapChain;
            pass.swapChainClearColor = data.clearColor;
            pass.swapChainClearDepth.depth = DepthClearValue(self.clipDepthMode);
        }
        else
        {
            pass.colorAttachments[0].texture = rt.colorTexture;
            pass.colorAttachments[0].clearValue = data.clearColor;
            pass.colorAttachmentCount = 1U;
            if (data.hasDepth)
            {
                pass.depthStencilAttachment.texture = rt.depthStencilTexture;
                pass.depthStencilAttachment.clearValue.depth = DepthClearValue(self.clipDepthMode);
                pass.hasDepthStencil = true;
            }
        }
        cmd.BeginRenderPass(pass);
        cmd.SetViewport(RHI::Viewport{.x = 0.0F,
                                      .y = 0.0F,
                                      .width = static_cast<float>(rt.width),
                                      .height = static_cast<float>(rt.height),
                                      .minDepth = 0.0F,
                                      .maxDepth = 1.0F});
        cmd.SetScissor(RHI::ScissorRect{.x = 0, .y = 0, .width = rt.width, .height = rt.height});

        RHI::GraphicsPipelineHandle lastPipeline{};
        RHI::BindGroupHandle lastMaterial{};
        auto bindPipeline = [&](RHI::GraphicsPipelineHandle graphicsPipeline) noexcept
        {
            if (graphicsPipeline.raw != lastPipeline.raw)
            {
                cmd.SetGraphicsPipeline(graphicsPipeline);
                cmd.SetBindGroup(0U, self.cache.group0BindGroup);
                lastPipeline = graphicsPipeline;
                lastMaterial = {};
                ++self.stats.pipelineSwitchCount;
            }
        };
        auto skipOnPipelineCapacity = [&](const Core::Error& error) noexcept -> bool
        {
            if (error.code != ToErrorCode(RendererError::CapacityExceeded))
            {
                return false;
            }
            ++self.stats.skippedDrawItemCount;
            if (!warned)
            {
                MJQ_LOG_WARNING(self.logger, "Renderer", "Skipped draw item after pipeline cache overflow");
                warned = true;
            }
            return true;
        };
        auto drawOpaqueOrBlend = [&](const ExpandedDraw& draw, std::uint32_t perDrawSlot,
                                     bool blend) noexcept -> Core::Result<void>
        {
            const bool effectiveNeg = data.cameraMirrored != draw.geomNeg;
            PipelineKey key{};
            key.program = PipelineProgram::ForwardPbr;
            key.cullMode = draw.doubleSided ? RHI::CullMode::Disabled : RHI::CullMode::Back;
            key.frontFace = effectiveNeg ? RHI::FrontFace::CounterClockwise : RHI::FrontFace::Clockwise;
            key.blendEnable = blend;
            key.depthTestEnable = data.hasDepth;
            key.depthWriteEnable = data.hasDepth && !blend;
            key.depthCompareOp = data.depthCompare;
            key.clipDepthMode = self.clipDepthMode;
            key.colorFormat = rt.colorFormat;
            key.depthStencilFormat = rt.depthStencilFormat;
            key.topology = RHI::PrimitiveTopology::TriangleList;
            auto graphicsPipeline = self.cache.GetOrCreatePipeline(key);
            if (!graphicsPipeline)
            {
                if (skipOnPipelineCapacity(graphicsPipeline.GetError()))
                {
                    return Core::Result<void>::Ok();
                }
                return graphicsPipeline.GetError();
            }
            bindPipeline(graphicsPipeline.Value());
            if (draw.materialBindGroup.raw != lastMaterial.raw)
            {
                cmd.SetBindGroup(1U, draw.materialBindGroup);
                lastMaterial = draw.materialBindGroup;
                ++self.stats.materialBindCount;
            }
            const std::uint32_t dynamicOffset = perDrawSlot * self.cache.perDrawStride;
            cmd.SetBindGroup(2U, self.cache.perDrawBindGroup, std::span<const std::uint32_t>(&dynamicOffset, 1U));
            cmd.SetVertexBuffer(0U, draw.vertexBuffer);
            cmd.SetIndexBuffer(draw.indexBuffer, RHI::IndexType::Uint32);
            cmd.DrawIndexed(draw.indexCount, 1U, draw.firstIndex, draw.vertexOffset);
            ++self.stats.drawCallCount;
            self.stats.triangleCount += draw.indexCount / 3U;
            return Core::Result<void>::Ok();
        };

        for (std::uint32_t i = 0U; i < data.opaqueCount; ++i)
        {
            auto drawn = drawOpaqueOrBlend(self.expandedDraws[self.sortIndices[i]], i, false);
            if (!drawn)
            {
                return drawn.GetError();
            }
        }

        if (sceneView.environment.skyboxMode == RenderSkyboxMode::Cubemap)
        {
            auto cubemap = self.cache.EnsureCubemap(sceneView.environment.skyboxFaces);
            if (cubemap)
            {
                PipelineKey key{};
                key.program = PipelineProgram::Skybox;
                key.cullMode = RHI::CullMode::Disabled;
                key.frontFace = RHI::FrontFace::Clockwise;
                key.blendEnable = false;
                key.depthTestEnable = data.hasDepth;
                key.depthWriteEnable = false;
                key.depthCompareOp = data.depthCompare;
                key.clipDepthMode = self.clipDepthMode;
                key.colorFormat = rt.colorFormat;
                key.depthStencilFormat = rt.depthStencilFormat;
                key.topology = RHI::PrimitiveTopology::TriangleList;
                auto graphicsPipeline = self.cache.GetOrCreatePipeline(key);
                if (!graphicsPipeline)
                {
                    if (!skipOnPipelineCapacity(graphicsPipeline.GetError()))
                    {
                        return graphicsPipeline.GetError();
                    }
                }
                else
                {
                    bindPipeline(graphicsPipeline.Value());
                    cmd.SetBindGroup(1U, cubemap.Value()->bindGroup);
                    lastMaterial = {};
                    cmd.Draw(3U);
                    ++self.stats.drawCallCount;
                }
            }
        }

        for (std::uint32_t i = 0U; i < data.blendCount; ++i)
        {
            auto drawn = drawOpaqueOrBlend(self.expandedDraws[data.blendIndices[i]], data.opaqueCount + i, true);
            if (!drawn)
            {
                return drawn.GetError();
            }
        }

        if (data.debugVertexCount > 0U)
        {
            lastMaterial = {};
            cmd.SetVertexBuffer(0U, self.cache.debugLineBuffer);
            if (data.depthTestedVertices > 0U)
            {
                PipelineKey key{};
                key.program = PipelineProgram::DebugLine;
                key.cullMode = RHI::CullMode::Disabled;
                key.frontFace = RHI::FrontFace::Clockwise;
                key.blendEnable = true;
                key.depthTestEnable = data.hasDepth;
                key.depthWriteEnable = false;
                key.depthCompareOp = data.depthCompare;
                key.clipDepthMode = self.clipDepthMode;
                key.colorFormat = rt.colorFormat;
                key.depthStencilFormat = rt.depthStencilFormat;
                key.topology = RHI::PrimitiveTopology::LineList;
                auto graphicsPipeline = self.cache.GetOrCreatePipeline(key);
                if (!graphicsPipeline)
                {
                    if (!skipOnPipelineCapacity(graphicsPipeline.GetError()))
                    {
                        return graphicsPipeline.GetError();
                    }
                }
                else
                {
                    bindPipeline(graphicsPipeline.Value());
                    cmd.Draw(data.depthTestedVertices);
                    ++self.stats.drawCallCount;
                    self.stats.debugLineCount += data.depthTestedVertices / 2U;
                }
            }
            if (data.overlayVertices > 0U)
            {
                PipelineKey key{};
                key.program = PipelineProgram::DebugLine;
                key.cullMode = RHI::CullMode::Disabled;
                key.frontFace = RHI::FrontFace::Clockwise;
                key.blendEnable = true;
                key.depthTestEnable = false;
                key.depthWriteEnable = false;
                key.depthCompareOp = data.depthCompare;
                key.clipDepthMode = self.clipDepthMode;
                key.colorFormat = rt.colorFormat;
                key.depthStencilFormat = rt.depthStencilFormat;
                key.topology = RHI::PrimitiveTopology::LineList;
                auto graphicsPipeline = self.cache.GetOrCreatePipeline(key);
                if (!graphicsPipeline)
                {
                    if (!skipOnPipelineCapacity(graphicsPipeline.GetError()))
                    {
                        return graphicsPipeline.GetError();
                    }
                }
                else
                {
                    bindPipeline(graphicsPipeline.Value());
                    cmd.SetVertexBuffer(0U, self.cache.debugLineBuffer,
                                        static_cast<std::uint64_t>(data.depthTestedVertices) * 16ULL);
                    cmd.Draw(data.overlayVertices);
                    ++self.stats.drawCallCount;
                    self.stats.debugLineCount += data.overlayVertices / 2U;
                }
            }
        }

        cmd.EndRenderPass();
        return Core::Result<void>::Ok();
    };

    auto added = renderGraph.AddPass("ForwardMainPass", std::span<const RgAccess>(passAccesses, passAccessCount),
                                     executeForwardPass, &passData);
    if (!added)
    {
        return added.GetError();
    }
    auto compiled = renderGraph.Compile();
    if (!compiled)
    {
        return compiled.GetError();
    }
    auto realized = renderGraph.Realize(transientPool);
    if (!realized)
    {
        return realized.GetError();
    }

    commandList.Reset();
    if (!commandList.Begin())
    {
        transientPool.ResetTouchedSlotsToUndefined();
        return MakeRendererError(RendererError::InternalFailure);
    }

    auto executed = renderGraph.Execute(commandList, transientPool);
    if (!executed)
    {
        commandList.Reset();
        return executed.GetError();
    }

    if (!commandList.End())
    {
        transientPool.ResetTouchedSlotsToUndefined();
        commandList.Reset();
        return MakeRendererError(RendererError::InternalFailure);
    }
    if (!device->Submit(commandList))
    {
        transientPool.ResetTouchedSlotsToUndefined();
        commandList.Reset();
        return MakeRendererError(RendererError::SubmitFailed);
    }

    transientPool.AdvanceFrame();

    if (debugContext != nullptr)
    {
        debugContext->RecordCounter("Renderer", "DrawCalls", static_cast<std::int64_t>(stats.drawCallCount));
        debugContext->RecordCounter("Renderer", "Triangles", static_cast<std::int64_t>(stats.triangleCount));
        debugContext->RecordCounter("Renderer", "SkippedDraws", static_cast<std::int64_t>(stats.skippedDrawItemCount));
    }
    return Core::Result<void>::Ok();
}
} // namespace MJQ::Renderer
