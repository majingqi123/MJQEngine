#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Platform/FileSystem.h>
#include <MJQ/Resource/ResourceError.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "ModelDecoder.h"

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4100)
#pragma warning(disable : 4244)
#pragma warning(disable : 4245)
#pragma warning(disable : 4456)
#pragma warning(disable : 4701)
#endif

#define CGLTF_IMPLEMENTATION
#include <cgltf.h>

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace MJQ::Resource
{
namespace
{
struct CgltfAllocHeader
{
    std::size_t size = 0U;
};

struct CgltfIoContext
{
    Core::Allocator* allocator = nullptr;
    const char* assetRoot = nullptr;
    const char* modelDirectory = nullptr;
    std::uint64_t maxFileSizeBytes = 0U;
    ResourceError lastError = ResourceError::InternalFailure;
};

[[nodiscard]] void* CgltfAlloc(void* user, cgltf_size size) noexcept
{
    auto* context = static_cast<CgltfIoContext*>(user);
    if (context == nullptr || context->allocator == nullptr || size == 0U)
    {
        return nullptr;
    }
    const std::size_t total = sizeof(CgltfAllocHeader) + static_cast<std::size_t>(size);
    void* raw = AllocateBytes(*context->allocator, total, alignof(CgltfAllocHeader));
    if (raw == nullptr)
    {
        context->lastError = ResourceError::OutOfMemory;
        return nullptr;
    }
    auto* header = static_cast<CgltfAllocHeader*>(raw);
    header->size = total;
    return static_cast<void*>(header + 1);
}

void CgltfFree(void* user, void* ptr) noexcept
{
    auto* context = static_cast<CgltfIoContext*>(user);
    if (context == nullptr || context->allocator == nullptr || ptr == nullptr)
    {
        return;
    }
    auto* header = static_cast<CgltfAllocHeader*>(ptr) - 1;
    FreeBytes(*context->allocator, header, header->size, alignof(CgltfAllocHeader));
}

[[nodiscard]] char NormalizePathChar(char ch) noexcept
{
    if (ch == '\\')
    {
        return '/';
    }
    return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
}

[[nodiscard]] bool PathIsWithinRootLocal(std::string_view root, std::string_view absolute) noexcept
{
    if (absolute.size() < root.size())
    {
        return false;
    }
    for (std::size_t i = 0U; i < root.size(); ++i)
    {
        if (NormalizePathChar(root[i]) != NormalizePathChar(absolute[i]))
        {
            return false;
        }
    }
    return absolute.size() == root.size() || root.empty() || NormalizePathChar(root.back()) == '/' ||
           NormalizePathChar(absolute[root.size()]) == '/';
}

[[nodiscard]] std::string_view RelativeVirtualFromRoot(std::string_view root, std::string_view absolute) noexcept
{
    if (absolute.size() < root.size())
    {
        return {};
    }
    std::string_view relative = absolute.substr(root.size());
    while (!relative.empty() && (relative.front() == '/' || relative.front() == '\\'))
    {
        relative.remove_prefix(1U);
    }
    return relative;
}

[[nodiscard]] bool LooksLikeRejectedUri(std::string_view path) noexcept
{
    if (path.find("://") != std::string_view::npos || Platform::FileSystem::IsAbsolutePath(path))
    {
        return true;
    }
    if (path.size() >= 2U && path[1] == ':')
    {
        return true;
    }
    return path.size() >= 2U && ((path[0] == '/' && path[1] == '/') || (path[0] == '\\' && path[1] == '\\'));
}

[[nodiscard]] Core::Result<ResolvedVirtualPath> ResolveRelativeUnderRoot(CgltfIoContext& context,
                                                                         std::string_view absolute) noexcept
{
    if (!PathIsWithinRootLocal(context.assetRoot, absolute))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }
    const std::string_view relative = RelativeVirtualFromRoot(context.assetRoot, absolute);
    if (relative.empty())
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }
    return ResolveVirtualPath(*context.allocator, context.assetRoot, relative, false);
}

[[nodiscard]] Core::Result<ResolvedVirtualPath> ResolveCgltfExternalUri(CgltfIoContext& context,
                                                                        const char* uri) noexcept
{
    if (context.allocator == nullptr || uri == nullptr || context.assetRoot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    char decoded[4096]{};
    std::size_t decodedSize = 0U;
    const Core::Result<void> decodeResult = DecodePercentEncoding(uri, decoded, sizeof(decoded), decodedSize);
    if (decodeResult.HasError())
    {
        return decodeResult.GetError();
    }
    const std::string_view decodedPath{decoded, decodedSize};
    if (LooksLikeRejectedUri(decodedPath))
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }

    const char* baseDirectory = context.modelDirectory != nullptr ? context.modelDirectory : context.assetRoot;
    Core::Result<Platform::Utf8String> joined =
        Platform::FileSystem::JoinPath(baseDirectory, decodedPath, context.allocator);
    if (joined.HasError())
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    return ResolveRelativeUnderRoot(context, std::string_view{joined.Value().CStr(), joined.Value().Size()});
}

[[nodiscard]] Core::Result<ResolvedVirtualPath> ResolveCgltfFileReadPath(CgltfIoContext& context,
                                                                         const char* path) noexcept
{
    // cgltf v1.15 combines gltf_path with the buffer URI and percent-decodes the URI tail
    // before calling file.read, so this callback typically receives an absolute path.
    if (context.allocator == nullptr || path == nullptr || context.assetRoot == nullptr)
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    const std::string_view incoming{path};
    if (incoming.find("://") != std::string_view::npos)
    {
        return MakeResourceError(ResourceError::PathEscapeDenied);
    }

    Core::Result<Platform::Utf8String> normalized = Platform::FileSystem::NormalizePath(incoming, context.allocator);
    if (normalized.HasError())
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    const std::string_view normalizedView{normalized.Value().CStr(), normalized.Value().Size()};
    if (Platform::FileSystem::IsAbsolutePath(normalizedView))
    {
        return ResolveRelativeUnderRoot(context, normalizedView);
    }

    const char* baseDirectory = context.modelDirectory != nullptr ? context.modelDirectory : context.assetRoot;
    Core::Result<Platform::Utf8String> joined =
        Platform::FileSystem::JoinPath(baseDirectory, normalizedView, context.allocator);
    if (joined.HasError())
    {
        return MakeResourceError(ResourceError::InvalidPath);
    }
    return ResolveRelativeUnderRoot(context, std::string_view{joined.Value().CStr(), joined.Value().Size()});
}

[[nodiscard]] ResourceError MapCgltfResolveError(const Core::Error& error) noexcept
{
    if (error.code == ToErrorCode(ResourceError::OutOfMemory))
    {
        return ResourceError::OutOfMemory;
    }
    if (error.code == ToErrorCode(ResourceError::InvalidPath) ||
        error.code == ToErrorCode(ResourceError::InvalidArgument))
    {
        return ResourceError::InvalidPath;
    }
    return ResourceError::PathEscapeDenied;
}

cgltf_result CgltfFileRead(const cgltf_memory_options* memoryOptions, const cgltf_file_options* fileOptions,
                           const char* path, cgltf_size* size, void** data) noexcept
{
    auto* context = fileOptions != nullptr ? static_cast<CgltfIoContext*>(fileOptions->user_data) : nullptr;
    if (context == nullptr || path == nullptr || size == nullptr || data == nullptr)
    {
        return cgltf_result_invalid_options;
    }

    Core::Result<ResolvedVirtualPath> resolved = ResolveCgltfFileReadPath(*context, path);
    if (resolved.HasError())
    {
        context->lastError = MapCgltfResolveError(resolved.GetError());
        return cgltf_result_io_error;
    }
    ResolvedVirtualPath resolvedPath = resolved.Value();
    const std::string_view absolute{resolvedPath.absolute, std::strlen(resolvedPath.absolute)};

    Core::Result<Platform::FileStat> statResult = Platform::FileSystem::QueryFileStat(absolute);
    if (statResult.HasError() || !statResult.Value().exists || statResult.Value().isDirectory)
    {
        ReleaseResolvedPath(*context->allocator, resolvedPath);
        context->lastError = ResourceError::FileNotFound;
        return cgltf_result_file_not_found;
    }
    if (statResult.Value().sizeBytes > context->maxFileSizeBytes)
    {
        ReleaseResolvedPath(*context->allocator, resolvedPath);
        context->lastError = ResourceError::AssetTooLarge;
        return cgltf_result_io_error;
    }

    Core::Result<Platform::ByteBuffer> readResult = Platform::FileSystem::ReadFileBytes(absolute, context->allocator);
    ReleaseResolvedPath(*context->allocator, resolvedPath);
    if (readResult.HasError())
    {
        context->lastError = ResourceError::IoFailure;
        return cgltf_result_io_error;
    }
    Platform::ByteBuffer buffer = std::move(readResult.Value());
    void* allocated = CgltfAlloc(context, buffer.Size() == 0U ? 1U : buffer.Size());
    if (allocated == nullptr)
    {
        return cgltf_result_out_of_memory;
    }
    if (buffer.Size() > 0U)
    {
        std::memcpy(allocated, buffer.Data(), buffer.Size());
    }
    *data = allocated;
    *size = buffer.Size();
    (void)memoryOptions;
    return cgltf_result_success;
}

void CgltfFileRelease(const cgltf_memory_options* memoryOptions, const cgltf_file_options* fileOptions,
                      void* data) noexcept
{
    auto* context = fileOptions != nullptr ? static_cast<CgltfIoContext*>(fileOptions->user_data) : nullptr;
    CgltfFree(context, data);
    (void)memoryOptions;
}

[[nodiscard]] const cgltf_accessor* FindAttribute(const cgltf_primitive& primitive, cgltf_attribute_type type,
                                                  cgltf_int index) noexcept
{
    return cgltf_find_accessor(&primitive, type, index);
}

[[nodiscard]] Core::Math::Mat4 Mat4FromColumnMajor(const cgltf_float* values) noexcept
{
    Core::Math::Mat4 matrix{};
    for (std::uint32_t col = 0U; col < 4U; ++col)
    {
        matrix.columns[col] = Core::Math::Vec4{values[col * 4U + 0U], values[col * 4U + 1U], values[col * 4U + 2U],
                                               values[col * 4U + 3U]};
    }
    return matrix;
}

[[nodiscard]] Core::Math::Mat4 ConvertHandedness(const Core::Math::Mat4& matrix) noexcept
{
    Core::Math::Mat4 converted = matrix;
    converted.At(0, 2) = -converted.At(0, 2);
    converted.At(1, 2) = -converted.At(1, 2);
    converted.At(2, 0) = -converted.At(2, 0);
    converted.At(2, 1) = -converted.At(2, 1);
    converted.At(2, 3) = -converted.At(2, 3);
    converted.At(3, 2) = -converted.At(3, 2);
    return converted;
}

[[nodiscard]] float LinearDeterminant(const Core::Math::Mat4& matrix) noexcept
{
    const float a00 = matrix.At(0, 0);
    const float a01 = matrix.At(0, 1);
    const float a02 = matrix.At(0, 2);
    const float a10 = matrix.At(1, 0);
    const float a11 = matrix.At(1, 1);
    const float a12 = matrix.At(1, 2);
    const float a20 = matrix.At(2, 0);
    const float a21 = matrix.At(2, 1);
    const float a22 = matrix.At(2, 2);
    return a00 * (a11 * a22 - a12 * a21) - a01 * (a10 * a22 - a12 * a20) + a02 * (a10 * a21 - a11 * a20);
}

void ComputeSmoothNormals(ModelVertex* vertices, std::uint32_t vertexCount, const std::uint32_t* indices,
                          std::uint32_t indexCount) noexcept
{
    for (std::uint32_t i = 0U; i < vertexCount; ++i)
    {
        vertices[i].normal = Core::Math::Vec3::Zero();
    }
    for (std::uint32_t i = 0U; i + 2U < indexCount; i += 3U)
    {
        const std::uint32_t i0 = indices[i];
        const std::uint32_t i1 = indices[i + 1U];
        const std::uint32_t i2 = indices[i + 2U];
        if (i0 >= vertexCount || i1 >= vertexCount || i2 >= vertexCount)
        {
            continue;
        }
        const Core::Math::Vec3& p0 = vertices[i0].position;
        const Core::Math::Vec3& p1 = vertices[i1].position;
        const Core::Math::Vec3& p2 = vertices[i2].position;
        const Core::Math::Vec3 face = Core::Math::Cross(p1 - p0, p2 - p0);
        vertices[i0].normal = vertices[i0].normal + face;
        vertices[i1].normal = vertices[i1].normal + face;
        vertices[i2].normal = vertices[i2].normal + face;
    }
    for (std::uint32_t i = 0U; i < vertexCount; ++i)
    {
        const Core::Math::Vec3 normalized = Core::Math::Normalize(vertices[i].normal);
        vertices[i].normal =
            Core::Math::LengthSquared(normalized) <= Core::Math::kEpsilon ? Core::Math::Vec3::UnitY() : normalized;
    }
}

[[nodiscard]] std::int32_t TextureImageIndex(const cgltf_data& data, const cgltf_texture_view& view) noexcept
{
    if (view.texture == nullptr || view.texture->image == nullptr)
    {
        return -1;
    }
    return static_cast<std::int32_t>(view.texture->image - data.images);
}

[[nodiscard]] bool EnsureCapacity(Core::Allocator& allocator, void*& data, std::uint32_t& capacity, std::uint32_t count,
                                  std::uint32_t required, std::size_t elementSize, std::size_t alignment) noexcept
{
    if (required <= capacity)
    {
        return true;
    }
    std::uint32_t newCapacity = capacity == 0U ? 8U : capacity;
    while (newCapacity < required)
    {
        newCapacity *= 2U;
    }
    void* grown = AllocateBytes(allocator, static_cast<std::size_t>(newCapacity) * elementSize, alignment);
    if (grown == nullptr)
    {
        return false;
    }
    if (data != nullptr)
    {
        std::memcpy(grown, data, static_cast<std::size_t>(count) * elementSize);
        FreeBytes(allocator, data, static_cast<std::size_t>(capacity) * elementSize, alignment);
    }
    data = grown;
    capacity = newCapacity;
    return true;
}

[[nodiscard]] bool ShrinkToCount(Core::Allocator& allocator, void*& data, std::uint32_t& capacity, std::uint32_t count,
                                 std::size_t elementSize, std::size_t alignment) noexcept
{
    if (data == nullptr || count == capacity)
    {
        return true;
    }
    if (count == 0U)
    {
        FreeBytes(allocator, data, static_cast<std::size_t>(capacity) * elementSize, alignment);
        data = nullptr;
        capacity = 0U;
        return true;
    }
    void* shrunk = AllocateBytes(allocator, static_cast<std::size_t>(count) * elementSize, alignment);
    if (shrunk == nullptr)
    {
        return false;
    }
    std::memcpy(shrunk, data, static_cast<std::size_t>(count) * elementSize);
    FreeBytes(allocator, data, static_cast<std::size_t>(capacity) * elementSize, alignment);
    data = shrunk;
    capacity = count;
    return true;
}
} // namespace

Core::Result<DecodedModel> DecodeGltfModel(Core::Allocator& allocator, std::string_view assetRoot,
                                           std::string_view modelVirtualPath, const std::byte* bytes,
                                           std::size_t sizeBytes, const ResourceConfig& config,
                                           ModelTextureRequest*& textures, std::uint32_t& textureCount) noexcept
{
    textures = nullptr;
    textureCount = 0U;
    if (bytes == nullptr || sizeBytes == 0U)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }

    CgltfIoContext io{};
    io.allocator = &allocator;
    char* assetRootCopy = DuplicateCString(allocator, assetRoot);
    if (assetRootCopy == nullptr)
    {
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    io.assetRoot = assetRootCopy;
    io.maxFileSizeBytes = config.maxFileSizeBytes;
    char* modelDirectoryCopy = nullptr;

    cgltf_options options{};
    options.memory.alloc_func = &CgltfAlloc;
    options.memory.free_func = &CgltfFree;
    options.memory.user_data = &io;
    options.file.read = &CgltfFileRead;
    options.file.release = &CgltfFileRelease;
    options.file.user_data = &io;

    cgltf_data* data = nullptr;
    const cgltf_result parseResult = cgltf_parse(&options, bytes, sizeBytes, &data);
    if (parseResult != cgltf_result_success || data == nullptr)
    {
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(io.lastError == ResourceError::InternalFailure ? ResourceError::DecodeFailed
                                                                                : io.lastError);
    }
    if (data->extensions_required_count > 0U)
    {
        cgltf_free(data);
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::UnsupportedFormat);
    }

    Core::Result<Platform::Utf8String> modelAbsolute =
        Platform::FileSystem::JoinPath(assetRoot, modelVirtualPath, &allocator);
    if (modelAbsolute.HasError())
    {
        cgltf_free(data);
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::InvalidPath);
    }
    Core::Result<Platform::Utf8String> modelDirectory = Platform::FileSystem::GetParentPath(
        std::string_view{modelAbsolute.Value().CStr(), modelAbsolute.Value().Size()}, &allocator);
    if (modelDirectory.HasError())
    {
        cgltf_free(data);
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::InvalidPath);
    }
    modelDirectoryCopy =
        DuplicateCString(allocator, std::string_view{modelDirectory.Value().CStr(), modelDirectory.Value().Size()});
    if (modelDirectoryCopy == nullptr)
    {
        cgltf_free(data);
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    io.modelDirectory = modelDirectoryCopy;

    const cgltf_result buffersResult = cgltf_load_buffers(&options, data, modelAbsolute.Value().CStr());
    if (buffersResult != cgltf_result_success)
    {
        cgltf_free(data);
        FreeBytes(allocator, modelDirectoryCopy, std::strlen(modelDirectoryCopy) + 1U, alignof(char));
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(io.lastError == ResourceError::InternalFailure ? ResourceError::DecodeFailed
                                                                                : io.lastError);
    }
    if (cgltf_validate(data) != cgltf_result_success)
    {
        cgltf_free(data);
        FreeBytes(allocator, modelDirectoryCopy, std::strlen(modelDirectoryCopy) + 1U, alignof(char));
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    if (data->nodes_count > config.maxModelNodeCount)
    {
        cgltf_free(data);
        FreeBytes(allocator, modelDirectoryCopy, std::strlen(modelDirectoryCopy) + 1U, alignof(char));
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(ResourceError::AssetTooLarge);
    }

    DecodedModel model{};
    auto fail = [&](ResourceError error) noexcept -> Core::Result<DecodedModel>
    {
        if (textures != nullptr)
        {
            for (std::uint32_t i = 0U; i < textureCount; ++i)
            {
                if (textures[i].virtualPath != nullptr)
                {
                    FreeBytes(allocator, textures[i].virtualPath, std::strlen(textures[i].virtualPath) + 1U,
                              alignof(char));
                }
                if (textures[i].embeddedBytes != nullptr)
                {
                    FreeBytes(allocator, const_cast<std::byte*>(textures[i].embeddedBytes), textures[i].embeddedSize);
                }
            }
            FreeBytes(allocator, textures, data->images_count * sizeof(ModelTextureRequest),
                      alignof(ModelTextureRequest));
            textures = nullptr;
            textureCount = 0U;
        }
        ReleaseDecodedModel(allocator, model);
        cgltf_free(data);
        FreeBytes(allocator, modelDirectoryCopy, std::strlen(modelDirectoryCopy) + 1U, alignof(char));
        FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
        return MakeResourceError(error);
    };

    if (data->images_count > 0U)
    {
        textures = static_cast<ModelTextureRequest*>(
            AllocateBytes(allocator, data->images_count * sizeof(ModelTextureRequest), alignof(ModelTextureRequest)));
        if (textures == nullptr)
        {
            return fail(ResourceError::OutOfMemory);
        }
        for (cgltf_size i = 0; i < data->images_count; ++i)
        {
            textures[i] = ModelTextureRequest{};
        }
    }

    for (cgltf_size imageIndex = 0; imageIndex < data->images_count; ++imageIndex)
    {
        const cgltf_image& image = data->images[imageIndex];
        ModelTextureRequest& request = textures[textureCount];
        request = ModelTextureRequest{};
        request.imageIndex = static_cast<std::uint32_t>(imageIndex);
        request.srgb = false;
        ++textureCount;
        if (image.buffer_view != nullptr && image.buffer_view->buffer != nullptr &&
            image.buffer_view->buffer->data != nullptr)
        {
            if (image.buffer_view->size == 0U)
            {
                return fail(ResourceError::DecodeFailed);
            }
            const auto* src =
                static_cast<const std::byte*>(image.buffer_view->buffer->data) + image.buffer_view->offset;
            request.embedded = true;
            request.embeddedSize = image.buffer_view->size;
            auto* copy = static_cast<std::byte*>(AllocateBytes(allocator, request.embeddedSize));
            if (copy == nullptr)
            {
                return fail(ResourceError::OutOfMemory);
            }
            std::memcpy(copy, src, request.embeddedSize);
            request.embeddedBytes = copy;
            request.virtualPath = DuplicateCString(allocator, modelVirtualPath);
        }
        else if (image.uri != nullptr && std::strncmp(image.uri, "data:", 5) == 0)
        {
            const char* comma = std::strchr(image.uri, ',');
            if (comma == nullptr)
            {
                return fail(ResourceError::DecodeFailed);
            }
            const char* base64 = comma + 1;
            std::size_t base64Length = std::strlen(base64);
            while (base64Length > 0U && (base64[base64Length - 1U] == '=' || base64[base64Length - 1U] == '\n' ||
                                         base64[base64Length - 1U] == '\r'))
            {
                --base64Length;
            }
            const std::size_t decodedSize = (base64Length * 3U) / 4U;
            void* decoded = nullptr;
            if (decodedSize == 0U ||
                cgltf_load_buffer_base64(&options, decodedSize, base64, &decoded) != cgltf_result_success)
            {
                return fail(ResourceError::DecodeFailed);
            }
            auto* copy = static_cast<std::byte*>(AllocateBytes(allocator, decodedSize));
            if (copy == nullptr)
            {
                CgltfFree(&io, decoded);
                return fail(ResourceError::OutOfMemory);
            }
            std::memcpy(copy, decoded, decodedSize);
            CgltfFree(&io, decoded);
            request.embedded = true;
            request.embeddedBytes = copy;
            request.embeddedSize = decodedSize;
            request.virtualPath = DuplicateCString(allocator, modelVirtualPath);
        }
        else if (image.uri != nullptr)
        {
            Core::Result<ResolvedVirtualPath> resolvedImage = ResolveCgltfExternalUri(io, image.uri);
            if (resolvedImage.HasError())
            {
                if (resolvedImage.GetError().code == ToErrorCode(ResourceError::InvalidPath))
                {
                    return fail(ResourceError::InvalidPath);
                }
                if (resolvedImage.GetError().code == ToErrorCode(ResourceError::OutOfMemory))
                {
                    return fail(ResourceError::OutOfMemory);
                }
                return fail(ResourceError::PathEscapeDenied);
            }
            request.embedded = false;
            request.virtualPath =
                DuplicateCString(allocator, std::string_view{resolvedImage.Value().normalized,
                                                             std::strlen(resolvedImage.Value().normalized)});
            ReleaseResolvedPath(allocator, resolvedImage.Value());
        }
        else
        {
            return fail(ResourceError::DecodeFailed);
        }
        if (request.virtualPath == nullptr)
        {
            return fail(ResourceError::OutOfMemory);
        }
    }

    std::uint32_t vertexCapacity = 0U;
    std::uint32_t indexCapacity = 0U;
    std::uint32_t primitiveCapacity = 0U;
    auto* meshFirst = static_cast<std::uint32_t*>(
        AllocateBytes(allocator, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t)));
    auto* meshCount = static_cast<std::uint32_t*>(
        AllocateBytes(allocator, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t)));
    if ((data->meshes_count > 0U && (meshFirst == nullptr || meshCount == nullptr)))
    {
        FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        return fail(ResourceError::OutOfMemory);
    }

    for (cgltf_size meshIndex = 0; meshIndex < data->meshes_count; ++meshIndex)
    {
        meshFirst[meshIndex] = model.primitiveCount;
        const cgltf_mesh& mesh = data->meshes[meshIndex];
        for (cgltf_size primIndex = 0; primIndex < mesh.primitives_count; ++primIndex)
        {
            const cgltf_primitive& primitive = mesh.primitives[primIndex];
            if (primitive.type != cgltf_primitive_type_triangles)
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::UnsupportedFormat);
            }
            if (primitive.has_draco_mesh_compression)
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::UnsupportedFormat);
            }
            const cgltf_accessor* position = FindAttribute(primitive, cgltf_attribute_type_position, 0);
            if (position == nullptr || position->count == 0U)
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::DecodeFailed);
            }
            const std::uint32_t vertexCount = static_cast<std::uint32_t>(position->count);
            if (model.vertexCount + vertexCount > config.maxModelVertexCount)
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::AssetTooLarge);
            }
            if (!EnsureCapacity(allocator, reinterpret_cast<void*&>(model.vertices), vertexCapacity, model.vertexCount,
                                model.vertexCount + vertexCount, sizeof(ModelVertex), alignof(ModelVertex)))
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::OutOfMemory);
            }
            model.vertexCapacity = vertexCapacity;

            const cgltf_accessor* normal = FindAttribute(primitive, cgltf_attribute_type_normal, 0);
            const cgltf_accessor* tangent = FindAttribute(primitive, cgltf_attribute_type_tangent, 0);
            const cgltf_accessor* texcoord = FindAttribute(primitive, cgltf_attribute_type_texcoord, 0);
            if ((normal != nullptr && normal->count != position->count) ||
                (tangent != nullptr && tangent->count != position->count) ||
                (texcoord != nullptr && texcoord->count != position->count))
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::DecodeFailed);
            }
            const std::uint32_t firstVertex = model.vertexCount;
            for (std::uint32_t v = 0U; v < vertexCount; ++v)
            {
                ModelVertex vertex{};
                float values[4]{};
                cgltf_accessor_read_float(position, v, values, 3);
                vertex.position = Core::Math::Vec3{values[0], values[1], -values[2]};
                if (normal != nullptr)
                {
                    cgltf_accessor_read_float(normal, v, values, 3);
                    vertex.normal = Core::Math::Vec3{values[0], values[1], -values[2]};
                }
                if (tangent != nullptr)
                {
                    cgltf_accessor_read_float(tangent, v, values, 4);
                    vertex.tangent = Core::Math::Vec4{values[0], values[1], -values[2], -values[3]};
                }
                else
                {
                    vertex.tangent = Core::Math::Vec4{1.0F, 0.0F, 0.0F, 1.0F};
                }
                if (texcoord != nullptr)
                {
                    cgltf_accessor_read_float(texcoord, v, values, 2);
                    vertex.uv0 = Core::Math::Vec2{values[0], values[1]};
                }
                model.vertices[model.vertexCount] = vertex;
                ++model.vertexCount;
            }

            std::uint32_t localIndexCount = 0U;
            if (primitive.indices != nullptr)
            {
                localIndexCount = static_cast<std::uint32_t>(primitive.indices->count);
            }
            else
            {
                localIndexCount = vertexCount;
            }
            if (localIndexCount % 3U != 0U || model.indexCount + localIndexCount > config.maxModelIndexCount)
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(model.indexCount + localIndexCount > config.maxModelIndexCount
                                ? ResourceError::AssetTooLarge
                                : ResourceError::DecodeFailed);
            }
            if (!EnsureCapacity(allocator, reinterpret_cast<void*&>(model.indices), indexCapacity, model.indexCount,
                                model.indexCount + localIndexCount, sizeof(std::uint32_t), alignof(std::uint32_t)))
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::OutOfMemory);
            }
            model.indexCapacity = indexCapacity;
            const std::uint32_t firstIndex = model.indexCount;
            if (primitive.indices != nullptr)
            {
                for (std::uint32_t i = 0U; i < localIndexCount; ++i)
                {
                    const cgltf_size unpacked = cgltf_accessor_read_index(primitive.indices, i);
                    if (unpacked >= vertexCount)
                    {
                        FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t),
                                  alignof(std::uint32_t));
                        FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t),
                                  alignof(std::uint32_t));
                        return fail(ResourceError::DecodeFailed);
                    }
                    model.indices[model.indexCount] = static_cast<std::uint32_t>(unpacked);
                    ++model.indexCount;
                }
            }
            else
            {
                for (std::uint32_t i = 0U; i < localIndexCount; ++i)
                {
                    model.indices[model.indexCount] = i;
                    ++model.indexCount;
                }
            }
            for (std::uint32_t i = 0U; i + 2U < localIndexCount; i += 3U)
            {
                const std::uint32_t tmp = model.indices[firstIndex + i + 1U];
                model.indices[firstIndex + i + 1U] = model.indices[firstIndex + i + 2U];
                model.indices[firstIndex + i + 2U] = tmp;
            }
            if (normal == nullptr)
            {
                ComputeSmoothNormals(model.vertices + firstVertex, vertexCount, model.indices + firstIndex,
                                     localIndexCount);
            }

            MeshPrimitiveView primitiveView{};
            primitiveView.firstVertex = firstVertex;
            primitiveView.vertexCount = vertexCount;
            primitiveView.firstIndex = firstIndex;
            primitiveView.indexCount = localIndexCount;
            primitiveView.materialIndex =
                primitive.material != nullptr ? static_cast<std::int32_t>(primitive.material - data->materials) : -1;
            primitiveView.localBounds = Core::Math::Aabb::Empty();
            for (std::uint32_t v = 0U; v < vertexCount; ++v)
            {
                primitiveView.localBounds.Expand(model.vertices[firstVertex + v].position);
            }
            if (!EnsureCapacity(allocator, reinterpret_cast<void*&>(model.primitives), primitiveCapacity,
                                model.primitiveCount, model.primitiveCount + 1U, sizeof(MeshPrimitiveView),
                                alignof(MeshPrimitiveView)))
            {
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::OutOfMemory);
            }
            model.primitiveCapacity = primitiveCapacity;
            model.primitives[model.primitiveCount] = primitiveView;
            ++model.primitiveCount;
        }
        meshCount[meshIndex] = model.primitiveCount - meshFirst[meshIndex];
    }

    model.materialCount = static_cast<std::uint32_t>(data->materials_count);
    if (model.materialCount > 0U)
    {
        model.materials = static_cast<MaterialDataView*>(
            AllocateBytes(allocator, model.materialCount * sizeof(MaterialDataView), alignof(MaterialDataView)));
        model.materialTextures = static_cast<MaterialTextureIndices*>(AllocateBytes(
            allocator, model.materialCount * sizeof(MaterialTextureIndices), alignof(MaterialTextureIndices)));
        if (model.materials == nullptr || model.materialTextures == nullptr)
        {
            FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
            FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
            return fail(ResourceError::OutOfMemory);
        }
        for (std::uint32_t i = 0U; i < model.materialCount; ++i)
        {
            const cgltf_material& src = data->materials[i];
            MaterialDataView material{};
            material.baseColorFactor = Core::Math::Vec4{1.0F, 1.0F, 1.0F, 1.0F};
            material.metallicFactor = 1.0F;
            material.roughnessFactor = 1.0F;
            material.alphaCutoff = 0.5F;
            if (src.has_pbr_metallic_roughness)
            {
                material.baseColorFactor = Core::Math::Vec4{
                    src.pbr_metallic_roughness.base_color_factor[0], src.pbr_metallic_roughness.base_color_factor[1],
                    src.pbr_metallic_roughness.base_color_factor[2], src.pbr_metallic_roughness.base_color_factor[3]};
                material.metallicFactor = src.pbr_metallic_roughness.metallic_factor;
                material.roughnessFactor = src.pbr_metallic_roughness.roughness_factor;
                model.materialTextures[i].baseColor =
                    TextureImageIndex(*data, src.pbr_metallic_roughness.base_color_texture);
                model.materialTextures[i].metallicRoughness =
                    TextureImageIndex(*data, src.pbr_metallic_roughness.metallic_roughness_texture);
            }
            else
            {
                model.materialTextures[i] = MaterialTextureIndices{};
            }
            material.emissiveFactor =
                Core::Math::Vec3{src.emissive_factor[0], src.emissive_factor[1], src.emissive_factor[2]};
            material.alphaCutoff = src.alpha_cutoff;
            material.doubleSided = src.double_sided != 0;
            if (src.alpha_mode == cgltf_alpha_mode_mask)
            {
                material.alphaMode = AlphaMode::Mask;
            }
            else if (src.alpha_mode == cgltf_alpha_mode_blend)
            {
                material.alphaMode = AlphaMode::Blend;
            }
            model.materialTextures[i].normal = TextureImageIndex(*data, src.normal_texture);
            model.materialTextures[i].occlusion = TextureImageIndex(*data, src.occlusion_texture);
            model.materialTextures[i].emissive = TextureImageIndex(*data, src.emissive_texture);
            model.materials[i] = material;
        }
    }

    const cgltf_node** roots = nullptr;
    cgltf_size rootCount = 0U;
    if (data->scene != nullptr)
    {
        roots = const_cast<const cgltf_node**>(data->scene->nodes);
        rootCount = data->scene->nodes_count;
    }
    else if (data->scenes_count > 0U)
    {
        roots = const_cast<const cgltf_node**>(data->scenes[0].nodes);
        rootCount = data->scenes[0].nodes_count;
    }

    auto* order = static_cast<cgltf_size*>(AllocateBytes(
        allocator, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(cgltf_size), alignof(cgltf_size)));
    auto* parentMap = static_cast<std::int32_t*>(AllocateBytes(
        allocator, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::int32_t), alignof(std::int32_t)));
    auto* visited = static_cast<std::uint8_t*>(AllocateBytes(
        allocator, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::uint8_t), alignof(std::uint8_t)));
    if (order == nullptr || parentMap == nullptr || visited == nullptr)
    {
        FreeBytes(allocator, order, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(cgltf_size),
                  alignof(cgltf_size));
        FreeBytes(allocator, parentMap, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::int32_t),
                  alignof(std::int32_t));
        FreeBytes(allocator, visited, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::uint8_t),
                  alignof(std::uint8_t));
        FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        return fail(ResourceError::OutOfMemory);
    }
    for (cgltf_size i = 0; i < data->nodes_count; ++i)
    {
        parentMap[i] = -1;
        visited[i] = 0U;
    }

    std::uint32_t orderCount = 0U;
    auto enqueueNode = [&](cgltf_size nodeIndex, std::int32_t parentOut) noexcept
    {
        if (nodeIndex < data->nodes_count && visited[nodeIndex] == 0U && orderCount < data->nodes_count)
        {
            visited[nodeIndex] = 1U;
            order[orderCount] = nodeIndex;
            parentMap[nodeIndex] = parentOut;
            ++orderCount;
        }
    };

    if (roots != nullptr)
    {
        for (cgltf_size i = 0; i < rootCount; ++i)
        {
            enqueueNode(static_cast<cgltf_size>(roots[i] - data->nodes), -1);
        }
    }
    else
    {
        for (cgltf_size i = 0; i < data->nodes_count; ++i)
        {
            if (data->nodes[i].parent == nullptr)
            {
                enqueueNode(i, -1);
            }
        }
    }
    for (std::uint32_t cursor = 0U; cursor < orderCount; ++cursor)
    {
        const cgltf_node& node = data->nodes[order[cursor]];
        for (cgltf_size child = 0; child < node.children_count; ++child)
        {
            enqueueNode(static_cast<cgltf_size>(node.children[child] - data->nodes), static_cast<std::int32_t>(cursor));
        }
    }

    model.nodeCount = orderCount;
    if (model.nodeCount > 0U)
    {
        model.nodes = static_cast<ModelNodeView*>(
            AllocateBytes(allocator, model.nodeCount * sizeof(ModelNodeView), alignof(ModelNodeView)));
        model.nodeNames =
            static_cast<char**>(AllocateBytes(allocator, model.nodeCount * sizeof(char*), alignof(char*)));
        if (model.nodes == nullptr || model.nodeNames == nullptr)
        {
            FreeBytes(allocator, order, data->nodes_count * sizeof(cgltf_size), alignof(cgltf_size));
            FreeBytes(allocator, parentMap, data->nodes_count * sizeof(std::int32_t), alignof(std::int32_t));
            FreeBytes(allocator, visited, data->nodes_count * sizeof(std::uint8_t), alignof(std::uint8_t));
            FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
            FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
            return fail(ResourceError::OutOfMemory);
        }
        for (std::uint32_t i = 0U; i < model.nodeCount; ++i)
        {
            model.nodeNames[i] = nullptr;
        }
        for (std::uint32_t i = 0U; i < model.nodeCount; ++i)
        {
            const cgltf_node& src = data->nodes[order[i]];
            cgltf_float local[16]{};
            cgltf_node_transform_local(&src, local);
            ModelNodeView node{};
            node.parentIndex = parentMap[order[i]];
            node.localTransform = ConvertHandedness(Mat4FromColumnMajor(local));
            node.hasNegativeScale = LinearDeterminant(node.localTransform) < 0.0F;
            if (src.mesh != nullptr)
            {
                const cgltf_size meshIndex = static_cast<cgltf_size>(src.mesh - data->meshes);
                node.firstPrimitive = meshFirst[meshIndex];
                node.primitiveCount = meshCount[meshIndex];
            }
            const char* name = src.name != nullptr ? src.name : "";
            model.nodeNames[i] = DuplicateCString(allocator, name);
            if (model.nodeNames[i] == nullptr)
            {
                FreeBytes(allocator, order, data->nodes_count * sizeof(cgltf_size), alignof(cgltf_size));
                FreeBytes(allocator, parentMap, data->nodes_count * sizeof(std::int32_t), alignof(std::int32_t));
                FreeBytes(allocator, visited, data->nodes_count * sizeof(std::uint8_t), alignof(std::uint8_t));
                FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
                return fail(ResourceError::OutOfMemory);
            }
            node.name = model.nodeNames[i];
            model.nodes[i] = node;
        }
    }

    if (!ShrinkToCount(allocator, reinterpret_cast<void*&>(model.vertices), model.vertexCapacity, model.vertexCount,
                       sizeof(ModelVertex), alignof(ModelVertex)) ||
        !ShrinkToCount(allocator, reinterpret_cast<void*&>(model.indices), model.indexCapacity, model.indexCount,
                       sizeof(std::uint32_t), alignof(std::uint32_t)) ||
        !ShrinkToCount(allocator, reinterpret_cast<void*&>(model.primitives), model.primitiveCapacity,
                       model.primitiveCount, sizeof(MeshPrimitiveView), alignof(MeshPrimitiveView)))
    {
        FreeBytes(allocator, order, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(cgltf_size),
                  alignof(cgltf_size));
        FreeBytes(allocator, parentMap, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::int32_t),
                  alignof(std::int32_t));
        FreeBytes(allocator, visited, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::uint8_t),
                  alignof(std::uint8_t));
        FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
        return fail(ResourceError::OutOfMemory);
    }

    model.bounds = Core::Math::Aabb::Empty();
    for (std::uint32_t i = 0U; i < model.vertexCount; ++i)
    {
        model.bounds.Expand(model.vertices[i].position);
    }
    model.cpuBytes = static_cast<std::uint64_t>(model.vertexCount) * sizeof(ModelVertex) +
                     static_cast<std::uint64_t>(model.indexCount) * sizeof(std::uint32_t) +
                     static_cast<std::uint64_t>(model.primitiveCount) * sizeof(MeshPrimitiveView) +
                     static_cast<std::uint64_t>(model.materialCount) * sizeof(MaterialDataView) +
                     static_cast<std::uint64_t>(model.nodeCount) * sizeof(ModelNodeView);
    if (model.nodeNames != nullptr)
    {
        model.cpuBytes += static_cast<std::uint64_t>(model.nodeCount) * sizeof(char*);
        for (std::uint32_t i = 0U; i < model.nodeCount; ++i)
        {
            if (model.nodeNames[i] != nullptr)
            {
                model.cpuBytes += std::strlen(model.nodeNames[i]) + 1U;
            }
        }
    }

    FreeBytes(allocator, order, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(cgltf_size),
              alignof(cgltf_size));
    FreeBytes(allocator, parentMap, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::int32_t),
              alignof(std::int32_t));
    FreeBytes(allocator, visited, (data->nodes_count == 0U ? 1U : data->nodes_count) * sizeof(std::uint8_t),
              alignof(std::uint8_t));
    FreeBytes(allocator, meshFirst, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
    FreeBytes(allocator, meshCount, data->meshes_count * sizeof(std::uint32_t), alignof(std::uint32_t));
    cgltf_free(data);
    FreeBytes(allocator, modelDirectoryCopy, std::strlen(modelDirectoryCopy) + 1U, alignof(char));
    FreeBytes(allocator, assetRootCopy, std::strlen(assetRootCopy) + 1U, alignof(char));
    return model;
}
} // namespace MJQ::Resource
