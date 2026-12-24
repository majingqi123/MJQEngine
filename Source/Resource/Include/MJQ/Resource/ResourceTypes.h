#pragma once

#include <MJQ/Core/Log.h>
#include <MJQ/Core/Memory.h>

#include <cstddef>
#include <cstdint>

namespace MJQ::Resource
{
/**
 * @brief Distinguishes the four CPU asset kinds managed by ResourceManager.
 */
enum class ResourceKind : std::uint8_t
{
    Blob = 0,
    Shader = 1,
    Image = 2,
    Model = 3
};

/**
 * @brief Lifecycle state of a resource slot.
 *
 * 1.0 synchronous loads produce Ready or return an error. Loading and Failed are reserved for a later
 * asynchronous loading stage.
 */
enum class ResourceState : std::uint8_t
{
    Empty = 0,
    Ready = 1,
    Unloaded = 2,
    Loading = 3,
    Failed = 4
};

/**
 * @brief Event kinds written to the slot-coalescing invalidation queue.
 */
enum class ResourceEventType : std::uint8_t
{
    Loaded = 0,
    Reloaded = 1,
    Unloaded = 2
};

/**
 * @brief Kind-tagged POD handle used by ResourceEvent payloads.
 *
 * Does not carry contentVersion; consumers read the version from the event or from a later Get* view.
 */
struct ResourceHandle
{
    ResourceKind kind = ResourceKind::Blob;
    /// Explicit padding so `raw` stays 8-byte aligned without implicit ABI holes.
    std::uint8_t reserved[7]{};
    std::uint64_t raw = 0U;
};

/**
 * @brief POD invalidation/update event consumed by Renderer at the start of a render frame.
 */
struct ResourceEvent
{
    ResourceEventType type = ResourceEventType::Loaded;
    /// Explicit padding so `handle` stays 8-byte aligned without implicit ABI holes.
    std::uint8_t reserved[7]{};
    ResourceHandle handle{};
    std::uint32_t contentVersion = 0U;
    /// Explicit tail padding that keeps `sizeof(ResourceEvent) == 32`.
    std::uint32_t reservedTail = 0U;
};

static_assert(sizeof(ResourceHandle) == 16U);
static_assert(offsetof(ResourceHandle, raw) == 8U);
static_assert(sizeof(ResourceEvent) == 32U);
static_assert(offsetof(ResourceEvent, handle) == 8U);
static_assert(offsetof(ResourceEvent, contentVersion) == 24U);

/**
 * @brief Read-only cache, memory, and load statistics snapshot.
 */
struct ResourceStats
{
    std::uint32_t loadedCount = 0U;
    std::uint32_t retiredSlotCount = 0U;
    std::uint64_t totalCpuBytes = 0U;
    std::uint64_t retiredCpuBytes = 0U;
    std::uint64_t cacheHitCount = 0U;
    std::uint64_t cacheMissCount = 0U;
    std::uint64_t loadFailureCount = 0U;
};

/**
 * @brief Creation parameters and safety limits for a ResourceManager.
 *
 * Non-owning allocator and logger pointers, when non-null, must outlive the ResourceManager.
 * assetRoot is copied during Create and must be a non-empty UTF-8 directory path.
 */
struct ResourceConfig
{
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    const char* assetRoot = nullptr;
    std::uint32_t maxResourceCount = 16384U;
    std::uint64_t maxFileSizeBytes = 256ULL * 1024ULL * 1024ULL;
    std::uint32_t maxImageDimension = 16384U;
    std::uint32_t maxImagePixels = 64000000U;
    std::uint64_t maxTotalCpuBytes = 512ULL * 1024ULL * 1024ULL;
    std::uint32_t maxModelVertexCount = 4000000U;
    std::uint32_t maxModelIndexCount = 12000000U;
    std::uint32_t maxModelNodeCount = 16384U;
};
} // namespace MJQ::Resource
