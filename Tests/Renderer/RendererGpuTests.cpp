#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Debug/Debug.h>
#include <MJQ/RHI/RHI.h>
#include <MJQ/Renderer/Renderer.h>
#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "RenderGraph.h"
#include "RenderGraphTransientPool.h"
#include "RendererTestSupport.h"

namespace
{
struct MeshQuad
{
    MJQ::Resource::ModelVertex vertices[4]{};
    std::uint32_t indices[6]{};
};

MeshQuad MakeQuad(float z, float extent, const MJQ::Core::Math::Vec4& tangent)
{
    MeshQuad quad{};
    MjqRendererTest::FillQuad(quad.vertices, quad.indices, z, extent, tangent);
    return quad;
}

MJQ::Renderer::MeshHandle CreateQuadMesh(MJQ::Renderer::RenderSystem& renderer, const MeshQuad& quad)
{
    MJQ::Renderer::ProceduralMeshDesc desc{};
    desc.vertices = quad.vertices;
    desc.vertexCount = 4U;
    desc.indices = quad.indices;
    desc.indexCount = 6U;
    desc.localBounds = MJQ::Core::Math::Aabb::FromMinMax(quad.vertices[0].position, quad.vertices[2].position);
    auto mesh = renderer.CreateMesh(desc);
    REQUIRE(mesh.HasValue());
    return mesh.Value();
}

struct MeshCube
{
    MJQ::Resource::ModelVertex vertices[24]{};
    std::uint32_t indices[36]{};
};

MeshCube MakeCube(const MJQ::Core::Math::Vec3& center, float halfExtent, bool authoredTangents,
                  bool inwardBackFaces = false)
{
    MeshCube cube{};
    MjqRendererTest::FillCube(cube.vertices, cube.indices, center, halfExtent, authoredTangents);
    if (inwardBackFaces)
    {
        for (std::uint32_t i = 0U; i < 36U; i += 3U)
        {
            const std::uint32_t swapped = cube.indices[i + 1U];
            cube.indices[i + 1U] = cube.indices[i + 2U];
            cube.indices[i + 2U] = swapped;
        }
        for (std::uint32_t i = 0U; i < 24U; ++i)
        {
            cube.vertices[i].normal = cube.vertices[i].normal * -1.0F;
        }
    }
    return cube;
}

MJQ::Renderer::MeshHandle CreateCubeMesh(MJQ::Renderer::RenderSystem& renderer, const MeshCube& cube)
{
    MJQ::Renderer::ProceduralMeshDesc desc{};
    desc.vertices = cube.vertices;
    desc.vertexCount = 24U;
    desc.indices = cube.indices;
    desc.indexCount = 36U;
    MJQ::Core::Math::Vec3 boundsMin = cube.vertices[0].position;
    MJQ::Core::Math::Vec3 boundsMax = cube.vertices[0].position;
    for (std::uint32_t i = 1U; i < 24U; ++i)
    {
        const MJQ::Core::Math::Vec3& position = cube.vertices[i].position;
        boundsMin.x = position.x < boundsMin.x ? position.x : boundsMin.x;
        boundsMin.y = position.y < boundsMin.y ? position.y : boundsMin.y;
        boundsMin.z = position.z < boundsMin.z ? position.z : boundsMin.z;
        boundsMax.x = position.x > boundsMax.x ? position.x : boundsMax.x;
        boundsMax.y = position.y > boundsMax.y ? position.y : boundsMax.y;
        boundsMax.z = position.z > boundsMax.z ? position.z : boundsMax.z;
    }
    desc.localBounds = MJQ::Core::Math::Aabb::FromMinMax(boundsMin, boundsMax);
    auto mesh = renderer.CreateMesh(desc);
    REQUIRE(mesh.HasValue());
    return mesh.Value();
}

MJQ::Renderer::MaterialHandle CreateUnlit(MJQ::Renderer::RenderSystem& renderer, MJQ::Core::Math::Vec4 color,
                                          MJQ::Resource::ImageHandle texture = {})
{
    MJQ::Renderer::MaterialDesc desc{};
    desc.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    desc.baseColorFactor = color;
    desc.baseColorTexture = texture;
    desc.doubleSided = true;
    auto material = renderer.CreateMaterial(desc);
    REQUIRE(material.HasValue());
    return material.Value();
}

void DrawOnce(MJQ::Renderer::RenderSystem& renderer, const MjqRendererTest::OffscreenTarget& target,
              const MJQ::Renderer::RenderDrawItem* items, std::size_t count,
              MJQ::Renderer::RenderEnvironmentView environment = {})
{
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.drawItems = items;
    view.drawItemCount = count;
    view.environment = environment;
    if (environment.skyboxMode == MJQ::Renderer::RenderSkyboxMode::SolidColor &&
        environment.solidBackgroundColor.x == 0.0F && environment.solidBackgroundColor.y == 0.0F &&
        environment.solidBackgroundColor.z == 0.0F && environment.ambientIntensity == 0.1F)
    {
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    }
    REQUIRE(renderer.RenderFrame(view).HasValue());
}
} // namespace

TEST_CASE("ColorSpaceEquivalence matches HardwareSrgb and ManualSrgb clears", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);

    auto drawClear = [&](MJQ::RHI::Format format)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        MJQ::Renderer::RenderSceneView view{};
        view.target = MjqRendererTest::MakeTargetDesc(target);
        view.camera = MjqRendererTest::MakeOrthoCamera();
        view.camera.clearColor = MJQ::Core::Math::Vec4{0.5F, 0.25F, 0.125F, 1.0F};
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
        REQUIRE(renderer.RenderFrame(view).HasValue());
        auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
        MjqRendererTest::DestroyTarget(device, target);
        return pixels;
    };

    auto readTarget = [&](MjqRendererTest::OffscreenTarget& target)
    {
        auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
        if (target.colorFormat == MJQ::RHI::Format::BGRA8Unorm)
        {
            MjqRendererTest::ConvertBgraToRgba(pixels);
        }
        return pixels;
    };

    const auto hardware = drawClear(MJQ::RHI::Format::RGBA8Srgb);
    const auto manual = drawClear(MJQ::RHI::Format::RGBA8Unorm);
    MjqRendererTest::RequireBuffersNear(hardware, manual);
    auto bgraClearTarget = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::BGRA8Unorm);
    MJQ::Renderer::RenderSceneView bgraClearView{};
    bgraClearView.target = MjqRendererTest::MakeTargetDesc(bgraClearTarget);
    bgraClearView.camera = MjqRendererTest::MakeOrthoCamera();
    bgraClearView.camera.clearColor = MJQ::Core::Math::Vec4{0.5F, 0.25F, 0.125F, 1.0F};
    bgraClearView.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    REQUIRE(renderer.RenderFrame(bgraClearView).HasValue());
    auto bgraClear = readTarget(bgraClearTarget);
    MjqRendererTest::DestroyTarget(device, bgraClearTarget);
    MjqRendererTest::RequireBuffersNear(hardware, bgraClear);

    MeshQuad quad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto mesh = CreateQuadMesh(renderer, quad);
    auto material = CreateUnlit(renderer, MJQ::Core::Math::Vec4{0.25F, 0.5F, 0.75F, 1.0F});
    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh;
    item.materialOverride = material;
    auto drawUnlit = [&](MJQ::RHI::Format format)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        DrawOnce(renderer, target, &item, 1U);
        auto pixels = readTarget(target);
        MjqRendererTest::DestroyTarget(device, target);
        return pixels;
    };
    const auto hardwareUnlit = drawUnlit(MJQ::RHI::Format::RGBA8Srgb);
    const auto manualUnlit = drawUnlit(MJQ::RHI::Format::RGBA8Unorm);
    const auto bgraUnlit = drawUnlit(MJQ::RHI::Format::BGRA8Unorm);
    MjqRendererTest::RequireBuffersNear(hardwareUnlit, manualUnlit);
    MjqRendererTest::RequireBuffersNear(hardwareUnlit, bgraUnlit);

    MJQ::Renderer::MaterialDesc pbrDesc{};
    pbrDesc.metallicFactor = 0.0F;
    pbrDesc.roughnessFactor = 1.0F;
    pbrDesc.baseColorFactor = MJQ::Core::Math::Vec4{0.8F, 0.4F, 0.2F, 1.0F};
    pbrDesc.doubleSided = true;
    auto pbrMaterial = renderer.CreateMaterial(pbrDesc);
    REQUIRE(pbrMaterial.HasValue());
    MJQ::Renderer::RenderDrawItem pbrItem{};
    pbrItem.mesh = mesh;
    pbrItem.materialOverride = pbrMaterial.Value();
    MJQ::Renderer::RenderDirectionalLight pbrLight{};
    pbrLight.direction = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
    pbrLight.intensity = 3.0F;
    auto drawPbr = [&](MJQ::RHI::Format format)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        MJQ::Renderer::RenderSceneView view{};
        view.target = MjqRendererTest::MakeTargetDesc(target);
        view.camera = MjqRendererTest::MakeOrthoCamera();
        view.drawItems = &pbrItem;
        view.drawItemCount = 1U;
        view.directionalLights = &pbrLight;
        view.directionalLightCount = 1U;
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
        view.environment.ambientIntensity = 0.0F;
        view.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
        view.environment.exposure = 1.0F;
        REQUIRE(renderer.RenderFrame(view).HasValue());
        auto pixels = readTarget(target);
        MjqRendererTest::DestroyTarget(device, target);
        return pixels;
    };
    const auto hardwarePbr = drawPbr(MJQ::RHI::Format::RGBA8Srgb);
    MjqRendererTest::RequireBuffersNear(hardwarePbr, drawPbr(MJQ::RHI::Format::RGBA8Unorm));
    MjqRendererTest::RequireBuffersNear(hardwarePbr, drawPbr(MJQ::RHI::Format::BGRA8Unorm));

    root.WriteBytes("sky.tga", MjqRendererTest::MakeTga32(2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, 180U, 90U, 40U)));
    auto skyImage = resources.LoadImage("sky.tga", {.forceRgba = true, .srgb = true});
    REQUIRE(skyImage.HasValue());
    auto drawSky = [&](MJQ::RHI::Format format)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        MJQ::Renderer::RenderSceneView view{};
        view.target = MjqRendererTest::MakeTargetDesc(target);
        view.camera = MjqRendererTest::MakeLookCamera(MJQ::Core::Math::Mat4::Identity());
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::Cubemap;
        view.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
        view.environment.exposure = 1.0F;
        view.environment.skyboxExposure = 1.0F;
        for (std::uint32_t face = 0U; face < 6U; ++face)
        {
            view.environment.skyboxFaces[face] = skyImage.Value();
        }
        REQUIRE(renderer.RenderFrame(view).HasValue());
        auto pixels = readTarget(target);
        MjqRendererTest::DestroyTarget(device, target);
        return pixels;
    };
    const auto hardwareSky = drawSky(MJQ::RHI::Format::RGBA8Srgb);
    MjqRendererTest::RequireBuffersNear(hardwareSky, drawSky(MJQ::RHI::Format::RGBA8Unorm));
    MjqRendererTest::RequireBuffersNear(hardwareSky, drawSky(MJQ::RHI::Format::BGRA8Unorm));

    auto debugResult = MJQ::Debug::DebugContext::Create();
    REQUIRE(debugResult.HasValue());
    MJQ::Debug::DebugContext debug = static_cast<MJQ::Debug::DebugContext&&>(debugResult.Value());
    debug.BeginFrame(0.016);
    MJQ::Debug::DebugDrawOptions overlay{};
    overlay.depthTest = false;
    overlay.colorRgba8 = MJQ::Debug::PackColorRgba8(220U, 40U, 180U);
    debug.DrawLine(MJQ::Core::Math::Vec3{-0.9F, 0.0F, 1.0F}, MJQ::Core::Math::Vec3{0.9F, 0.0F, 1.0F}, overlay);
    const auto debugSnapshot = debug.ExtractDrawSnapshot();
    auto drawDebug = [&](MJQ::RHI::Format format)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        MJQ::Renderer::RenderSceneView view{};
        view.target = MjqRendererTest::MakeTargetDesc(target);
        view.camera = MjqRendererTest::MakeOrthoCamera();
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
        view.debugDraw = debugSnapshot;
        REQUIRE(renderer.RenderFrame(view).HasValue());
        auto pixels = readTarget(target);
        MjqRendererTest::DestroyTarget(device, target);
        return pixels;
    };
    const auto hardwareDebug = drawDebug(MJQ::RHI::Format::RGBA8Srgb);
    const auto debugLinePixel =
        MjqRendererTest::FindPixelNear(hardwareDebug, MjqRendererTest::kTargetSize, MjqRendererTest::kTargetSize, 8U,
                                       14U, 24U, 18U, 220U, 40U, 180U, 40U);
    REQUIRE(debugLinePixel.found);
    MjqRendererTest::RequirePixelNear(hardwareDebug, MjqRendererTest::kTargetSize, debugLinePixel.x, debugLinePixel.y,
                                      220U, 40U, 180U, 40U);
    MjqRendererTest::RequireBuffersNear(hardwareDebug, drawDebug(MJQ::RHI::Format::RGBA8Unorm));
    MjqRendererTest::RequireBuffersNear(hardwareDebug, drawDebug(MJQ::RHI::Format::BGRA8Unorm));
    debug.EndFrame();

    auto hdr = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA16Float);
    MJQ::Renderer::RenderSceneView hdrView{};
    hdrView.target = MjqRendererTest::MakeTargetDesc(hdr);
    hdrView.camera = MjqRendererTest::MakeOrthoCamera();
    hdrView.drawItems = &item;
    hdrView.drawItemCount = 1U;
    hdrView.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    hdrView.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
    REQUIRE(renderer.RenderFrame(hdrView).HasValue());
    std::vector<std::byte> hdrPixels(static_cast<std::size_t>(hdr.width) * hdr.height * 8U);
    REQUIRE(device.ReadbackTexture(hdr.color, 0U, 0U, hdrPixels).HasValue());
    MjqRendererTest::RequireHalfNear(hdrPixels, hdr.width, 16U, 16U, 0.25F, 0.5F, 0.75F, 0.05F);
    MjqRendererTest::DestroyTarget(device, hdr);
}

TEST_CASE("TextureUvAndSkyboxCube keeps 2D orientation and cube face colors", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;

    constexpr std::uint32_t kQuadTex = 16U;
    std::vector<std::uint8_t> quadrant(static_cast<std::size_t>(kQuadTex) * kQuadTex * 4U);
    for (std::uint32_t y = 0U; y < kQuadTex; ++y)
    {
        for (std::uint32_t x = 0U; x < kQuadTex; ++x)
        {
            const std::size_t offset = (static_cast<std::size_t>(y) * kQuadTex + x) * 4U;
            const bool right = x >= (kQuadTex / 2U);
            const bool bottom = y >= (kQuadTex / 2U);
            quadrant[offset + 0U] = (!right && !bottom) || (right && bottom) ? 255U : 0U;
            quadrant[offset + 1U] = (right && !bottom) || (right && bottom) ? 255U : 0U;
            quadrant[offset + 2U] = (!right && bottom) ? 255U : 0U;
            quadrant[offset + 3U] = 255U;
        }
    }
    root.WriteBytes("quad.tga", MjqRendererTest::MakeTga32(kQuadTex, kQuadTex, quadrant));

    const std::uint8_t faceRgb[6][3] = {{255U, 0U, 0U},   {0U, 255U, 255U}, {0U, 255U, 0U},
                                        {255U, 0U, 255U}, {0U, 0U, 255U},   {255U, 255U, 0U}};
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        root.WriteBytes(
            "face" + std::to_string(face) + ".tga",
            MjqRendererTest::MakeTga32(
                2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, faceRgb[face][0], faceRgb[face][1], faceRgb[face][2])));
    }

    auto resources = MjqRendererTest::MakeManager(root);
    auto image = resources.LoadImage("quad.tga", {.forceRgba = true, .srgb = true});
    REQUIRE(image.HasValue());
    MJQ::Resource::ImageHandle faces[6]{};
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        auto loaded = resources.LoadImage("face" + std::to_string(face) + ".tga", {.forceRgba = true, .srgb = true});
        REQUIRE(loaded.HasValue());
        faces[face] = loaded.Value();
    }

    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);
    MeshQuad quad = MakeQuad(1.0F, 0.95F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto mesh = CreateQuadMesh(renderer, quad);
    auto material = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F}, image.Value());
    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh;
    item.materialOverride = material;
    DrawOnce(renderer, target, &item, 1U);
    auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 6U, 6U, 255U, 0U, 0U, 20U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 26U, 6U, 0U, 255U, 0U, 20U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 6U, 26U, 0U, 0U, 255U, 20U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 26U, 26U, 255U, 255U, 0U, 20U);

    MJQ::Renderer::RenderSceneView sky{};
    sky.target = MjqRendererTest::MakeTargetDesc(target);
    sky.camera = MjqRendererTest::MakeOrthoCamera();
    sky.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::Cubemap;
    sky.environment.skyboxExposure = 1.0F;
    sky.environment.exposure = 1.0F;
    sky.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.environment.skyboxFaces[face] = faces[face];
    }
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 0U, 255U, 24U);

    const MJQ::Core::Math::Mat4 looks[6] = {
        MJQ::Core::Math::Mat4::RotateY(MJQ::Core::Math::Radians(90.0F)),
        MJQ::Core::Math::Mat4::RotateY(MJQ::Core::Math::Radians(-90.0F)),
        MJQ::Core::Math::Mat4::RotateX(MJQ::Core::Math::Radians(-90.0F)),
        MJQ::Core::Math::Mat4::RotateX(MJQ::Core::Math::Radians(90.0F)),
        MJQ::Core::Math::Mat4::Identity(),
        MJQ::Core::Math::Mat4::RotateY(MJQ::Core::Math::Radians(180.0F)),
    };
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.camera = MjqRendererTest::MakeLookCamera(looks[face]);
        REQUIRE(renderer.RenderFrame(sky).HasValue());
        pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
        MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, faceRgb[face][0], faceRgb[face][1],
                                          faceRgb[face][2], 24U);
    }

    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        root.WriteBytes(
            "dual" + std::to_string(face) + ".tga",
            MjqRendererTest::MakeTga32(8U, 8U, MjqRendererTest::DualColorRgba(8U, 8U, 255U, 0U, 0U, 0U, 255U, 0U)));
        auto loaded = resources.LoadImage("dual" + std::to_string(face) + ".tga", {.forceRgba = true, .srgb = true});
        REQUIRE(loaded.HasValue());
        sky.environment.skyboxFaces[face] = loaded.Value();
    }
    sky.camera = MjqRendererTest::MakeLookCamera(MJQ::Core::Math::Mat4::Identity());
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 6U, 255U, 0U, 0U, 32U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 26U, 0U, 255U, 0U, 32U);
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.camera = MjqRendererTest::MakeLookCamera(looks[face]);
        REQUIRE(renderer.RenderFrame(sky).HasValue());
        pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
        MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 6U, 255U, 0U, 0U, 40U);
        MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 26U, 0U, 255U, 0U, 40U);
    }

    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.environment.skyboxFaces[face] = faces[face];
    }
    sky.camera = MjqRendererTest::MakeLookCamera(MJQ::Core::Math::Mat4::Identity());
    sky.environment.skyboxExposure = 1.0F;
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const int fullSkyLuma = MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U);
    sky.environment.skyboxExposure = 0.25F;
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U) + 20 < fullSkyLuma);

    sky.environment.skyboxExposure = 1.0F;
    MeshQuad foregroundQuad = MakeQuad(1.0F, 0.4F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto foregroundMesh = CreateQuadMesh(renderer, foregroundQuad);
    auto foreground = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MJQ::Renderer::RenderDrawItem foregroundItem{};
    foregroundItem.mesh = foregroundMesh;
    foregroundItem.materialOverride = foreground;
    sky.camera = MjqRendererTest::MakeOrthoCamera();
    sky.drawItems = &foregroundItem;
    sky.drawItemCount = 1U;
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 0U, 24U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 1U, 1U, faceRgb[4][0], faceRgb[4][1], faceRgb[4][2], 32U);
    sky.drawItems = nullptr;
    sky.drawItemCount = 0U;

    root.WriteBytes("gray.tga", MjqRendererTest::MakeTga8(2U, 2U, 128U));
    auto gray = resources.LoadImage("gray.tga", {.forceRgba = false, .srgb = false});
    REQUIRE(gray.HasValue());
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.environment.skyboxFaces[face] = gray.Value();
    }
    sky.camera.clearColor = MJQ::Core::Math::Vec4{0.0F, 0.0F, 0.0F, 1.0F};
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 0U, 0U, 8U);
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("DepthModesAndAlpha covers occlusion, mask, and blend order", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);

    MeshQuad nearQuad = MakeQuad(1.0F, 0.4F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MeshQuad farQuad = MakeQuad(2.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto nearMesh = CreateQuadMesh(renderer, nearQuad);
    auto farMesh = CreateQuadMesh(renderer, farQuad);
    auto red = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto green = CreateUnlit(renderer, MJQ::Core::Math::Vec4{0.0F, 1.0F, 0.0F, 1.0F});

    MJQ::Renderer::RenderDrawItem items[2]{};
    items[0].mesh = farMesh;
    items[0].materialOverride = green;
    items[1].mesh = nearMesh;
    items[1].materialOverride = red;
    DrawOnce(renderer, target, items, 2U);
    auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 0U);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 2U, 2U, 0U, 255U, 0U);

    MJQ::Renderer::MaterialDesc maskDesc{};
    maskDesc.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    maskDesc.alphaMode = MJQ::Resource::AlphaMode::Mask;
    maskDesc.alphaCutoff = 0.5F;
    maskDesc.baseColorFactor = MJQ::Core::Math::Vec4{0.0F, 0.0F, 1.0F, 0.1F};
    maskDesc.doubleSided = true;
    auto mask = renderer.CreateMaterial(maskDesc);
    REQUIRE(mask.HasValue());
    items[1].materialOverride = mask.Value();
    DrawOnce(renderer, target, items, 2U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 255U, 0U);

    MJQ::Renderer::MaterialDesc blendNear{};
    blendNear.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    blendNear.alphaMode = MJQ::Resource::AlphaMode::Blend;
    blendNear.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 0.5F};
    blendNear.doubleSided = true;
    MJQ::Renderer::MaterialDesc blendFar = blendNear;
    blendFar.baseColorFactor = MJQ::Core::Math::Vec4{0.0F, 0.0F, 1.0F, 0.5F};
    auto nearBlend = renderer.CreateMaterial(blendNear);
    auto farBlend = renderer.CreateMaterial(blendFar);
    REQUIRE(nearBlend.HasValue());
    REQUIRE(farBlend.HasValue());
    items[0].materialOverride = farBlend.Value();
    items[1].materialOverride = nearBlend.Value();
    DrawOnce(renderer, target, items, 2U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const std::size_t center = (static_cast<std::size_t>(16U) * target.width + 16U) * 4U;
    REQUIRE(static_cast<std::uint8_t>(pixels[center]) > 40U);
    REQUIRE(static_cast<std::uint8_t>(pixels[center + 2U]) > 20U);

    items[0].mesh = farMesh;
    items[1].mesh = nearMesh;
    items[0].worldMatrix = MJQ::Core::Math::Mat4::Identity();
    items[1].worldMatrix = MJQ::Core::Math::Mat4::Identity();
    MeshQuad sameA = MakeQuad(1.5F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MeshQuad sameB = MakeQuad(1.5F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto meshA = CreateQuadMesh(renderer, sameA);
    auto meshB = CreateQuadMesh(renderer, sameB);
    MJQ::Renderer::MaterialDesc blendGreen = blendNear;
    blendGreen.baseColorFactor = MJQ::Core::Math::Vec4{0.0F, 1.0F, 0.0F, 0.5F};
    MJQ::Renderer::MaterialDesc blendRed = blendNear;
    blendRed.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 0.5F};
    auto greenBlend = renderer.CreateMaterial(blendGreen);
    auto redBlend = renderer.CreateMaterial(blendRed);
    REQUIRE(greenBlend.HasValue());
    REQUIRE(redBlend.HasValue());
    items[0].mesh = meshA;
    items[0].materialOverride = greenBlend.Value();
    items[1].mesh = meshB;
    items[1].materialOverride = redBlend.Value();
    DrawOnce(renderer, target, items, 2U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<std::uint8_t>(pixels[center]) > static_cast<std::uint8_t>(pixels[center + 1U]));
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("PbrLightsAndTbnMatrix covers punctual lights and normal-map TBN paths", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;
    root.WriteBytes("flatn.tga",
                    MjqRendererTest::MakeTga32(4U, 4U, MjqRendererTest::SolidRgba(4U, 4U, 128U, 128U, 255U)));
    root.WriteBytes("tiltn.tga",
                    MjqRendererTest::MakeTga32(4U, 4U, MjqRendererTest::SolidRgba(4U, 4U, 200U, 128U, 220U)));
    root.WriteBytes("darkao.tga", MjqRendererTest::MakeTga32(4U, 4U, MjqRendererTest::SolidRgba(4U, 4U, 0U, 0U, 0U)));
    root.WriteBytes("emit.tga", MjqRendererTest::MakeTga32(4U, 4U, MjqRendererTest::SolidRgba(4U, 4U, 0U, 0U, 255U)));
    auto resources = MjqRendererTest::MakeManager(root);
    auto flatNormal = resources.LoadImage("flatn.tga", {.forceRgba = true, .srgb = false});
    auto tiltNormal = resources.LoadImage("tiltn.tga", {.forceRgba = true, .srgb = false});
    auto darkAo = resources.LoadImage("darkao.tga", {.forceRgba = true, .srgb = false});
    auto emitTex = resources.LoadImage("emit.tga", {.forceRgba = true, .srgb = true});
    REQUIRE(flatNormal.HasValue());
    REQUIRE(tiltNormal.HasValue());
    REQUIRE(darkAo.HasValue());
    REQUIRE(emitTex.HasValue());
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);

    MeshQuad authoredQuad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.02F, 0.0F, 1.0F});
    MeshQuad sentinelQuad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MeshQuad wrongQuad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{0.0F, 1.0F, 0.0F, 1.0F});
    auto authoredMesh = CreateQuadMesh(renderer, authoredQuad);
    auto sentinelMesh = CreateQuadMesh(renderer, sentinelQuad);
    auto wrongMesh = CreateQuadMesh(renderer, wrongQuad);

    MJQ::Renderer::MaterialDesc pbr{};
    pbr.metallicFactor = 0.0F;
    pbr.roughnessFactor = 1.0F;
    pbr.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F};
    pbr.doubleSided = true;
    auto material = renderer.CreateMaterial(pbr);
    REQUIRE(material.HasValue());

    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = authoredMesh;
    item.materialOverride = material.Value();
    item.tintColor = MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F};
    MJQ::Renderer::RenderDirectionalLight light{};
    light.direction = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
    light.intensity = 3.0F;
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.drawItems = &item;
    view.drawItemCount = 1U;
    view.directionalLights = &light;
    view.directionalLightCount = 1U;
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    view.environment.ambientIntensity = 0.0F;
    view.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const std::size_t center = (static_cast<std::size_t>(16U) * target.width + 16U) * 4U;
    REQUIRE(static_cast<std::uint8_t>(pixels[center]) > static_cast<std::uint8_t>(pixels[center + 1U]));
    REQUIRE(static_cast<std::uint8_t>(pixels[center]) > 20U);

    item.tintColor = MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F};
    MJQ::Renderer::RenderPunctualLight point{};
    point.type = MJQ::Renderer::RenderLightType::Point;
    point.position = MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.2F};
    point.range = 4.0F;
    point.intensity = 8.0F;
    view.directionalLightCount = 0U;
    view.punctualLights = &point;
    view.punctualLightCount = 1U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto nearPoint = static_cast<std::uint8_t>(pixels[center]);
    point.position = MJQ::Core::Math::Vec3{0.0F, 0.0F, -3.0F};
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(nearPoint > static_cast<std::uint8_t>(pixels[center]));
    REQUIRE(nearPoint > 20U);

    MJQ::Renderer::RenderPunctualLight spot{};
    spot.type = MJQ::Renderer::RenderLightType::Spot;
    spot.position = MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.0F};
    spot.direction = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
    spot.range = 8.0F;
    spot.intensity = 10.0F;
    spot.innerConeAngleRadians = MJQ::Core::Math::Radians(8.0F);
    spot.outerConeAngleRadians = MJQ::Core::Math::Radians(16.0F);
    view.punctualLights = &spot;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const std::size_t corner = (static_cast<std::size_t>(4U) * target.width + 4U) * 4U;
    REQUIRE(static_cast<std::uint8_t>(pixels[center]) > static_cast<std::uint8_t>(pixels[corner]) + 10U);

    pbr.normalTexture = tiltNormal.Value();
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    view.punctualLightCount = 0U;
    view.directionalLights = &light;
    view.directionalLightCount = 1U;
    light.direction = MJQ::Core::Math::Vec3{-1.0F, 0.0F, 0.35F};
    item.mesh = authoredMesh;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto authoredLit = static_cast<std::uint8_t>(pixels[center]);
    item.mesh = sentinelMesh;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto sentinelLit = static_cast<std::uint8_t>(pixels[center]);
    item.mesh = wrongMesh;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto wrongLit = static_cast<std::uint8_t>(pixels[center]);
    REQUIRE(authoredLit > 10U);
    REQUIRE(sentinelLit > 10U);
    const int authoredSentinel = static_cast<int>(authoredLit) - static_cast<int>(sentinelLit);
    REQUIRE(authoredSentinel <= 16);
    REQUIRE(authoredSentinel >= -16);
    REQUIRE(static_cast<int>(authoredLit) > static_cast<int>(wrongLit) + 8);
    REQUIRE(static_cast<int>(sentinelLit) > static_cast<int>(wrongLit) + 8);

    MeshCube authoredCube = MakeCube(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.5F}, 0.55F, true);
    MeshCube sentinelCube = MakeCube(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.5F}, 0.55F, false);
    auto authoredCubeMesh = CreateCubeMesh(renderer, authoredCube);
    auto sentinelCubeMesh = CreateCubeMesh(renderer, sentinelCube);
    const MJQ::Core::Math::Mat4 rotateCube = MJQ::Core::Math::Mat4::Translate(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.5F}) *
                                             MJQ::Core::Math::Mat4::RotateY(MJQ::Core::Math::Radians(45.0F)) *
                                             MJQ::Core::Math::Mat4::Translate(MJQ::Core::Math::Vec3{0.0F, 0.0F, -1.5F});
    const MJQ::Core::Math::Vec3 quadLightFromPlusX{-1.0F, 0.0F, 0.35F};
    const MJQ::Core::Math::Vec3 quadLightFromMinusX{1.0F, 0.0F, 0.35F};

    auto renderNormal = [&](MJQ::Renderer::MeshHandle meshHandle, const MJQ::Core::Math::Mat4& world,
                            bool negativeScale, const MJQ::Renderer::RenderCameraView& camera,
                            MJQ::Resource::ImageHandle normalTexture, bool doubleSided,
                            const MJQ::Core::Math::Vec3& lightDirection)
    {
        pbr.normalTexture = normalTexture;
        pbr.doubleSided = doubleSided;
        REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
        item.mesh = meshHandle;
        item.worldMatrix = world;
        item.worldNegativeScale = negativeScale;
        view.camera = camera;
        light.direction = lightDirection;
        view.directionalLights = &light;
        view.directionalLightCount = 1U;
        REQUIRE(renderer.RenderFrame(view).HasValue());
        return MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    };
    auto sampleLuma = [&](MJQ::Renderer::MeshHandle meshHandle, const MJQ::Core::Math::Mat4& world, bool negativeScale,
                          const MJQ::Renderer::RenderCameraView& camera, MJQ::Resource::ImageHandle normalTexture,
                          bool doubleSided, const MJQ::Core::Math::Vec3& lightDirection, std::uint32_t x,
                          std::uint32_t y)
    {
        const auto pixels =
            renderNormal(meshHandle, world, negativeScale, camera, normalTexture, doubleSided, lightDirection);
        return MjqRendererTest::PixelLuma(pixels, target.width, x, y);
    };
    auto requireDirectionalOffsetAt =
        [&](MJQ::Renderer::MeshHandle meshHandle, const MJQ::Core::Math::Mat4& world, bool negativeScale,
            const MJQ::Renderer::RenderCameraView& camera, bool doubleSided, std::uint32_t x, std::uint32_t y,
            const MJQ::Core::Math::Vec3& lightPlus, const MJQ::Core::Math::Vec3& lightMinus, bool expectPlusPositive,
            const char* caseName)
    {
        const int flatPlus =
            sampleLuma(meshHandle, world, negativeScale, camera, flatNormal.Value(), doubleSided, lightPlus, x, y);
        const int tiltPlus =
            sampleLuma(meshHandle, world, negativeScale, camera, tiltNormal.Value(), doubleSided, lightPlus, x, y);
        const int flatMinus =
            sampleLuma(meshHandle, world, negativeScale, camera, flatNormal.Value(), doubleSided, lightMinus, x, y);
        const int tiltMinus =
            sampleLuma(meshHandle, world, negativeScale, camera, tiltNormal.Value(), doubleSided, lightMinus, x, y);
        INFO(caseName << " sample " << x << "," << y << " flatPlus " << flatPlus << " tiltPlus " << tiltPlus
                      << " flatMinus " << flatMinus << " tiltMinus " << tiltMinus);
        REQUIRE(flatPlus > 18);
        REQUIRE(flatMinus > 18);
        const int deltaPlus = tiltPlus - flatPlus;
        const int deltaMinus = tiltMinus - flatMinus;
        REQUIRE((deltaPlus >= 4 || deltaPlus <= -4));
        REQUIRE((deltaMinus >= 4 || deltaMinus <= -4));
        if (expectPlusPositive)
        {
            REQUIRE(deltaPlus >= 4);
            REQUIRE(deltaMinus <= -4);
        }
        else
        {
            REQUIRE(deltaPlus <= -4);
            REQUIRE(deltaMinus >= 4);
        }
        return tiltPlus;
    };
    auto requireMeshMatrix = [&](MJQ::Renderer::MeshHandle meshHandle, MJQ::Renderer::MeshHandle backMeshHandle,
                                 const MJQ::Core::Math::Mat4& frontWorld, const MJQ::Core::Math::Mat4& backWorld,
                                 bool backNegativeScale, std::uint32_t frontX, std::uint32_t negativeX,
                                 std::uint32_t mirroredX, std::uint32_t backX, std::uint32_t y,
                                 const MJQ::Core::Math::Vec3& lightPlus, const MJQ::Core::Math::Vec3& lightMinus,
                                 bool backExpectPlusPositive, bool expectCulledBack, const char* meshName)
    {
        auto identityCamera = MjqRendererTest::MakeOrthoCamera();
        identityCamera.position = MJQ::Core::Math::Vec3{0.0F, 0.0F, -8.0F};
        requireDirectionalOffsetAt(meshHandle, frontWorld, false, identityCamera, true, frontX, y, lightPlus,
                                   lightMinus, true, "front");
        const MJQ::Core::Math::Mat4 negativeWorld =
            MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F}) * frontWorld;
        requireDirectionalOffsetAt(meshHandle, negativeWorld, true, identityCamera, true, negativeX, y, lightPlus,
                                   lightMinus, false, "negScale");
        auto mirroredCamera = identityCamera;
        mirroredCamera.viewMatrix = MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F});
        requireDirectionalOffsetAt(meshHandle, frontWorld, false, mirroredCamera, true, mirroredX, y, lightPlus,
                                   lightMinus, true, "mirrorCam");
        requireDirectionalOffsetAt(backMeshHandle, backWorld, backNegativeScale, identityCamera, true, backX, y,
                                   lightPlus, lightMinus, backExpectPlusPositive, "back");
        INFO(meshName);
        const auto culledBack = renderNormal(backMeshHandle, backWorld, backNegativeScale, identityCamera,
                                             tiltNormal.Value(), false, lightPlus);
        if (expectCulledBack)
        {
            REQUIRE(MjqRendererTest::PixelLuma(culledBack, target.width, backX, y) <= 8);
        }
        else
        {
            const auto frontSingle =
                renderNormal(meshHandle, frontWorld, false, identityCamera, tiltNormal.Value(), false, lightPlus);
            REQUIRE(MjqRendererTest::PixelLuma(frontSingle, target.width, frontX, y) > 18);
        }
    };

    const MJQ::Core::Math::Mat4 identityWorld = MJQ::Core::Math::Mat4::Identity();
    const MJQ::Core::Math::Mat4 quadBack = MJQ::Core::Math::Mat4::Translate(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F}) *
                                           MJQ::Core::Math::Mat4::RotateY(MJQ::Core::Math::Radians(180.0F)) *
                                           MJQ::Core::Math::Mat4::Translate(MJQ::Core::Math::Vec3{0.0F, 0.0F, -1.0F});
    requireMeshMatrix(authoredMesh, authoredMesh, identityWorld, quadBack, false, 16U, 16U, 16U, 16U, 16U,
                      quadLightFromPlusX, quadLightFromMinusX, true, true, "authoredQuad");
    requireMeshMatrix(sentinelMesh, sentinelMesh, identityWorld, quadBack, false, 16U, 16U, 16U, 16U, 16U,
                      quadLightFromPlusX, quadLightFromMinusX, true, true, "sentinelQuad");
    const MJQ::Core::Math::Vec3 cubeLightFromPlusX{0.0F, 0.0F, 1.0F};
    const MJQ::Core::Math::Vec3 cubeLightFromMinusX{0.85F, 0.0F, 0.35F};
    MeshCube authoredBackCube = MakeCube(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.5F}, 0.55F, true, true);
    MeshCube sentinelBackCube = MakeCube(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.5F}, 0.55F, false, true);
    auto authoredBackCubeMesh = CreateCubeMesh(renderer, authoredBackCube);
    auto sentinelBackCubeMesh = CreateCubeMesh(renderer, sentinelBackCube);
    requireMeshMatrix(authoredCubeMesh, authoredBackCubeMesh, rotateCube, rotateCube, false, 11U, 11U, 20U, 11U, 16U,
                      cubeLightFromPlusX, cubeLightFromMinusX, false, false, "authoredCube");
    requireMeshMatrix(sentinelCubeMesh, sentinelBackCubeMesh, rotateCube, rotateCube, false, 11U, 11U, 20U, 11U, 16U,
                      cubeLightFromPlusX, cubeLightFromMinusX, false, false, "sentinelCube");
    auto compareCamera = MjqRendererTest::MakeOrthoCamera();
    compareCamera.position = MJQ::Core::Math::Vec3{0.0F, 0.0F, -8.0F};
    const int authoredCubeLit = sampleLuma(authoredCubeMesh, rotateCube, false, compareCamera, tiltNormal.Value(), true,
                                           cubeLightFromPlusX, 11U, 16U);
    const int sentinelCubeLit = sampleLuma(sentinelCubeMesh, rotateCube, false, compareCamera, tiltNormal.Value(), true,
                                           cubeLightFromPlusX, 11U, 16U);
    REQUIRE(authoredCubeLit - sentinelCubeLit <= 16);
    REQUIRE(sentinelCubeLit - authoredCubeLit <= 16);

    light.direction = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
    pbr.normalTexture = {};
    pbr.metallicFactor = 0.0F;
    pbr.roughnessFactor = 1.0F;
    pbr.doubleSided = true;
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    item.mesh = authoredMesh;
    item.worldMatrix = MJQ::Core::Math::Mat4::Identity();
    item.worldNegativeScale = false;
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.directionalLights = &light;
    view.directionalLightCount = 1U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const int dielectricLuma = MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U);
    pbr.metallicFactor = 1.0F;
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const int metalLuma = MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U);
    REQUIRE(((dielectricLuma - metalLuma >= 4) || (metalLuma - dielectricLuma >= 4)));

    pbr.metallicFactor = 0.0F;
    pbr.roughnessFactor = 0.08F;
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const int smoothLuma = MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U);
    pbr.roughnessFactor = 1.0F;
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const int roughLuma = MjqRendererTest::PixelLuma(pixels, target.width, 16U, 16U);
    REQUIRE(((smoothLuma - roughLuma >= 4) || (roughLuma - smoothLuma >= 4)));

    pbr.metallicFactor = 0.0F;
    pbr.roughnessFactor = 1.0F;
    pbr.occlusionTexture = darkAo.Value();
    pbr.occlusionStrength = 1.0F;
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    item.worldMatrix = MJQ::Core::Math::Mat4::Identity();
    view.environment.ambientIntensity = 1.0F;
    view.directionalLightCount = 0U;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto occluded = static_cast<std::uint8_t>(pixels[center]);
    pbr.occlusionTexture = {};
    pbr.emissiveTexture = emitTex.Value();
    pbr.emissiveFactor = MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F};
    REQUIRE(renderer.UpdateMaterial(material.Value(), pbr).HasValue());
    view.environment.ambientIntensity = 0.0F;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<std::uint8_t>(pixels[center + 2U]) > occluded);
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("ResourceEventsAndHandles reloads textures used by materials", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;
    root.WriteBytes("albedo.tga", MjqRendererTest::MakeTga32(2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, 255U, 0U, 0U)));
    auto resources = MjqRendererTest::MakeManager(root);
    auto image = resources.LoadImage("albedo.tga", {.forceRgba = true, .srgb = true});
    REQUIRE(image.HasValue());
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);
    MeshQuad quad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto mesh = CreateQuadMesh(renderer, quad);
    auto material = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F}, image.Value());
    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh;
    item.materialOverride = material;
    DrawOnce(renderer, target, &item, 1U);
    auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 0U, 16U);

    root.WriteBytes("albedo.tga", MjqRendererTest::MakeTga32(2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, 0U, 255U, 0U)));
    REQUIRE(resources.ReloadImage(image.Value()).HasValue());
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 255U, 0U, 16U);

    REQUIRE(resources.UnloadImage(image.Value()).HasValue());
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 255U, 255U, 16U);

    root.WriteBytes("shared.tga", MjqRendererTest::MakeTga32(2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, 255U, 0U, 0U)));
    auto shared = resources.LoadImage("shared.tga", {.forceRgba = true, .srgb = true});
    REQUIRE(shared.HasValue());
    auto sharedMaterial = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F}, shared.Value());
    item.materialOverride = sharedMaterial;
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 0U, 16U);

    MJQ::Renderer::RenderSceneView sky{};
    sky.target = MjqRendererTest::MakeTargetDesc(target);
    sky.camera = MjqRendererTest::MakeLookCamera(MJQ::Core::Math::Mat4::Identity());
    sky.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::Cubemap;
    sky.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
    sky.environment.exposure = 1.0F;
    sky.environment.skyboxExposure = 1.0F;
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        sky.environment.skyboxFaces[face] = shared.Value();
    }
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 0U, 24U);

    root.WriteBytes("shared.tga", MjqRendererTest::MakeTga32(2U, 2U, MjqRendererTest::SolidRgba(2U, 2U, 0U, 255U, 0U)));
    REQUIRE(resources.ReloadImage(shared.Value()).HasValue());
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 255U, 0U, 16U);
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 0U, 255U, 0U, 24U);

    REQUIRE(resources.UnloadImage(shared.Value()).HasValue());
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 255U, 255U, 16U);
    REQUIRE(renderer.RenderFrame(sky).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<int>(MjqRendererTest::PixelChannel(pixels, target.width, 16U, 16U, 0U)) <= 8);
    REQUIRE(static_cast<int>(MjqRendererTest::PixelChannel(pixels, target.width, 16U, 16U, 1U)) <= 8);
    REQUIRE(static_cast<int>(MjqRendererTest::PixelChannel(pixels, target.width, 16U, 16U, 2U)) <= 8);

    root.WriteBytes("quad.bin", MjqRendererTest::MakeQuadBin(false));
    root.WriteText("nomat.gltf", MjqRendererTest::MakeQuadGltf("quad.bin", false, false, "[1,0,0,1]"));
    root.WriteBytes("red.bin", MjqRendererTest::MakeQuadBin(false));
    root.WriteText("red.gltf", MjqRendererTest::MakeQuadGltf("red.bin", true, false, "[1,0,0,1]"));
    auto redModel = resources.LoadModel("red.gltf");
    REQUIRE(redModel.HasValue());
    MJQ::Renderer::RenderDrawItem modelItem{};
    modelItem.model = redModel.Value();
    MJQ::Renderer::RenderSceneView modelView{};
    modelView.target = MjqRendererTest::MakeTargetDesc(target);
    modelView.camera = MjqRendererTest::MakeOrthoCamera();
    modelItem.worldMatrix = MJQ::Core::Math::Mat4::Translate(MJQ::Core::Math::Vec3{0.0F, 0.0F, 1.0F});
    modelView.drawItems = &modelItem;
    modelView.drawItemCount = 1U;
    modelView.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    modelView.environment.ambientIntensity = 1.0F;
    modelView.environment.toneMapMode = MJQ::Renderer::ToneMapMode::Disabled;
    REQUIRE(renderer.RenderFrame(modelView).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const std::size_t modelCenter = (static_cast<std::size_t>(16U) * target.width + 16U) * 4U;
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter]) > 20U);

    root.WriteText("red.gltf", MjqRendererTest::MakeQuadGltf("red.bin", true, false, "[0,1,0,1]"));
    REQUIRE(resources.ReloadModel(redModel.Value()).HasValue());
    REQUIRE(renderer.RenderFrame(modelView).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter + 1U]) > static_cast<std::uint8_t>(pixels[modelCenter]));

    root.WriteText("mixed.gltf",
                   std::string("{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],") +
                       "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,"
                       "\"NORMAL\":1,\"TEXCOORD_0\":2},\"indices\":3}]}],\"materials\":[{\"pbrMetallicRoughness\":{"
                       "\"baseColorFactor\":[1,0,0,1],\"metallicFactor\":0,\"roughnessFactor\":1}}],"
                       "\"accessors\":["
                       "{\"bufferView\":0,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\",\"max\":[0.8,0.8,0],"
                       "\"min\":[-0.8,-0.8,0]},"
                       "{\"bufferView\":1,\"componentType\":5126,\"count\":4,\"type\":\"VEC3\"},"
                       "{\"bufferView\":2,\"componentType\":5126,\"count\":4,\"type\":\"VEC2\"},"
                       "{\"bufferView\":3,\"componentType\":5125,\"count\":6,\"type\":\"SCALAR\"}],"
                       "\"bufferViews\":["
                       "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":48},"
                       "{\"buffer\":0,\"byteOffset\":48,\"byteLength\":48},"
                       "{\"buffer\":0,\"byteOffset\":96,\"byteLength\":32},"
                       "{\"buffer\":0,\"byteOffset\":128,\"byteLength\":24}],"
                       "\"buffers\":[{\"byteLength\":152,\"uri\":\"quad.bin\"}]}");
    auto mixed = resources.LoadModel("mixed.gltf");
    REQUIRE(mixed.HasValue());
    modelItem.model = mixed.Value();
    REQUIRE(renderer.RenderFrame(modelView).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter]) > 20U);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter + 1U]) > 20U);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter + 2U]) > 20U);

    auto noMaterial = resources.LoadModel("nomat.gltf");
    REQUIRE(noMaterial.HasValue());
    modelItem.model = noMaterial.Value();
    REQUIRE(renderer.RenderFrame(modelView).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter]) > 20U);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter + 1U]) > 20U);
    REQUIRE(static_cast<std::uint8_t>(pixels[modelCenter + 2U]) > 20U);

    const std::filesystem::path shaderPath = root.Path() / "Shaders" / "ForwardPbr.frag";
    std::ifstream original(shaderPath, std::ios::binary);
    REQUIRE(original.good());
    const std::string originalFrag((std::istreambuf_iterator<char>(original)), std::istreambuf_iterator<char>());
    original.close();
    auto shader = resources.LoadShader("Shaders/ForwardPbr.frag", MJQ::Resource::ShaderStageHint::Fragment);
    REQUIRE(shader.HasValue());
    root.WriteText(
        "Shaders/ForwardPbr.frag",
        "#version 430 core\nin vec3 v_WorldPos; in vec3 v_WorldNormal; in vec4 v_WorldTangent; in vec2 "
        "v_Uv0; in vec4 v_TintColor; out vec4 o_Color; void main(){ o_Color = vec4(1.0, 0.0, 1.0, 1.0); }\n");
    REQUIRE(resources.ReloadShader(shader.Value()).HasValue());
    item.materialOverride = sharedMaterial;
    DrawOnce(renderer, target, &item, 1U);
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    root.WriteText("Shaders/ForwardPbr.frag", originalFrag);
    REQUIRE(resources.ReloadShader(shader.Value()).HasValue());
    MjqRendererTest::RequirePixelNear(pixels, target.width, 16U, 16U, 255U, 0U, 255U, 24U);
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("DebugLinesDualBucket draws overlay through occluders", "[Renderer][GPU]")
{
    const auto version = GENERATE(MJQ::RHI::OpenGLVersion::GL43, MJQ::RHI::OpenGLVersion::GL45);
    auto device = MjqRendererTest::CreateDeviceOrSkip(version);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    auto renderer = MjqRendererTest::MakeRenderer(device, resources);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);
    auto debugResult = MJQ::Debug::DebugContext::Create();
    REQUIRE(debugResult.HasValue());
    MJQ::Debug::DebugContext debug = static_cast<MJQ::Debug::DebugContext&&>(debugResult.Value());
    debug.BeginFrame(0.016);
    MJQ::Debug::DebugDrawOptions overlay{};
    overlay.depthTest = false;
    overlay.colorRgba8 = MJQ::Debug::PackColorRgba8(255U, 255U, 0U);
    debug.DrawLine(MJQ::Core::Math::Vec3{-0.9F, 0.0F, 2.0F}, MJQ::Core::Math::Vec3{0.9F, 0.0F, 2.0F}, overlay);
    const auto snapshot = debug.ExtractDrawSnapshot();

    MeshQuad quad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto mesh = CreateQuadMesh(renderer, quad);
    auto material = CreateUnlit(renderer, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    MJQ::Renderer::RenderDrawItem item{};
    item.mesh = mesh;
    item.materialOverride = material;
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.drawItems = &item;
    view.drawItemCount = 1U;
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    view.debugDraw = snapshot;
    REQUIRE(renderer.RenderFrame(view).HasValue());
    auto pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    const auto overlayPixel =
        MjqRendererTest::FindPixelNear(pixels, target.width, target.height, 8U, 14U, 24U, 18U, 255U, 255U, 0U, 40U);
    REQUIRE(overlayPixel.found);
    MjqRendererTest::RequirePixelNear(pixels, target.width, overlayPixel.x, overlayPixel.y, 255U, 255U, 0U, 40U);

    debug.EndFrame();
    debug.BeginFrame(0.016);
    MJQ::Debug::DebugDrawOptions depthTested{};
    depthTested.depthTest = true;
    depthTested.colorRgba8 = MJQ::Debug::PackColorRgba8(0U, 255U, 255U);
    debug.DrawLine(MJQ::Core::Math::Vec3{-0.9F, 0.0F, 2.0F}, MJQ::Core::Math::Vec3{0.9F, 0.0F, 2.0F}, depthTested);
    view.debugDraw = debug.ExtractDrawSnapshot();
    REQUIRE(renderer.RenderFrame(view).HasValue());
    pixels = MjqRendererTest::ReadbackRgba8(device, target.color, target.width, target.height);
    MjqRendererTest::RequirePixelNear(pixels, target.width, overlayPixel.x, overlayPixel.y, 255U, 0U, 0U, 24U);
    debug.EndFrame();
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("DebugLinesDualBucket clips overflow vertices", "[Renderer][GPU]")
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    MJQ::Renderer::RendererConfig config{};
    config.maxDebugLineVerticesPerFrame = 2U;
    auto renderer = MjqRendererTest::MakeRenderer(device, resources, config);
    auto target = MjqRendererTest::CreateTarget(device, MJQ::RHI::Format::RGBA8Unorm);
    auto debugResult = MJQ::Debug::DebugContext::Create();
    REQUIRE(debugResult.HasValue());
    MJQ::Debug::DebugContext debug = static_cast<MJQ::Debug::DebugContext&&>(debugResult.Value());
    debug.BeginFrame(0.016);
    MJQ::Debug::DebugDrawOptions overlay{};
    overlay.depthTest = false;
    overlay.colorRgba8 = MJQ::Debug::PackColorRgba8(255U, 255U, 0U);
    debug.DrawLine(MJQ::Core::Math::Vec3{-0.9F, -0.2F, 1.0F}, MJQ::Core::Math::Vec3{0.9F, -0.2F, 1.0F}, overlay);
    debug.DrawLine(MJQ::Core::Math::Vec3{-0.9F, 0.2F, 1.0F}, MJQ::Core::Math::Vec3{0.9F, 0.2F, 1.0F}, overlay);
    MJQ::Renderer::RenderSceneView view{};
    view.target = MjqRendererTest::MakeTargetDesc(target);
    view.camera = MjqRendererTest::MakeOrthoCamera();
    view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
    view.debugDraw = debug.ExtractDrawSnapshot();
    REQUIRE(renderer.RenderFrame(view).HasValue());
    REQUIRE(renderer.GetStats().clippedDebugVertexCount >= 2U);
    REQUIRE(renderer.GetStats().debugLineCount == 1U);
    debug.EndFrame();
    MjqRendererTest::DestroyTarget(device, target);
}

TEST_CASE("Pipeline cache overflow skips draws without failing the frame", "[Renderer][GPU]")
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion::GL43);
    MjqRendererTest::TempAssetRoot root;
    auto resources = MjqRendererTest::MakeManager(root);
    MJQ::Renderer::RendererConfig config{};
    config.maxCachedPipelines = 16U;
    auto renderer = MjqRendererTest::MakeRenderer(device, resources, config);
    MeshQuad quad = MakeQuad(1.0F, 0.9F, MJQ::Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F});
    auto mesh = CreateQuadMesh(renderer, quad);
    MJQ::Renderer::MaterialDesc opaque{};
    opaque.shadingModel = MJQ::Renderer::ShadingModel::Unlit;
    opaque.doubleSided = false;
    auto opaqueMaterial = renderer.CreateMaterial(opaque);
    MJQ::Renderer::MaterialDesc blend = opaque;
    blend.alphaMode = MJQ::Resource::AlphaMode::Blend;
    blend.baseColorFactor = MJQ::Core::Math::Vec4{1.0F, 1.0F, 1.0F, 0.5F};
    blend.doubleSided = true;
    auto blendMaterial = renderer.CreateMaterial(blend);
    REQUIRE(opaqueMaterial.HasValue());
    REQUIRE(blendMaterial.HasValue());

    const MJQ::RHI::Format formats[5] = {MJQ::RHI::Format::RGBA8Unorm, MJQ::RHI::Format::RGBA8Srgb,
                                         MJQ::RHI::Format::BGRA8Unorm, MJQ::RHI::Format::RGBA16Float,
                                         MJQ::RHI::Format::RGBA32Float};
    bool sawSkip = false;
    for (MJQ::RHI::Format format : formats)
    {
        auto target = MjqRendererTest::CreateTarget(device, format);
        MJQ::Renderer::RenderDrawItem items[4]{};
        items[0].mesh = mesh;
        items[0].materialOverride = opaqueMaterial.Value();
        items[1].mesh = mesh;
        items[1].materialOverride = blendMaterial.Value();
        items[1].worldNegativeScale = true;
        items[1].worldMatrix = MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F});
        items[2].mesh = mesh;
        items[2].materialOverride = opaqueMaterial.Value();
        items[2].worldNegativeScale = true;
        items[2].worldMatrix = MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F});
        items[3].mesh = mesh;
        items[3].materialOverride = blendMaterial.Value();
        MJQ::Renderer::RenderSceneView view{};
        view.target = MjqRendererTest::MakeTargetDesc(target);
        view.camera = MjqRendererTest::MakeOrthoCamera();
        view.drawItems = items;
        view.drawItemCount = 4U;
        view.environment.skyboxMode = MJQ::Renderer::RenderSkyboxMode::None;
        REQUIRE(renderer.RenderFrame(view).HasValue());
        if (renderer.GetStats().skippedDrawItemCount > 0U)
        {
            sawSkip = true;
        }
        MjqRendererTest::DestroyTarget(device, target);
    }
    REQUIRE(sawSkip);
    REQUIRE(renderer.GetStats().cachedPipelineCount <= 16U);
}

namespace
{
struct GpuClearPassData
{
    MJQ::Renderer::RgResourceId target{};
    MJQ::RHI::ClearColor color{};
};

MJQ::Core::Result<void> ClearTexturePass(void* userData, MJQ::RHI::CommandList& cmd,
                                         const MJQ::Renderer::RgPassResources& resources) noexcept
{
    const auto& data = *static_cast<const GpuClearPassData*>(userData);
    MJQ::RHI::RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = resources.GetTexture(data.target);
    pass.colorAttachments[0].loadOp = MJQ::RHI::LoadOp::Clear;
    pass.colorAttachments[0].storeOp = MJQ::RHI::StoreOp::Store;
    pass.colorAttachments[0].clearValue = data.color;
    pass.colorAttachmentCount = 1U;
    cmd.BeginRenderPass(pass);
    cmd.EndRenderPass();
    return MJQ::Core::Result<void>::Ok();
}

struct GpuBlitPassData
{
    MJQ::Renderer::RgResourceId source{};
    MJQ::Renderer::RgResourceId destination{};
    MJQ::RHI::BindGroupLayoutHandle layout{};
    MJQ::RHI::SamplerHandle sampler{};
    MJQ::RHI::GraphicsPipelineHandle pipeline{};
    MJQ::RHI::Device* device = nullptr;
    MJQ::RHI::BindGroupHandle createdBindGroup{};
    std::uint32_t size = 16U;
};

MJQ::Core::Result<void> BlitTexturePass(void* userData, MJQ::RHI::CommandList& cmd,
                                        const MJQ::Renderer::RgPassResources& resources) noexcept
{
    auto& data = *static_cast<GpuBlitPassData*>(userData);
    MJQ::RHI::BindGroupEntry entry{};
    entry.binding = 0U;
    entry.texture = resources.GetTexture(data.source);
    entry.sampler = data.sampler;
    MJQ::RHI::BindGroupDesc bgDesc{};
    bgDesc.layout = data.layout;
    bgDesc.entries[0] = entry;
    bgDesc.entryCount = 1U;
    auto bg = data.device->CreateBindGroup(bgDesc);
    if (!bg)
    {
        return bg.GetError();
    }
    data.createdBindGroup = bg.Value();

    MJQ::RHI::RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = resources.GetTexture(data.destination);
    pass.colorAttachments[0].loadOp = MJQ::RHI::LoadOp::Clear;
    pass.colorAttachments[0].storeOp = MJQ::RHI::StoreOp::Store;
    pass.colorAttachments[0].clearValue = {0.0F, 0.0F, 0.0F, 1.0F};
    pass.colorAttachmentCount = 1U;
    cmd.BeginRenderPass(pass);
    cmd.SetViewport(MJQ::RHI::Viewport{.x = 0.0F,
                                       .y = 0.0F,
                                       .width = static_cast<float>(data.size),
                                       .height = static_cast<float>(data.size),
                                       .minDepth = 0.0F,
                                       .maxDepth = 1.0F});
    cmd.SetScissor(MJQ::RHI::ScissorRect{.x = 0, .y = 0, .width = data.size, .height = data.size});
    cmd.SetGraphicsPipeline(data.pipeline);
    cmd.SetBindGroup(0U, bg.Value());
    cmd.Draw(3U);
    cmd.EndRenderPass();
    return MJQ::Core::Result<void>::Ok();
}

MJQ::Core::Result<void> IllegalBarrierInsidePass(void* userData, MJQ::RHI::CommandList& cmd,
                                                 const MJQ::Renderer::RgPassResources& resources) noexcept
{
    const auto& targetId = *static_cast<const MJQ::Renderer::RgResourceId*>(userData);
    const MJQ::RHI::TextureHandle tex = resources.GetTexture(targetId);
    MJQ::RHI::RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = tex;
    pass.colorAttachments[0].loadOp = MJQ::RHI::LoadOp::Clear;
    pass.colorAttachments[0].storeOp = MJQ::RHI::StoreOp::Store;
    pass.colorAttachmentCount = 1U;
    cmd.BeginRenderPass(pass);
    const MJQ::RHI::TextureBarrier bad{.texture = tex,
                                       .beforeState = MJQ::RHI::ResourceState::ColorAttachment,
                                       .afterState = MJQ::RHI::ResourceState::ShaderRead};
    cmd.ResourceBarrier({&bad, 1U});
    cmd.EndRenderPass();
    return MJQ::Core::Result<void>::Ok();
}

void RunRenderGraphGpuSuite(MJQ::RHI::OpenGLVersion glVersion)
{
    auto device = MjqRendererTest::CreateDeviceOrSkip(glVersion);
    constexpr std::uint32_t kSize = 16U;
    constexpr char kBlitVert[] = R"(
#version 430 core
out vec2 v_Uv;
void main()
{
    vec2 pos = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    v_Uv = pos * 0.5 + 0.5;
    gl_Position = vec4(pos, 0.0, 1.0);
}
)";
    constexpr char kBlitFrag[] = R"(
#version 430 core
layout(binding = 0) uniform sampler2D u_Src;
in vec2 v_Uv;
out vec4 o_Color;
void main()
{
    o_Color = texture(u_Src, v_Uv);
}
)";
    auto vs = device.CreateShader(MJQ::RHI::ShaderDesc{.stage = MJQ::RHI::ShaderStage::Vertex,
                                                       .format = MJQ::RHI::ShaderFormat::GlslSource,
                                                       .code = reinterpret_cast<const std::byte*>(kBlitVert),
                                                       .codeSize = sizeof(kBlitVert) - 1U});
    auto fs = device.CreateShader(MJQ::RHI::ShaderDesc{.stage = MJQ::RHI::ShaderStage::Fragment,
                                                       .format = MJQ::RHI::ShaderFormat::GlslSource,
                                                       .code = reinterpret_cast<const std::byte*>(kBlitFrag),
                                                       .codeSize = sizeof(kBlitFrag) - 1U});
    REQUIRE(vs.HasValue());
    REQUIRE(fs.HasValue());

    MJQ::RHI::BindGroupLayoutEntry layoutEntry{};
    layoutEntry.binding = 0U;
    layoutEntry.type = MJQ::RHI::BindingType::TextureSampler;
    layoutEntry.visibility = MJQ::RHI::ShaderStage::Fragment;
    MJQ::RHI::BindGroupLayoutDesc layoutDesc{};
    layoutDesc.entries[0] = layoutEntry;
    layoutDesc.entryCount = 1U;
    auto layout = device.CreateBindGroupLayout(layoutDesc);
    auto sampler = device.CreateSampler(MJQ::RHI::SamplerDesc{});
    REQUIRE(layout.HasValue());
    REQUIRE(sampler.HasValue());

    MJQ::RHI::GraphicsPipelineDesc psoDesc{};
    psoDesc.vertexShader = vs.Value();
    psoDesc.fragmentShader = fs.Value();
    psoDesc.bindGroupLayouts[0] = layout.Value();
    psoDesc.bindGroupLayoutCount = 1U;
    psoDesc.colorFormats[0] = MJQ::RHI::Format::RGBA8Unorm;
    psoDesc.colorFormatCount = 1U;
    psoDesc.depthStencil.depthTestEnable = false;
    psoDesc.depthStencil.depthWriteEnable = false;
    psoDesc.rasterizer.cullMode = MJQ::RHI::CullMode::Disabled;
    auto pipeline = device.CreateGraphicsPipeline(psoDesc);
    REQUIRE(pipeline.HasValue());

    MJQ::RHI::TextureDesc extDesc{};
    extDesc.width = kSize;
    extDesc.height = kSize;
    extDesc.mipLevels = 1U;
    extDesc.dimension = MJQ::RHI::TextureDimension::Tex2D;
    extDesc.format = MJQ::RHI::Format::RGBA8Unorm;
    using MJQ::Core::operator|;
    extDesc.usage = MJQ::RHI::TextureUsage::RenderAttachment | MJQ::RHI::TextureUsage::Sampled;
    auto outColorRed = device.CreateTexture(extDesc);
    auto outColorGreen = device.CreateTexture(extDesc);
    REQUIRE(outColorRed.HasValue());
    REQUIRE(outColorGreen.HasValue());

    MJQ::Core::SystemAllocator allocator;
    MJQ::Renderer::RenderGraphTransientPool pool;
    REQUIRE(pool.Initialize(allocator, MJQ::Renderer::MakeDevicePoolBackend(device)).HasValue());
    MJQ::Renderer::RenderGraph graph;
    REQUIRE(graph.Initialize(allocator, nullptr).HasValue());

    // G01 & G02: Two non-overlapping transient textures share one logical slot; separate outputs verify both colors.
    auto t0 = graph.CreateTransientTexture(extDesc);
    auto t1 = graph.CreateTransientTexture(extDesc);
    auto outRedId = graph.ImportTexture(outColorRed.Value(), extDesc, MJQ::RHI::ResourceState::Undefined);
    auto outGreenId = graph.ImportTexture(outColorGreen.Value(), extDesc, MJQ::RHI::ResourceState::Undefined);
    REQUIRE(t0.HasValue());
    REQUIRE(t1.HasValue());
    REQUIRE(outRedId.HasValue());
    REQUIRE(outGreenId.HasValue());

    GpuClearPassData clearRed{.target = t0.Value(), .color = {1.0F, 0.0F, 0.0F, 1.0F}};
    GpuClearPassData clearGreen{.target = t1.Value(), .color = {0.0F, 1.0F, 0.0F, 1.0F}};
    GpuBlitPassData blit0{.source = t0.Value(),
                          .destination = outRedId.Value(),
                          .layout = layout.Value(),
                          .sampler = sampler.Value(),
                          .pipeline = pipeline.Value(),
                          .device = &device,
                          .size = kSize};
    GpuBlitPassData blit1{.source = t1.Value(),
                          .destination = outGreenId.Value(),
                          .layout = layout.Value(),
                          .sampler = sampler.Value(),
                          .pipeline = pipeline.Value(),
                          .device = &device,
                          .size = kSize};

    const MJQ::Renderer::RgAccess p0A{
        .resource = t0.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess p1A[2] = {
        {.resource = t0.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = outRedId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};
    const MJQ::Renderer::RgAccess p2A{
        .resource = t1.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    const MJQ::Renderer::RgAccess p3A[2] = {
        {.resource = t1.Value(), .state = MJQ::RHI::ResourceState::ShaderRead, .isWrite = false},
        {.resource = outGreenId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true}};

    REQUIRE(graph.AddPass("ClearRed", {&p0A, 1U}, &ClearTexturePass, &clearRed).HasValue());
    REQUIRE(graph.AddPass("BlitRed", p1A, &BlitTexturePass, &blit0).HasValue());
    REQUIRE(graph.AddPass("ClearGreen", {&p2A, 1U}, &ClearTexturePass, &clearGreen).HasValue());
    REQUIRE(graph.AddPass("BlitGreen", p3A, &BlitTexturePass, &blit1).HasValue());

    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.GetLogicalSlotCount() == 1U);
    REQUIRE(graph.GetTransientLogicalSlot(t0.Value()) == graph.GetTransientLogicalSlot(t1.Value()));
    const auto clearGreenBarriers = graph.GetPassLogicalBarriers(2U);
    REQUIRE(clearGreenBarriers.size() == 1U);
    REQUIRE(clearGreenBarriers[0].beforeState == MJQ::RHI::ResourceState::ShaderRead);
    REQUIRE(clearGreenBarriers[0].afterState == MJQ::RHI::ResourceState::ColorAttachment);
    REQUIRE(graph.Realize(pool).HasValue());

    auto cmdRes = MJQ::RHI::CommandList::Create(&allocator);
    REQUIRE(cmdRes.HasValue());
    MJQ::RHI::CommandList cmd = static_cast<MJQ::RHI::CommandList&&>(cmdRes.Value());
    REQUIRE(cmd.Begin().HasValue());
    REQUIRE(graph.Execute(cmd, pool).HasValue());
    REQUIRE(cmd.End().HasValue());
    REQUIRE(device.Submit(cmd).HasValue());
    pool.AdvanceFrame();

    const auto redPixels = MjqRendererTest::ReadbackRgba8(device, outColorRed.Value(), kSize, kSize);
    MjqRendererTest::RequirePixelNear(redPixels, kSize, kSize / 2U, kSize / 2U, 255U, 0U, 0U, 10U);
    const auto greenPixels = MjqRendererTest::ReadbackRgba8(device, outColorGreen.Value(), kSize, kSize);
    MjqRendererTest::RequirePixelNear(greenPixels, kSize, kSize / 2U, kSize / 2U, 0U, 255U, 0U, 10U);

    // G03: Illegal ResourceBarrier inside BeginRenderPass triggers sticky CommandListInvalidState.
    graph.Reset();
    auto badId = graph.ImportTexture(outColorGreen.Value(), extDesc, MJQ::RHI::ResourceState::Undefined);
    const MJQ::Renderer::RgAccess badA{
        .resource = badId.Value(), .state = MJQ::RHI::ResourceState::ColorAttachment, .isWrite = true};
    REQUIRE(graph.AddPass("IllegalBarrier", {&badA, 1U}, &IllegalBarrierInsidePass, &badId.Value()).HasValue());
    REQUIRE(graph.Compile().HasValue());
    REQUIRE(graph.Realize(pool).HasValue());
    cmd.Reset();
    REQUIRE(cmd.Begin().HasValue());
    REQUIRE(graph.Execute(cmd, pool).HasValue());
    REQUIRE(!cmd.End());

    device.DestroyBindGroup(blit0.createdBindGroup);
    device.DestroyBindGroup(blit1.createdBindGroup);
    graph.Shutdown();
    pool.Shutdown();
    device.DestroyTexture(outColorGreen.Value());
    device.DestroyTexture(outColorRed.Value());
    device.DestroyGraphicsPipeline(pipeline.Value());
    device.DestroySampler(sampler.Value());
    device.DestroyBindGroupLayout(layout.Value());
    device.DestroyShader(fs.Value());
    device.DestroyShader(vs.Value());
}
} // namespace

TEST_CASE("RenderGraph G01-G03 multi-pass barrier, slot reuse, and illegal in-pass barrier (GL43)",
          "[Renderer][RenderGraph][GPU]")
{
    RunRenderGraphGpuSuite(MJQ::RHI::OpenGLVersion::GL43);
}

TEST_CASE("RenderGraph G01-G03 multi-pass barrier, slot reuse, and illegal in-pass barrier (GL45)",
          "[Renderer][RenderGraph][GPU]")
{
    RunRenderGraphGpuSuite(MJQ::RHI::OpenGLVersion::GL45);
}
