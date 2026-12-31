#include "UserApp.h"

void UserApp::Configure(MJQ::Runtime::EngineConfig& config) noexcept
{
    // Override only what you need; unset fields keep the defaults from Main.cpp.
    config.window.title = "MJQEngine SkyboxTemplate (ESC to exit)";
}

MJQ::Core::Result<void> UserApp::OnInitialize(MJQ::Runtime::EngineContext& context) noexcept
{
    MJQ::Scene::SceneWorld& scene = context.GetScene();

    MJQ::Scene::SceneEnvironment environment{};
    environment.skyboxMode = MJQ::Scene::SkyboxMode::SolidColor;
    environment.solidBackgroundColor = MJQ::Core::Math::Vec4{0.12F, 0.24F, 0.48F, 1.0F};
    environment.ambientColor = MJQ::Core::Math::Vec3{1.0F, 1.0F, 1.0F};
    environment.ambientIntensity = 0.2F;
    environment.skyboxExposure = 1.0F;
    const MJQ::Core::Result<void> envResult = scene.SetEnvironment(environment);
    if (envResult.HasError())
    {
        return envResult.GetError();
    }

    const MJQ::Core::Result<MJQ::Scene::Entity> cameraResult = scene.CreateEntity("MainCamera");
    if (cameraResult.HasError())
    {
        return cameraResult.GetError();
    }
    const MJQ::Scene::Entity cameraEntity = cameraResult.Value();
    const MJQ::Core::Result<void> posResult =
        scene.SetLocalPosition(cameraEntity, MJQ::Core::Math::Vec3{0.0F, 1.5F, -5.0F});
    if (posResult.HasError())
    {
        return posResult.GetError();
    }

    MJQ::Scene::CameraComponent camera{};
    camera.projection = MJQ::Scene::CameraProjection::Perspective;
    camera.verticalFovRadians = MJQ::Core::Math::Radians(60.0F);
    camera.nearPlane = 0.1F;
    camera.farPlane = 100.0F;
    camera.clearColor = MJQ::Core::Math::Vec4{0.12F, 0.24F, 0.48F, 1.0F};
    const MJQ::Core::Result<void> addCamResult = scene.AddCamera(cameraEntity, camera);
    if (addCamResult.HasError())
    {
        return addCamResult.GetError();
    }
    return scene.SetMainCamera(cameraEntity);
}

void UserApp::OnUpdate(MJQ::Runtime::EngineContext& context, float /*deltaSeconds*/) noexcept
{
    if (context.GetInput().WasKeyPressed(MJQ::Platform::KeyCode::Escape))
    {
        context.RequestExit(0);
        return;
    }

    MJQ::Debug::DebugContext& debug = context.GetDebugContext();
    debug.DrawGrid(MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.0F}, 1.0F, 8U);
    debug.DrawAxes(MJQ::Core::Math::Mat4::Identity(), 1.5F);
}

void UserApp::OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept {}
