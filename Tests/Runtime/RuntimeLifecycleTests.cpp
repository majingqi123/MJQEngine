#include <MJQ/Engine.h>

#include <catch2/catch_test_macros.hpp>

#ifdef _WIN32
#include <windows.h>
#ifdef LoadImage
#undef LoadImage
#endif
#endif

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#ifndef MJQ_RUNTIME_REPO_ROOT
#define MJQ_RUNTIME_REPO_ROOT "."
#endif

namespace
{
class HeadlessLifecycleApp final : public MJQ::Runtime::Application
{
public:
    bool initCalled = false;
    bool shutdownCalled = false;
    std::uint32_t updateCount = 0U;
    bool sawHeadless = false;
    bool sawInvalidSwapChain = false;
    bool sawValidOffscreenColor = false;
    bool sawDebugStats = false;
    std::uint32_t exitAtFrame = 0U;
    int exitCode = 0;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override
    {
        initCalled = true;
        sawHeadless = context.IsHeadless();
        sawInvalidSwapChain = !context.GetSwapChain().IsValid();
        sawValidOffscreenColor = context.GetOffscreenColorTexture().IsValid();

        MJQ::Scene::SceneEnvironment env{};
        env.skyboxMode = MJQ::Scene::SkyboxMode::SolidColor;
        env.solidBackgroundColor = MJQ::Core::Math::Vec4{0.1F, 0.2F, 0.3F, 1.0F};
        const auto envRes = context.GetScene().SetEnvironment(env);
        if (envRes.HasError())
        {
            return envRes.GetError();
        }
        const auto camEntity = context.GetScene().CreateEntity("Camera");
        if (camEntity.HasError())
        {
            return camEntity.GetError();
        }
        const auto addRes = context.GetScene().AddCamera(camEntity.Value(), MJQ::Scene::CameraComponent{});
        if (addRes.HasError())
        {
            return addRes.GetError();
        }
        return context.GetScene().SetMainCamera(camEntity.Value());
    }

    void OnUpdate(MJQ::Runtime::EngineContext& context, float /*deltaSeconds*/) noexcept override
    {
        ++updateCount;
        if (updateCount > 1U)
        {
            const MJQ::Debug::DebugStatsSnapshot snap = context.GetDebugContext().GetStatsSnapshot();
            sawDebugStats = snap.metricCount > 0U;
        }
        if (exitAtFrame > 0U && updateCount >= exitAtFrame)
        {
            context.RequestExit(exitCode);
        }
    }

    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override
    {
        shutdownCalled = true;
    }
};

class FailingInitApp final : public MJQ::Runtime::Application
{
public:
    bool initCalled = false;
    bool updateCalled = false;
    bool shutdownCalled = false;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& /*context*/) noexcept override
    {
        initCalled = true;
        return MJQ::Core::MakeError(MJQ::Core::ErrorCode::InternalFailure, "Intentional init failure");
    }

    void OnUpdate(MJQ::Runtime::EngineContext& /*context*/, float /*deltaSeconds*/) noexcept override
    {
        updateCalled = true;
    }

    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override
    {
        shutdownCalled = true;
    }
};

class ReentrantApp final : public MJQ::Runtime::Application
{
public:
    bool nestedWasAlreadyRunning = false;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override
    {
        MJQ::Runtime::EngineConfig nestedConfig{};
        nestedConfig.headless = true;
        nestedConfig.maxFrames = 1U;
        nestedConfig.resource.assetRoot = MJQ_RUNTIME_REPO_ROOT;

        HeadlessLifecycleApp nestedApp;
        const auto nestedResult = MJQ::Runtime::Run(nestedConfig, nestedApp);
        nestedWasAlreadyRunning =
            nestedResult.HasError() &&
            nestedResult.GetError().code == MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::AlreadyRunning);

        context.RequestExit(0);
        return MJQ::Core::Result<void>::Ok();
    }

    void OnUpdate(MJQ::Runtime::EngineContext& /*context*/, float /*deltaSeconds*/) noexcept override {}
    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override {}
};

class CubemapSkyboxApp final : public MJQ::Runtime::Application
{
public:
    bool loadedAllFaces = false;
    bool renderedFrames = false;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override
    {
        const std::array<const char*, 6U> facePaths = {
            "Color16.png", "Color16.png", "Color16.png", "Color16.png", "Color16.png", "Color16.png",
        };

        MJQ::Scene::SceneEnvironment env{};
        env.skyboxMode = MJQ::Scene::SkyboxMode::Cubemap;
        env.skyboxExposure = 1.0F;
        for (std::size_t i = 0U; i < facePaths.size(); ++i)
        {
            const auto imageRes = context.GetResourceManager().LoadImage(facePaths[i], {.srgb = true});
            if (imageRes.HasError())
            {
                return imageRes.GetError();
            }
            m_faces[i] = imageRes.Value();
            env.skyboxFaces[i] = m_faces[i];
        }
        loadedAllFaces = true;

        const auto envRes = context.GetScene().SetEnvironment(env);
        if (envRes.HasError())
        {
            return envRes.GetError();
        }
        const auto camEntity = context.GetScene().CreateEntity("Camera");
        if (camEntity.HasError())
        {
            return camEntity.GetError();
        }
        const auto addRes = context.GetScene().AddCamera(camEntity.Value(), MJQ::Scene::CameraComponent{});
        if (addRes.HasError())
        {
            return addRes.GetError();
        }
        return context.GetScene().SetMainCamera(camEntity.Value());
    }

    void OnUpdate(MJQ::Runtime::EngineContext& context, float /*deltaSeconds*/) noexcept override
    {
        if (context.GetFrameIndex() >= 1U)
        {
            renderedFrames = true;
        }
    }

    void OnShutdown(MJQ::Runtime::EngineContext& context) noexcept override
    {
        for (const auto& face : m_faces)
        {
            if (face.IsValid())
            {
                static_cast<void>(context.GetResourceManager().UnloadImage(face));
            }
        }
    }

private:
    std::array<MJQ::Resource::ImageHandle, 6U> m_faces{};
};

class MinimizedWindowApp final : public MJQ::Runtime::Application
{
public:
    std::uint32_t frameCount = 0U;
    bool sawSwapChain = false;
    bool sawMinimizedFrame = false;
    bool triggeredUnloadWhileMinimized = false;
    bool verifiedMinimizedFlush = false;

    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& context) noexcept override
    {
        sawSwapChain = context.GetSwapChain().IsValid();
        return MJQ::Core::Result<void>::Ok();
    }

    void OnUpdate(MJQ::Runtime::EngineContext& context, float /*deltaSeconds*/) noexcept override
    {
        ++frameCount;
#ifdef _WIN32
        if (frameCount == 1U)
        {
            const MJQ::Core::NativeWindowHandle native = context.GetWindow().GetNativeHandle();
            if (native.IsValid())
            {
                ShowWindow(static_cast<HWND>(native.window), SW_SHOWMINNOACTIVE);
            }
        }
#endif
        if (triggeredUnloadWhileMinimized)
        {
            const MJQ::Resource::ResourceStats stats = context.GetResourceManager().GetStats();
            verifiedMinimizedFlush =
                context.GetResourceManager().GetPendingEventCount() == 0U && stats.retiredSlotCount == 0U;
            context.RequestExit(0);
            return;
        }
        if (context.GetStats().isMinimized)
        {
            sawMinimizedFrame = true;
            const auto blobResult = context.GetResourceManager().LoadBlob("Shaders/Skybox.vert");
            if (blobResult.HasValue())
            {
                const auto unloadResult = context.GetResourceManager().UnloadBlob(blobResult.Value());
                if (unloadResult.HasValue())
                {
                    triggeredUnloadWhileMinimized = true;
                }
            }
        }
    }

    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override {}
};

[[nodiscard]] bool IsDeviceUnavailable(const MJQ::Core::Error& error) noexcept
{
    return error.code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::ContextCreationFailed) ||
           error.code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::UnsupportedVersion) ||
           error.code == MJQ::Platform::ToErrorCode(MJQ::Platform::PlatformError::BackendUnavailable) ||
           error.code == MJQ::Platform::ToErrorCode(MJQ::Platform::PlatformError::WindowCreationFailed);
}

[[nodiscard]] MJQ::Runtime::EngineConfig MakeHeadlessConfig(std::uint32_t maxFrames) noexcept
{
    MJQ::Runtime::EngineConfig config{};
    config.window.width = 64U;
    config.window.height = 64U;
    config.headless = true;
    config.enableConsoleLog = false;
    config.maxFrames = maxFrames;
    config.resource.assetRoot = MJQ_RUNTIME_REPO_ROOT;
    return config;
}
} // namespace

TEST_CASE("Runtime.HeadlessLifecycleAndStats", "[Runtime][GPU]")
{
    HeadlessLifecycleApp app;
    const MJQ::Runtime::EngineConfig config = MakeHeadlessConfig(3U);
    const auto result = MJQ::Runtime::Run(config, app);
    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 headless device unavailable");
    }

    REQUIRE(result.HasValue());
    CHECK(result.Value() == 0);
    CHECK(app.initCalled);
    CHECK(app.shutdownCalled);
    CHECK(app.updateCount == 3U);
    CHECK(app.sawHeadless);
    CHECK(app.sawInvalidSwapChain);
    CHECK(app.sawValidOffscreenColor);
    CHECK(app.sawDebugStats);
}

TEST_CASE("Runtime.RequestExitCompletesCurrentFrame", "[Runtime][GPU]")
{
    HeadlessLifecycleApp app;
    app.exitAtFrame = 2U;
    app.exitCode = 42;

    const MJQ::Runtime::EngineConfig config = MakeHeadlessConfig(10U);
    const auto result = MJQ::Runtime::Run(config, app);
    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 headless device unavailable");
    }

    REQUIRE(result.HasValue());
    CHECK(result.Value() == 42);
    CHECK(app.updateCount == 2U);
    CHECK(app.shutdownCalled);
}

TEST_CASE("Runtime.InitFailureSkipsUpdateAndShutdown", "[Runtime][GPU]")
{
    FailingInitApp app;
    const MJQ::Runtime::EngineConfig config = MakeHeadlessConfig(3U);
    const auto result = MJQ::Runtime::Run(config, app);
    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 headless device unavailable");
    }

    REQUIRE(result.HasError());
    CHECK(result.GetError().code == MJQ::Core::ErrorCode::InternalFailure);
    CHECK(app.initCalled);
    CHECK(!app.updateCalled);
    CHECK(!app.shutdownCalled);
}

TEST_CASE("Runtime.ReentrantRunRejected", "[Runtime][GPU]")
{
    ReentrantApp app;
    const MJQ::Runtime::EngineConfig config = MakeHeadlessConfig(2U);
    const auto result = MJQ::Runtime::Run(config, app);
    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 headless device unavailable");
    }

    REQUIRE(result.HasValue());
    CHECK(app.nestedWasAlreadyRunning);
}

TEST_CASE("Runtime.HeadlessCubemapSkybox", "[Runtime][GPU]")
{
    const std::filesystem::path repoRoot{MJQ_RUNTIME_REPO_ROOT};
    const std::filesystem::path fixturePath = repoRoot / "Tests" / "Resource" / "Fixtures" / "Color16.png";
    const std::filesystem::path tempRoot = std::filesystem::temp_directory_path() / "mjq-runtime-cubemap-test";

    std::error_code fsError;
    std::filesystem::remove_all(tempRoot, fsError);
    std::filesystem::create_directories(tempRoot / "Shaders", fsError);
    std::filesystem::copy_file(fixturePath, tempRoot / "Color16.png", std::filesystem::copy_options::overwrite_existing,
                               fsError);
    for (const auto& entry : std::filesystem::directory_iterator(repoRoot / "Shaders", fsError))
    {
        if (entry.is_regular_file())
        {
            std::filesystem::copy_file(entry.path(), tempRoot / "Shaders" / entry.path().filename(),
                                       std::filesystem::copy_options::overwrite_existing, fsError);
        }
    }

    const std::string tempRootUtf8 = tempRoot.string();
    MJQ::Runtime::EngineConfig config = MakeHeadlessConfig(2U);
    config.resource.assetRoot = tempRootUtf8.c_str();

    CubemapSkyboxApp app;
    const auto result = MJQ::Runtime::Run(config, app);
    std::filesystem::remove_all(tempRoot, fsError);

    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 headless device unavailable");
    }

    REQUIRE(result.HasValue());
    CHECK(app.loadedAllFaces);
    CHECK(app.renderedFrames);
}

TEST_CASE("Runtime.WindowedSwapChainLifecycle", "[Runtime][GPU]")
{
    MJQ::Runtime::EngineConfig config{};
    config.window.title = "MJQRuntimeTest";
    config.window.width = 160U;
    config.window.height = 120U;
    config.window.visible = false;
    config.headless = false;
    config.enableConsoleLog = false;
    config.maxFrames = 20U;
    config.resource.assetRoot = MJQ_RUNTIME_REPO_ROOT;

    MinimizedWindowApp app;
    const auto result = MJQ::Runtime::Run(config, app);
    if (result.HasError() && IsDeviceUnavailable(result.GetError()))
    {
        SKIP("OpenGL 4.3 windowed device unavailable");
    }

    REQUIRE(result.HasValue());
    CHECK(app.sawSwapChain);
#ifdef _WIN32
    CHECK(app.sawMinimizedFrame);
    CHECK(app.triggeredUnloadWhileMinimized);
    CHECK(app.verifiedMinimizedFlush);
#endif
    CHECK(app.frameCount >= 2U);
}
