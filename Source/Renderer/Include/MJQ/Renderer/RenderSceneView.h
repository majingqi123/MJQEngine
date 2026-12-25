#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Debug/DebugDrawTypes.h>
#include <MJQ/EngineExport.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/RHI/RhiTypes.h>
#include <MJQ/Renderer/RendererHandles.h>
#include <MJQ/Renderer/RendererTypes.h>
#include <MJQ/Resource/ResourceHandles.h>

#include <cstddef>
#include <cstdint>

namespace MJQ::Renderer
{
/**
 * @brief Camera projection kind stored in RenderCameraView.
 */
enum class RenderCameraProjection : std::uint8_t
{
    Perspective = 0,
    Orthographic = 1
};

/**
 * @brief Punctual light kind stored in RenderPunctualLight.
 */
enum class RenderLightType : std::uint32_t
{
    Point = 0U,
    Spot = 1U
};

/**
 * @brief Skybox mode stored in RenderEnvironmentView.
 *
 * None avoids drawing a skybox. SolidColor clears to solidBackgroundColor. Cubemap samples skyboxFaces.
 */
enum class RenderSkyboxMode : std::uint8_t
{
    None = 0,
    SolidColor = 1,
    Cubemap = 2
};

/**
 * @brief Builds a view matrix from a camera world matrix.
 * @param cameraWorldMatrix Camera world transform. All elements must be finite.
 * @return Inverse view matrix, or InvalidArgument when the matrix is non-finite, non-invertible, or
 *         the linear 3x3 determinant magnitude is not greater than kEpsilon.
 * @note Thread safety: Thread-safe; pure value conversion.
 * @note Errors: Returns InvalidArgument; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Result<Core::Math::Mat4>
MakeViewMatrixFromWorld(const Core::Math::Mat4& cameraWorldMatrix) noexcept;

/**
 * @brief Render target description for a swap chain or an offscreen color/depth pair.
 *
 * swapChain and colorTexture are mutually exclusive. width/height/format must match the created
 * offscreen textures. Swap-chain {0, 0} is treated as a minimized safe no-op after event consumption.
 */
struct RenderTargetDesc
{
    RHI::SwapChainHandle swapChain{};
    RHI::TextureHandle colorTexture{};
    RHI::TextureHandle depthStencilTexture{};
    std::uint32_t width = 0U;
    std::uint32_t height = 0U;
    RHI::Format colorFormat = RHI::Format::RGBA8Unorm;
    RHI::Format depthStencilFormat = RHI::Format::Depth24PlusStencil8;
};

/**
 * @brief Per-frame camera view, projection, and clear parameters.
 */
struct RenderCameraView
{
    Core::Math::Mat4 viewMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 position{0.0F, 0.0F, 0.0F};
    RenderCameraProjection projection = RenderCameraProjection::Perspective;
    float verticalFovRadians = Core::Math::Radians(60.0F);
    float orthoHalfHeight = 5.0F;
    float aspectRatio = 0.0F;
    float nearPlane = 0.1F;
    float farPlane = 1000.0F;
    Core::Math::Vec4 clearColor{0.1F, 0.1F, 0.1F, 1.0F};
};

/**
 * @brief One drawable item referencing either a Resource model or a procedural mesh.
 *
 * model and mesh are mutually exclusive. nodeIndex applies only when model is valid.
 */
// NOLINTNEXTLINE(clang-analyzer-optin.performance.Padding) -- Field order is the approved PROP-0012 public ABI.
struct RenderDrawItem
{
    Resource::ModelHandle model{};
    MeshHandle mesh{};
    std::uint32_t nodeIndex = kAllModelNodes;
    MaterialHandle materialOverride{};
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec4 tintColor{1.0F, 1.0F, 1.0F, 1.0F};
    bool worldNegativeScale = false;
};

/**
 * @brief Directional light. direction is the incoming light travel direction.
 */
struct RenderDirectionalLight
{
    Core::Math::Vec3 direction{0.0F, -1.0F, 0.0F};
    float intensity = 1.0F;
    Core::Math::Vec3 color{1.0F, 1.0F, 1.0F};
    float reserved = 0.0F;
};

/**
 * @brief Point or spot light in world space.
 */
struct RenderPunctualLight
{
    RenderLightType type = RenderLightType::Point;
    Core::Math::Vec3 position{0.0F, 0.0F, 0.0F};
    Core::Math::Vec3 direction{0.0F, 0.0F, 1.0F};
    float range = 10.0F;
    Core::Math::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float innerConeAngleRadians = Core::Math::Radians(15.0F);
    float outerConeAngleRadians = Core::Math::Radians(30.0F);
};

/**
 * @brief Scene environment, skybox, ambient, and exposure parameters.
 */
struct RenderEnvironmentView
{
    RenderSkyboxMode skyboxMode = RenderSkyboxMode::SolidColor;
    Core::Math::Vec4 solidBackgroundColor{0.1F, 0.1F, 0.1F, 1.0F};
    Resource::ImageHandle skyboxFaces[6]{};
    Core::Math::Vec3 ambientColor{1.0F, 1.0F, 1.0F};
    float ambientIntensity = 0.1F;
    float skyboxExposure = 1.0F;
    float exposure = 1.0F;
    ToneMapMode toneMapMode = ToneMapMode::AcesApprox;
};

/**
 * @brief Pipeline-agnostic read-only frame snapshot consumed by RenderSystem::RenderFrame.
 *
 * All raw pointers are borrowed only for the synchronous RenderFrame call. Future multi-threaded
 * runtimes keep a double-buffered snapshot on the Runtime side.
 */
struct RenderSceneView
{
    RenderTargetDesc target{};
    RenderCameraView camera{};
    const RenderDrawItem* drawItems = nullptr;
    std::size_t drawItemCount = 0U;
    const RenderDirectionalLight* directionalLights = nullptr;
    std::size_t directionalLightCount = 0U;
    const RenderPunctualLight* punctualLights = nullptr;
    std::size_t punctualLightCount = 0U;
    RenderEnvironmentView environment{};
    Debug::DebugDrawSnapshot debugDraw{};
};
} // namespace MJQ::Renderer
