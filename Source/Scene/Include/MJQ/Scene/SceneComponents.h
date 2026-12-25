#pragma once

#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Resource/ResourceHandles.h>
#include <MJQ/Scene/SceneTypes.h>

#include <cstdint>

namespace MJQ::Scene
{
/**
 * @brief Local translation, rotation, and scale of an entity.
 */
struct TransformData
{
    Core::Math::Vec3 position{0.0F, 0.0F, 0.0F};
    Core::Math::Quat rotation{0.0F, 0.0F, 0.0F, 1.0F};
    Core::Math::Vec3 scale{1.0F, 1.0F, 1.0F};
};

/**
 * @brief Cached world transform derived from the entity hierarchy.
 */
struct WorldTransformData
{
    Core::Math::Mat4 worldMatrix = Core::Math::Mat4::Identity();
    Core::Math::Vec3 worldPosition{};
    bool hasNegativeScale = false;
};

/**
 * @brief Camera projection mode.
 */
enum class CameraProjection : std::uint8_t
{
    Perspective = 0,
    Orthographic = 1
};

/**
 * @brief Pure-data camera component.
 *
 * The camera looks along the entity world +Z axis. aspectRatio <= 0 means the consumer should
 * use the target viewport or swap-chain aspect ratio.
 */
struct CameraComponent
{
    CameraProjection projection = CameraProjection::Perspective;
    bool enabled = true;
    float verticalFovRadians = Core::Math::Radians(60.0F);
    float orthoHalfHeight = 5.0F;
    float aspectRatio = 0.0F;
    float nearPlane = 0.1F;
    float farPlane = 1000.0F;
    std::int32_t priority = 0;
    Core::Math::Vec4 clearColor{0.1F, 0.1F, 0.1F, 1.0F};
};

/**
 * @brief Pure-data model attachment component.
 *
 * nodeIndex == kAllModelNodes attaches the whole model. A specific nodeIndex attaches one
 * ModelView node. The two attachment modes are mutually exclusive. SceneWorld does not retain
 * ResourceManager reference counts for model.
 */
struct ModelComponent
{
    Resource::ModelHandle model{};
    std::uint32_t nodeIndex = kAllModelNodes;
    bool visible = true;
    Core::Math::Vec4 tintColor{1.0F, 1.0F, 1.0F, 1.0F};
};

/**
 * @brief Light kind stored by LightComponent.
 */
enum class LightType : std::uint8_t
{
    Directional = 0,
    Point = 1,
    Spot = 2
};

/**
 * @brief Pure-data light component.
 *
 * Directional and spot lights emit along the entity world +Z axis. innerConeAngleRadians and
 * outerConeAngleRadians are half-angles and must satisfy 0 < inner <= outer < kHalfPi for Spot.
 */
struct LightComponent
{
    LightType type = LightType::Directional;
    bool enabled = true;
    Core::Math::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    float range = 10.0F;
    float innerConeAngleRadians = Core::Math::Radians(15.0F);
    float outerConeAngleRadians = Core::Math::Radians(30.0F);
};

/**
 * @brief Scene skybox presentation mode.
 */
enum class SkyboxMode : std::uint8_t
{
    None = 0,
    SolidColor = 1,
    Cubemap = 2
};

/**
 * @brief Scene-level skybox and ambient lighting configuration.
 *
 * skyboxFaces order is +X/-X/+Y/-Y/+Z/-Z. SceneWorld does not retain ResourceManager reference
 * counts for skyboxFaces.
 */
struct SceneEnvironment
{
    SkyboxMode skyboxMode = SkyboxMode::SolidColor;
    Core::Math::Vec4 solidBackgroundColor{0.1F, 0.1F, 0.1F, 1.0F};
    Resource::ImageHandle skyboxFaces[6]{};
    Core::Math::Vec3 ambientColor{1.0F, 1.0F, 1.0F};
    float ambientIntensity = 0.1F;
    float skyboxExposure = 1.0F;
};
} // namespace MJQ::Scene
