#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

#include "SceneTestSupport.h"

TEST_CASE("EntityGenerationAndMeta create destroy generation and names", "[scene][entity]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    auto created = world.CreateEntity("Hero");
    REQUIRE(created.HasValue());
    const MJQ::Scene::Entity entity = created.Value();
    REQUIRE(world.IsAlive(entity));
    REQUIRE(std::strcmp(world.GetName(entity), "Hero") == 0);
    REQUIRE(world.SetTag(entity, 42U).HasValue());
    REQUIRE(world.GetTag(entity).Value() == 42U);

    REQUIRE(world.DestroyEntity(entity).HasValue());
    REQUIRE_FALSE(world.IsAlive(entity));
    REQUIRE(world.GetStats().retiredSlotCount == 0U);
    MjqSceneTest::RequireError(world.DestroyEntity(entity).GetError(), MJQ::Scene::SceneError::InvalidEntity);
    REQUIRE(std::strcmp(world.GetName(entity), "") == 0);

    auto reused = world.CreateEntity("Next");
    REQUIRE(reused.HasValue());
    REQUIRE(reused.Value().Index() == entity.Index());
    REQUIRE(reused.Value().Generation() != entity.Generation());
    REQUIRE_FALSE(world.IsAlive(entity));
}

TEST_CASE("EntityGenerationAndMeta sanitizes and truncates names", "[scene][entity]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 4U});
    std::string longName(80U, 'A');
    longName[1] = '\n';
    auto created = world.CreateEntity(longName);
    REQUIRE(created.HasValue());
    const char* name = world.GetName(created.Value());
    REQUIRE(std::strlen(name) == MJQ::Scene::kMaxEntityNameLength);
    REQUIRE(name[0] == 'A');
    REQUIRE(name[1] == '?');
}

TEST_CASE("EntityGenerationAndMeta cascade destroy", "[scene][entity]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U});
    const auto parent = world.CreateEntity("p");
    REQUIRE(parent.HasValue());
    const auto child = world.CreateEntity("c", parent.Value());
    REQUIRE(child.HasValue());
    const auto grand = world.CreateEntity("g", child.Value());
    REQUIRE(grand.HasValue());
    REQUIRE(world.DestroyEntity(parent.Value()).HasValue());
    REQUIRE_FALSE(world.IsAlive(parent.Value()));
    REQUIRE_FALSE(world.IsAlive(child.Value()));
    REQUIRE_FALSE(world.IsAlive(grand.Value()));
    REQUIRE(world.GetStats().aliveEntityCount == 0U);
}

TEST_CASE("EntityGenerationAndMeta capacity exceeded", "[scene][entity]")
{
    MJQ::Scene::SceneWorld world =
        MjqSceneTest::MakeWorld({.maxEntityCount = 2U, .maxCameraCount = 0U, .maxModelCount = 0U, .maxLightCount = 0U});
    REQUIRE(world.CreateEntity("a").HasValue());
    REQUIRE(world.CreateEntity("b").HasValue());
    MjqSceneTest::RequireError(world.CreateEntity("c").GetError(), MJQ::Scene::SceneError::CapacityExceeded);
}
