#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

#include "SceneTestSupport.h"

TEST_CASE("SceneLifecycleAndConfig create shutdown clear and move", "[scene][lifecycle]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld();
    REQUIRE(world.IsValid());

    MJQ::Scene::SceneWorld moved = std::move(world);
    REQUIRE(moved.IsValid());
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from SceneWorld contract.
    REQUIRE_FALSE(world.IsValid());
    MjqSceneTest::RequireError(world.CreateEntity("x").GetError(), MJQ::Scene::SceneError::NotInitialized);
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)

    auto entity = moved.CreateEntity("root");
    REQUIRE(entity.HasValue());
    moved.Clear();
    REQUIRE(moved.GetStats().aliveEntityCount == 0U);
    REQUIRE_FALSE(moved.IsAlive(entity.Value()));

    moved.Shutdown();
    REQUIRE_FALSE(moved.IsValid());
    MjqSceneTest::RequireError(moved.CreateEntity().GetError(), MJQ::Scene::SceneError::NotInitialized);
}

TEST_CASE("SceneLifecycleAndConfig rejects invalid capacities", "[scene][lifecycle]")
{
    MJQ::Scene::SceneConfig config{};
    config.maxEntityCount = 0U;
    MjqSceneTest::RequireError(MJQ::Scene::SceneWorld::Create(config).GetError(),
                               MJQ::Scene::SceneError::InvalidArgument);

    config = {};
    config.maxHierarchyDepth = 0U;
    MjqSceneTest::RequireError(MJQ::Scene::SceneWorld::Create(config).GetError(),
                               MJQ::Scene::SceneError::InvalidArgument);

    config = {};
    config.maxHierarchyDepth = 257U;
    MjqSceneTest::RequireError(MJQ::Scene::SceneWorld::Create(config).GetError(),
                               MJQ::Scene::SceneError::InvalidArgument);

    config = {};
    config.maxEntityCount = 8U;
    config.maxCameraCount = 9U;
    MjqSceneTest::RequireError(MJQ::Scene::SceneWorld::Create(config).GetError(),
                               MJQ::Scene::SceneError::InvalidArgument);
}

TEST_CASE("SceneLifecycleAndConfig allocation failure rolls back", "[scene][lifecycle]")
{
    MjqSceneTest::CountingAllocator allocator;
    MJQ::Scene::SceneConfig config{};
    config.allocator = &allocator;
    config.maxEntityCount = 16U;
    config.maxCameraCount = 4U;
    config.maxModelCount = 8U;
    config.maxLightCount = 4U;

    auto probe = MJQ::Scene::SceneWorld::Create(config);
    REQUIRE(probe.HasValue());
    const std::uint32_t createCalls = allocator.AllocateCalls();
    probe.Value().Shutdown();
    REQUIRE(allocator.LiveAllocations() == 0);

    allocator.SetFailAtCall(allocator.AllocateCalls() + createCalls);
    auto failed = MJQ::Scene::SceneWorld::Create(config);
    REQUIRE(failed.HasError());
    MjqSceneTest::RequireError(failed.GetError(), MJQ::Scene::SceneError::OutOfMemory);
    REQUIRE(allocator.LiveAllocations() == 0);
}

TEST_CASE("SceneLifecycleAndConfig default capacity reports memory", "[scene][lifecycle]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld();
    const MJQ::Scene::SceneStats stats = world.GetStats();
    REQUIRE(stats.totalMemoryBytes > 0U);
    REQUIRE(stats.aliveEntityCount == 0U);
}

TEST_CASE("SceneLifecycleAndConfig independent worlds do not share state", "[scene][lifecycle]")
{
    MJQ::Scene::SceneWorld first = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    MJQ::Scene::SceneWorld second = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    const auto firstEntity = first.CreateEntity("first");
    REQUIRE(firstEntity.HasValue());
    REQUIRE(first.SetLocalPosition(firstEntity.Value(), MJQ::Core::Math::Vec3{4.0F, 0.0F, 0.0F}).HasValue());
    first.UpdateTransforms();

    REQUIRE(first.GetStats().aliveEntityCount == 1U);
    REQUIRE(second.GetStats().aliveEntityCount == 0U);
    REQUIRE_FALSE(second.IsAlive(firstEntity.Value()));
    const auto secondEntity = second.CreateEntity("second");
    REQUIRE(secondEntity.HasValue());
    REQUIRE(first.IsAlive(firstEntity.Value()));
    REQUIRE(second.IsAlive(secondEntity.Value()));
    REQUIRE(first.GetStats().aliveEntityCount == 1U);
    REQUIRE(second.GetStats().aliveEntityCount == 1U);
}
