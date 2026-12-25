#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include "SceneTestSupport.h"

TEST_CASE("ComponentsAndMainCamera crud validation and swap-and-pop", "[scene][component]")
{
    MJQ::Scene::SceneWorld world =
        MjqSceneTest::MakeWorld({.maxEntityCount = 8U, .maxCameraCount = 4U, .maxModelCount = 4U, .maxLightCount = 4U});
    const auto a = world.CreateEntity("a");
    const auto b = world.CreateEntity("b");
    REQUIRE(a.HasValue());
    REQUIRE(b.HasValue());

    MJQ::Scene::CameraComponent camera{};
    REQUIRE(world.AddCamera(a.Value(), camera).HasValue());
    MjqSceneTest::RequireError(world.AddCamera(a.Value(), camera).GetError(),
                               MJQ::Scene::SceneError::ComponentAlreadyExists);
    camera.aspectRatio = 0.0F;
    REQUIRE(world.SetCamera(a.Value(), camera).HasValue());
    camera.nearPlane = 0.0F;
    MjqSceneTest::RequireError(world.SetCamera(a.Value(), camera).GetError(), MJQ::Scene::SceneError::InvalidArgument);

    MJQ::Scene::LightComponent light{};
    light.type = MJQ::Scene::LightType::Spot;
    light.innerConeAngleRadians = MJQ::Core::Math::Radians(40.0F);
    light.outerConeAngleRadians = MJQ::Core::Math::Radians(20.0F);
    MjqSceneTest::RequireError(world.AddLight(a.Value(), light).GetError(), MJQ::Scene::SceneError::InvalidArgument);
    light.innerConeAngleRadians = MJQ::Core::Math::Radians(10.0F);
    light.outerConeAngleRadians = MJQ::Core::Math::Radians(20.0F);
    REQUIRE(world.AddLight(a.Value(), light).HasValue());
    light.color.x = -0.1F;
    MjqSceneTest::RequireError(world.SetLight(a.Value(), light).GetError(), MJQ::Scene::SceneError::InvalidArgument);
    light.color.x = 1.0F;
    light.type = MJQ::Scene::LightType::Point;
    light.range = 0.0F;
    MjqSceneTest::RequireError(world.SetLight(a.Value(), light).GetError(), MJQ::Scene::SceneError::InvalidArgument);

    REQUIRE(world.AddCamera(b.Value(), MJQ::Scene::CameraComponent{}).HasValue());
    REQUIRE(world.AddModel(b.Value(), MJQ::Scene::ModelComponent{}).HasValue());
    REQUIRE(world.RemoveCamera(a.Value()).HasValue());
    const auto cameras = world.GetCameras();
    REQUIRE(cameras.count == 1U);
    REQUIRE(cameras.data[0].entity == b.Value());
    REQUIRE(world.HasCamera(b.Value()));
    REQUIRE_FALSE(world.HasCamera(a.Value()));

    MJQ::Scene::SceneEnvironment environment{};
    environment.ambientIntensity = 0.25F;
    REQUIRE(world.SetEnvironment(environment).HasValue());
    REQUIRE(world.GetEnvironment().ambientIntensity == 0.25F);
    environment.ambientIntensity = -1.0F;
    MjqSceneTest::RequireError(world.SetEnvironment(environment).GetError(), MJQ::Scene::SceneError::InvalidArgument);
}

TEST_CASE("ComponentsAndMainCamera priority then index fallback", "[scene][component]")
{
    MJQ::Scene::SceneWorld world = MjqSceneTest::MakeWorld({.maxEntityCount = 8U, .maxCameraCount = 4U});
    const auto first = world.CreateEntity("first");
    const auto second = world.CreateEntity("second");
    REQUIRE(first.HasValue());
    REQUIRE(second.HasValue());

    MJQ::Scene::CameraComponent camera{};
    camera.priority = 1;
    REQUIRE(world.AddCamera(first.Value(), camera).HasValue());
    REQUIRE(world.AddCamera(second.Value(), camera).HasValue());
    REQUIRE(world.GetMainCamera() == first.Value());

    camera.priority = 5;
    REQUIRE(world.SetCamera(second.Value(), camera).HasValue());
    REQUIRE(world.GetMainCamera() == second.Value());

    REQUIRE(world.SetMainCamera(first.Value()).HasValue());
    REQUIRE(world.GetMainCamera() == first.Value());
    REQUIRE(world.SetActive(first.Value(), false).HasValue());
    REQUIRE(world.GetMainCamera() == second.Value());
}
