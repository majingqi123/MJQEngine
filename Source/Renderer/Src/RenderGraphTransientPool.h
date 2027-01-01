#pragma once

#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/RHI/Barrier.h>
#include <MJQ/RHI/Resources.h>
#include <MJQ/RHI/RhiHandles.h>

#include <cstdint>

namespace MJQ::RHI
{
class Device;
}

namespace MJQ::Renderer
{
inline constexpr std::uint32_t kInvalidRgPoolSlot = 0xFFFFFFFFU;

struct RgTransientTextureKey
{
    std::uint32_t width = 0U;
    std::uint32_t height = 0U;
    std::uint32_t mipLevels = 1U;
    RHI::TextureDimension dimension = RHI::TextureDimension::Tex2D;
    RHI::Format format = RHI::Format::Undefined;
    RHI::TextureUsage usage = RHI::TextureUsage::Sampled;

    [[nodiscard]] bool operator==(const RgTransientTextureKey& other) const noexcept = default;
};

[[nodiscard]] inline RgTransientTextureKey MakeTransientTextureKey(const RHI::TextureDesc& desc) noexcept
{
    return RgTransientTextureKey{.width = desc.width,
                                 .height = desc.height,
                                 .mipLevels = desc.mipLevels,
                                 .dimension = desc.dimension,
                                 .format = desc.format,
                                 .usage = desc.usage};
}

using RgCreateTextureFn = Core::Result<RHI::TextureHandle> (*)(void* userData, const RHI::TextureDesc& desc) noexcept;
using RgDestroyTextureFn = void (*)(void* userData, RHI::TextureHandle texture) noexcept;

struct RgPoolBackend
{
    RgCreateTextureFn createTexture = nullptr;
    RgDestroyTextureFn destroyTexture = nullptr;
    void* userData = nullptr;
};

[[nodiscard]] RgPoolBackend MakeDevicePoolBackend(RHI::Device& device) noexcept;

struct RgTransientPoolConfig
{
    std::uint32_t maxPooledTextures = 32U;
    std::uint32_t maxIdleFrames = 4U;
};

struct RgAcquiredTexture
{
    std::uint32_t poolSlot = kInvalidRgPoolSlot;
    RHI::TextureHandle handle{};
    RHI::ResourceState lastState = RHI::ResourceState::Undefined;
};

class RenderGraphTransientPool
{
public:
    RenderGraphTransientPool() noexcept = default;
    ~RenderGraphTransientPool() noexcept;

    RenderGraphTransientPool(const RenderGraphTransientPool&) = delete;
    RenderGraphTransientPool& operator=(const RenderGraphTransientPool&) = delete;
    RenderGraphTransientPool(RenderGraphTransientPool&&) = delete;
    RenderGraphTransientPool& operator=(RenderGraphTransientPool&&) = delete;

    [[nodiscard]] Core::Result<void> Initialize(Core::Allocator& allocator, const RgPoolBackend& backend,
                                                const RgTransientPoolConfig& config = {}) noexcept;
    void Shutdown() noexcept;

    [[nodiscard]] Core::Result<RgAcquiredTexture> AcquireTexture(const RHI::TextureDesc& desc) noexcept;
    void ReleaseFrameLeases() noexcept;
    void SetSlotLastState(std::uint32_t poolSlot, RHI::ResourceState state) noexcept;
    // Intentionally clears touchedThisFrame so repeatedly failing frames do not pin idle textures indefinitely.
    void ResetTouchedSlotsToUndefined() noexcept;
    void AdvanceFrame() noexcept;

    [[nodiscard]] bool IsInitialized() const noexcept;
    [[nodiscard]] std::uint32_t GetOccupiedSlotCount() const noexcept;
    [[nodiscard]] std::uint32_t GetInUseSlotCount() const noexcept;
    [[nodiscard]] std::uint32_t GetMaxPooledTextures() const noexcept;
    [[nodiscard]] RHI::ResourceState GetSlotLastState(std::uint32_t poolSlot) const noexcept;

private:
    struct Slot
    {
        RgTransientTextureKey key{};
        RHI::TextureHandle handle{};
        RHI::ResourceState lastState = RHI::ResourceState::Undefined;
        std::uint32_t idleFrames = 0U;
        bool occupied = false;
        bool inUse = false;
        bool touchedThisFrame = false;
    };

    Core::Allocator* m_allocator = nullptr;
    RgPoolBackend m_backend{};
    RgTransientPoolConfig m_config{};
    Slot* m_slots = nullptr;
};
} // namespace MJQ::Renderer
