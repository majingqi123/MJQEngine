#include <MJQ/RHI/Device.h>
#include <MJQ/Renderer/RendererError.h>

#include <cstddef>
#include <cstdint>

#include "RenderGraphTransientPool.h"

namespace MJQ::Renderer
{
namespace
{
Core::Result<RHI::TextureHandle> DeviceCreateTexture(void* userData, const RHI::TextureDesc& desc) noexcept
{
    auto* device = static_cast<RHI::Device*>(userData);
    return device->CreateTexture(desc);
}

void DeviceDestroyTexture(void* userData, RHI::TextureHandle texture) noexcept
{
    auto* device = static_cast<RHI::Device*>(userData);
    device->DestroyTexture(texture);
}
} // namespace

RgPoolBackend MakeDevicePoolBackend(RHI::Device& device) noexcept
{
    return RgPoolBackend{
        .createTexture = &DeviceCreateTexture, .destroyTexture = &DeviceDestroyTexture, .userData = &device};
}

RenderGraphTransientPool::~RenderGraphTransientPool() noexcept
{
    Shutdown();
}

Core::Result<void> RenderGraphTransientPool::Initialize(Core::Allocator& allocator, const RgPoolBackend& backend,
                                                        const RgTransientPoolConfig& config) noexcept
{
    if (backend.createTexture == nullptr || backend.destroyTexture == nullptr || config.maxPooledTextures == 0U ||
        config.maxIdleFrames == 0U)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }
    if (m_slots != nullptr)
    {
        Shutdown();
    }

    const std::size_t bytes = sizeof(Slot) * static_cast<std::size_t>(config.maxPooledTextures);
    void* raw = allocator.Allocate(bytes, alignof(Slot));
    if (raw == nullptr)
    {
        return MakeRendererError(RendererError::OutOfMemory);
    }

    auto* slots = static_cast<Slot*>(raw);
    for (std::uint32_t i = 0U; i < config.maxPooledTextures; ++i)
    {
        slots[i] = Slot{};
    }

    m_allocator = &allocator;
    m_backend = backend;
    m_config = config;
    m_slots = slots;
    return Core::Result<void>::Ok();
}

void RenderGraphTransientPool::Shutdown() noexcept
{
    if (m_slots == nullptr)
    {
        return;
    }

    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        if (m_slots[i].occupied && m_slots[i].handle.IsValid() && m_backend.destroyTexture != nullptr)
        {
            m_backend.destroyTexture(m_backend.userData, m_slots[i].handle);
        }
        m_slots[i] = Slot{};
    }

    if (m_allocator != nullptr)
    {
        const std::size_t bytes = sizeof(Slot) * static_cast<std::size_t>(m_config.maxPooledTextures);
        m_allocator->Deallocate(m_slots, bytes, alignof(Slot));
    }

    m_slots = nullptr;
    m_allocator = nullptr;
    m_backend = RgPoolBackend{};
    m_config = RgTransientPoolConfig{};
}

Core::Result<RgAcquiredTexture> RenderGraphTransientPool::AcquireTexture(const RHI::TextureDesc& desc) noexcept
{
    if (m_slots == nullptr)
    {
        return MakeRendererError(RendererError::NotInitialized);
    }
    if (desc.width == 0U || desc.height == 0U || desc.mipLevels == 0U || desc.format == RHI::Format::Undefined)
    {
        return MakeRendererError(RendererError::InvalidArgument);
    }

    const RgTransientTextureKey key = MakeTransientTextureKey(desc);
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        Slot& slot = m_slots[i];
        if (slot.occupied && !slot.inUse && slot.key == key)
        {
            slot.inUse = true;
            slot.touchedThisFrame = true;
            slot.idleFrames = 0U;
            return RgAcquiredTexture{.poolSlot = i, .handle = slot.handle, .lastState = slot.lastState};
        }
    }

    std::uint32_t targetSlot = kInvalidRgPoolSlot;
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        if (!m_slots[i].occupied)
        {
            targetSlot = i;
            break;
        }
    }

    if (targetSlot == kInvalidRgPoolSlot)
    {
        std::uint32_t bestDifferent = kInvalidRgPoolSlot;
        std::uint32_t bestDifferentIdle = 0U;
        std::uint32_t bestAny = kInvalidRgPoolSlot;
        std::uint32_t bestAnyIdle = 0U;

        for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
        {
            const Slot& slot = m_slots[i];
            if (!slot.occupied || slot.inUse)
            {
                continue;
            }
            if (bestAny == kInvalidRgPoolSlot || slot.idleFrames > bestAnyIdle)
            {
                bestAny = i;
                bestAnyIdle = slot.idleFrames;
            }
            if (!(slot.key == key) && (bestDifferent == kInvalidRgPoolSlot || slot.idleFrames > bestDifferentIdle))
            {
                bestDifferent = i;
                bestDifferentIdle = slot.idleFrames;
            }
        }

        targetSlot = bestDifferent != kInvalidRgPoolSlot ? bestDifferent : bestAny;
        if (targetSlot == kInvalidRgPoolSlot)
        {
            return MakeRendererError(RendererError::CapacityExceeded);
        }

        if (m_slots[targetSlot].handle.IsValid())
        {
            m_backend.destroyTexture(m_backend.userData, m_slots[targetSlot].handle);
        }
        m_slots[targetSlot] = Slot{};
    }

    auto created = m_backend.createTexture(m_backend.userData, desc);
    if (!created || !created.Value().IsValid())
    {
        return MakeRendererError(RendererError::GpuResourceCreationFailed);
    }

    Slot& slot = m_slots[targetSlot];
    slot.key = key;
    slot.handle = created.Value();
    slot.lastState = RHI::ResourceState::Undefined;
    slot.idleFrames = 0U;
    slot.occupied = true;
    slot.inUse = true;
    slot.touchedThisFrame = true;
    return RgAcquiredTexture{.poolSlot = targetSlot, .handle = slot.handle, .lastState = slot.lastState};
}

void RenderGraphTransientPool::ReleaseFrameLeases() noexcept
{
    if (m_slots == nullptr)
    {
        return;
    }
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        m_slots[i].inUse = false;
    }
}

void RenderGraphTransientPool::SetSlotLastState(std::uint32_t poolSlot, RHI::ResourceState state) noexcept
{
    if (m_slots == nullptr || poolSlot >= m_config.maxPooledTextures)
    {
        return;
    }
    if (m_slots[poolSlot].occupied)
    {
        m_slots[poolSlot].lastState = state;
    }
}

void RenderGraphTransientPool::ResetTouchedSlotsToUndefined() noexcept
{
    if (m_slots == nullptr)
    {
        return;
    }
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        Slot& slot = m_slots[i];
        if (slot.touchedThisFrame)
        {
            slot.lastState = RHI::ResourceState::Undefined;
            slot.inUse = false;
            slot.touchedThisFrame = false;
        }
    }
}

void RenderGraphTransientPool::AdvanceFrame() noexcept
{
    if (m_slots == nullptr)
    {
        return;
    }
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        Slot& slot = m_slots[i];
        slot.inUse = false;
        if (!slot.occupied)
        {
            slot.touchedThisFrame = false;
            continue;
        }
        if (slot.touchedThisFrame)
        {
            slot.idleFrames = 0U;
            slot.touchedThisFrame = false;
            continue;
        }
        ++slot.idleFrames;
        if (slot.idleFrames >= m_config.maxIdleFrames)
        {
            if (slot.handle.IsValid())
            {
                m_backend.destroyTexture(m_backend.userData, slot.handle);
            }
            slot = Slot{};
        }
    }
}

bool RenderGraphTransientPool::IsInitialized() const noexcept
{
    return m_slots != nullptr;
}

std::uint32_t RenderGraphTransientPool::GetOccupiedSlotCount() const noexcept
{
    if (m_slots == nullptr)
    {
        return 0U;
    }
    std::uint32_t count = 0U;
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        if (m_slots[i].occupied)
        {
            ++count;
        }
    }
    return count;
}

std::uint32_t RenderGraphTransientPool::GetInUseSlotCount() const noexcept
{
    if (m_slots == nullptr)
    {
        return 0U;
    }
    std::uint32_t count = 0U;
    for (std::uint32_t i = 0U; i < m_config.maxPooledTextures; ++i)
    {
        if (m_slots[i].occupied && m_slots[i].inUse)
        {
            ++count;
        }
    }
    return count;
}

std::uint32_t RenderGraphTransientPool::GetMaxPooledTextures() const noexcept
{
    return m_config.maxPooledTextures;
}

RHI::ResourceState RenderGraphTransientPool::GetSlotLastState(std::uint32_t poolSlot) const noexcept
{
    if (m_slots == nullptr || poolSlot >= m_config.maxPooledTextures || !m_slots[poolSlot].occupied)
    {
        return RHI::ResourceState::Undefined;
    }
    return m_slots[poolSlot].lastState;
}
} // namespace MJQ::Renderer
