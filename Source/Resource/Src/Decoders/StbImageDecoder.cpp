#include <MJQ/Resource/ResourceError.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>

#include "ImageDecoder.h"

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4244)
#pragma warning(disable : 4245)
#pragma warning(disable : 4456)
#pragma warning(disable : 4457)
#pragma warning(disable : 4996)
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#include <stb_image.h>

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace MJQ::Resource
{
Core::Result<DecodedImage> DecodeImageFromMemory(Core::Allocator& allocator, const std::byte* bytes,
                                                 std::size_t sizeBytes, const ImageLoadOptions& options,
                                                 const ResourceConfig& config) noexcept
{
    if (bytes == nullptr || sizeBytes == 0U)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    if (sizeBytes > static_cast<std::size_t>(std::numeric_limits<int>::max()))
    {
        return MakeResourceError(ResourceError::AssetTooLarge);
    }

    const auto* encoded = reinterpret_cast<const stbi_uc*>(bytes);
    const int encodedSize = static_cast<int>(sizeBytes);
    int width = 0;
    int height = 0;
    int channelsInFile = 0;
    if (stbi_info_from_memory(encoded, encodedSize, &width, &height, &channelsInFile) == 0)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    if (width <= 0 || height <= 0 || channelsInFile <= 0)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }
    if (static_cast<std::uint32_t>(width) > config.maxImageDimension ||
        static_cast<std::uint32_t>(height) > config.maxImageDimension)
    {
        return MakeResourceError(ResourceError::AssetTooLarge);
    }
    const std::uint64_t pixelCount = static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height);
    if (pixelCount > config.maxImagePixels)
    {
        return MakeResourceError(ResourceError::AssetTooLarge);
    }

    const bool promoteToRgba = options.forceRgba || channelsInFile == 3;
    const int desiredChannels = promoteToRgba ? 4 : channelsInFile;
    if (desiredChannels < 1 || desiredChannels > 4)
    {
        return MakeResourceError(ResourceError::UnsupportedFormat);
    }

    int loadedWidth = 0;
    int loadedHeight = 0;
    int loadedChannels = 0;
    stbi_uc* decoded =
        stbi_load_from_memory(encoded, encodedSize, &loadedWidth, &loadedHeight, &loadedChannels, desiredChannels);
    if (decoded == nullptr)
    {
        return MakeResourceError(ResourceError::DecodeFailed);
    }

    DecodedImage image{};
    image.width = static_cast<std::uint32_t>(loadedWidth);
    image.height = static_cast<std::uint32_t>(loadedHeight);
    image.channels = static_cast<std::uint32_t>(desiredChannels);
    image.rowPitchBytes = image.width * image.channels;
    image.sizeBytes = static_cast<std::size_t>(image.rowPitchBytes) * static_cast<std::size_t>(image.height);
    if (image.channels == 1U)
    {
        image.format = ImagePixelFormat::R8Unorm;
    }
    else if (image.channels == 2U)
    {
        image.format = ImagePixelFormat::RG8Unorm;
    }
    else
    {
        image.format = options.srgb ? ImagePixelFormat::RGBA8Srgb : ImagePixelFormat::RGBA8Unorm;
    }

    image.pixels = static_cast<std::byte*>(AllocateBytes(allocator, image.sizeBytes));
    if (image.pixels == nullptr)
    {
        stbi_image_free(decoded);
        return MakeResourceError(ResourceError::OutOfMemory);
    }
    std::memcpy(image.pixels, decoded, image.sizeBytes);
    stbi_image_free(decoded);
    return image;
}
} // namespace MJQ::Resource
