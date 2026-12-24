#pragma once

#include <MJQ/Core/Handle.h>

#include <cstdint>

namespace MJQ::Resource
{
/**
 * @brief Phantom tag for raw byte-block handles.
 */
struct BlobTag
{
};

/**
 * @brief Phantom tag for shader byte-block handles.
 */
struct ShaderTag
{
};

/**
 * @brief Phantom tag for decoded image handles.
 */
struct ImageTag
{
};

/**
 * @brief Phantom tag for decoded model handles.
 */
struct ModelTag
{
};

using BlobHandle = Core::Handle<BlobTag, std::uint64_t>;
using ShaderHandle = Core::Handle<ShaderTag, std::uint64_t>;
using ImageHandle = Core::Handle<ImageTag, std::uint64_t>;
using ModelHandle = Core::Handle<ModelTag, std::uint64_t>;
} // namespace MJQ::Resource
