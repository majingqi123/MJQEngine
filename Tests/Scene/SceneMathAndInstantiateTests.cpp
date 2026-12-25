#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Math.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <string>

#include "SceneInternal.h"
#include "SceneTestSupport.h"

namespace
{
class CapturingSink final : public MJQ::Core::LogSink
{
public:
    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        ++m_count;
        m_lastLevel = record.level;
    }

    void Flush() noexcept override {}

    [[nodiscard]] std::uint32_t Count() const noexcept
    {
        return m_count;
    }

private:
    std::uint32_t m_count = 0U;
    MJQ::Core::LogLevel m_lastLevel = MJQ::Core::LogLevel::Info;
};
} // namespace

namespace
{
[[nodiscard]] bool NearlyMat4(const MJQ::Core::Math::Mat4& a, const MJQ::Core::Math::Mat4& b, float epsilon) noexcept
{
    return MJQ::Core::Math::NearlyEqual(a, b, epsilon);
}

void RequireRoundTrip(const MJQ::Core::Math::Mat4& matrix, bool expectNegative)
{
    MJQ::Scene::TransformData decomposed{};
    bool hadShear = false;
    MJQ::Scene::DecomposeTrs(matrix, decomposed, &hadShear);
    const MJQ::Core::Math::Mat4 recomposed =
        MJQ::Core::Math::Mat4::ComposeTrs(decomposed.position, decomposed.rotation, decomposed.scale);
    REQUIRE(NearlyMat4(matrix, recomposed, 1.0e-4F));
    REQUIRE((MJQ::Scene::LinearDeterminant(matrix) < 0.0F) == expectNegative);
    REQUIRE(!hadShear);
}
} // namespace

TEST_CASE("DecomposeTrsMatrix mirror small scale shear and degenerate", "[scene][math]")
{
    RequireRoundTrip(MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F}), true);
    RequireRoundTrip(MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-0.01F, 0.01F, 0.01F}), true);
    RequireRoundTrip(MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{-0.001F, 0.001F, 0.001F}), true);

    const MJQ::Core::Math::Mat4 rotated =
        MJQ::Core::Math::Mat4::ComposeTrs(MJQ::Core::Math::Vec3{1.0F, 2.0F, 3.0F},
                                          MJQ::Core::Math::Quat::FromAxisAngle(MJQ::Core::Math::Vec3::UnitY(), 0.7F),
                                          MJQ::Core::Math::Vec3{2.0F, 3.0F, 4.0F});
    RequireRoundTrip(rotated, false);

    MJQ::Core::Math::Mat4 shear = MJQ::Core::Math::Mat4::Identity();
    shear.At(0, 1) = 0.5F;
    MJQ::Scene::TransformData decomposed{};
    bool hadShear = false;
    MJQ::Scene::DecomposeTrs(shear, decomposed, &hadShear);
    REQUIRE(hadShear);
    REQUIRE(std::isfinite(decomposed.rotation.x));
    REQUIRE(std::isfinite(decomposed.scale.x));

    MJQ::Core::Math::Mat4 singleZero = MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{0.0F, 1.0F, 1.0F});
    MJQ::Scene::DecomposeTrs(singleZero, decomposed, &hadShear);
    REQUIRE(std::fabs(decomposed.scale.x) <= MJQ::Core::Math::kEpsilon);
    REQUIRE(std::isfinite(decomposed.rotation.w));

    const MJQ::Core::Math::Quat yaw = MJQ::Core::Math::Quat::FromAxisAngle(MJQ::Core::Math::Vec3::UnitY(), 0.7F);
    const MJQ::Core::Math::Mat4 rotatedZeroX =
        MJQ::Core::Math::Mat4::ComposeTrs(MJQ::Core::Math::Vec3::Zero(), yaw, MJQ::Core::Math::Vec3{0.0F, 1.0F, 1.0F});
    MJQ::Scene::DecomposeTrs(rotatedZeroX, decomposed, &hadShear);
    REQUIRE(std::fabs(decomposed.scale.x) <= MJQ::Core::Math::kEpsilon);
    REQUIRE(
        MJQ::Core::Math::NearlyEqual(MJQ::Core::Math::RotateVector(decomposed.rotation, MJQ::Core::Math::Vec3::UnitY()),
                                     MJQ::Core::Math::RotateVector(yaw, MJQ::Core::Math::Vec3::UnitY()), 1.0e-4F));
    REQUIRE(
        MJQ::Core::Math::NearlyEqual(MJQ::Core::Math::RotateVector(decomposed.rotation, MJQ::Core::Math::Vec3::UnitZ()),
                                     MJQ::Core::Math::RotateVector(yaw, MJQ::Core::Math::Vec3::UnitZ()), 1.0e-4F));

    MJQ::Core::Math::Mat4 tripleZero = MJQ::Core::Math::Mat4::Scale(MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.0F});
    MJQ::Scene::DecomposeTrs(tripleZero, decomposed, &hadShear);
    REQUIRE(decomposed.rotation.w == 1.0F);
    REQUIRE(decomposed.scale.x == 0.0F);
}

TEST_CASE("InstantiateModelAtomic single root multi root and failure", "[scene][instantiate]")
{
    MjqSceneTest::TempAssetRoot root;
    const auto bin = MjqSceneTest::MakeTriangleBin();
    root.WriteBytes("tri.bin", bin);
    root.WriteText("tri.gltf", MjqSceneTest::MakeTriangleGltf("tri.bin"));

    const std::string hierarchy =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
        R"("nodes":[{"children":[1],"translation":[1,0,0]},{"mesh":0,"translation":[0,2,0]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("hierarchy.gltf", hierarchy);

    const std::string multiRoot =
        R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0,1]}],)"
        R"("nodes":[{"mesh":0},{"mesh":0,"translation":[2,0,0]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0}}]}],)"
        R"("accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","max":[1,1,1],"min":[0,0,0]}],)"
        R"("bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36}],)"
        R"("buffers":[{"byteLength":36,"uri":"tri.bin"}]})";
    root.WriteText("multi.gltf", multiRoot);

    MJQ::Resource::ResourceManager resources = MjqSceneTest::MakeManager(root);
    MJQ::Scene::SceneWorld world =
        MjqSceneTest::MakeWorld({.maxEntityCount = 16U, .maxHierarchyDepth = 8U, .maxModelCount = 8U});

    auto single = resources.LoadModel("tri.gltf");
    REQUIRE(single.HasValue());
    MJQ::Scene::Entity nodes[4]{};
    nodes[0] = MJQ::Scene::Entity::Pack(99U, 1U);
    auto instantiated = world.InstantiateModel(resources, single.Value(), MJQ::Scene::Entity::Invalid(), nodes, 4U);
    REQUIRE(instantiated.HasValue());
    REQUIRE(world.IsAlive(instantiated.Value()));
    REQUIRE(nodes[0] == instantiated.Value());
    REQUIRE(world.HasModel(nodes[0]));
    REQUIRE(world.GetModel(nodes[0]).Value().nodeIndex == 0U);

    auto hier = resources.LoadModel("hierarchy.gltf");
    REQUIRE(hier.HasValue());
    MJQ::Scene::Entity hierNodes[2]{};
    auto hierRoot = world.InstantiateModel(resources, hier.Value(), MJQ::Scene::Entity::Invalid(), hierNodes, 2U);
    REQUIRE(hierRoot.HasValue());
    REQUIRE(world.GetParent(hierNodes[1]) == hierNodes[0]);
    world.UpdateTransforms();
    const auto childWorld = world.GetWorldTransform(hierNodes[1]);
    REQUIRE(childWorld.HasValue());
    REQUIRE(std::fabs(childWorld.Value().worldPosition.y - 2.0F) < 1.0e-4F);

    auto multi = resources.LoadModel("multi.gltf");
    REQUIRE(multi.HasValue());
    MJQ::Scene::Entity multiNodes[2]{MJQ::Scene::Entity::Pack(7U, 1U), MJQ::Scene::Entity::Pack(8U, 1U)};
    auto wrapper = world.InstantiateModel(resources, multi.Value(), MJQ::Scene::Entity::Invalid(), multiNodes, 2U);
    REQUIRE(wrapper.HasValue());
    REQUIRE(wrapper.Value() != multiNodes[0]);
    REQUIRE(wrapper.Value() != multiNodes[1]);
    REQUIRE(world.GetParent(multiNodes[0]) == wrapper.Value());
    REQUIRE(world.GetParent(multiNodes[1]) == wrapper.Value());

    MJQ::Scene::Entity untouched[2]{MJQ::Scene::Entity::Pack(3U, 1U), MJQ::Scene::Entity::Pack(4U, 1U)};
    MjqSceneTest::RequireError(
        world.InstantiateModel(resources, multi.Value(), MJQ::Scene::Entity::Invalid(), untouched, 1U).GetError(),
        MJQ::Scene::SceneError::InvalidArgument);
    REQUIRE(untouched[0].Index() == 3U);
    REQUIRE(untouched[1].Index() == 4U);

    MjqSceneTest::RequireError(world.InstantiateModel(resources, MJQ::Resource::ModelHandle::Invalid()).GetError(),
                               MJQ::Scene::SceneError::InvalidResource);
    const auto doomed = world.CreateEntity("doomed");
    REQUIRE(doomed.HasValue());
    const MJQ::Scene::Entity staleParent = doomed.Value();
    REQUIRE(world.DestroyEntity(staleParent).HasValue());
    MjqSceneTest::RequireError(world.InstantiateModel(resources, single.Value(), staleParent).GetError(),
                               MJQ::Scene::SceneError::InvalidEntity);

    MJQ::Scene::SceneWorld entityCapWorld =
        MjqSceneTest::MakeWorld({.maxEntityCount = 1U, .maxCameraCount = 0U, .maxModelCount = 1U, .maxLightCount = 0U});
    REQUIRE(entityCapWorld.CreateEntity("occupied").HasValue());
    MjqSceneTest::RequireError(entityCapWorld.InstantiateModel(resources, single.Value()).GetError(),
                               MJQ::Scene::SceneError::CapacityExceeded);
    REQUIRE(entityCapWorld.GetStats().aliveEntityCount == 1U);

    MJQ::Scene::SceneWorld modelCapWorld =
        MjqSceneTest::MakeWorld({.maxEntityCount = 4U, .maxCameraCount = 0U, .maxModelCount = 0U, .maxLightCount = 0U});
    MjqSceneTest::RequireError(modelCapWorld.InstantiateModel(resources, single.Value()).GetError(),
                               MJQ::Scene::SceneError::CapacityExceeded);
    REQUIRE(modelCapWorld.GetStats().aliveEntityCount == 0U);

    MJQ::Scene::SceneWorld depthWorld =
        MjqSceneTest::MakeWorld({.maxEntityCount = 8U, .maxHierarchyDepth = 1U, .maxModelCount = 4U});
    const auto depthParent = depthWorld.CreateEntity("depthParent");
    REQUIRE(depthParent.HasValue());
    MjqSceneTest::RequireError(depthWorld.InstantiateModel(resources, hier.Value(), depthParent.Value()).GetError(),
                               MJQ::Scene::SceneError::HierarchyTooDeep);
    REQUIRE(depthWorld.GetStats().aliveEntityCount == 1U);

    const std::string shearNode = R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],)"
                                  R"("nodes":[{"matrix":[1,0,0,0,0.5,1,0,0,0,0,1,0,0,0,0,1]}]})";
    root.WriteText("shear.gltf", shearNode);
    auto shearModel = resources.LoadModel("shear.gltf");
    REQUIRE(shearModel.HasValue());
    MJQ::Core::Logger logger;
    CapturingSink sink;
    REQUIRE(logger.AddSink(&sink));
    MJQ::Scene::SceneWorld shearWorld = MjqSceneTest::MakeWorld({.logger = &logger, .maxEntityCount = 8U});
    REQUIRE(shearWorld.InstantiateModel(resources, shearModel.Value()).HasValue());
    REQUIRE(sink.Count() >= 1U);
}
