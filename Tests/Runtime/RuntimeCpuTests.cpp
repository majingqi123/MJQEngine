#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Memory.h>
#include <MJQ/Debug/DebugContext.h>
#include <MJQ/Runtime/Runtime.h>
#include <MJQ/Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>

#include "RuntimeInternal.h"

namespace
{
class DummyConfigApp final : public MJQ::Runtime::Application
{
public:
    [[nodiscard]] MJQ::Core::Result<void> OnInitialize(MJQ::Runtime::EngineContext& /*context*/) noexcept override
    {
        return MJQ::Core::Result<void>::Ok();
    }
    void OnUpdate(MJQ::Runtime::EngineContext& /*context*/, float /*deltaSeconds*/) noexcept override {}
    void OnShutdown(MJQ::Runtime::EngineContext& /*context*/) noexcept override {}
};

class CountingAllocator final : public MJQ::Core::Allocator
{
public:
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment) noexcept override
    {
        ++m_allocateCalls;
        return m_inner.Allocate(size, alignment);
    }

    void Deallocate(void* ptr, std::size_t size, std::size_t alignment) noexcept override
    {
        m_inner.Deallocate(ptr, size, alignment);
    }

    [[nodiscard]] std::uint32_t AllocateCalls() const noexcept
    {
        return m_allocateCalls;
    }

private:
    MJQ::Core::SystemAllocator m_inner;
    std::uint32_t m_allocateCalls = 0U;
};

class CountingWarningSink final : public MJQ::Core::LogSink
{
public:
    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        if (record.level == MJQ::Core::LogLevel::Warning)
        {
            ++m_warningCount;
        }
    }

    void Flush() noexcept override {}

    [[nodiscard]] std::uint32_t WarningCount() const noexcept
    {
        return m_warningCount;
    }

private:
    std::uint32_t m_warningCount = 0U;
};
} // namespace

TEST_CASE("Runtime.ErrorCodesAndStrings", "[Runtime][CPU]")
{
    CHECK(MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig) == MJQ::Core::ErrorCode::RuntimeBase);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::InvalidConfig) != nullptr);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::NotInitialized) != nullptr);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::AlreadyRunning) != nullptr);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::OffscreenTargetFailed) != nullptr);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::OutOfMemory) != nullptr);
    CHECK(MJQ::Runtime::RuntimeErrorToString(MJQ::Runtime::RuntimeError::InternalFailure) != nullptr);

    const MJQ::Core::Error err = MJQ::Runtime::MakeRuntimeError(MJQ::Runtime::RuntimeError::AlreadyRunning);
    CHECK(err.IsError());
    CHECK(err.code == MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::AlreadyRunning));
}

TEST_CASE("Runtime.ValidateEngineConfig", "[Runtime][CPU]")
{
    DummyConfigApp dummyApp;
    MJQ::Runtime::EngineConfig config{};

    // maxDeltaSeconds
    config.maxDeltaSeconds = 0.0;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.maxDeltaSeconds = std::numeric_limits<double>::quiet_NaN();
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.maxDeltaSeconds = 0.25;

    // exposure
    config.exposure = -1.0F;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.exposure = std::numeric_limits<float>::infinity();
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.exposure = 1.0F;

    // toneMapMode whitelist
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Intentionally tests invalid enum rejection.
    config.toneMapMode = static_cast<MJQ::Renderer::ToneMapMode>(99U);
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.toneMapMode = MJQ::Renderer::ToneMapMode::Reinhard;

    // window dimensions
    config.window.width = 0U;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.window.width = 640U;
    config.window.height = 0U;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.window.height = 480U;

    // non-headless + Null backend
    config.headless = false;
    config.platformBackend = MJQ::Platform::PlatformBackend::Null;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.platformBackend = MJQ::Platform::PlatformBackend::Auto;

    // explicit empty assetRoot
    config.resource.assetRoot = "";
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.resource.assetRoot = ".";

    // shaderPathPrefix
    config.renderer.shaderPathPrefix = nullptr;
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
    config.renderer.shaderPathPrefix = "";
    CHECK(MJQ::Runtime::Run(config, dummyApp).GetError().code ==
          MJQ::Runtime::ToErrorCode(MJQ::Runtime::RuntimeError::InvalidConfig));
}

TEST_CASE("Runtime.SceneFrameExtractorFallbackAndWarningOnce", "[Runtime][CPU]")
{
    MJQ::Core::SystemAllocator allocator;
    MJQ::Core::Logger logger;
    CountingWarningSink sink;
    logger.AddSink(&sink);

    auto debugResult = MJQ::Debug::DebugContext::Create({.allocator = &allocator, .logger = &logger});
    REQUIRE(debugResult.HasValue());
    MJQ::Debug::DebugContext debug = std::move(debugResult.Value());

    auto sceneResult = MJQ::Scene::SceneWorld::Create({.allocator = &allocator, .logger = &logger});
    REQUIRE(sceneResult.HasValue());
    MJQ::Scene::SceneWorld scene = std::move(sceneResult.Value());

    MJQ::Runtime::SceneFrameExtractor extractor;
    REQUIRE(extractor.Initialize(&allocator, 8U).HasValue());

    MJQ::Renderer::RenderTargetDesc target{};
    target.width = 160U;
    target.height = 90U;

    MJQ::Renderer::RenderSceneView view{};
    MJQ::Runtime::RuntimeStats stats{};

    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.5F, MJQ::Renderer::ToneMapMode::Reinhard, &logger, view, stats);
    debug.EndFrame();

    CHECK(stats.usedFallbackCamera);
    CHECK(view.drawItemCount == 0U);
    CHECK(view.directionalLightCount == 0U);
    CHECK(view.punctualLightCount == 0U);
    CHECK(view.target.width == 160U);
    CHECK(view.target.height == 90U);
    CHECK(view.environment.skyboxMode == MJQ::Renderer::RenderSkyboxMode::None);
    CHECK(view.environment.exposure == Catch::Approx(1.5F));
    CHECK(view.environment.toneMapMode == MJQ::Renderer::ToneMapMode::Reinhard);
    CHECK(sink.WarningCount() == 1U);

    // Second frame without camera must not repeat the warning
    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.0F, MJQ::Renderer::ToneMapMode::AcesApprox, &logger, view, stats);
    debug.EndFrame();
    CHECK(stats.usedFallbackCamera);
    CHECK(sink.WarningCount() == 1U);

    // Adding a valid camera clears the fallback warning latch
    const auto camEntity = scene.CreateEntity("Cam").Value();
    REQUIRE(scene.AddCamera(camEntity, MJQ::Scene::CameraComponent{}).HasValue());
    scene.UpdateTransforms();

    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.0F, MJQ::Renderer::ToneMapMode::AcesApprox, &logger, view, stats);
    debug.EndFrame();
    CHECK_FALSE(stats.usedFallbackCamera);

    // Removing the camera triggers the single warning again
    REQUIRE(scene.RemoveCamera(camEntity).HasValue());
    scene.UpdateTransforms();

    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.0F, MJQ::Renderer::ToneMapMode::AcesApprox, &logger, view, stats);
    debug.EndFrame();
    CHECK(stats.usedFallbackCamera);
    CHECK(sink.WarningCount() == 2U);

    extractor.Release();
    logger.RemoveSink(&sink);
}

TEST_CASE("Runtime.SceneFrameExtractorFullMappingAndClipping", "[Runtime][CPU]")
{
    MJQ::Core::SystemAllocator allocator;
    MJQ::Core::Logger logger;

    auto debugResult = MJQ::Debug::DebugContext::Create({.allocator = &allocator, .logger = &logger});
    REQUIRE(debugResult.HasValue());
    MJQ::Debug::DebugContext debug = std::move(debugResult.Value());

    auto sceneResult = MJQ::Scene::SceneWorld::Create({.allocator = &allocator, .logger = &logger});
    REQUIRE(sceneResult.HasValue());
    MJQ::Scene::SceneWorld scene = std::move(sceneResult.Value());

    // Camera positioned at (1, 2, -5)
    const auto camEntity = scene.CreateEntity("MainCam").Value();
    REQUIRE(scene.SetLocalPosition(camEntity, MJQ::Core::Math::Vec3{1.0F, 2.0F, -5.0F}).HasValue());
    MJQ::Scene::CameraComponent cam{};
    cam.projection = MJQ::Scene::CameraProjection::Perspective;
    cam.aspectRatio = 0.0F;
    cam.nearPlane = 0.25F;
    cam.farPlane = 500.0F;
    cam.clearColor = MJQ::Core::Math::Vec4{0.2F, 0.3F, 0.4F, 1.0F};
    REQUIRE(scene.AddCamera(camEntity, cam).HasValue());
    REQUIRE(scene.SetMainCamera(camEntity).HasValue());

    // Models: 2 visible with negative scale + 1 hidden + 1 overflow (capacity = 2)
    for (std::uint32_t i = 0U; i < 3U; ++i)
    {
        const auto entity = scene.CreateEntity("Model").Value();
        MJQ::Scene::ModelComponent model{};
        model.model = MJQ::Resource::ModelHandle::Pack(i + 1U, 1U);
        model.nodeIndex = (i == 1U) ? 3U : MJQ::Scene::kAllModelNodes;
        model.visible = true;
        model.tintColor = MJQ::Core::Math::Vec4{0.5F, 0.6F, 0.7F, 1.0F};
        REQUIRE(scene.AddModel(entity, model).HasValue());
        if (i == 0U)
        {
            REQUIRE(scene.SetLocalScale(entity, MJQ::Core::Math::Vec3{-1.0F, 1.0F, 1.0F}).HasValue());
        }
    }
    const auto hiddenModel = scene.CreateEntity("HiddenModel").Value();
    MJQ::Scene::ModelComponent hiddenComp{};
    hiddenComp.model = MJQ::Resource::ModelHandle::Pack(99U, 1U);
    hiddenComp.visible = false;
    REQUIRE(scene.AddModel(hiddenModel, hiddenComp).HasValue());

    // Directional lights: 5 valid + 1 zero-scale degenerate -> max 4 extracted, 2 clipped
    for (std::uint32_t i = 0U; i < 5U; ++i)
    {
        const auto lightEntity = scene.CreateEntity("DirLight").Value();
        MJQ::Scene::LightComponent light{};
        light.type = MJQ::Scene::LightType::Directional;
        light.intensity = 2.0F;
        REQUIRE(scene.AddLight(lightEntity, light).HasValue());
    }
    const auto degenerateDir = scene.CreateEntity("DegenerateDir").Value();
    REQUIRE(scene.SetLocalScale(degenerateDir, MJQ::Core::Math::Vec3{1.0F, 1.0F, 0.0F}).HasValue());
    MJQ::Scene::LightComponent degLight{};
    degLight.type = MJQ::Scene::LightType::Directional;
    REQUIRE(scene.AddLight(degenerateDir, degLight).HasValue());

    // Point light (should receive default finite direction {0, 0, 1})
    const auto pointEntity = scene.CreateEntity("PointLight").Value();
    REQUIRE(scene.SetLocalPosition(pointEntity, MJQ::Core::Math::Vec3{3.0F, 4.0F, 5.0F}).HasValue());
    MJQ::Scene::LightComponent pointLight{};
    pointLight.type = MJQ::Scene::LightType::Point;
    pointLight.range = 25.0F;
    REQUIRE(scene.AddLight(pointEntity, pointLight).HasValue());

    // Spot light with zero-scale Z axis -> skipped and counted in clippedLightCount
    const auto degenerateSpot = scene.CreateEntity("DegenerateSpot").Value();
    REQUIRE(scene.SetLocalScale(degenerateSpot, MJQ::Core::Math::Vec3{1.0F, 1.0F, 0.0F}).HasValue());
    MJQ::Scene::LightComponent spotLight{};
    spotLight.type = MJQ::Scene::LightType::Spot;
    REQUIRE(scene.AddLight(degenerateSpot, spotLight).HasValue());

    // Environment
    MJQ::Scene::SceneEnvironment env{};
    env.skyboxMode = MJQ::Scene::SkyboxMode::SolidColor;
    env.solidBackgroundColor = MJQ::Core::Math::Vec4{0.05F, 0.1F, 0.2F, 1.0F};
    env.skyboxExposure = 1.25F;
    REQUIRE(scene.SetEnvironment(env).HasValue());

    scene.UpdateTransforms();

    MJQ::Runtime::SceneFrameExtractor extractor;
    CountingAllocator extractAllocator;
    REQUIRE(extractor.Initialize(&extractAllocator, 2U).HasValue());
    const std::uint32_t allocsAfterInit = extractAllocator.AllocateCalls();

    MJQ::Renderer::RenderTargetDesc target{};
    target.width = 800U;
    target.height = 400U;

    MJQ::Renderer::RenderSceneView view{};
    MJQ::Runtime::RuntimeStats stats{};

    for (std::uint32_t iter = 0U; iter < 3U; ++iter)
    {
        debug.BeginFrame(0.016);
        extractor.Extract(scene, debug, target, 2.0F, MJQ::Renderer::ToneMapMode::Disabled, &logger, view, stats);
        debug.EndFrame();
    }
    CHECK(extractAllocator.AllocateCalls() == allocsAfterInit);

    CHECK(!stats.usedFallbackCamera);
    CHECK(view.camera.position.x == Catch::Approx(1.0F));
    CHECK(view.camera.position.y == Catch::Approx(2.0F));
    CHECK(view.camera.position.z == Catch::Approx(-5.0F));
    CHECK(view.camera.aspectRatio == Catch::Approx(2.0F));
    CHECK(view.camera.nearPlane == Catch::Approx(0.25F));
    CHECK(view.camera.farPlane == Catch::Approx(500.0F));

    CHECK(stats.extractedDrawItemCount == 2U);
    CHECK(stats.clippedDrawItemCount == 1U);
    REQUIRE(view.drawItemCount == 2U);
    CHECK(view.drawItems[0].worldNegativeScale);
    CHECK(view.drawItems[1].nodeIndex == 3U);

    CHECK(stats.extractedDirectionalLightCount == 4U);
    CHECK(stats.extractedPunctualLightCount == 1U);
    CHECK(stats.clippedLightCount == 3U); // 1 overflow dir + 1 degenerate dir + 1 degenerate spot
    CHECK(view.directionalLights[0].direction.z == Catch::Approx(1.0F));
    CHECK(view.punctualLights[0].type == MJQ::Renderer::RenderLightType::Point);
    CHECK(view.punctualLights[0].direction.x == Catch::Approx(0.0F));
    CHECK(view.punctualLights[0].direction.y == Catch::Approx(0.0F));
    CHECK(view.punctualLights[0].direction.z == Catch::Approx(1.0F));
    CHECK(view.punctualLights[0].position.x == Catch::Approx(3.0F));

    CHECK(view.environment.skyboxMode == MJQ::Renderer::RenderSkyboxMode::SolidColor);
    CHECK(view.environment.skyboxExposure == Catch::Approx(1.25F));
    CHECK(view.environment.exposure == Catch::Approx(2.0F));
    CHECK(view.environment.toneMapMode == MJQ::Renderer::ToneMapMode::Disabled);

    // Orthographic camera projection forwarding
    cam.projection = MJQ::Scene::CameraProjection::Orthographic;
    cam.orthoHalfHeight = 7.5F;
    REQUIRE(scene.SetCamera(camEntity, cam).HasValue());
    scene.UpdateTransforms();
    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.0F, MJQ::Renderer::ToneMapMode::AcesApprox, &logger, view, stats);
    debug.EndFrame();
    CHECK(view.camera.projection == MJQ::Renderer::RenderCameraProjection::Orthographic);
    CHECK(view.camera.orthoHalfHeight == Catch::Approx(7.5F));

    // Singular camera world matrix triggers fallback camera
    REQUIRE(scene.SetLocalScale(camEntity, MJQ::Core::Math::Vec3{0.0F, 0.0F, 0.0F}).HasValue());
    scene.UpdateTransforms();
    debug.BeginFrame(0.016);
    extractor.Extract(scene, debug, target, 1.0F, MJQ::Renderer::ToneMapMode::AcesApprox, &logger, view, stats);
    debug.EndFrame();
    CHECK(stats.usedFallbackCamera);
    CHECK(view.drawItemCount == 0U);
    CHECK(view.environment.skyboxMode == MJQ::Renderer::RenderSkyboxMode::None);

    extractor.Release();
}
