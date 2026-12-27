#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/RHI/RHI.h>
#include <MJQ/Renderer/Renderer.h>
#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <filesystem>
#include <string>

#include "RendererTestSupport.h"

TEST_CASE("RendererErrorAndConfig maps codes and rejects invalid Create config", "[Renderer][CPU]")
{
    using namespace MJQ::Renderer;
    REQUIRE(static_cast<std::uint32_t>(RendererError::InvalidArgument) == 1536U);
    REQUIRE(static_cast<std::uint32_t>(RendererError::InternalFailure) == 1548U);
    REQUIRE(std::string(RendererErrorToString(RendererError::UnsupportedPipeline)).find("pipeline") !=
            std::string::npos);

    MjqRendererTest::RequireError(RenderSystem::Create({}).GetError(), RendererError::InvalidArgument);

    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);

    RendererConfig config{};
    config.device = &device;
    config.resourceManager = &resources;
    config.pipeline = PipelineType::Deferred;
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::UnsupportedPipeline);

    config.pipeline = PipelineType::Forward;
    config.maxProceduralMeshes = 0U;
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);

    config.maxProceduralMeshes = 8U;
    config.maxDebugLineVerticesPerFrame = 3U;
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);

    config.maxDebugLineVerticesPerFrame = 16U;
    config.maxCachedPipelines = 8U;
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);

    config.maxCachedPipelines = 16U;
    config.shaderPathPrefix = "";
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);
    config.shaderPathPrefix = "..";
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);
    config.shaderPathPrefix = "C:/Shaders";
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);
    config.shaderPathPrefix = "Shaders\\Bad";
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);
    config.shaderPathPrefix = "/Shaders";
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);
    const std::string overlong(129U, 'A');
    config.shaderPathPrefix = overlong.c_str();
    MjqRendererTest::RequireError(RenderSystem::Create(config).GetError(), RendererError::InvalidArgument);

    RenderSystem idle;
    REQUIRE_FALSE(idle.IsInitialized());
    MjqRendererTest::RequireError(idle.CreateMesh({}).GetError(), RendererError::NotInitialized);
}

TEST_CASE("BuiltinShaderStrictLoad fails on missing or invalid shaders", "[Renderer][CPU]")
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::CountingAllocator allocator;

    MjqRendererTest::TempAssetRoot empty;
    std::filesystem::remove_all(empty.Path() / "Shaders");
    std::filesystem::create_directories(empty.Path() / "Shaders");
    auto emptyResources = MjqRendererTest::MakeManager(empty);
    MJQ::Renderer::RendererConfig config{};
    config.device = &device;
    config.resourceManager = &emptyResources;
    config.allocator = &allocator;
    MjqRendererTest::RequireError(MJQ::Renderer::RenderSystem::Create(config).GetError(),
                                  MJQ::Renderer::RendererError::ShaderLoadFailed);
    REQUIRE(allocator.LiveAllocations() == 0);

    MjqRendererTest::TempAssetRoot missing;
    std::filesystem::remove(missing.Path() / "Shaders" / "ForwardPbr.vert");
    auto missingResources = MjqRendererTest::MakeManager(missing);
    config.resourceManager = &missingResources;
    MjqRendererTest::RequireError(MJQ::Renderer::RenderSystem::Create(config).GetError(),
                                  MJQ::Renderer::RendererError::ShaderLoadFailed);
    REQUIRE(allocator.LiveAllocations() == 0);

    MjqRendererTest::TempAssetRoot broken;
    broken.WriteText("Shaders/ForwardPbr.vert", "#version 430 core\nthis is not valid glsl\n");
    auto brokenResources = MjqRendererTest::MakeManager(broken);
    config.resourceManager = &brokenResources;
    MjqRendererTest::RequireError(MJQ::Renderer::RenderSystem::Create(config).GetError(),
                                  MJQ::Renderer::RendererError::ShaderCompileFailed);
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("ViewValidationAndSorting covers view matrix, targets, and mesh handles", "[Renderer][CPU]")
{
    using MJQ::Core::Math::Mat4;
    using MJQ::Core::Math::Vec3;
    REQUIRE(MJQ::Renderer::MakeViewMatrixFromWorld(Mat4::Identity()).HasValue());
    Mat4 singular = Mat4::Identity();
    singular.columns[0] = MJQ::Core::Math::Vec4{0.0F, 0.0F, 0.0F, 0.0F};
    MjqRendererTest::RequireError(MJQ::Renderer::MakeViewMatrixFromWorld(singular).GetError(),
                                  MJQ::Renderer::RendererError::InvalidArgument);
    Mat4 nanMatrix = Mat4::Identity();
    nanMatrix.columns[3].x = std::nanf("");
    MjqRendererTest::RequireError(MJQ::Renderer::MakeViewMatrixFromWorld(nanMatrix).GetError(),
                                  MJQ::Renderer::RendererError::InvalidArgument);

    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);

    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    REQUIRE(renderer.RenderFrame(view).HasValue());

    view.target.colorFormat = MJQ::RHI::Format::R8Unorm;
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);
    const MJQ::RHI::Format legalColorFormats[5] = {MJQ::RHI::Format::RGBA8Srgb, MJQ::RHI::Format::RGBA8Unorm,
                                                   MJQ::RHI::Format::BGRA8Unorm, MJQ::RHI::Format::RGBA16Float,
                                                   MJQ::RHI::Format::RGBA32Float};
    for (MJQ::RHI::Format format : legalColorFormats)
    {
        auto legalTarget = MjqRendererTest::CreateTarget(device, format);
        view.target = MjqRendererTest::MakeTargetDesc(legalTarget);
        REQUIRE(renderer.RenderFrame(view).HasValue());
        MjqRendererTest::DestroyTarget(device, legalTarget);
    }
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.target.depthStencilFormat = MJQ::RHI::Format::Undefined;
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.target.depthStencilTexture = {};
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.target.depthStencilFormat = MJQ::RHI::Format::R8Unorm;
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);
    auto noDepthTarget =
        MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm, MJQ::RHI::Format::Undefined);
    view.target = MjqRendererTest::MakeTargetDesc(noDepthTarget);
    REQUIRE(renderer.RenderFrame(view).HasValue());
    MjqRendererTest::DestroyTarget(device, noDepthTarget);
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.target.swapChain = MJQ::RHI::SwapChainHandle::Pack(1U, 1U);
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.target.width = 0U;
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(),
                                  MJQ::Renderer::RendererError::InvalidRenderTarget);

    view.target = {};
    view.target.swapChain = MJQ::RHI::SwapChainHandle::Pack(1U, 1U);
    view.target.width = 0U;
    view.target.height = 0U;
    view.target.colorFormat = MJQ::RHI::Format::RGBA8Unorm;
    view.target.depthStencilFormat = MJQ::RHI::Format::Depth24PlusStencil8;
    REQUIRE(renderer.RenderFrame(view).HasValue());

    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera.nearPlane = 0.0F;
    MjqRendererTest::RequireError(renderer.RenderFrame(view).GetError(), MJQ::Renderer::RendererError::InvalidArgument);
    view.camera = MjqRendererTest::MakeOrthoCamera();

    MJQ::Resource::ModelVertex vertices[4]{};
    std::uint32_t indices[6]{};
    MjqRendererTest::FillQuad(vertices, indices, 1.0F, 0.8F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MJQ::Renderer::ProceduralMeshDesc meshDesc{};
    meshDesc.vertices = vertices;
    meshDesc.vertexCount = 4U;
    meshDesc.indices = indices;
    meshDesc.indexCount = 6U;
    meshDesc.localBounds = MJQ::Core::Math::Aabb::FromMinMax(Vec3{-0.8F, -0.8F, 1.0F}, Vec3{0.8F, 0.8F, 1.0F});
    auto mesh = renderer.CreateMesh(meshDesc);
    REQUIRE(mesh.HasValue());
    REQUIRE(renderer.IsMeshValid(mesh.Value()));

    auto material = renderer.CreateMaterial(MJQ::Renderer::MaterialDesc{});
    REQUIRE(material.HasValue());
    MJQ::Renderer::MaterialDesc updated{};
    updated.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    updated.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F};
    REQUIRE(renderer.UpdateMaterial(material.Value(), updated).HasValue());
    REQUIRE(renderer.GetMaterial(material.Value()).Value().shadingModel == MJQ::Renderer::ShadingModel::Unlit);

    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh.Value();
    item.materialOverride = material.Value();
    item.worldMatrix = Mat4::Identity();
    view.drawItems = &item;
    view.drawItemCount = 1U;
    REQUIRE(renderer.RenderFrame(view).HasValue());

    MJQ::Renderer::MaterialDesc blendGreen{};
    blendGreen.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    blendGreen.alphaMode = MJQ::Resource::AlphaMode::Blend;
    blendGreen.baseColorFactor = MJQ::Core::Math::Vec4{0.0F, 1.0F, 0.0F, 0.5F};
    blendGreen.doubleSided = true;
    MJQ::Renderer::MaterialDesc blendRed = blendGreen;
    blendRed.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 0.5F};
    auto greenBlend = renderer.CreateMaterial(blendGreen);
    auto redBlend = renderer.CreateMaterial(blendRed);
    REQUIRE(greenBlend.HasValue());
    REQUIRE(redBlend.HasValue());
    MJQ::Renderer::RenderDrawItem blendItems[2]{};
    blendItems[0].mesh = mesh.Value();
    blendItems[0].materialOverride = greenBlend.Value();
    blendItems[1].mesh = mesh.Value();
    blendItems[1].materialOverride = redBlend.Value();
    view.drawItems = blendItems;
    view.drawItemCount = 2U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    auto blendPixelsA = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    blendItems[0].materialOverride = redBlend.Value();
    blendItems[1].materialOverride = greenBlend.Value();
    REQUIRE(renderer.RenderFrame(view).HasValue());
    auto blendPixelsB = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const std::size_t blendCenter = (static_cast<std::size_t>(16U) * target.width + 16U) * 4U;
    REQUIRE(static_cast<std::uint8_t>(blendPixelsA[blendCenter]) >
            static_cast<std::uint8_t>(blendPixelsA[blendCenter + 1U]));
    REQUIRE(static_cast<std::uint8_t>(blendPixelsB[blendCenter + 1U]) >
            static_cast<std::uint8_t>(blendPixelsB[blendCenter]));

    view.drawItems = &item;
    view.drawItemCount = 1U;
    REQUIRE(renderer.DestroyMesh(mesh.Value()).HasValue());
    REQUIRE_FALSE(renderer.IsMeshValid(mesh.Value()));
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().skippedDrawItemCount >= 1U);

    MJQ::Renderer::RenderDirectionalLight badLight{};
    badLight.intensity = std::nanf("");
    view.drawItemCount = 0U;
    view.directionalLights = &badLight;
    view.directionalLightCount = 1U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().skippedLightCount >= 1U);

    MJQ::Renderer::RenderDirectionalLight lights[5]{};
    for (auto& light : lights)
    {
        light.direction = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
        light.intensity = 1.0F;
    }
    view.directionalLights = lights;
    view.directionalLightCount = 5U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().clippedLightCount >= 1U);

    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("ViewValidationAndSorting clips expanded draws and keeps sentinel meshes", "[Renderer][CPU]")
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    MJQ::Renderer::RendererConfig config{};
    config.maxExpandedDrawsPerFrame = 1U;
    auto renderer = MjqRendererTest::MakeRenderer(device, resources, config);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);

    MJQ::Resource::ModelVertex vertices[4]{};
    std::uint32_t indices[6]{};
    MjqRendererTest::FillQuad(vertices, indices, 1.0F, 0.8F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MJQ::Renderer::ProceduralMeshDesc meshDesc{};
    meshDesc.vertices = vertices;
    meshDesc.vertexCount = 4U;
    meshDesc.indices = indices;
    meshDesc.indexCount = 6U;
    meshDesc.localBounds = MJQ::Core::Math::Aabb::FromMinMax(MJQ::Core::Math::Vec3{-0.8F, -0.8F, 1.0F},
                                                             MJQ::Core::Math::Vec3{0.8F, 0.8F, 1.0F});
    auto sentinelMesh = renderer.CreateMesh(meshDesc);
    REQUIRE(sentinelMesh.HasValue());
    MjqRendererTest::FillQuad(vertices, indices, 1.2F, 0.4F, MJQ::Core::Math::Vec4{0.0F, 1.0F, 0.0F, 1.0F});
    auto authoredMesh = renderer.CreateMesh(meshDesc);
    REQUIRE(authoredMesh.HasValue());

    MJQ::Renderer::MaterialDesc unlit{};
    unlit.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    unlit.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F};
    unlit.doubleSided = true;
    auto material = renderer.CreateMaterial(unlit);
    REQUIRE(material.HasValue());

    MJQ::Renderer::RenderDrawItem items[2]{};
    items[0].mesh = sentinelMesh.Value();
    items[0].materialOverride = material.Value();
    items[1].mesh = authoredMesh.Value();
    items[1].materialOverride = material.Value();
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.drawItems = items;
    view.drawItemCount = 2U;
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().drawCallCount == 1U);
    REQUIRE(renderer.GetStats().skippedDrawItemCount >= 1U);

    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("StableFrameAllocation does not grow after warmup", "[Renderer][CPU]")
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    MjqRendererTest::CountingAllocator allocator;
    MJQ::Renderer::RendererConfig config{};
    config.allocator = &allocator;
    auto renderer = MjqRendererTest::MakeRenderer(device, resources, config);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);

    MJQ::Resource::ModelVertex vertices[4]{};
    std::uint32_t indices[6]{};
    MjqRendererTest::FillQuad(vertices, indices, 1.0F, 0.8F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MJQ::Renderer::ProceduralMeshDesc meshDesc{};
    meshDesc.vertices = vertices;
    meshDesc.vertexCount = 4U;
    meshDesc.indices = indices;
    meshDesc.indexCount = 6U;
    auto mesh = renderer.CreateMesh(meshDesc);
    REQUIRE(mesh.HasValue());
    auto material = renderer.CreateMaterial(MJQ::Renderer::MaterialDesc{});
    REQUIRE(material.HasValue());

    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh.Value();
    item.materialOverride = material.Value();
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.drawItems = &item;
    view.drawItemCount = 1U;
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    const std::int32_t liveAfterWarmup = allocator.LiveAllocations();
    const std::uint32_t callsAfterWarmup = allocator.AllocateCalls();
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(allocator.LiveAllocations() == liveAfterWarmup);
    REQUIRE(allocator.AllocateCalls() == callsAfterWarmup);
    REQUIRE(renderer.GetStats().estimatedGpuTextureBytes > 0U);

    MJQ::Renderer::RenderDrawItem batched[4]{};
    for (auto& draw : batched)
    {
        draw.mesh = mesh.Value();
        draw.materialOverride = material.Value();
    }
    view.drawItems = batched;
    view.drawItemCount = 4U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().drawCallCount == 4U);
    REQUIRE(renderer.GetStats().pipelineSwitchCount == 1U);
    REQUIRE(renderer.GetStats().materialBindCount == 1U);

    MJQ::Renderer::MaterialDesc otherDesc{};
    otherDesc.baseColorFactor = MJQ::Core::Math::Vec4{0.2F, 0.4F, 0.6F, 1.0F};
    auto otherMaterial = renderer.CreateMaterial(otherDesc);
    REQUIRE(otherMaterial.HasValue());
    batched[1].materialOverride = otherMaterial.Value();
    batched[3].materialOverride = otherMaterial.Value();
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().drawCallCount == 4U);
    REQUIRE(renderer.GetStats().pipelineSwitchCount == 1U);
    REQUIRE(renderer.GetStats().materialBindCount == 2U);

    MjqRendererTest::DestroyTarget(device, target);
}
