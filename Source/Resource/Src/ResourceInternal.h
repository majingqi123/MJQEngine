#pragma once

#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Platform/FileSystem.h>
#include <MJQ/Resource/ResourceData.h>
#include <MJQ/Resource/ResourceError.h>
#include <MJQ/Resource/ResourceHandles.h>
#include <MJQ/Resource/ResourceManager.h>
#include <MJQ/Resource/ResourceTypes.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Resource
{
inline constexpr std::uint32_t kInvalidSlotIndex = 0xFFFFFFFFU;
inline constexpr std::uint32_t kCacheEmpty = 0xFFFFFFFFU;
inline constexpr std::uint32_t kCacheTombstone = 0xFFFFFFFEU;

struct RetiredBuffer
{
    void* ptr = nullptr;
    std::size_t size = 0U;
    std::size_t alignment = alignof(std::max_align_t);
};

struct ResourceSlot
{
    ResourceKind kind = ResourceKind::Blob;
    ResourceState state = ResourceState::Empty;
    std::uint32_t generation = 1U;
    std::uint32_t refCount = 0U;
    std::uint32_t contentVersion = 0U;
    bool permanentlyRetired = false;
    bool pendingQueued = false;
    ResourceEventType pendingType = ResourceEventType::Loaded;
    std::uint32_t pendingVersion = 0U;
    std::uint64_t pendingRaw = 0U;
    char* cacheKey = nullptr;
    char* virtualPath = nullptr;
    char* absolutePath = nullptr;
    std::byte* bytes = nullptr;
    std::size_t byteCount = 0U;
    ShaderSourceFormat shaderFormat = ShaderSourceFormat::GlslSource;
    ShaderStageHint shaderStage = ShaderStageHint::Unknown;
    ImagePixelFormat imageFormat = ImagePixelFormat::RGBA8Unorm;
    std::uint32_t imageWidth = 0U;
    std::uint32_t imageHeight = 0U;
    std::uint32_t imageChannels = 0U;
    std::uint32_t imageRowPitchBytes = 0U;
    bool imageSrgb = false;
    bool imageEmbedded = false;
    bool imageForceRgba = true;
    ModelVertex* vertices = nullptr;
    std::uint32_t vertexCount = 0U;
    std::uint32_t* indices = nullptr;
    std::uint32_t indexCount = 0U;
    MeshPrimitiveView* primitives = nullptr;
    std::uint32_t primitiveCount = 0U;
    MaterialDataView* materials = nullptr;
    std::uint32_t materialCount = 0U;
    ModelNodeView* nodes = nullptr;
    std::uint32_t nodeCount = 0U;
    char** nodeNames = nullptr;
    ImageHandle* textureDependencies = nullptr;
    std::uint32_t textureDependencyCount = 0U;
    Core::Math::Aabb bounds{};
    std::uint64_t cpuBytes = 0U;
};

struct ResolvedVirtualPath
{
    char* normalized = nullptr;
    char* absolute = nullptr;
};

[[nodiscard]] void* AllocateBytes(Core::Allocator& allocator, std::size_t size,
                                  std::size_t alignment = alignof(std::max_align_t)) noexcept;
void FreeBytes(Core::Allocator& allocator, void* ptr, std::size_t size,
               std::size_t alignment = alignof(std::max_align_t)) noexcept;
[[nodiscard]] char* DuplicateCString(Core::Allocator& allocator, std::string_view text) noexcept;
[[nodiscard]] bool EqualsIgnoreCaseAscii(std::string_view lhs, std::string_view rhs) noexcept;
void AsciiLowerInPlace(char* text) noexcept;
[[nodiscard]] Core::Result<void> DecodePercentEncoding(std::string_view input, char* output, std::size_t outputCapacity,
                                                       std::size_t& outputSize) noexcept;
[[nodiscard]] Core::Error MapPlatformError(const Core::Error& error) noexcept;
[[nodiscard]] Core::Result<ResolvedVirtualPath> ResolveVirtualPath(Core::Allocator& allocator,
                                                                   std::string_view assetRoot,
                                                                   std::string_view virtualPath,
                                                                   bool decodePercent) noexcept;
void ReleaseResolvedPath(Core::Allocator& allocator, ResolvedVirtualPath& path) noexcept;
[[nodiscard]] bool InferShaderFormat(std::string_view virtualPath, ShaderSourceFormat& format,
                                     ShaderStageHint& stage) noexcept;
[[nodiscard]] bool IsSupportedImageExtension(std::string_view virtualPath) noexcept;
[[nodiscard]] bool IsSupportedModelExtension(std::string_view virtualPath) noexcept;

struct DecodedImage
{
    std::byte* pixels = nullptr;
    std::size_t sizeBytes = 0U;
    ImagePixelFormat format = ImagePixelFormat::RGBA8Unorm;
    std::uint32_t width = 0U;
    std::uint32_t height = 0U;
    std::uint32_t channels = 0U;
    std::uint32_t rowPitchBytes = 0U;
};

struct MaterialTextureIndices
{
    std::int32_t baseColor = -1;
    std::int32_t metallicRoughness = -1;
    std::int32_t normal = -1;
    std::int32_t occlusion = -1;
    std::int32_t emissive = -1;
};

struct DecodedModel
{
    ModelVertex* vertices = nullptr;
    std::uint32_t vertexCount = 0U;
    std::uint32_t vertexCapacity = 0U;
    std::uint32_t* indices = nullptr;
    std::uint32_t indexCount = 0U;
    std::uint32_t indexCapacity = 0U;
    MeshPrimitiveView* primitives = nullptr;
    std::uint32_t primitiveCount = 0U;
    std::uint32_t primitiveCapacity = 0U;
    MaterialDataView* materials = nullptr;
    MaterialTextureIndices* materialTextures = nullptr;
    std::uint32_t materialCount = 0U;
    ModelNodeView* nodes = nullptr;
    std::uint32_t nodeCount = 0U;
    char** nodeNames = nullptr;
    Core::Math::Aabb bounds{};
    std::uint64_t cpuBytes = 0U;
};

struct ModelTextureRequest
{
    char* virtualPath = nullptr;
    const std::byte* embeddedBytes = nullptr;
    std::size_t embeddedSize = 0U;
    std::uint32_t imageIndex = 0U;
    bool srgb = false;
    bool embedded = false;
};

void ReleaseDecodedImage(Core::Allocator& allocator, DecodedImage& image) noexcept;
void ReleaseDecodedModel(Core::Allocator& allocator, DecodedModel& model) noexcept;

[[nodiscard]] Core::Result<DecodedImage> DecodeImageFromMemory(Core::Allocator& allocator, const std::byte* bytes,
                                                               std::size_t sizeBytes, const ImageLoadOptions& options,
                                                               const ResourceConfig& config) noexcept;

[[nodiscard]] Core::Result<DecodedModel> DecodeGltfModel(Core::Allocator& allocator, std::string_view assetRoot,
                                                         std::string_view modelVirtualPath, const std::byte* bytes,
                                                         std::size_t sizeBytes, const ResourceConfig& config,
                                                         ModelTextureRequest*& textures,
                                                         std::uint32_t& textureCount) noexcept;
} // namespace MJQ::Resource

namespace MJQ::Resource
{
struct ResourceManagerState
{
    Core::SystemAllocator fallbackAllocator{};
    Core::Allocator* allocator = nullptr;
    Core::Logger* logger = nullptr;
    ResourceConfig config{};
    char* assetRoot = nullptr;
    ResourceSlot* slots = nullptr;
    std::uint32_t slotCount = 0U;
    std::uint32_t* freeList = nullptr;
    std::uint32_t freeCount = 0U;
    std::uint32_t* cacheKeys = nullptr;
    std::uint32_t cacheCapacity = 0U;
    RetiredBuffer* retireList = nullptr;
    std::uint32_t retireCount = 0U;
    std::uint32_t retireCapacity = 0U;
    std::uint32_t* eventQueue = nullptr;
    std::uint32_t eventHead = 0U;
    std::uint32_t eventCount = 0U;
    std::uint32_t eventCapacity = 0U;
    mutable std::atomic_flag eventLock = ATOMIC_FLAG_INIT;
    ResourceStats stats{};
    bool initialized = false;
};

struct ResourceManager::Impl : ResourceManagerState
{
};
} // namespace MJQ::Resource
