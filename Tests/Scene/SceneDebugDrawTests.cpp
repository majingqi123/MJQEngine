#include <MJQ/Debug/Debug.h>
#include <MJQ/Resource/Resource.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstddef>
#include <vector>

#include "SceneTestSupport.h"

namespace
{
void CopyDepthTestedPositions(const MJQ::Debug::DebugDrawSnapshot& snapshot, std::vector<MJQ::Core::Math::Vec3>& out)
{
    out.clear();
    out.reserve(snapshot.depthTestedVertexCount);
    for (std::size_t i = 0U; i < snapshot.depthTestedVertexCount; ++i)
    {
        out.push_back(snapshot.depthTestedVertices[i].position);
    }
}

[[nodiscard]] bool PositionsDiffer(const std::vector<MJQ::Core::Math::Vec3>& a,
                                   const std::vector<MJQ::Core::Math::Vec3>& b) noexcept
{
    if (a.size() != b.size())
    {
        return true;
    }
    for (std::size_t i = 0U; i < a.size(); ++i)
    {
        if (std::fabs(a[i].x - b[i].x) > 1.0e-4F || std::fabs(a[i].y - b[i].y) > 1.0e-4F ||
            std::fabs(a[i].z - b[i].z) > 1.0e-4F)
        {
            return true;
        }
    }
    return false;
}
} // namespace

TEST_CASE("SubmitDebugDrawIntegration skips inactive and optional model bounds", "[scene][debug]")
{
    auto debugCreated = MJQ::Debug::DebugContext::Create();
    REQUIRE(debugCreated.HasValue());
    MJQ::Debug::DebugContext debugContext = std::move(debugCreated.Value());
    debugContext.BeginFrame(0.016);

    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.debugContext = &debugContext,
                                                            .maxEntityCount = 8U,
                                                            .maxCameraCount = 2U,
                                                            .maxModelCount = 2U,
                                                            .maxLightCount = 2U});
    const auto active = world.CreateEntity("active");
    const auto inactive = world.CreateEntity("inactive");
    REQUIRE(active.HasValue());
    REQUIRE(inactive.HasValue());
    REQUIRE(world.SetActive(inactive.Value(), false).HasValue());

    MJQ::Scene::CameraComponent camera{};
    camera.aspectRatio = 0.0F;
    REQUIRE(world.AddCamera(active.Value(), camera).HasValue());
    REQUIRE(world.AddLight(active.Value(), MJQ::Scene::LightComponent{}).HasValue());
    REQUIRE(world.AddModel(active.Value(), MJQ::Scene::ModelComponent{}).HasValue());
    world.UpdateTransforms();

    MJQ::Scene::SceneDebugDrawOptions options{};
    options.fallbackAspectRatio = 1.5F;
    world.SubmitDebugDraw(options, nullptr);
    const auto withoutModels = debugContext.ExtractDrawSnapshot();
    REQUIRE(withoutModels.depthTestedVertexCount > 0U);

    debugContext.ClearDrawPrimitives();
    REQUIRE(world.SetActive(active.Value(), false).HasValue());
    world.SubmitDebugDraw(options, nullptr);
    const auto skipped = debugContext.ExtractDrawSnapshot();
    REQUIRE(skipped.depthTestedVertexCount == 0U);
    debugContext.EndFrame();
}

TEST_CASE("SubmitDebugDrawIntegration fallback aspect and resource model bounds", "[scene][debug]")
{
    auto debugCreated = MJQ::Debug::DebugContext::Create();
    REQUIRE(debugCreated.HasValue());
    MJQ::Debug::DebugContext debugContext = std::move(debugCreated.Value());
    debugContext.BeginFrame(0.016);

    MjqSceneTest::TempAssetRoot root;
    root.WriteBytes("tri.bin", MjqSceneTest::MakeTriangleBin());
    root.WriteText("tri.gltf", MjqSceneTest::MakeTriangleGltf("tri.bin"));
    MJQ::Resource::ResourceManager resources = MjqSceneTest::MakeManager(root);
    auto model = resources.LoadModel("tri.gltf");
    REQUIRE(model.HasValue());

    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.debugContext = &debugContext,
                                                            .maxEntityCount = 8U,
                                                            .maxCameraCount = 2U,
                                                            .maxModelCount = 2U,
                                                            .maxLightCount = 0U});
    const auto entity = world.CreateEntity("camera");
    REQUIRE(entity.HasValue());
    MJQ::Scene::CameraComponent camera{};
    camera.aspectRatio = 0.0F;
    REQUIRE(world.AddCamera(entity.Value(), camera).HasValue());
    MJQ::Scene::ModelComponent modelComponent{};
    modelComponent.model = model.Value();
    REQUIRE(world.AddModel(entity.Value(), modelComponent).HasValue());
    world.UpdateTransforms();

    MJQ::Scene::SceneDebugDrawOptions options{};
    options.drawAxes = false;
    options.drawLightMarkers = false;
    options.drawModelBounds = false;
    options.fallbackAspectRatio = 1.0F;
    world.SubmitDebugDraw(options, nullptr);
    std::vector<MJQ::Core::Math::Vec3> squareFrustum;
    CopyDepthTestedPositions(debugContext.ExtractDrawSnapshot(), squareFrustum);
    REQUIRE(squareFrustum.size() > 0U);

    debugContext.ClearDrawPrimitives();
    options.fallbackAspectRatio = 2.0F;
    world.SubmitDebugDraw(options, nullptr);
    std::vector<MJQ::Core::Math::Vec3> wideFrustum;
    CopyDepthTestedPositions(debugContext.ExtractDrawSnapshot(), wideFrustum);
    REQUIRE(wideFrustum.size() == squareFrustum.size());
    REQUIRE(PositionsDiffer(squareFrustum, wideFrustum));

    debugContext.ClearDrawPrimitives();
    options.drawCameraFrustums = false;
    options.drawModelBounds = true;
    world.SubmitDebugDraw(options, nullptr);
    const auto withoutManager = debugContext.ExtractDrawSnapshot();
    REQUIRE(withoutManager.depthTestedVertexCount == 0U);

    debugContext.ClearDrawPrimitives();
    world.SubmitDebugDraw(options, &resources);
    const auto withManager = debugContext.ExtractDrawSnapshot();
    REQUIRE(withManager.depthTestedVertexCount == 24U);
    debugContext.EndFrame();
}
