#include <MJQ/Engine.h>

#include <cstdio>

namespace
{
class SkyboxTemplateApp final : public MJQ::Runtime::Application
{
public:
    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override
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

    void OnUpdate(MJQ::Runtime::EngineContext& context, float /*deltaSeconds*/) noexcept override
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

    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override {}
};
} // namespace

int main()
{
    // Keep exeDir alive until MJQ::Runtime::Run returns so assetRoot never dangles.
    MJQ::Platform::Utf8String exeDir{};
    const char* assetRoot = ".";

    MJQ::Core::Result<MJQ::Platform::Utf8String> exeDirResult = MJQ::Platform::FileSystem::GetExecutableDirectory();
    if (!exeDirResult.HasError())
    {
        exeDir = std::move(exeDirResult.Value());
        const MJQ::Core::Result<MJQ::Platform::Utf8String> shadersPathResult =
            MJQ::Platform::FileSystem::JoinPath(exeDir.CStr(), "Shaders");
        if (!shadersPathResult.HasError() && MJQ::Platform::FileSystem::IsDirectory(shadersPathResult.Value().CStr()))
        {
            assetRoot = exeDir.CStr();
        }
    }

    MJQ::Runtime::EngineConfig config{};
    config.window.title = "MJQEngine SkyboxTemplate (ESC to exit)";
    config.window.width = 1280U;
    config.window.height = 720U;
    config.resource.assetRoot = assetRoot;
    config.submitSceneDebugDraw = true;
    config.logDebugSummaryOnExit = true;

    SkyboxTemplateApp app;
    const MJQ::Core::Result<int> result = MJQ::Runtime::Run(config, app);
    if (result.HasError())
    {
        std::fprintf(stderr, "SkyboxTemplate failed: %s\n", result.GetError().GetMessage());
        return 1;
    }
    return result.Value();
}
