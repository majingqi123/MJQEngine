#pragma once

#include <MJQ/Core/Handle.h>

#include <cstdint>

namespace MJQ::Renderer
{
/**
 * @brief Phantom tag for procedural mesh handles.
 */
struct MeshTag
{
};

/**
 * @brief Phantom tag for custom material handles.
 */
struct MaterialTag
{
};

/**
 * @brief 64-bit generational handle identifying a procedural mesh owned by a RenderSystem.
 */
using MeshHandle = Core::Handle<MeshTag, std::uint64_t>;

/**
 * @brief 64-bit generational handle identifying a custom material owned by a RenderSystem.
 */
using MaterialHandle = Core::Handle<MaterialTag, std::uint64_t>;
} // namespace MJQ::Renderer
