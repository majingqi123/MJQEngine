#pragma once

#include <MJQ/Core/Handle.h>
#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Memory.h>

#include <cstdint>

namespace MJQ::Debug
{
class DebugContext;
}

namespace MJQ::Scene
{
/**
 * @brief Phantom tag for scene entity handles.
 */
struct EntityTag
{
};

/**
 * @brief 64-bit generational entity handle (low 32-bit index + high 32-bit generation).
 *
 * Raw value 0 is reserved for Invalid(). Generation 0 is never packed into a live handle.
 */
using Entity = Core::Handle<EntityTag, std::uint64_t>;

/**
 * @brief Maximum stored entity name length in bytes, excluding the trailing null terminator.
 */
inline constexpr std::uint32_t kMaxEntityNameLength = 63U;

/**
 * @brief Sentinel nodeIndex selecting whole-model attachment instead of a single ModelView node.
 */
inline constexpr std::uint32_t kAllModelNodes = 0xFFFFFFFFU;

/**
 * @brief Creation parameters and capacity limits for a SceneWorld.
 *
 * Non-owning allocator, logger, and debugContext pointers, when non-null, must outlive the SceneWorld.
 * Default capacities are tunable implementation defaults and are not hard ABI constraints.
 * Component capacities may be 0 to disable that component pool; each must be <= maxEntityCount.
 */
struct SceneConfig
{
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    Debug::DebugContext* debugContext = nullptr;
    std::uint32_t maxEntityCount = 16384U;
    std::uint32_t maxHierarchyDepth = 64U;
    std::uint32_t maxCameraCount = 64U;
    std::uint32_t maxModelCount = 16384U;
    std::uint32_t maxLightCount = 256U;
};

/**
 * @brief Read-only SceneWorld occupancy and transform statistics snapshot.
 */
struct SceneStats
{
    std::uint32_t aliveEntityCount = 0U;
    std::uint32_t retiredSlotCount = 0U;
    std::uint32_t activeEntityCount = 0U;
    std::uint32_t cameraCount = 0U;
    std::uint32_t modelCount = 0U;
    std::uint32_t lightCount = 0U;
    std::uint32_t dirtyTransformCount = 0U;
    std::uint32_t lastUpdatedTransformCount = 0U;
    std::uint64_t totalMemoryBytes = 0U;
};

/**
 * @brief Options controlling SceneWorld::SubmitDebugDraw.
 *
 * fallbackAspectRatio is used when CameraComponent::aspectRatio <= 0.
 */
struct SceneDebugDrawOptions
{
    bool drawAxes = true;
    bool drawCameraFrustums = true;
    bool drawLightMarkers = true;
    bool drawModelBounds = true;
    float axesLength = 0.5F;
    float fallbackAspectRatio = 16.0F / 9.0F;
    Core::Math::ClipDepthMode frustumDepthMode = Core::Math::ClipDepthMode::ZeroToOne;
    bool depthTest = true;
};
} // namespace MJQ::Scene
