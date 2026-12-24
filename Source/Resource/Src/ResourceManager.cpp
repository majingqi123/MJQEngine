#include <MJQ/Resource/ResourceManager.h>

#include <MJQ/Core/Assert.h>
#include <MJQ/Core/Log.h>
#include <MJQ/Core/Types.h>
#include <MJQ/Platform/FileSystem.h>
#include <MJQ/Platform/PlatformError.h>
#include <MJQ/Resource/ResourceError.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <string_view>

#include "ResourceInternal.h"

namespace MJQ::Resource
{
namespace
{
constexpr std::size_t kMaxResolvedPathBytes = 4096U;

[[nodiscard]] char ToLowerAscii(char ch) noexcept
{
    if (ch >= 'A' && ch <= 'Z')
    {
        return static_cast<char>(ch - 'A' + 'a');
    }
    return ch;
}

[[nodiscard]] bool IsHexDigit(char ch) noexcept
{
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
}

[[nodiscard]] std::uint32_t HexValue(char ch) noexcept
{
    if (ch >= '0' && ch <= '9')
    {
        return static_cast<std::uint32_t>(ch - '0');
    }
    if (ch >= 'a' && ch <= 'f')
    {
        return 10U + static_cast<std::uint32_t>(ch - 'a');
    }
    return 10U + static_cast<std::uint32_t>(ch - 'A');
}

[[nodiscard]] bool ContainsColonSlashSlash(std::string_view text) noexcept
{
    for (std::size_t i = 0U; i + 2U < text.size(); ++i)
    {
        if (text[i] == ':' && text[i + 1U] == '/' && text[i + 2U] == '/')
        {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool IsDriveRelativePath(std::string_view path) noexcept
{
    if (path.size() < 2U)
    {
        return false;
    }
    const char letter = path[0];
    const bool isLetter = (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z');
    if (!isLetter || path[1] != ':')
    {
        return false;
    }
    return path.size() == 2U || (path[2] != '/' && path[2] != '\\');
}

[[nodiscard]] bool ComponentEqualsReserved(std::string_view component) noexcept
{
    char buffer[16]{};
    std::size_t length = 0U;
    for (const char ch : component)
    {
        if (ch == '.')
        {
            break;
        }
        if (length + 1U >= sizeof(buffer))
        {
            return false;
        }
        buffer[length] = ToLowerAscii(ch);
        ++length;
    }
    buffer[length] = '\0';
    const std::string_view name{buffer, length};
    if (name == "con" || name == "prn" || name == "aux" || name == "nul")
    {
        return true;
    }
    if (length == 4U && (name.substr(0U, 3U) == "com" || name.substr(0U, 3U) == "lpt") && name[3] >= '1' &&
        name[3] <= '9')
    {
        return true;
    }
    return false;
}

[[nodiscard]] Core::Result<void> ValidateVirtualComponents(std::string_view path) noexcept
{
    std::size_t start = 0U;
    while (start <= path.size())
    {
        std::size_t end = start;
        while (end < path.size() && path[end] != '/')
        {
            ++end;
        }
        const std::string_view component = path.substr(start, end - start);
        if (!component.empty())
        {
            const char last = component.back();
            if (last == '.' || last == ' ')
            {
                return MakeResourceError(ResourceError::PathEscapeDenied);
            }
            if (ComponentEqualsReserved(component))
            {
                return MakeResourceError(ResourceError::PathEscapeDenied);
            }
        }
        if (end == path.size())
        {
            break;
        }
        start = end + 1U;
    }
    return Core::Result<void>::Ok();
}

[[nodiscard]] bool PathIsWithinRoot(std::string_view root, std::string_view absolute) noexcept
{
    if (absolute.size() < root.size())
    {
        return false;
    }
    for (std::size_t i = 0U; i < root.size(); ++i)
    {
        if (ToLowerAscii(root[i]) != ToLowerAscii(absolute[i]))
        {
            return false;
        }
    }
    if (absolute.size() == root.size())
    {
        return true;
    }
    return root.empty() || root.back() == '/' || absolute[root.size()] == '/';
}

[[nodiscard]] std::uint32_t NextPowerOfTwo(std::uint32_t value) noexcept
{
    std::uint32_t result = 1U;
    while (result < value)
    {
        if (result > 0x7FFFFFFFU)
        {
            return value;
        }
        result <<= 1U;
    }
    return result;
}

void SpinLock(std::atomic_flag& flag) noexcept
{
    while (flag.test_and_set(std::memory_order_acquire))
    {
    }
}

void SpinUnlock(std::atomic_flag& flag) noexcept
{
    flag.clear(std::memory_order_release);
}

[[nodiscard]] ResourceHandle MakeGenericHandle(ResourceKind kind, std::uint64_t raw) noexcept
{
    return ResourceHandle{.kind = kind, .raw = raw};
}
} // namespace

void* AllocateBytes(Core::Allocator& allocator, std::size_t size, std::size_t alignment) noexcept
{
    if (size == 0U)
    {
        return nullptr;
    }
    return allocator.Allocate(size, alignment);
}

void FreeBytes(Core::Allocator& allocator, void* ptr, std::size_t size, std::size_t alignment) noexcept
{
    if (ptr == nullptr)
    {
        return;
    }
    allocator.Deallocate(ptr, size, alignment);
}

char* DuplicateCString(Core::Allocator& allocator, std::string_view text) noexcept
{
    char* copy = static_cast<char*>(AllocateBytes(allocator, text.size() + 1U, alignof(char)));
    if (copy == nullptr)
    {
        return nullptr;
    }
    if (!text.empty())
    {
        std::memcpy(copy, text.data(), text.size());
    }
    copy[text.size()] = '\0';
    return copy;
}

bool EqualsIgnoreCaseAscii(std::string_view lhs, std::string_view rhs) noexcept
{
    if (lhs.size() != rhs.size())
    {
        return false;
    }
    for (std::size_t i = 0U; i < lhs.size(); ++i)
    {
        if (ToLowerAscii(lhs[i]) != ToLowerAscii(rhs[i]))
        {
            return false;
        }
    }
    return true;
}

void AsciiLowerInPlace(char* text) noexcept
{
    if (text == nullptr)
    {
        return;
    }
    for (char* cursor = text; *cursor != '\0'; ++cursor)
    {
        *cursor = ToLowerAscii(*cursor);
    }
}

Core::Result<void> DecodePercentEncoding(std::string_view input, char* output, std::size_t outputCapacity,
                                         std::size_t& outputSize) noexcept
{
    outputSize = 0U;
    if (output == nullptr || outputCapacity == 0U)
    {
        return MakeResourceError(ResourceError::InvalidArgument);
    }
    for (std::size_t i = 0U; i < input.size(); ++i)
    {
        char decoded = input[i];
        if (input[i] == '%')
        {
            if (i + 2U >= input.size() || !IsHexDigit(input[i + 1U]) || !IsHexDigit(input[i + 2U]))
            {
                return MakeResourceError(ResourceError::InvalidPath);
            }
            decoded = static_cast<char>((HexValue(input[i + 1U]) << 4U) | HexValue(input[i + 2U]));
            i += 2U;
            if (decoded == '\0')
            {
                return MakeResourceError(ResourceError::InvalidPath);
            }
        }
        if (outputSize + 1U >= outputCapacity)
        {
            return MakeResourceError(ResourceError::InvalidPath);
        }
        output[outputSize] = decoded;
        ++outputSize;
    }
    output[outputSize] = '\0';
    return Core::Result<void>::Ok();
}

Core::Error MapPlatformError(const Core::Error& error) noexcept
{
    if (error.code == Core::ErrorCode::NotFound)
    {
        return MakeResourceError(ResourceError::FileNotFound);
    }
    if (error.code == Core::ErrorCode::InvalidArgument)
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    if (error.code == Platform::ToErrorCode(Platform::PlatformError::InvalidUtf8Path))
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    if (error.code == Platform::ToErrorCode(Platform::PlatformError::FileTooLarge))
    {
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    if (error.code == Core::ErrorCode::OutOfMemory)
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    return MakeResourceError(ResourceError::IoFailure);
}

void ReleaseResolvedPath(Core::Allocator& allocator, ResolvedVirtualPath& path) noexcept
{
    if (path.normalized != nullptr)
    {
        FreeBytes(allocator, path.normalized, std::strlen(path.normalized) + 1U, alignof(char));
        path.normalized = nullptr;
    }
    if (path.absolute != nullptr)
    {
        FreeBytes(allocator, path.absolute, std::strlen(path.absolute) + 1U, alignof(char));
        path.absolute = nullptr;
    }
}

Core::Result<ResolvedVirtualPath> ResolveVirtualPath(Core::Allocator& allocator, std::string_view assetRoot,
                                                     std::string_view virtualPath, bool decodePercent) noexcept
{
    if (virtualPath.empty())
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    if (virtualPath.size() >= kMaxResolvedPathBytes)
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }

    char decoded[kMaxResolvedPathBytes]{};
    std::string_view working = virtualPath;
    if (decodePercent)
    {
        std::size_t decodedSize = 0U;
        const Core::Result<void> decodeResult =
            DecodePercentEncoding(virtualPath, decoded, kMaxResolvedPathBytes, decodedSize);
        if (decodeResult.HasError())
        {
            return decodeResult.GetError();
        }
        working = std::string_view{decoded, decodedSize};
    }

    if (ContainsColonSlashSlash(working) || working.find("://") != std::string_view::npos)
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }
    if (working.size() >= 5U)
    {
        const char h0 = ToLowerAscii(working[0]);
        const char h1 = ToLowerAscii(working[1]);
        const char h2 = ToLowerAscii(working[2]);
        const char h3 = ToLowerAscii(working[3]);
        if ((h0 == 'h' && h1 == 't' && h2 == 't' && h3 == 'p') || (h0 == 'f' && h1 == 'i' && h2 == 'l' && h3 == 'e'))
        {
            if (working.size() > 4U && working[4] == ':')
            {
                return MakeResourceError(ResourceError::PathEscapeDenied);
            }
        }
    }
    if (working.size() >= 2U &&
        ((working[0] == '/' && working[1] == '/') || (working[0] == '\\' && working[1] == '\\')))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }
    if (Platform::FileSystem::IsAbsolutePath(working) || IsDriveRelativePath(working))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }

    const Core::Result<void> componentResult = ValidateVirtualComponents(working);
    if (componentResult.HasError())
    {
        return componentResult.GetError();
    }

    Core::Result<Platform::Utf8String> normalizedResult = Platform::FileSystem::NormalizePath(working, &allocator);
    if (normalizedResult.HasError())
    {
        return MapPlatformError(normalizedResult.GetError());
    }
    const std::string_view normalizedView{normalizedResult.Value().CStr(), normalizedResult.Value().Size()};
    if (normalizedView.empty() || normalizedView == "." || normalizedView == ".." ||
        (normalizedView.size() >= 3U && normalizedView[0] == '.' && normalizedView[1] == '.' &&
         normalizedView[2] == '/'))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }
    const Core::Result<void> normalizedComponents = ValidateVirtualComponents(normalizedView);
    if (normalizedComponents.HasError())
    {
        return normalizedComponents.GetError();
    }

    Core::Result<Platform::Utf8String> joinedResult =
        Platform::FileSystem::JoinPath(assetRoot, normalizedView, &allocator);
    if (joinedResult.HasError())
    {
        return MapPlatformError(joinedResult.GetError());
    }
    if (!PathIsWithinRoot(assetRoot, std::string_view{joinedResult.Value().CStr(), joinedResult.Value().Size()}))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }

    ResolvedVirtualPath resolved{};
    resolved.normalized = DuplicateCString(allocator, normalizedView);
    resolved.absolute =
        DuplicateCString(allocator, std::string_view{joinedResult.Value().CStr(), joinedResult.Value().Size()});
    if (resolved.normalized == nullptr || resolved.absolute == nullptr)
    {
        ReleaseResolvedPath(allocator, resolved);
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    return resolved;
}

bool InferShaderFormat(std::string_view virtualPath, ShaderSourceFormat& format, ShaderStageHint& stage) noexcept
{
    const std::size_t slash = virtualPath.find_last_of('/');
    const std::string_view filename = slash == std::string_view::npos ? virtualPath : virtualPath.substr(slash + 1U);
    const std::size_t dot = filename.find_last_of('.');
    if (dot == std::string_view::npos)
    {
        return false;
    }
    char ext[8]{};
    const std::string_view rawExt = filename.substr(dot);
    if (rawExt.size() >= sizeof(ext))
    {
        return false;
    }
    for (std::size_t i = 0U; i < rawExt.size(); ++i)
    {
        ext[i] = ToLowerAscii(rawExt[i]);
    }
    const std::string_view extension{ext, rawExt.size()};
    stage = ShaderStageHint::Unknown;
    if (extension == ".glsl")
    {
        format = ShaderSourceFormat::GlslSource;
        return true;
    }
    if (extension == ".vert")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::Vertex;
        return true;
    }
    if (extension == ".frag")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::Fragment;
        return true;
    }
    if (extension == ".comp")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::Compute;
        return true;
    }
    if (extension == ".geom")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::Geometry;
        return true;
    }
    if (extension == ".tesc")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::TessControl;
        return true;
    }
    if (extension == ".tese")
    {
        format = ShaderSourceFormat::GlslSource;
        stage = ShaderStageHint::TessEvaluation;
        return true;
    }
    if (extension == ".spv")
    {
        format = ShaderSourceFormat::Spirv;
        return true;
    }
    if (extension == ".dxil")
    {
        format = ShaderSourceFormat::Dxil;
        return true;
    }
    return false;
}

bool IsSupportedImageExtension(std::string_view virtualPath) noexcept
{
    const std::size_t dot = virtualPath.find_last_of('.');
    if (dot == std::string_view::npos)
    {
        return false;
    }
    char ext[8]{};
    const std::string_view rawExt = virtualPath.substr(dot);
    if (rawExt.size() >= sizeof(ext))
    {
        return false;
    }
    for (std::size_t i = 0U; i < rawExt.size(); ++i)
    {
        ext[i] = ToLowerAscii(rawExt[i]);
    }
    const std::string_view extension{ext, rawExt.size()};
    return extension == ".png" || extension == ".jpg" || extension == ".jpeg" || extension == ".bmp" ||
           extension == ".tga";
}

bool IsSupportedModelExtension(std::string_view virtualPath) noexcept
{
    const std::size_t dot = virtualPath.find_last_of('.');
    if (dot == std::string_view::npos)
    {
        return false;
    }
    char ext[8]{};
    const std::string_view rawExt = virtualPath.substr(dot);
    if (rawExt.size() >= sizeof(ext))
    {
        return false;
    }
    for (std::size_t i = 0U; i < rawExt.size(); ++i)
    {
        ext[i] = ToLowerAscii(rawExt[i]);
    }
    const std::string_view extension{ext, rawExt.size()};
    return extension == ".gltf" || extension == ".glb";
}

void ReleaseDecodedImage(Core::Allocator& allocator, DecodedImage& image) noexcept
{
    FreeBytes(allocator, image.pixels, image.sizeBytes);
    image = DecodedImage{};
}

void ReleaseDecodedModel(Core::Allocator& allocator, DecodedModel& model) noexcept
{
    const std::uint32_t vertexAlloc = model.vertexCapacity != 0U ? model.vertexCapacity : model.vertexCount;
    const std::uint32_t indexAlloc = model.indexCapacity != 0U ? model.indexCapacity : model.indexCount;
    const std::uint32_t primitiveAlloc = model.primitiveCapacity != 0U ? model.primitiveCapacity : model.primitiveCount;
    FreeBytes(allocator, model.vertices, static_cast<std::size_t>(vertexAlloc) * sizeof(ModelVertex),
              alignof(ModelVertex));
    FreeBytes(allocator, model.indices, static_cast<std::size_t>(indexAlloc) * sizeof(std::uint32_t),
              alignof(std::uint32_t));
    FreeBytes(allocator, model.primitives, static_cast<std::size_t>(primitiveAlloc) * sizeof(MeshPrimitiveView),
              alignof(MeshPrimitiveView));
    FreeBytes(allocator, model.materials, static_cast<std::size_t>(model.materialCount) * sizeof(MaterialDataView),
              alignof(MaterialDataView));
    FreeBytes(allocator, model.materialTextures,
              static_cast<std::size_t>(model.materialCount) * sizeof(MaterialTextureIndices),
              alignof(MaterialTextureIndices));
    if (model.nodeNames != nullptr)
    {
        for (std::uint32_t i = 0U; i < model.nodeCount; ++i)
        {
            if (model.nodeNames[i] != nullptr)
            {
                FreeBytes(allocator, model.nodeNames[i], std::strlen(model.nodeNames[i]) + 1U, alignof(char));
            }
        }
        FreeBytes(allocator, static_cast<void*>(model.nodeNames),
                  static_cast<std::size_t>(model.nodeCount) * sizeof(char*), alignof(char*));
    }
    FreeBytes(allocator, model.nodes, static_cast<std::size_t>(model.nodeCount) * sizeof(ModelNodeView),
              alignof(ModelNodeView));
    model = DecodedModel{};
}

namespace
{
[[nodiscard]] Core::Allocator& AllocatorOf(ResourceManagerState& impl) noexcept
{
    return *impl.allocator;
}

void DestroySlotPayload(ResourceManagerState& impl, ResourceSlot& slot, bool retire) noexcept;
void ReleaseSlotStrings(ResourceManagerState& impl, ResourceSlot& slot) noexcept;
[[nodiscard]] Core::Result<void> EnsureCpuBudget(ResourceManagerState& impl, std::uint64_t extraBytes) noexcept;

[[nodiscard]] std::uint32_t FindCacheSlot(const ResourceManagerState& impl, std::string_view cacheKey) noexcept
{
    if (impl.cacheCapacity == 0U || impl.cacheKeys == nullptr)
    {
        return kInvalidSlotIndex;
    }
    const std::uint64_t hash = Core::HashStringFnv1a(cacheKey);
    std::uint32_t index = static_cast<std::uint32_t>(hash) & (impl.cacheCapacity - 1U);
    for (std::uint32_t probe = 0U; probe < impl.cacheCapacity; ++probe)
    {
        const std::uint32_t stored = impl.cacheKeys[index];
        if (stored == kCacheEmpty)
        {
            return kInvalidSlotIndex;
        }
        if (stored != kCacheTombstone && stored < impl.slotCount)
        {
            const ResourceSlot& slot = impl.slots[stored];
            if (slot.cacheKey != nullptr && cacheKey == slot.cacheKey)
            {
                return stored;
            }
        }
        index = (index + 1U) & (impl.cacheCapacity - 1U);
    }
    return kInvalidSlotIndex;
}

[[nodiscard]] bool InsertCacheSlot(ResourceManagerState& impl, std::uint32_t slotIndex) noexcept
{
    const ResourceSlot& slot = impl.slots[slotIndex];
    if (slot.cacheKey == nullptr)
    {
        return false;
    }
    const std::uint64_t hash = Core::HashStringFnv1a(slot.cacheKey);
    std::uint32_t index = static_cast<std::uint32_t>(hash) & (impl.cacheCapacity - 1U);
    std::uint32_t firstTombstone = kInvalidSlotIndex;
    for (std::uint32_t probe = 0U; probe < impl.cacheCapacity; ++probe)
    {
        const std::uint32_t stored = impl.cacheKeys[index];
        if (stored == kCacheTombstone && firstTombstone == kInvalidSlotIndex)
        {
            firstTombstone = index;
        }
        if (stored == kCacheEmpty)
        {
            impl.cacheKeys[firstTombstone == kInvalidSlotIndex ? index : firstTombstone] = slotIndex;
            return true;
        }
        index = (index + 1U) & (impl.cacheCapacity - 1U);
    }
    if (firstTombstone != kInvalidSlotIndex)
    {
        impl.cacheKeys[firstTombstone] = slotIndex;
        return true;
    }
    return false;
}

void RemoveCacheSlot(ResourceManagerState& impl, std::uint32_t slotIndex) noexcept
{
    const ResourceSlot& slot = impl.slots[slotIndex];
    if (slot.cacheKey == nullptr || impl.cacheCapacity == 0U)
    {
        return;
    }
    const std::uint64_t hash = Core::HashStringFnv1a(slot.cacheKey);
    std::uint32_t index = static_cast<std::uint32_t>(hash) & (impl.cacheCapacity - 1U);
    for (std::uint32_t probe = 0U; probe < impl.cacheCapacity; ++probe)
    {
        const std::uint32_t stored = impl.cacheKeys[index];
        if (stored == kCacheEmpty)
        {
            return;
        }
        if (stored == slotIndex)
        {
            impl.cacheKeys[index] = kCacheTombstone;
            return;
        }
        index = (index + 1U) & (impl.cacheCapacity - 1U);
    }
}

[[nodiscard]] bool PushRetire(ResourceManagerState& impl, void* ptr, std::size_t size, std::size_t alignment) noexcept
{
    if (ptr == nullptr || size == 0U)
    {
        return true;
    }
    if (impl.retireCount == impl.retireCapacity)
    {
        const std::uint32_t newCapacity = impl.retireCapacity == 0U ? 16U : impl.retireCapacity * 2U;
        auto* grown = static_cast<RetiredBuffer*>(AllocateBytes(
            AllocatorOf(impl), static_cast<std::size_t>(newCapacity) * sizeof(RetiredBuffer), alignof(RetiredBuffer)));
        if (grown == nullptr)
        {
            return false;
        }
        if (impl.retireList != nullptr)
        {
            std::memcpy(grown, impl.retireList, static_cast<std::size_t>(impl.retireCount) * sizeof(RetiredBuffer));
            FreeBytes(AllocatorOf(impl), impl.retireList,
                      static_cast<std::size_t>(impl.retireCapacity) * sizeof(RetiredBuffer), alignof(RetiredBuffer));
        }
        impl.retireList = grown;
        impl.retireCapacity = newCapacity;
    }
    impl.retireList[impl.retireCount] = RetiredBuffer{.ptr = ptr, .size = size, .alignment = alignment};
    ++impl.retireCount;
    impl.stats.retiredCpuBytes += size;
    return true;
}

[[nodiscard]] std::uint32_t CountSlotRetireEntries(const ResourceSlot& slot) noexcept
{
    std::uint32_t count = 0U;
    if (slot.bytes != nullptr && slot.byteCount > 0U)
    {
        ++count;
    }
    if (slot.vertices != nullptr && slot.vertexCount > 0U)
    {
        ++count;
    }
    if (slot.indices != nullptr && slot.indexCount > 0U)
    {
        ++count;
    }
    if (slot.primitives != nullptr && slot.primitiveCount > 0U)
    {
        ++count;
    }
    if (slot.materials != nullptr && slot.materialCount > 0U)
    {
        ++count;
    }
    if (slot.nodeNames != nullptr)
    {
        ++count;
        for (std::uint32_t i = 0U; i < slot.nodeCount; ++i)
        {
            if (slot.nodeNames[i] != nullptr)
            {
                ++count;
            }
        }
    }
    if (slot.nodes != nullptr && slot.nodeCount > 0U)
    {
        ++count;
    }
    if (slot.textureDependencies != nullptr && slot.textureDependencyCount > 0U)
    {
        ++count;
    }
    return count;
}

[[nodiscard]] bool TryAddRetireEntries(std::uint32_t& count, std::uint32_t extra) noexcept
{
    if (count > 0xFFFFFFFFU - extra)
    {
        return false;
    }
    count += extra;
    return true;
}

[[nodiscard]] bool TryModelBindingCapacity(std::uint32_t textureCount, std::uint32_t& capacity) noexcept
{
    if (textureCount == 0U)
    {
        capacity = 1U;
        return true;
    }
    if (textureCount > (0xFFFFFFFFU / 2U))
    {
        return false;
    }
    // Each image may occupy both an sRGB slot and a linear slot.
    capacity = textureCount * 2U;
    return true;
}

[[nodiscard]] bool EnsureRetireCapacity(ResourceManagerState& impl, std::uint32_t extraCount) noexcept
{
    if (extraCount == 0U)
    {
        return true;
    }
    const std::uint32_t needed = impl.retireCount + extraCount;
    if (needed <= impl.retireCapacity)
    {
        return true;
    }
    std::uint32_t newCapacity = impl.retireCapacity == 0U ? 16U : impl.retireCapacity;
    while (newCapacity < needed)
    {
        if (newCapacity > 0x7FFFFFFFU)
        {
            return false;
        }
        newCapacity *= 2U;
    }
    auto* grown = static_cast<RetiredBuffer*>(AllocateBytes(
        AllocatorOf(impl), static_cast<std::size_t>(newCapacity) * sizeof(RetiredBuffer), alignof(RetiredBuffer)));
    if (grown == nullptr)
    {
        return false;
    }
    if (impl.retireList != nullptr)
    {
        std::memcpy(grown, impl.retireList, static_cast<std::size_t>(impl.retireCount) * sizeof(RetiredBuffer));
        FreeBytes(AllocatorOf(impl), impl.retireList,
                  static_cast<std::size_t>(impl.retireCapacity) * sizeof(RetiredBuffer), alignof(RetiredBuffer));
    }
    impl.retireList = grown;
    impl.retireCapacity = newCapacity;
    return true;
}

void LogResourceFailure(const ResourceManagerState& impl, std::string_view action, std::string_view path,
                        const Core::Error& error) noexcept
{
    MJQ_LOG_WARNING(impl.logger, "Resource", "{} '{}' failed: {}", action, path,
                    error.message != nullptr ? error.message : "unknown");
}

void EnqueueEvent(ResourceManagerState& impl, std::uint32_t slotIndex, ResourceEventType type, std::uint32_t version,
                  std::uint64_t raw) noexcept
{
    ResourceSlot& slot = impl.slots[slotIndex];
    SpinLock(impl.eventLock);
    if (slot.pendingQueued)
    {
        if (type == ResourceEventType::Unloaded)
        {
            slot.pendingType = ResourceEventType::Unloaded;
        }
        else if (slot.pendingType != ResourceEventType::Unloaded)
        {
            slot.pendingType = type == ResourceEventType::Loaded ? slot.pendingType : ResourceEventType::Reloaded;
            if (slot.pendingType == ResourceEventType::Loaded && type == ResourceEventType::Reloaded)
            {
                slot.pendingType = ResourceEventType::Reloaded;
            }
        }
        slot.pendingVersion = version;
        slot.pendingRaw = raw;
        SpinUnlock(impl.eventLock);
        return;
    }
    if (impl.eventCount < impl.eventCapacity)
    {
        const std::uint32_t tail = (impl.eventHead + impl.eventCount) % impl.eventCapacity;
        impl.eventQueue[tail] = slotIndex;
        ++impl.eventCount;
        slot.pendingQueued = true;
        slot.pendingType = type;
        slot.pendingVersion = version;
        slot.pendingRaw = raw;
    }
    SpinUnlock(impl.eventLock);
}

void RecycleDrainedSlots(ResourceManagerState& impl) noexcept
{
    for (std::uint32_t slotIndex = 0U; slotIndex < impl.slotCount; ++slotIndex)
    {
        ResourceSlot& slot = impl.slots[slotIndex];
        if (slot.state != ResourceState::Unloaded || slot.permanentlyRetired)
        {
            continue;
        }
        SpinLock(impl.eventLock);
        const bool queued = slot.pendingQueued;
        SpinUnlock(impl.eventLock);
        if (queued)
        {
            continue;
        }
        const std::uint32_t stringEntries = (slot.cacheKey != nullptr ? 1U : 0U) +
                                            (slot.virtualPath != nullptr ? 1U : 0U) +
                                            (slot.absolutePath != nullptr ? 1U : 0U);
        if (!EnsureRetireCapacity(impl, stringEntries))
        {
            continue;
        }
        if (slot.cacheKey != nullptr)
        {
            (void)PushRetire(impl, slot.cacheKey, std::strlen(slot.cacheKey) + 1U, alignof(char));
            slot.cacheKey = nullptr;
        }
        if (slot.virtualPath != nullptr)
        {
            (void)PushRetire(impl, slot.virtualPath, std::strlen(slot.virtualPath) + 1U, alignof(char));
            slot.virtualPath = nullptr;
        }
        if (slot.absolutePath != nullptr)
        {
            (void)PushRetire(impl, slot.absolutePath, std::strlen(slot.absolutePath) + 1U, alignof(char));
            slot.absolutePath = nullptr;
        }
        slot.state = ResourceState::Empty;
        slot.refCount = 0U;
        slot.contentVersion = 0U;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
    }
}

[[nodiscard]] Core::Result<std::uint32_t> AcquireSlot(ResourceManagerState& impl) noexcept
{
    RecycleDrainedSlots(impl);
    if (impl.freeCount == 0U)
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    --impl.freeCount;
    return impl.freeList[impl.freeCount];
}

void ReleaseSlotStrings(ResourceManagerState& impl, ResourceSlot& slot) noexcept
{
    Core::Allocator& allocator = AllocatorOf(impl);
    if (slot.cacheKey != nullptr)
    {
        FreeBytes(allocator, slot.cacheKey, std::strlen(slot.cacheKey) + 1U, alignof(char));
        slot.cacheKey = nullptr;
    }
    if (slot.virtualPath != nullptr)
    {
        FreeBytes(allocator, slot.virtualPath, std::strlen(slot.virtualPath) + 1U, alignof(char));
        slot.virtualPath = nullptr;
    }
    if (slot.absolutePath != nullptr)
    {
        FreeBytes(allocator, slot.absolutePath, std::strlen(slot.absolutePath) + 1U, alignof(char));
        slot.absolutePath = nullptr;
    }
}

void DestroySlotPayload(ResourceManagerState& impl, ResourceSlot& slot, bool retire) noexcept
{
    Core::Allocator& allocator = AllocatorOf(impl);
    auto releaseOrRetire = [&](void* ptr, std::size_t size, std::size_t alignment) noexcept
    {
        if (ptr == nullptr || size == 0U)
        {
            return;
        }
        if (retire)
        {
            (void)PushRetire(impl, ptr, size, alignment);
        }
        else
        {
            FreeBytes(allocator, ptr, size, alignment);
        }
    };

    releaseOrRetire(slot.bytes, slot.byteCount, alignof(std::byte));
    slot.bytes = nullptr;
    slot.byteCount = 0U;
    releaseOrRetire(slot.vertices, static_cast<std::size_t>(slot.vertexCount) * sizeof(ModelVertex),
                    alignof(ModelVertex));
    slot.vertices = nullptr;
    releaseOrRetire(slot.indices, static_cast<std::size_t>(slot.indexCount) * sizeof(std::uint32_t),
                    alignof(std::uint32_t));
    slot.indices = nullptr;
    releaseOrRetire(slot.primitives, static_cast<std::size_t>(slot.primitiveCount) * sizeof(MeshPrimitiveView),
                    alignof(MeshPrimitiveView));
    slot.primitives = nullptr;
    releaseOrRetire(slot.materials, static_cast<std::size_t>(slot.materialCount) * sizeof(MaterialDataView),
                    alignof(MaterialDataView));
    slot.materials = nullptr;
    if (slot.nodeNames != nullptr)
    {
        for (std::uint32_t i = 0U; i < slot.nodeCount; ++i)
        {
            if (slot.nodeNames[i] != nullptr)
            {
                releaseOrRetire(slot.nodeNames[i], std::strlen(slot.nodeNames[i]) + 1U, alignof(char));
                slot.nodeNames[i] = nullptr;
            }
        }
        releaseOrRetire(static_cast<void*>(slot.nodeNames), static_cast<std::size_t>(slot.nodeCount) * sizeof(char*),
                        alignof(char*));
        slot.nodeNames = nullptr;
    }
    releaseOrRetire(slot.nodes, static_cast<std::size_t>(slot.nodeCount) * sizeof(ModelNodeView),
                    alignof(ModelNodeView));
    slot.nodes = nullptr;
    releaseOrRetire(slot.textureDependencies,
                    static_cast<std::size_t>(slot.textureDependencyCount) * sizeof(ImageHandle), alignof(ImageHandle));
    slot.textureDependencies = nullptr;
    slot.vertexCount = 0U;
    slot.indexCount = 0U;
    slot.primitiveCount = 0U;
    slot.materialCount = 0U;
    slot.nodeCount = 0U;
    slot.textureDependencyCount = 0U;
    if (impl.stats.totalCpuBytes >= slot.cpuBytes)
    {
        impl.stats.totalCpuBytes -= slot.cpuBytes;
    }
    else
    {
        impl.stats.totalCpuBytes = 0U;
    }
    slot.cpuBytes = 0U;
}

[[nodiscard]] ResourceSlot* FindLiveSlot(ResourceManagerState& impl, ResourceKind kind, std::uint32_t index,
                                         std::uint32_t generation) noexcept
{
    if (index >= impl.slotCount)
    {
        return nullptr;
    }
    ResourceSlot& slot = impl.slots[index];
    if (slot.kind != kind || slot.generation != generation || slot.state != ResourceState::Ready)
    {
        return nullptr;
    }
    return &slot;
}

[[nodiscard]] const ResourceSlot* FindLiveSlot(const ResourceManagerState& impl, ResourceKind kind, std::uint32_t index,
                                               std::uint32_t generation) noexcept
{
    if (index >= impl.slotCount)
    {
        return nullptr;
    }
    const ResourceSlot& slot = impl.slots[index];
    if (slot.kind != kind || slot.generation != generation || slot.state != ResourceState::Ready)
    {
        return nullptr;
    }
    return &slot;
}

[[nodiscard]] bool CountLastRefImageRetireEntries(ResourceManagerState& impl, const ImageHandle* dependencies,
                                                  std::uint32_t dependencyCount, std::uint32_t& count) noexcept
{
    if (dependencies == nullptr)
    {
        return true;
    }
    for (std::uint32_t i = 0U; i < dependencyCount; ++i)
    {
        const ImageHandle handle = dependencies[i];
        if (!handle.IsValid())
        {
            continue;
        }
        bool seen = false;
        for (std::uint32_t j = 0U; j < i; ++j)
        {
            if (dependencies[j].raw == handle.raw)
            {
                seen = true;
                break;
            }
        }
        if (seen)
        {
            continue;
        }
        std::uint32_t occurrences = 0U;
        for (std::uint32_t j = 0U; j < dependencyCount; ++j)
        {
            if (dependencies[j].raw == handle.raw)
            {
                ++occurrences;
            }
        }
        ResourceSlot* image = FindLiveSlot(impl, ResourceKind::Image, handle.Index(), handle.Generation());
        if (image != nullptr && image->refCount == occurrences &&
            !TryAddRetireEntries(count, CountSlotRetireEntries(*image)))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] Core::Result<void> ReadAssetBytes(ResourceManagerState& impl, std::string_view absolutePath,
                                                std::byte*& outBytes, std::size_t& outSize) noexcept
{
    outBytes = nullptr;
    outSize = 0U;
    Core::Result<Platform::FileStat> statResult = Platform::FileSystem::QueryFileStat(absolutePath);
    if (statResult.HasError())
    {
        ++impl.stats.loadFailureCount;
        return MapPlatformError(statResult.GetError());
    }
    const Platform::FileStat stat = statResult.Value();
    if (!stat.exists || stat.isDirectory)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(stat.isDirectory ? ResourceError::InvalidPath : ResourceError::FileNotFound);
    }
    if (stat.sizeBytes > impl.config.maxFileSizeBytes)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    Core::Result<Platform::ByteBuffer> readResult = Platform::FileSystem::ReadFileBytes(absolutePath, impl.allocator);
    if (readResult.HasError())
    {
        ++impl.stats.loadFailureCount;
        return MapPlatformError(readResult.GetError());
    }
    Platform::ByteBuffer buffer = std::move(readResult.Value());
    outSize = buffer.Size();
    if (outSize == 0U)
    {
        return Core::Result<void>::Ok();
    }
    outBytes = static_cast<std::byte*>(AllocateBytes(AllocatorOf(impl), outSize));
    if (outBytes == nullptr)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    std::memcpy(outBytes, buffer.Data(), outSize);
    return Core::Result<void>::Ok();
}

[[nodiscard]] char* MakeCacheKey(Core::Allocator& allocator, char prefix, std::string_view normalized) noexcept
{
    const std::size_t size = normalized.size() + 3U;
    char* key = static_cast<char*>(AllocateBytes(allocator, size, alignof(char)));
    if (key == nullptr)
    {
        return nullptr;
    }
    key[0] = prefix;
    key[1] = '|';
    if (!normalized.empty())
    {
        std::memcpy(key + 2, normalized.data(), normalized.size());
    }
    key[size - 1U] = '\0';
    AsciiLowerInPlace(key);
    return key;
}

[[nodiscard]] char* MakeImageCacheKey(Core::Allocator& allocator, std::string_view normalized,
                                      const ImageLoadOptions& options) noexcept
{
    const char* rgba = options.forceRgba ? "1" : "0";
    const char* srgb = options.srgb ? "1" : "0";
    const std::size_t size = normalized.size() + 16U;
    char* key = static_cast<char*>(AllocateBytes(allocator, size, alignof(char)));
    if (key == nullptr)
    {
        return nullptr;
    }
    std::size_t offset = 0U;
    if (!normalized.empty())
    {
        std::memcpy(key, normalized.data(), normalized.size());
        offset = normalized.size();
    }
    const char suffix[] = {'|', 'r', 'g', 'b', 'a', '=', rgba[0], '|', 's', 'r', 'g', 'b', '=', srgb[0], '\0'};
    std::memcpy(key + offset, suffix, sizeof(suffix));
    AsciiLowerInPlace(key);
    return key;
}

[[nodiscard]] Core::Result<std::uint32_t> LoadImageAsset(ResourceManagerState& impl, std::string_view virtualPath,
                                                         const ImageLoadOptions& options, bool decodePercent) noexcept
{
    Core::Result<ResolvedVirtualPath> resolved =
        ResolveVirtualPath(AllocatorOf(impl), impl.assetRoot, virtualPath, decodePercent);
    if (resolved.HasError())
    {
        ++impl.stats.loadFailureCount;
        return resolved.GetError();
    }
    ResolvedVirtualPath path = resolved.Value();
    if (!IsSupportedImageExtension(path.normalized))
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::UnsupportedFormat);
    }

    char* cacheKey = MakeImageCacheKey(AllocatorOf(impl), path.normalized, options);
    if (cacheKey == nullptr)
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    const std::uint32_t cached = FindCacheSlot(impl, cacheKey);
    if (cached != kInvalidSlotIndex)
    {
        ResourceSlot& slot = impl.slots[cached];
        ++slot.refCount;
        ++impl.stats.cacheHitCount;
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return cached;
    }
    ++impl.stats.cacheMissCount;

    std::byte* encoded = nullptr;
    std::size_t encodedSize = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(impl, path.absolute, encoded, encodedSize);
    if (readResult.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return readResult.GetError();
    }

    Core::Result<DecodedImage> decoded =
        DecodeImageFromMemory(AllocatorOf(impl), encoded, encodedSize, options, impl.config);
    FreeBytes(AllocatorOf(impl), encoded, encodedSize);
    if (decoded.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return decoded.GetError();
    }
    DecodedImage image = decoded.Value();
    const Core::Result<void> budget = EnsureCpuBudget(impl, image.sizeBytes);
    if (budget.HasError())
    {
        ReleaseDecodedImage(AllocatorOf(impl), image);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return budget.GetError();
    }

    Core::Result<std::uint32_t> slotResult = AcquireSlot(impl);
    if (slotResult.HasError())
    {
        ReleaseDecodedImage(AllocatorOf(impl), image);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return slotResult.GetError();
    }

    const std::uint32_t slotIndex = slotResult.Value();
    ResourceSlot& slot = impl.slots[slotIndex];
    slot.kind = ResourceKind::Image;
    slot.state = ResourceState::Ready;
    slot.refCount = 1U;
    slot.contentVersion = 1U;
    slot.cacheKey = cacheKey;
    slot.virtualPath = path.normalized;
    slot.absolutePath = path.absolute;
    path.normalized = nullptr;
    path.absolute = nullptr;
    slot.bytes = image.pixels;
    slot.byteCount = image.sizeBytes;
    slot.cpuBytes = image.sizeBytes;
    slot.imageFormat = image.format;
    slot.imageWidth = image.width;
    slot.imageHeight = image.height;
    slot.imageChannels = image.channels;
    slot.imageRowPitchBytes = image.rowPitchBytes;
    slot.imageSrgb = options.srgb;
    slot.imageEmbedded = false;
    slot.imageForceRgba = options.forceRgba;
    image.pixels = nullptr;
    image.sizeBytes = 0U;
    if (!InsertCacheSlot(impl, slotIndex))
    {
        DestroySlotPayload(impl, slot, false);
        ReleaseSlotStrings(impl, slot);
        slot.state = ResourceState::Empty;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::InternalFailure);
    }
    impl.stats.totalCpuBytes += slot.cpuBytes;
    ++impl.stats.loadedCount;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot.generation) << 32U) | slotIndex;
    EnqueueEvent(impl, slotIndex, ResourceEventType::Loaded, slot.contentVersion, raw);
    return slotIndex;
}

[[nodiscard]] Core::Result<void> EnsureCpuBudget(ResourceManagerState& impl, std::uint64_t extraBytes) noexcept
{
    if (impl.stats.totalCpuBytes + extraBytes > impl.config.maxTotalCpuBytes)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    return Core::Result<void>::Ok();
}

[[nodiscard]] Core::Result<void> UnloadLiveSlot(ResourceManagerState& impl, ResourceSlot& slot,
                                                std::uint32_t slotIndex) noexcept
{
    if (!EnsureRetireCapacity(impl, CountSlotRetireEntries(slot)))
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot.generation) << 32U) | slotIndex;
    RemoveCacheSlot(impl, slotIndex);
    DestroySlotPayload(impl, slot, true);
    slot.refCount = 0U;
    slot.state = ResourceState::Unloaded;
    if (impl.stats.loadedCount > 0U)
    {
        --impl.stats.loadedCount;
    }
    EnqueueEvent(impl, slotIndex, ResourceEventType::Unloaded, slot.contentVersion, raw);
    if (slot.generation >= Core::Handle<BlobTag, std::uint64_t>::kMaxGeneration)
    {
        slot.permanentlyRetired = true;
        ++impl.stats.retiredSlotCount;
    }
    else
    {
        slot.generation = Core::Handle<BlobTag, std::uint64_t>::NextGeneration(slot.generation);
    }
    return Core::Result<void>::Ok();
}

template <typename HandleType>
[[nodiscard]] Core::Result<void> AddRefHandle(ResourceManagerState* impl, ResourceKind kind, HandleType handle) noexcept
{
    if (impl == nullptr || !impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    ResourceSlot* slot = FindLiveSlot(*impl, kind, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    ++slot->refCount;
    return Core::Result<void>::Ok();
}

template <typename HandleType>
[[nodiscard]] Core::Result<void> UnloadHandle(ResourceManagerState* impl, ResourceKind kind, HandleType handle) noexcept
{
    if (impl == nullptr || !impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    ResourceSlot* slot = FindLiveSlot(*impl, kind, handle.Index(), handle.Generation());
    if (slot == nullptr || slot->refCount == 0U)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    --slot->refCount;
    if (slot->refCount == 0U)
    {
        const Core::Result<void> unloaded = UnloadLiveSlot(*impl, *slot, handle.Index());
        if (unloaded.HasError())
        {
            ++slot->refCount;
            return unloaded.GetError();
        }
    }
    return Core::Result<void>::Ok();
}

template <typename HandleType>
[[nodiscard]] bool IsValidHandle(const ResourceManagerState* impl, ResourceKind kind, HandleType handle) noexcept
{
    if (impl == nullptr || !impl->initialized)
    {
        return false;
    }
    return FindLiveSlot(*impl, kind, handle.Index(), handle.Generation()) != nullptr;
}

template <typename HandleType>
[[nodiscard]] ResourceState GetHandleState(const ResourceManagerState* impl, ResourceKind kind,
                                           HandleType handle) noexcept
{
    if (impl == nullptr || !impl->initialized || handle.Index() >= impl->slotCount)
    {
        return ResourceState::Empty;
    }
    const ResourceSlot& slot = impl->slots[handle.Index()];
    if (slot.kind != kind)
    {
        return ResourceState::Empty;
    }
    if (slot.generation == handle.Generation() && slot.state == ResourceState::Ready)
    {
        return ResourceState::Ready;
    }
    if (handle.IsValid())
    {
        return ResourceState::Unloaded;
    }
    return ResourceState::Empty;
}

[[nodiscard]] Core::Result<std::uint32_t> LoadByteAsset(ResourceManagerState& impl, ResourceKind kind, char prefix,
                                                        std::string_view virtualPath, ShaderStageHint stageHint,
                                                        bool shader) noexcept
{
    Core::Result<ResolvedVirtualPath> resolved =
        ResolveVirtualPath(AllocatorOf(impl), impl.assetRoot, virtualPath, true);
    if (resolved.HasError())
    {
        ++impl.stats.loadFailureCount;
        return resolved.GetError();
    }
    ResolvedVirtualPath path = resolved.Value();
    ShaderSourceFormat format = ShaderSourceFormat::GlslSource;
    ShaderStageHint inferredStage = ShaderStageHint::Unknown;
    if (shader && !InferShaderFormat(path.normalized, format, inferredStage))
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::UnsupportedFormat);
    }
    if (shader && stageHint != ShaderStageHint::Unknown)
    {
        inferredStage = stageHint;
    }

    char* cacheKey = MakeCacheKey(AllocatorOf(impl), prefix, path.normalized);
    if (cacheKey == nullptr)
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    const std::uint32_t cached = FindCacheSlot(impl, cacheKey);
    if (cached != kInvalidSlotIndex)
    {
        ResourceSlot& slot = impl.slots[cached];
        ++slot.refCount;
        ++impl.stats.cacheHitCount;
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return cached;
    }
    ++impl.stats.cacheMissCount;

    std::byte* bytes = nullptr;
    std::size_t sizeBytes = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(impl, path.absolute, bytes, sizeBytes);
    if (readResult.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return readResult.GetError();
    }
    const Core::Result<void> budget = EnsureCpuBudget(impl, sizeBytes);
    if (budget.HasError())
    {
        FreeBytes(AllocatorOf(impl), bytes, sizeBytes);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return budget.GetError();
    }

    Core::Result<std::uint32_t> slotResult = AcquireSlot(impl);
    if (slotResult.HasError())
    {
        FreeBytes(AllocatorOf(impl), bytes, sizeBytes);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return slotResult.GetError();
    }
    const std::uint32_t slotIndex = slotResult.Value();
    ResourceSlot& slot = impl.slots[slotIndex];
    slot.kind = kind;
    slot.state = ResourceState::Ready;
    slot.refCount = 1U;
    slot.contentVersion = 1U;
    slot.cacheKey = cacheKey;
    slot.virtualPath = path.normalized;
    slot.absolutePath = path.absolute;
    path.normalized = nullptr;
    path.absolute = nullptr;
    slot.bytes = bytes;
    slot.byteCount = sizeBytes;
    slot.cpuBytes = sizeBytes;
    slot.shaderFormat = format;
    slot.shaderStage = inferredStage;
    if (!InsertCacheSlot(impl, slotIndex))
    {
        DestroySlotPayload(impl, slot, false);
        ReleaseSlotStrings(impl, slot);
        slot.state = ResourceState::Empty;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::InternalFailure);
    }
    impl.stats.totalCpuBytes += sizeBytes;
    ++impl.stats.loadedCount;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot.generation) << 32U) | slotIndex;
    EnqueueEvent(impl, slotIndex, ResourceEventType::Loaded, slot.contentVersion, raw);
    return slotIndex;
}

[[nodiscard]] Core::Result<void> ReloadByteAsset(ResourceManagerState& impl, ResourceKind kind, std::uint32_t index,
                                                 std::uint32_t generation) noexcept
{
    ResourceSlot* slot = FindLiveSlot(impl, kind, index, generation);
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    std::byte* bytes = nullptr;
    std::size_t sizeBytes = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(impl, slot->absolutePath, bytes, sizeBytes);
    if (readResult.HasError())
    {
        return readResult.GetError();
    }
    const std::uint64_t newTotal = impl.stats.totalCpuBytes - slot->cpuBytes + sizeBytes;
    if (newTotal > impl.config.maxTotalCpuBytes)
    {
        FreeBytes(AllocatorOf(impl), bytes, sizeBytes);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    if (!EnsureRetireCapacity(impl, 1U))
    {
        FreeBytes(AllocatorOf(impl), bytes, sizeBytes);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    (void)PushRetire(impl, slot->bytes, slot->byteCount, alignof(std::byte));
    if (impl.stats.totalCpuBytes >= slot->cpuBytes)
    {
        impl.stats.totalCpuBytes -= slot->cpuBytes;
    }
    slot->bytes = bytes;
    slot->byteCount = sizeBytes;
    slot->cpuBytes = sizeBytes;
    impl.stats.totalCpuBytes += sizeBytes;
    ++slot->contentVersion;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot->generation) << 32U) | index;
    EnqueueEvent(impl, index, ResourceEventType::Reloaded, slot->contentVersion, raw);
    return Core::Result<void>::Ok();
}

void ReleaseTextureRequests(Core::Allocator& allocator, ModelTextureRequest* textures,
                            std::uint32_t textureCount) noexcept
{
    if (textures == nullptr)
    {
        return;
    }
    for (std::uint32_t i = 0U; i < textureCount; ++i)
    {
        if (textures[i].virtualPath != nullptr)
        {
            FreeBytes(allocator, textures[i].virtualPath, std::strlen(textures[i].virtualPath) + 1U, alignof(char));
            textures[i].virtualPath = nullptr;
        }
        if (textures[i].embeddedBytes != nullptr)
        {
            FreeBytes(allocator, const_cast<std::byte*>(textures[i].embeddedBytes), textures[i].embeddedSize);
            textures[i].embeddedBytes = nullptr;
        }
    }
}

[[nodiscard]] Core::Result<void> ReleaseImageSlotRef(ResourceManagerState& impl, std::uint32_t slotIndex,
                                                     std::uint32_t expectedGeneration) noexcept
{
    ResourceSlot* slot = FindLiveSlot(impl, ResourceKind::Image, slotIndex, expectedGeneration);
    if (slot == nullptr || slot->refCount == 0U)
    {
        return Core::Result<void>::Ok();
    }
    --slot->refCount;
    if (slot->refCount == 0U)
    {
        const Core::Result<void> unloaded = UnloadLiveSlot(impl, *slot, slotIndex);
        if (unloaded.HasError())
        {
            ++slot->refCount;
            return unloaded.GetError();
        }
    }
    return Core::Result<void>::Ok();
}

[[nodiscard]] Core::Result<void> ReleaseModelTextureDependencies(ResourceManagerState& impl,
                                                                 ResourceSlot& slot) noexcept
{
    if (slot.textureDependencies == nullptr)
    {
        return Core::Result<void>::Ok();
    }
    std::uint32_t needed = 0U;
    if (CountLastRefImageRetireEntries(impl, slot.textureDependencies, slot.textureDependencyCount, needed))
    {
        (void)EnsureRetireCapacity(impl, needed);
    }
    Core::Result<void> firstError = Core::Result<void>::Ok();
    for (std::uint32_t i = 0U; i < slot.textureDependencyCount; ++i)
    {
        const ImageHandle handle = slot.textureDependencies[i];
        if (!handle.IsValid())
        {
            continue;
        }
        const Core::Result<void> released = ReleaseImageSlotRef(impl, handle.Index(), handle.Generation());
        if (released.HasError() && firstError.HasValue())
        {
            firstError = released.GetError();
        }
    }
    return firstError;
}

[[nodiscard]] Core::Result<void> ReleaseImageHandleList(ResourceManagerState& impl, const ImageHandle* handles,
                                                        std::uint32_t count) noexcept
{
    if (handles == nullptr)
    {
        return Core::Result<void>::Ok();
    }
    Core::Result<void> firstError = Core::Result<void>::Ok();
    for (std::uint32_t i = 0U; i < count; ++i)
    {
        if (!handles[i].IsValid())
        {
            continue;
        }
        const Core::Result<void> released = ReleaseImageSlotRef(impl, handles[i].Index(), handles[i].Generation());
        if (released.HasError() && firstError.HasValue())
        {
            firstError = released.GetError();
        }
    }
    return firstError;
}

[[nodiscard]] Core::Result<void> RollbackImageHandles(ResourceManagerState& impl, const ImageHandle* handles,
                                                      std::uint32_t count) noexcept
{
    if (handles == nullptr || count == 0U)
    {
        return Core::Result<void>::Ok();
    }
    std::uint32_t needed = 0U;
    if (CountLastRefImageRetireEntries(impl, handles, count, needed))
    {
        (void)EnsureRetireCapacity(impl, needed);
    }
    return ReleaseImageHandleList(impl, handles, count);
}

[[nodiscard]] Core::Error PreferRollbackError(const Core::Result<void>& rollback, const Core::Error& original) noexcept
{
    if (rollback.HasError())
    {
        return rollback.GetError();
    }
    return original;
}

[[nodiscard]] char* MakeEmbeddedImagePath(Core::Allocator& allocator, std::string_view modelPath,
                                          std::uint32_t imageIndex) noexcept
{
    char digits[16]{};
    std::uint32_t digitCount = 0U;
    std::uint32_t value = imageIndex;
    do
    {
        digits[digitCount] = static_cast<char>('0' + (value % 10U));
        ++digitCount;
        value /= 10U;
    } while (value > 0U && digitCount < sizeof(digits));

    const std::size_t size = modelPath.size() + 7U + digitCount + 1U;
    char* path = static_cast<char*>(AllocateBytes(allocator, size, alignof(char)));
    if (path == nullptr)
    {
        return nullptr;
    }
    std::size_t offset = 0U;
    if (!modelPath.empty())
    {
        std::memcpy(path, modelPath.data(), modelPath.size());
        offset = modelPath.size();
    }
    const char prefix[] = {'#', 'i', 'm', 'a', 'g', 'e', ':'};
    std::memcpy(path + offset, prefix, sizeof(prefix));
    offset += sizeof(prefix);
    for (std::uint32_t i = 0U; i < digitCount; ++i)
    {
        path[offset + i] = digits[digitCount - 1U - i];
    }
    path[offset + digitCount] = '\0';
    return path;
}

[[nodiscard]] Core::Result<std::uint32_t> LoadEmbeddedImageAsset(ResourceManagerState& impl,
                                                                 std::string_view virtualPath, const std::byte* bytes,
                                                                 std::size_t sizeBytes,
                                                                 const ImageLoadOptions& options) noexcept
{
    if (bytes == nullptr || sizeBytes == 0U)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    if (sizeBytes > impl.config.maxFileSizeBytes)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    char* cacheKey = MakeImageCacheKey(AllocatorOf(impl), virtualPath, options);
    if (cacheKey == nullptr)
    {
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    const std::uint32_t cached = FindCacheSlot(impl, cacheKey);
    if (cached != kInvalidSlotIndex)
    {
        ResourceSlot& slot = impl.slots[cached];
        ++slot.refCount;
        ++impl.stats.cacheHitCount;
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        return cached;
    }
    ++impl.stats.cacheMissCount;

    Core::Result<DecodedImage> decoded =
        DecodeImageFromMemory(AllocatorOf(impl), bytes, sizeBytes, options, impl.config);
    if (decoded.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ++impl.stats.loadFailureCount;
        return decoded.GetError();
    }
    DecodedImage image = decoded.Value();
    const Core::Result<void> budget = EnsureCpuBudget(impl, image.sizeBytes);
    if (budget.HasError())
    {
        ReleaseDecodedImage(AllocatorOf(impl), image);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        return budget.GetError();
    }
    Core::Result<std::uint32_t> slotResult = AcquireSlot(impl);
    if (slotResult.HasError())
    {
        ReleaseDecodedImage(AllocatorOf(impl), image);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ++impl.stats.loadFailureCount;
        return slotResult.GetError();
    }
    const std::uint32_t slotIndex = slotResult.Value();
    ResourceSlot& slot = impl.slots[slotIndex];
    slot.kind = ResourceKind::Image;
    slot.state = ResourceState::Ready;
    slot.refCount = 1U;
    slot.contentVersion = 1U;
    slot.cacheKey = cacheKey;
    slot.virtualPath = DuplicateCString(AllocatorOf(impl), virtualPath);
    slot.absolutePath = DuplicateCString(AllocatorOf(impl), virtualPath);
    if (slot.virtualPath == nullptr || slot.absolutePath == nullptr)
    {
        DestroySlotPayload(impl, slot, false);
        ReleaseSlotStrings(impl, slot);
        ReleaseDecodedImage(AllocatorOf(impl), image);
        slot.state = ResourceState::Empty;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    slot.bytes = image.pixels;
    slot.byteCount = image.sizeBytes;
    slot.cpuBytes = image.sizeBytes;
    slot.imageFormat = image.format;
    slot.imageWidth = image.width;
    slot.imageHeight = image.height;
    slot.imageChannels = image.channels;
    slot.imageRowPitchBytes = image.rowPitchBytes;
    slot.imageSrgb = options.srgb;
    slot.imageEmbedded = true;
    slot.imageForceRgba = options.forceRgba;
    image.pixels = nullptr;
    image.sizeBytes = 0U;
    if (!InsertCacheSlot(impl, slotIndex))
    {
        DestroySlotPayload(impl, slot, false);
        ReleaseSlotStrings(impl, slot);
        slot.state = ResourceState::Empty;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::InternalFailure);
    }
    impl.stats.totalCpuBytes += slot.cpuBytes;
    ++impl.stats.loadedCount;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot.generation) << 32U) | slotIndex;
    EnqueueEvent(impl, slotIndex, ResourceEventType::Loaded, slot.contentVersion, raw);
    return slotIndex;
}

struct ModelTextureBinding
{
    std::uint32_t imageIndex = 0U;
    bool srgb = false;
    std::uint32_t slotIndex = kInvalidSlotIndex;
    std::uint32_t generation = 0U;
};

[[nodiscard]] Core::Result<std::uint32_t>
FindOrLoadModelTexture(ResourceManagerState& impl, const ModelTextureRequest* textures, std::uint32_t textureCount,
                       std::string_view modelPath, std::int32_t imageIndex, bool srgb, ModelTextureBinding* bindings,
                       std::uint32_t& bindingCount, std::uint32_t bindingCapacity) noexcept
{
    if (imageIndex < 0)
    {
        return kInvalidSlotIndex;
    }
    const std::uint32_t index = static_cast<std::uint32_t>(imageIndex);
    if (index >= textureCount)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    for (std::uint32_t i = 0U; i < bindingCount; ++i)
    {
        if (bindings[i].imageIndex == index && bindings[i].srgb == srgb)
        {
            return bindings[i].slotIndex;
        }
    }
    if (bindingCount >= bindingCapacity)
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }

    const ImageLoadOptions options{.forceRgba = true, .srgb = srgb};
    Core::Result<std::uint32_t> loaded = kInvalidSlotIndex;
    if (textures[index].embedded)
    {
        char* embeddedPath = MakeEmbeddedImagePath(AllocatorOf(impl), modelPath, textures[index].imageIndex);
        if (embeddedPath == nullptr)
        {
            return MakeResourceError(ResourceError::OutOfMemory);
        }
        loaded = LoadEmbeddedImageAsset(impl, embeddedPath, textures[index].embeddedBytes, textures[index].embeddedSize,
                                        options);
        FreeBytes(AllocatorOf(impl), embeddedPath, std::strlen(embeddedPath) + 1U, alignof(char));
    }
    else
    {
        loaded = LoadImageAsset(impl, textures[index].virtualPath, options, false);
    }
    if (loaded.HasError())
    {
        return loaded.GetError();
    }
    bindings[bindingCount] = ModelTextureBinding{.imageIndex = index,
                                                 .srgb = srgb,
                                                 .slotIndex = loaded.Value(),
                                                 .generation = impl.slots[loaded.Value()].generation};
    ++bindingCount;
    return loaded.Value();
}

[[nodiscard]] bool CountLastRefBindingRetireEntries(ResourceManagerState& impl, const ModelTextureBinding* bindings,
                                                    std::uint32_t bindingCount, std::uint32_t& count) noexcept
{
    if (bindings == nullptr)
    {
        return true;
    }
    for (std::uint32_t i = 0U; i < bindingCount; ++i)
    {
        const std::uint32_t slotIndex = bindings[i].slotIndex;
        if (slotIndex >= impl.slotCount)
        {
            continue;
        }
        bool seen = false;
        for (std::uint32_t j = 0U; j < i; ++j)
        {
            if (bindings[j].slotIndex == slotIndex)
            {
                seen = true;
                break;
            }
        }
        if (seen)
        {
            continue;
        }
        std::uint32_t occurrences = 0U;
        for (std::uint32_t j = 0U; j < bindingCount; ++j)
        {
            if (bindings[j].slotIndex == slotIndex)
            {
                ++occurrences;
            }
        }
        ResourceSlot& image = impl.slots[slotIndex];
        if (image.kind == ResourceKind::Image && image.state == ResourceState::Ready && image.refCount == occurrences &&
            !TryAddRetireEntries(count, CountSlotRetireEntries(image)))
        {
            return false;
        }
    }
    return true;
}

[[nodiscard]] Core::Result<void> ReleaseModelTextureBindings(ResourceManagerState& impl,
                                                             const ModelTextureBinding* bindings,
                                                             std::uint32_t bindingCount) noexcept
{
    if (bindings == nullptr || bindingCount == 0U)
    {
        return Core::Result<void>::Ok();
    }
    std::uint32_t needed = 0U;
    if (CountLastRefBindingRetireEntries(impl, bindings, bindingCount, needed))
    {
        (void)EnsureRetireCapacity(impl, needed);
    }
    Core::Result<void> firstError = Core::Result<void>::Ok();
    for (std::uint32_t i = 0U; i < bindingCount; ++i)
    {
        const Core::Result<void> released = ReleaseImageSlotRef(impl, bindings[i].slotIndex, bindings[i].generation);
        if (released.HasError() && firstError.HasValue())
        {
            firstError = released.GetError();
        }
    }
    return firstError;
}

[[nodiscard]] ImageHandle HandleFromImageSlot(const ResourceManagerState& impl, std::uint32_t slotIndex) noexcept
{
    if (slotIndex == kInvalidSlotIndex || slotIndex >= impl.slotCount)
    {
        return ImageHandle::Invalid();
    }
    return ImageHandle::Pack(slotIndex, impl.slots[slotIndex].generation);
}

void AssignModelPayload(ResourceSlot& slot, DecodedModel& model) noexcept
{
    slot.vertices = model.vertices;
    slot.vertexCount = model.vertexCount;
    slot.indices = model.indices;
    slot.indexCount = model.indexCount;
    slot.primitives = model.primitives;
    slot.primitiveCount = model.primitiveCount;
    slot.materials = model.materials;
    slot.materialCount = model.materialCount;
    slot.nodes = model.nodes;
    slot.nodeCount = model.nodeCount;
    slot.nodeNames = model.nodeNames;
    slot.bounds = model.bounds;
    slot.cpuBytes = model.cpuBytes;
    model.vertices = nullptr;
    model.indices = nullptr;
    model.primitives = nullptr;
    model.materials = nullptr;
    model.materialTextures = nullptr;
    model.nodes = nullptr;
    model.nodeNames = nullptr;
    model.vertexCount = 0U;
    model.indexCount = 0U;
    model.primitiveCount = 0U;
    model.materialCount = 0U;
    model.nodeCount = 0U;
}

[[nodiscard]] Core::Result<void> BindModelTextures(ResourceManagerState& impl, DecodedModel& model,
                                                   const ModelTextureRequest* textures, std::uint32_t textureCount,
                                                   std::string_view modelPath, ModelTextureBinding* bindings,
                                                   std::uint32_t bindingCapacity, std::uint32_t& bindingCount,
                                                   ImageHandle*& dependencies, std::uint32_t& dependencyCount) noexcept
{
    bindingCount = 0U;
    dependencyCount = 0U;
    dependencies = nullptr;
    auto loadSlot = [&](std::int32_t imageIndex, bool srgb) noexcept -> Core::Result<std::uint32_t>
    {
        return FindOrLoadModelTexture(impl, textures, textureCount, modelPath, imageIndex, srgb, bindings, bindingCount,
                                      bindingCapacity);
    };

    for (std::uint32_t i = 0U; i < model.materialCount; ++i)
    {
        Core::Result<std::uint32_t> baseColor = loadSlot(model.materialTextures[i].baseColor, true);
        Core::Result<std::uint32_t> metallicRoughness = loadSlot(model.materialTextures[i].metallicRoughness, false);
        Core::Result<std::uint32_t> normal = loadSlot(model.materialTextures[i].normal, false);
        Core::Result<std::uint32_t> occlusion = loadSlot(model.materialTextures[i].occlusion, false);
        Core::Result<std::uint32_t> emissive = loadSlot(model.materialTextures[i].emissive, true);
        if (baseColor.HasError() || metallicRoughness.HasError() || normal.HasError() || occlusion.HasError() ||
            emissive.HasError())
        {
            const Core::Result<void> rolled = ReleaseModelTextureBindings(impl, bindings, bindingCount);
            bindingCount = 0U;
            if (baseColor.HasError())
            {
                return PreferRollbackError(rolled, baseColor.GetError());
            }
            if (metallicRoughness.HasError())
            {
                return PreferRollbackError(rolled, metallicRoughness.GetError());
            }
            if (normal.HasError())
            {
                return PreferRollbackError(rolled, normal.GetError());
            }
            if (occlusion.HasError())
            {
                return PreferRollbackError(rolled, occlusion.GetError());
            }
            return PreferRollbackError(rolled, emissive.GetError());
        }
        model.materials[i].baseColorTexture = HandleFromImageSlot(impl, baseColor.Value());
        model.materials[i].metallicRoughnessTexture = HandleFromImageSlot(impl, metallicRoughness.Value());
        model.materials[i].normalTexture = HandleFromImageSlot(impl, normal.Value());
        model.materials[i].occlusionTexture = HandleFromImageSlot(impl, occlusion.Value());
        model.materials[i].emissiveTexture = HandleFromImageSlot(impl, emissive.Value());
    }

    for (std::uint32_t imageIndex = 0U; imageIndex < textureCount; ++imageIndex)
    {
        bool used = false;
        for (std::uint32_t i = 0U; i < bindingCount; ++i)
        {
            if (bindings[i].imageIndex == imageIndex)
            {
                used = true;
                break;
            }
        }
        if (!used)
        {
            Core::Result<std::uint32_t> loaded = loadSlot(static_cast<std::int32_t>(imageIndex), false);
            if (loaded.HasError())
            {
                const Core::Result<void> rolled = ReleaseModelTextureBindings(impl, bindings, bindingCount);
                bindingCount = 0U;
                return PreferRollbackError(rolled, loaded.GetError());
            }
        }
    }

    if (bindingCount == 0U)
    {
        return Core::Result<void>::Ok();
    }
    dependencies = static_cast<ImageHandle*>(AllocateBytes(
        AllocatorOf(impl), static_cast<std::size_t>(bindingCount) * sizeof(ImageHandle), alignof(ImageHandle)));
    if (dependencies == nullptr)
    {
        const Core::Result<void> rolled = ReleaseModelTextureBindings(impl, bindings, bindingCount);
        bindingCount = 0U;
        return PreferRollbackError(rolled, MakeResourceError(ResourceError::OutOfMemory));
    }
    for (std::uint32_t i = 0U; i < bindingCount; ++i)
    {
        dependencies[i] = HandleFromImageSlot(impl, bindings[i].slotIndex);
    }
    dependencyCount = bindingCount;
    model.cpuBytes += static_cast<std::uint64_t>(bindingCount) * sizeof(ImageHandle);
    return Core::Result<void>::Ok();
}

[[nodiscard]] Core::Result<std::uint32_t> LoadModelAsset(ResourceManagerState& impl,
                                                         std::string_view virtualPath) noexcept
{
    Core::Result<ResolvedVirtualPath> resolved =
        ResolveVirtualPath(AllocatorOf(impl), impl.assetRoot, virtualPath, true);
    if (resolved.HasError())
    {
        ++impl.stats.loadFailureCount;
        return resolved.GetError();
    }
    ResolvedVirtualPath path = resolved.Value();
    if (!IsSupportedModelExtension(path.normalized))
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::UnsupportedFormat);
    }
    char* cacheKey = MakeCacheKey(AllocatorOf(impl), 'M', path.normalized);
    if (cacheKey == nullptr)
    {
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    const std::uint32_t cached = FindCacheSlot(impl, cacheKey);
    if (cached != kInvalidSlotIndex)
    {
        ResourceSlot& slot = impl.slots[cached];
        ++slot.refCount;
        ++impl.stats.cacheHitCount;
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return cached;
    }
    ++impl.stats.cacheMissCount;

    std::byte* encoded = nullptr;
    std::size_t encodedSize = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(impl, path.absolute, encoded, encodedSize);
    if (readResult.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return readResult.GetError();
    }

    ModelTextureRequest* textures = nullptr;
    std::uint32_t textureCount = 0U;
    Core::Result<DecodedModel> decoded = DecodeGltfModel(AllocatorOf(impl), impl.assetRoot, path.normalized, encoded,
                                                         encodedSize, impl.config, textures, textureCount);
    FreeBytes(AllocatorOf(impl), encoded, encodedSize);
    if (decoded.HasError())
    {
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return decoded.GetError();
    }
    DecodedModel model = decoded.Value();
    std::uint32_t bindingCapacity = 0U;
    ModelTextureBinding* bindings = nullptr;
    if (TryModelBindingCapacity(textureCount, bindingCapacity))
    {
        bindings = static_cast<ModelTextureBinding*>(
            AllocateBytes(AllocatorOf(impl), static_cast<std::size_t>(bindingCapacity) * sizeof(ModelTextureBinding),
                          alignof(ModelTextureBinding)));
    }
    if (bindings == nullptr)
    {
        ReleaseDecodedModel(AllocatorOf(impl), model);
        ReleaseTextureRequests(AllocatorOf(impl), textures, textureCount);
        FreeBytes(AllocatorOf(impl), textures, static_cast<std::size_t>(textureCount) * sizeof(ModelTextureRequest),
                  alignof(ModelTextureRequest));
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }

    ImageHandle* dependencies = nullptr;
    std::uint32_t dependencyCount = 0U;
    std::uint32_t bindingCount = 0U;
    const Core::Result<void> bindResult =
        BindModelTextures(impl, model, textures, textureCount, path.normalized, bindings, bindingCapacity, bindingCount,
                          dependencies, dependencyCount);
    ReleaseTextureRequests(AllocatorOf(impl), textures, textureCount);
    FreeBytes(AllocatorOf(impl), textures, static_cast<std::size_t>(textureCount) * sizeof(ModelTextureRequest),
              alignof(ModelTextureRequest));
    FreeBytes(AllocatorOf(impl), bindings, static_cast<std::size_t>(bindingCapacity) * sizeof(ModelTextureBinding),
              alignof(ModelTextureBinding));
    if (bindResult.HasError())
    {
        ReleaseDecodedModel(AllocatorOf(impl), model);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return bindResult.GetError();
    }

    const Core::Result<void> budget = EnsureCpuBudget(impl, model.cpuBytes);
    if (budget.HasError())
    {
        const Core::Result<void> rolled = RollbackImageHandles(impl, dependencies, dependencyCount);
        FreeBytes(AllocatorOf(impl), dependencies, static_cast<std::size_t>(dependencyCount) * sizeof(ImageHandle),
                  alignof(ImageHandle));
        ReleaseDecodedModel(AllocatorOf(impl), model);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        return PreferRollbackError(rolled, budget.GetError());
    }

    Core::Result<std::uint32_t> slotResult = AcquireSlot(impl);
    if (slotResult.HasError())
    {
        const Core::Result<void> rolled = RollbackImageHandles(impl, dependencies, dependencyCount);
        FreeBytes(AllocatorOf(impl), dependencies, static_cast<std::size_t>(dependencyCount) * sizeof(ImageHandle),
                  alignof(ImageHandle));
        ReleaseDecodedModel(AllocatorOf(impl), model);
        FreeBytes(AllocatorOf(impl), cacheKey, std::strlen(cacheKey) + 1U, alignof(char));
        ReleaseResolvedPath(AllocatorOf(impl), path);
        ++impl.stats.loadFailureCount;
        return PreferRollbackError(rolled, slotResult.GetError());
    }

    const std::uint32_t slotIndex = slotResult.Value();
    ResourceSlot& slot = impl.slots[slotIndex];
    slot.kind = ResourceKind::Model;
    slot.state = ResourceState::Ready;
    slot.refCount = 1U;
    slot.contentVersion = 1U;
    slot.cacheKey = cacheKey;
    slot.virtualPath = path.normalized;
    slot.absolutePath = path.absolute;
    path.normalized = nullptr;
    path.absolute = nullptr;
    if (model.materialTextures != nullptr)
    {
        FreeBytes(AllocatorOf(impl), model.materialTextures,
                  static_cast<std::size_t>(model.materialCount) * sizeof(MaterialTextureIndices),
                  alignof(MaterialTextureIndices));
        model.materialTextures = nullptr;
    }
    AssignModelPayload(slot, model);
    slot.textureDependencies = dependencies;
    slot.textureDependencyCount = dependencyCount;
    ReleaseDecodedModel(AllocatorOf(impl), model);
    if (!InsertCacheSlot(impl, slotIndex))
    {
        const Core::Result<void> rolled = ReleaseModelTextureDependencies(impl, slot);
        DestroySlotPayload(impl, slot, false);
        ReleaseSlotStrings(impl, slot);
        slot.state = ResourceState::Empty;
        impl.freeList[impl.freeCount] = slotIndex;
        ++impl.freeCount;
        ++impl.stats.loadFailureCount;
        return PreferRollbackError(rolled, MakeResourceError(ResourceError::InternalFailure));
    }
    impl.stats.totalCpuBytes += slot.cpuBytes;
    ++impl.stats.loadedCount;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot.generation) << 32U) | slotIndex;
    EnqueueEvent(impl, slotIndex, ResourceEventType::Loaded, slot.contentVersion, raw);
    return slotIndex;
}

[[nodiscard]] Core::Result<void> ReloadModelAsset(ResourceManagerState& impl, std::uint32_t index,
                                                  std::uint32_t generation) noexcept
{
    ResourceSlot* slot = FindLiveSlot(impl, ResourceKind::Model, index, generation);
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    std::byte* encoded = nullptr;
    std::size_t encodedSize = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(impl, slot->absolutePath, encoded, encodedSize);
    if (readResult.HasError())
    {
        return readResult.GetError();
    }

    ModelTextureRequest* textures = nullptr;
    std::uint32_t textureCount = 0U;
    Core::Result<DecodedModel> decoded = DecodeGltfModel(AllocatorOf(impl), impl.assetRoot, slot->virtualPath, encoded,
                                                         encodedSize, impl.config, textures, textureCount);
    FreeBytes(AllocatorOf(impl), encoded, encodedSize);
    if (decoded.HasError())
    {
        ++impl.stats.loadFailureCount;
        return decoded.GetError();
    }
    DecodedModel model = decoded.Value();
    std::uint32_t bindingCapacity = 0U;
    ModelTextureBinding* bindings = nullptr;
    if (TryModelBindingCapacity(textureCount, bindingCapacity))
    {
        bindings = static_cast<ModelTextureBinding*>(
            AllocateBytes(AllocatorOf(impl), static_cast<std::size_t>(bindingCapacity) * sizeof(ModelTextureBinding),
                          alignof(ModelTextureBinding)));
    }
    if (bindings == nullptr)
    {
        ReleaseDecodedModel(AllocatorOf(impl), model);
        ReleaseTextureRequests(AllocatorOf(impl), textures, textureCount);
        FreeBytes(AllocatorOf(impl), textures, static_cast<std::size_t>(textureCount) * sizeof(ModelTextureRequest),
                  alignof(ModelTextureRequest));
        ++impl.stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }

    ImageHandle* dependencies = nullptr;
    std::uint32_t dependencyCount = 0U;
    std::uint32_t bindingCount = 0U;
    const Core::Result<void> bindResult =
        BindModelTextures(impl, model, textures, textureCount, slot->virtualPath, bindings, bindingCapacity,
                          bindingCount, dependencies, dependencyCount);
    ReleaseTextureRequests(AllocatorOf(impl), textures, textureCount);
    FreeBytes(AllocatorOf(impl), textures, static_cast<std::size_t>(textureCount) * sizeof(ModelTextureRequest),
              alignof(ModelTextureRequest));
    FreeBytes(AllocatorOf(impl), bindings, static_cast<std::size_t>(bindingCapacity) * sizeof(ModelTextureBinding),
              alignof(ModelTextureBinding));
    if (bindResult.HasError())
    {
        ReleaseDecodedModel(AllocatorOf(impl), model);
        ++impl.stats.loadFailureCount;
        return bindResult.GetError();
    }

    const std::uint64_t newTotal = impl.stats.totalCpuBytes - slot->cpuBytes + model.cpuBytes;
    if (newTotal > impl.config.maxTotalCpuBytes)
    {
        const Core::Result<void> rolled = RollbackImageHandles(impl, dependencies, dependencyCount);
        FreeBytes(AllocatorOf(impl), dependencies, static_cast<std::size_t>(dependencyCount) * sizeof(ImageHandle),
                  alignof(ImageHandle));
        ReleaseDecodedModel(AllocatorOf(impl), model);
        ++impl.stats.loadFailureCount;
        return PreferRollbackError(rolled, MakeResourceError(ResourceError::AssetTooLarge));
    }

    ImageHandle* oldDependencies = slot->textureDependencies;
    const std::uint32_t oldDependencyCount = slot->textureDependencyCount;
    std::uint32_t retireNeeded = CountSlotRetireEntries(*slot);
    if (oldDependencies != nullptr && !TryAddRetireEntries(retireNeeded, 1U))
    {
        retireNeeded = 0xFFFFFFFFU;
    }
    if (retireNeeded == 0xFFFFFFFFU ||
        !CountLastRefImageRetireEntries(impl, oldDependencies, oldDependencyCount, retireNeeded) ||
        !EnsureRetireCapacity(impl, retireNeeded))
    {
        const Core::Result<void> rolled = RollbackImageHandles(impl, dependencies, dependencyCount);
        FreeBytes(AllocatorOf(impl), dependencies, static_cast<std::size_t>(dependencyCount) * sizeof(ImageHandle),
                  alignof(ImageHandle));
        ReleaseDecodedModel(AllocatorOf(impl), model);
        ++impl.stats.loadFailureCount;
        return PreferRollbackError(rolled, MakeResourceError(ResourceError::OutOfMemory));
    }
    slot->textureDependencies = nullptr;
    slot->textureDependencyCount = 0U;
    DestroySlotPayload(impl, *slot, true);
    if (model.materialTextures != nullptr)
    {
        FreeBytes(AllocatorOf(impl), model.materialTextures,
                  static_cast<std::size_t>(model.materialCount) * sizeof(MaterialTextureIndices),
                  alignof(MaterialTextureIndices));
        model.materialTextures = nullptr;
    }
    AssignModelPayload(*slot, model);
    slot->textureDependencies = dependencies;
    slot->textureDependencyCount = dependencyCount;
    ReleaseDecodedModel(AllocatorOf(impl), model);
    impl.stats.totalCpuBytes += slot->cpuBytes;
    Core::Result<void> releasedOld = Core::Result<void>::Ok();
    if (oldDependencies != nullptr)
    {
        releasedOld = ReleaseImageHandleList(impl, oldDependencies, oldDependencyCount);
        MJQ_ASSERT(releasedOld.HasValue(), "Pre-reserved retire capacity must allow releasing old model textures.");
        (void)releasedOld;
        (void)PushRetire(impl, oldDependencies, static_cast<std::size_t>(oldDependencyCount) * sizeof(ImageHandle),
                         alignof(ImageHandle));
    }
    ++slot->contentVersion;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot->generation) << 32U) | index;
    EnqueueEvent(impl, index, ResourceEventType::Reloaded, slot->contentVersion, raw);
    return Core::Result<void>::Ok();
}

void DestroyImpl(ResourceManagerState* impl) noexcept
{
    if (impl == nullptr)
    {
        return;
    }
    Core::Allocator& allocator = impl->allocator != nullptr ? *impl->allocator : impl->fallbackAllocator;
    if (impl->slots != nullptr)
    {
        for (std::uint32_t i = 0U; i < impl->slotCount; ++i)
        {
            DestroySlotPayload(*impl, impl->slots[i], false);
            ReleaseSlotStrings(*impl, impl->slots[i]);
        }
        FreeBytes(allocator, impl->slots, static_cast<std::size_t>(impl->slotCount) * sizeof(ResourceSlot),
                  alignof(ResourceSlot));
    }
    if (impl->retireList != nullptr)
    {
        for (std::uint32_t i = 0U; i < impl->retireCount; ++i)
        {
            FreeBytes(allocator, impl->retireList[i].ptr, impl->retireList[i].size, impl->retireList[i].alignment);
        }
        FreeBytes(allocator, impl->retireList, static_cast<std::size_t>(impl->retireCapacity) * sizeof(RetiredBuffer),
                  alignof(RetiredBuffer));
    }
    FreeBytes(allocator, impl->freeList, static_cast<std::size_t>(impl->slotCount) * sizeof(std::uint32_t),
              alignof(std::uint32_t));
    FreeBytes(allocator, impl->cacheKeys, static_cast<std::size_t>(impl->cacheCapacity) * sizeof(std::uint32_t),
              alignof(std::uint32_t));
    FreeBytes(allocator, impl->eventQueue, static_cast<std::size_t>(impl->eventCapacity) * sizeof(std::uint32_t),
              alignof(std::uint32_t));
    if (impl->assetRoot != nullptr)
    {
        FreeBytes(allocator, impl->assetRoot, std::strlen(impl->assetRoot) + 1U, alignof(char));
    }
    delete impl;
}
} // namespace

Core::Result<ResourceManager> ResourceManager::Create(const ResourceConfig& config) noexcept
{
    if (config.assetRoot == nullptr || config.assetRoot[0] == '\0' || config.maxResourceCount == 0U ||
        config.maxFileSizeBytes == 0U)
    {
        return MakeResourceError(ResourceError::InvalidArgument);
    }

    Impl* impl = new (std::nothrow) Impl();
    if (impl == nullptr)
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    impl->allocator = config.allocator != nullptr ? config.allocator : &impl->fallbackAllocator;
    impl->logger = config.logger;
    impl->config = config;
    impl->config.allocator = impl->allocator;
    impl->slotCount = config.maxResourceCount;
    impl->cacheCapacity = NextPowerOfTwo(config.maxResourceCount * 2U);
    impl->eventCapacity = config.maxResourceCount;
    impl->retireCapacity = 16U;

    Core::Result<Platform::Utf8String> rootResult =
        Platform::FileSystem::NormalizePath(config.assetRoot, impl->allocator);
    if (rootResult.HasError())
    {
        DestroyImpl(impl);
        return MapPlatformError(rootResult.GetError());
    }
    Platform::Utf8String normalizedRoot = std::move(rootResult.Value());
    if (!Platform::FileSystem::IsAbsolutePath(std::string_view{normalizedRoot.CStr(), normalizedRoot.Size()}))
    {
        Core::Result<Platform::Utf8String> cwdResult =
            Platform::FileSystem::GetCurrentWorkingDirectory(impl->allocator);
        if (cwdResult.HasError())
        {
            DestroyImpl(impl);
            return MapPlatformError(cwdResult.GetError());
        }
        Core::Result<Platform::Utf8String> joinedRoot = Platform::FileSystem::JoinPath(
            std::string_view{cwdResult.Value().CStr(), cwdResult.Value().Size()},
            std::string_view{normalizedRoot.CStr(), normalizedRoot.Size()}, impl->allocator);
        if (joinedRoot.HasError())
        {
            DestroyImpl(impl);
            return MapPlatformError(joinedRoot.GetError());
        }
        normalizedRoot = std::move(joinedRoot.Value());
    }
    impl->assetRoot =
        DuplicateCString(*impl->allocator, std::string_view{normalizedRoot.CStr(), normalizedRoot.Size()});
    if (impl->assetRoot == nullptr)
    {
        DestroyImpl(impl);
        return MakeResourceError(ResourceError::OutOfMemory);
    }

    Core::Result<Platform::FileStat> rootStat = Platform::FileSystem::QueryFileStat(impl->assetRoot);
    if (rootStat.HasError() || !rootStat.Value().exists || !rootStat.Value().isDirectory)
    {
        DestroyImpl(impl);
        return MakeResourceError(ResourceError::InvalidArgument);
    }

    Core::Allocator& allocator = *impl->allocator;
    impl->slots = static_cast<ResourceSlot*>(AllocateBytes(
        allocator, static_cast<std::size_t>(impl->slotCount) * sizeof(ResourceSlot), alignof(ResourceSlot)));
    impl->freeList = static_cast<std::uint32_t*>(AllocateBytes(
        allocator, static_cast<std::size_t>(impl->slotCount) * sizeof(std::uint32_t), alignof(std::uint32_t)));
    impl->cacheKeys = static_cast<std::uint32_t*>(AllocateBytes(
        allocator, static_cast<std::size_t>(impl->cacheCapacity) * sizeof(std::uint32_t), alignof(std::uint32_t)));
    impl->eventQueue = static_cast<std::uint32_t*>(AllocateBytes(
        allocator, static_cast<std::size_t>(impl->eventCapacity) * sizeof(std::uint32_t), alignof(std::uint32_t)));
    impl->retireList = static_cast<RetiredBuffer*>(AllocateBytes(
        allocator, static_cast<std::size_t>(impl->retireCapacity) * sizeof(RetiredBuffer), alignof(RetiredBuffer)));
    if (impl->slots == nullptr || impl->freeList == nullptr || impl->cacheKeys == nullptr ||
        impl->eventQueue == nullptr || impl->retireList == nullptr)
    {
        DestroyImpl(impl);
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    for (std::uint32_t i = 0U; i < impl->slotCount; ++i)
    {
        impl->slots[i] = ResourceSlot{};
        impl->slots[i].generation = 1U;
        impl->freeList[i] = impl->slotCount - 1U - i;
    }
    impl->freeCount = impl->slotCount;
    for (std::uint32_t i = 0U; i < impl->cacheCapacity; ++i)
    {
        impl->cacheKeys[i] = kCacheEmpty;
    }
    impl->initialized = true;

    ResourceManager manager;
    manager.m_impl = impl;
    return manager;
}

ResourceManager::~ResourceManager() noexcept
{
    Shutdown();
}

ResourceManager::ResourceManager(ResourceManager&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

ResourceManager& ResourceManager::operator=(ResourceManager&& other) noexcept
{
    if (this != &other)
    {
        Shutdown();
        m_impl = other.m_impl;
        other.m_impl = nullptr;
    }
    return *this;
}

void ResourceManager::Shutdown() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    DestroyImpl(m_impl);
    m_impl = nullptr;
}

bool ResourceManager::IsInitialized() const noexcept
{
    return m_impl != nullptr && m_impl->initialized;
}

Core::Result<BlobHandle> ResourceManager::LoadBlob(std::string_view virtualPath) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    Core::Result<std::uint32_t> loaded =
        LoadByteAsset(*m_impl, ResourceKind::Blob, 'B', virtualPath, ShaderStageHint::Unknown, false);
    if (loaded.HasError())
    {
        LogResourceFailure(*m_impl, "LoadBlob", virtualPath, loaded.GetError());
        return loaded.GetError();
    }
    const ResourceSlot& slot = m_impl->slots[loaded.Value()];
    return BlobHandle::Pack(loaded.Value(), slot.generation);
}

Core::Result<ShaderHandle> ResourceManager::LoadShader(std::string_view virtualPath, ShaderStageHint stageHint) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    Core::Result<std::uint32_t> loaded =
        LoadByteAsset(*m_impl, ResourceKind::Shader, 'S', virtualPath, stageHint, true);
    if (loaded.HasError())
    {
        LogResourceFailure(*m_impl, "LoadShader", virtualPath, loaded.GetError());
        return loaded.GetError();
    }
    const ResourceSlot& slot = m_impl->slots[loaded.Value()];
    return ShaderHandle::Pack(loaded.Value(), slot.generation);
}

Core::Result<ImageHandle> ResourceManager::LoadImage(std::string_view virtualPath,
                                                     const ImageLoadOptions& options) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    Core::Result<std::uint32_t> loaded = LoadImageAsset(*m_impl, virtualPath, options, true);
    if (loaded.HasError())
    {
        LogResourceFailure(*m_impl, "LoadImage", virtualPath, loaded.GetError());
        return loaded.GetError();
    }
    const ResourceSlot& slot = m_impl->slots[loaded.Value()];
    return ImageHandle::Pack(loaded.Value(), slot.generation);
}

Core::Result<ModelHandle> ResourceManager::LoadModel(std::string_view virtualPath) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    Core::Result<std::uint32_t> loaded = LoadModelAsset(*m_impl, virtualPath);
    if (loaded.HasError())
    {
        LogResourceFailure(*m_impl, "LoadModel", virtualPath, loaded.GetError());
        return loaded.GetError();
    }
    const ResourceSlot& slot = m_impl->slots[loaded.Value()];
    return ModelHandle::Pack(loaded.Value(), slot.generation);
}

Core::Result<void> ResourceManager::AddRef(BlobHandle handle) noexcept
{
    return AddRefHandle(m_impl, ResourceKind::Blob, handle);
}

Core::Result<void> ResourceManager::AddRef(ShaderHandle handle) noexcept
{
    return AddRefHandle(m_impl, ResourceKind::Shader, handle);
}

Core::Result<void> ResourceManager::AddRef(ImageHandle handle) noexcept
{
    return AddRefHandle(m_impl, ResourceKind::Image, handle);
}

Core::Result<void> ResourceManager::AddRef(ModelHandle handle) noexcept
{
    return AddRefHandle(m_impl, ResourceKind::Model, handle);
}

Core::Result<void> ResourceManager::ReloadBlob(BlobHandle handle) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    return ReloadByteAsset(*m_impl, ResourceKind::Blob, handle.Index(), handle.Generation());
}

Core::Result<void> ResourceManager::ReloadShader(ShaderHandle handle) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    return ReloadByteAsset(*m_impl, ResourceKind::Shader, handle.Index(), handle.Generation());
}

Core::Result<void> ResourceManager::ReloadImage(ImageHandle handle) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Image, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    if (slot->imageEmbedded)
    {
        return MakeResourceError(ResourceError::InvalidArgument);
    }

    std::byte* encoded = nullptr;
    std::size_t encodedSize = 0U;
    const Core::Result<void> readResult = ReadAssetBytes(*m_impl, slot->absolutePath, encoded, encodedSize);
    if (readResult.HasError())
    {
        return readResult.GetError();
    }
    const ImageLoadOptions options{.forceRgba = slot->imageForceRgba, .srgb = slot->imageSrgb};
    Core::Result<DecodedImage> decoded =
        DecodeImageFromMemory(AllocatorOf(*m_impl), encoded, encodedSize, options, m_impl->config);
    FreeBytes(AllocatorOf(*m_impl), encoded, encodedSize);
    if (decoded.HasError())
    {
        return decoded.GetError();
    }
    DecodedImage image = decoded.Value();
    const std::uint64_t newTotal = m_impl->stats.totalCpuBytes - slot->cpuBytes + image.sizeBytes;
    if (newTotal > m_impl->config.maxTotalCpuBytes)
    {
        ReleaseDecodedImage(AllocatorOf(*m_impl), image);
        ++m_impl->stats.loadFailureCount;
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    if (!EnsureRetireCapacity(*m_impl, 1U))
    {
        ReleaseDecodedImage(AllocatorOf(*m_impl), image);
        ++m_impl->stats.loadFailureCount;
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    (void)PushRetire(*m_impl, slot->bytes, slot->byteCount, alignof(std::byte));
    if (m_impl->stats.totalCpuBytes >= slot->cpuBytes)
    {
        m_impl->stats.totalCpuBytes -= slot->cpuBytes;
    }
    slot->bytes = image.pixels;
    slot->byteCount = image.sizeBytes;
    slot->cpuBytes = image.sizeBytes;
    slot->imageFormat = image.format;
    slot->imageWidth = image.width;
    slot->imageHeight = image.height;
    slot->imageChannels = image.channels;
    slot->imageRowPitchBytes = image.rowPitchBytes;
    image.pixels = nullptr;
    image.sizeBytes = 0U;
    m_impl->stats.totalCpuBytes += slot->cpuBytes;
    ++slot->contentVersion;
    const std::uint64_t raw = (static_cast<std::uint64_t>(slot->generation) << 32U) | handle.Index();
    EnqueueEvent(*m_impl, handle.Index(), ResourceEventType::Reloaded, slot->contentVersion, raw);
    return Core::Result<void>::Ok();
}

Core::Result<void> ResourceManager::ReloadModel(ModelHandle handle) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    return ReloadModelAsset(*m_impl, handle.Index(), handle.Generation());
}

Core::Result<void> ResourceManager::UnloadBlob(BlobHandle handle) noexcept
{
    return UnloadHandle(m_impl, ResourceKind::Blob, handle);
}

Core::Result<void> ResourceManager::UnloadShader(ShaderHandle handle) noexcept
{
    return UnloadHandle(m_impl, ResourceKind::Shader, handle);
}

Core::Result<void> ResourceManager::UnloadImage(ImageHandle handle) noexcept
{
    return UnloadHandle(m_impl, ResourceKind::Image, handle);
}

Core::Result<void> ResourceManager::UnloadModel(ModelHandle handle) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Model, handle.Index(), handle.Generation());
    if (slot == nullptr || slot->refCount == 0U)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    --slot->refCount;
    if (slot->refCount == 0U)
    {
        std::uint32_t retireNeeded = CountSlotRetireEntries(*slot);
        if (!CountLastRefImageRetireEntries(*m_impl, slot->textureDependencies, slot->textureDependencyCount,
                                            retireNeeded) ||
            !EnsureRetireCapacity(*m_impl, retireNeeded))
        {
            ++slot->refCount;
            return MakeResourceError(ResourceError::OutOfMemory);
        }
        ImageHandle* dependencies = slot->textureDependencies;
        const std::uint32_t dependencyCount = slot->textureDependencyCount;
        const Core::Result<void> unloaded = UnloadLiveSlot(*m_impl, *slot, handle.Index());
        if (unloaded.HasError())
        {
            ++slot->refCount;
            return unloaded.GetError();
        }
        // UnloadLiveSlot retires the dependency array but leaves the handles readable until FlushRetired.
        // Retire capacity for both the model and all last-ref textures was reserved before committing state.
        const Core::Result<void> released = ReleaseImageHandleList(*m_impl, dependencies, dependencyCount);
        MJQ_ASSERT(released.HasValue(), "Pre-reserved retire capacity must allow releasing model textures.");
        (void)released;
    }
    return Core::Result<void>::Ok();
}

Core::Result<BlobView> ResourceManager::GetBlob(BlobHandle handle) const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    const ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Blob, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    return BlobView{.data = slot->bytes,
                    .sizeBytes = slot->byteCount,
                    .contentVersion = slot->contentVersion,
                    .virtualPath = slot->virtualPath};
}

Core::Result<ShaderView> ResourceManager::GetShader(ShaderHandle handle) const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    const ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Shader, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    return ShaderView{.format = slot->shaderFormat,
                      .stage = slot->shaderStage,
                      .data = slot->bytes,
                      .sizeBytes = slot->byteCount,
                      .contentVersion = slot->contentVersion,
                      .virtualPath = slot->virtualPath};
}

Core::Result<ImageView> ResourceManager::GetImage(ImageHandle handle) const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    const ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Image, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    return ImageView{.format = slot->imageFormat,
                     .width = slot->imageWidth,
                     .height = slot->imageHeight,
                     .channels = slot->imageChannels,
                     .rowPitchBytes = slot->imageRowPitchBytes,
                     .isSrgb = slot->imageSrgb,
                     .isEmbedded = slot->imageEmbedded,
                     .pixels = slot->bytes,
                     .sizeBytes = slot->byteCount,
                     .contentVersion = slot->contentVersion,
                     .virtualPath = slot->virtualPath};
}

Core::Result<ModelView> ResourceManager::GetModel(ModelHandle handle) const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return MakeResourceError(ResourceError::NotInitialized);
    }
    const ResourceSlot* slot = FindLiveSlot(*m_impl, ResourceKind::Model, handle.Index(), handle.Generation());
    if (slot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidHandle);
    }
    return ModelView{.vertices = slot->vertices,
                     .vertexCount = slot->vertexCount,
                     .indices = slot->indices,
                     .indexCount = slot->indexCount,
                     .primitives = slot->primitives,
                     .primitiveCount = slot->primitiveCount,
                     .materials = slot->materials,
                     .materialCount = slot->materialCount,
                     .nodes = slot->nodes,
                     .nodeCount = slot->nodeCount,
                     .textureDependencies = slot->textureDependencies,
                     .textureDependencyCount = slot->textureDependencyCount,
                     .bounds = slot->bounds,
                     .contentVersion = slot->contentVersion,
                     .virtualPath = slot->virtualPath};
}

bool ResourceManager::IsValid(BlobHandle handle) const noexcept
{
    return IsValidHandle(m_impl, ResourceKind::Blob, handle);
}

bool ResourceManager::IsValid(ShaderHandle handle) const noexcept
{
    return IsValidHandle(m_impl, ResourceKind::Shader, handle);
}

bool ResourceManager::IsValid(ImageHandle handle) const noexcept
{
    return IsValidHandle(m_impl, ResourceKind::Image, handle);
}

bool ResourceManager::IsValid(ModelHandle handle) const noexcept
{
    return IsValidHandle(m_impl, ResourceKind::Model, handle);
}

ResourceState ResourceManager::GetState(BlobHandle handle) const noexcept
{
    return GetHandleState(m_impl, ResourceKind::Blob, handle);
}

ResourceState ResourceManager::GetState(ShaderHandle handle) const noexcept
{
    return GetHandleState(m_impl, ResourceKind::Shader, handle);
}

ResourceState ResourceManager::GetState(ImageHandle handle) const noexcept
{
    return GetHandleState(m_impl, ResourceKind::Image, handle);
}

ResourceState ResourceManager::GetState(ModelHandle handle) const noexcept
{
    return GetHandleState(m_impl, ResourceKind::Model, handle);
}

ResourceStats ResourceManager::GetStats() const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return ResourceStats{};
    }
    return m_impl->stats;
}

std::size_t ResourceManager::DrainEvents(ResourceEvent* outEvents, std::size_t capacity) noexcept
{
    if (m_impl == nullptr || !m_impl->initialized || outEvents == nullptr || capacity == 0U)
    {
        return 0U;
    }
    std::size_t written = 0U;
    SpinLock(m_impl->eventLock);
    while (written < capacity && m_impl->eventCount > 0U)
    {
        const std::uint32_t slotIndex = m_impl->eventQueue[m_impl->eventHead];
        m_impl->eventHead = (m_impl->eventHead + 1U) % m_impl->eventCapacity;
        --m_impl->eventCount;
        ResourceSlot& slot = m_impl->slots[slotIndex];
        outEvents[written] = ResourceEvent{.type = slot.pendingType,
                                           .handle = MakeGenericHandle(slot.kind, slot.pendingRaw),
                                           .contentVersion = slot.pendingVersion};
        slot.pendingQueued = false;
        ++written;
    }
    SpinUnlock(m_impl->eventLock);
    return written;
}

std::size_t ResourceManager::GetPendingEventCount() const noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return 0U;
    }
    SpinLock(m_impl->eventLock);
    const std::size_t count = m_impl->eventCount;
    SpinUnlock(m_impl->eventLock);
    return count;
}

void ResourceManager::FlushRetired() noexcept
{
    if (m_impl == nullptr || !m_impl->initialized)
    {
        return;
    }
    Core::Allocator& allocator = AllocatorOf(*m_impl);
    for (std::uint32_t i = 0U; i < m_impl->retireCount; ++i)
    {
        FreeBytes(allocator, m_impl->retireList[i].ptr, m_impl->retireList[i].size, m_impl->retireList[i].alignment);
    }
    m_impl->retireCount = 0U;
    m_impl->stats.retiredCpuBytes = 0U;
    RecycleDrainedSlots(*m_impl);
}
} // namespace MJQ::Resource
