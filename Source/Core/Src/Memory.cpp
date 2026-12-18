#include <MJQ/Core/Memory.h>

#include <MJQ/Core/Types.h>

#include <cstdint>
#include <new>

namespace MJQ::Core
{
namespace
{
[[nodiscard]] bool IsAlignedPointer(const void* ptr, std::size_t alignment) noexcept
{
    if (ptr == nullptr || !IsPowerOfTwo(alignment))
    {
        return false;
    }
    const auto address = reinterpret_cast<std::uintptr_t>(ptr);
    return (address & (alignment - 1U)) == 0U;
}
} // namespace

void* SystemAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    if (size == 0U || !IsPowerOfTwo(alignment))
    {
        return nullptr;
    }
    const std::size_t effectiveAlignment = alignment < alignof(void*) ? alignof(void*) : alignment;
    return ::operator new(size, std::align_val_t{effectiveAlignment}, std::nothrow);
}

void SystemAllocator::Deallocate(void* ptr, std::size_t /*size*/, std::size_t alignment) noexcept
{
    if (ptr == nullptr)
    {
        return;
    }
    const std::size_t effectiveAlignment = alignment < alignof(void*) ? alignof(void*) : alignment;
    ::operator delete(ptr, std::align_val_t{effectiveAlignment});
}

LinearAllocator::LinearAllocator(void* externalBuffer, std::size_t capacityBytes) noexcept
    : m_buffer(static_cast<std::byte*>(externalBuffer)), m_capacity(externalBuffer != nullptr ? capacityBytes : 0U)
{
}

LinearAllocator::LinearAllocator(Allocator& parentAllocator, std::size_t capacityBytes,
                                 std::size_t bufferAlignment) noexcept
    : m_parentAllocator(&parentAllocator), m_bufferAlignment(bufferAlignment)
{
    if (capacityBytes > 0U && IsPowerOfTwo(bufferAlignment))
    {
        m_buffer = static_cast<std::byte*>(parentAllocator.Allocate(capacityBytes, bufferAlignment));
        if (m_buffer != nullptr)
        {
            m_capacity = capacityBytes;
        }
    }
}

LinearAllocator::~LinearAllocator() noexcept
{
    if (m_parentAllocator != nullptr && m_buffer != nullptr)
    {
        m_parentAllocator->Deallocate(m_buffer, m_capacity, m_bufferAlignment);
    }
    m_buffer = nullptr;
    m_parentAllocator = nullptr;
    m_capacity = 0U;
    m_offset = 0U;
}

void* LinearAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    if (m_buffer == nullptr || size == 0U || !IsPowerOfTwo(alignment))
    {
        return nullptr;
    }

    const auto baseAddress = reinterpret_cast<std::uintptr_t>(m_buffer);
    const std::uintptr_t currentAddress = baseAddress + m_offset;
    const std::uintptr_t alignedAddress = AlignUp(currentAddress, alignment);
    const std::size_t alignedOffset = static_cast<std::size_t>(alignedAddress - baseAddress);

    if (alignedOffset > m_capacity || size > (m_capacity - alignedOffset))
    {
        return nullptr;
    }

    m_offset = alignedOffset + size;
    return m_buffer + alignedOffset;
}

void LinearAllocator::Deallocate(void* /*ptr*/, std::size_t /*size*/, std::size_t /*alignment*/) noexcept {}

void LinearAllocator::Reset() noexcept
{
    m_offset = 0U;
}

bool LinearAllocator::IsValid() const noexcept
{
    return m_buffer != nullptr && m_capacity > 0U;
}

std::size_t LinearAllocator::GetCapacity() const noexcept
{
    return m_capacity;
}

std::size_t LinearAllocator::GetUsedBytes() const noexcept
{
    return m_offset;
}

std::size_t LinearAllocator::GetRemainingBytes() const noexcept
{
    return m_capacity - m_offset;
}

PoolAllocator::PoolAllocator(void* externalBuffer, std::size_t bufferBytes, std::size_t blockSize,
                             std::size_t blockAlignment) noexcept
    : m_blockSize(blockSize), m_blockAlignment(blockAlignment)
{
    if (externalBuffer == nullptr || blockSize < sizeof(FreeNode) || !IsPowerOfTwo(blockAlignment) ||
        blockAlignment < alignof(void*) || !IsAlignedPointer(externalBuffer, blockAlignment))
    {
        return;
    }

    const std::size_t stride = AlignUp(blockSize, blockAlignment);
    if (stride == 0U || bufferBytes < stride)
    {
        return;
    }

    m_buffer = static_cast<std::byte*>(externalBuffer);
    m_bufferBytes = bufferBytes;
    m_blockStride = stride;
    m_blockCount = bufferBytes / stride;
    InitializeFreeList();
}

PoolAllocator::PoolAllocator(Allocator& parentAllocator, std::size_t blockCount, std::size_t blockSize,
                             std::size_t blockAlignment) noexcept
    : m_blockSize(blockSize), m_blockAlignment(blockAlignment)
{
    if (blockCount == 0U || blockSize < sizeof(FreeNode) || !IsPowerOfTwo(blockAlignment) ||
        blockAlignment < alignof(void*))
    {
        return;
    }

    const std::size_t stride = AlignUp(blockSize, blockAlignment);
    if (stride == 0U || blockCount > (static_cast<std::size_t>(-1) / stride))
    {
        return;
    }

    const std::size_t totalBytes = stride * blockCount;
    void* mem = parentAllocator.Allocate(totalBytes, blockAlignment);
    if (mem == nullptr)
    {
        return;
    }

    m_buffer = static_cast<std::byte*>(mem);
    m_parentAllocator = &parentAllocator;
    m_bufferBytes = totalBytes;
    m_blockStride = stride;
    m_blockCount = blockCount;
    InitializeFreeList();
}

PoolAllocator::~PoolAllocator() noexcept
{
    if (m_parentAllocator != nullptr && m_buffer != nullptr)
    {
        m_parentAllocator->Deallocate(m_buffer, m_bufferBytes, m_blockAlignment);
    }
    m_buffer = nullptr;
    m_parentAllocator = nullptr;
    m_freeHead = nullptr;
    m_bufferBytes = 0U;
    m_blockCount = 0U;
    m_usedBlocks = 0U;
}

void* PoolAllocator::Allocate(std::size_t size, std::size_t alignment) noexcept
{
    if (m_freeHead == nullptr || size == 0U || size > m_blockSize || !IsPowerOfTwo(alignment) ||
        alignment > m_blockAlignment)
    {
        return nullptr;
    }

    FreeNode* block = m_freeHead;
    m_freeHead = block->next;
    ++m_usedBlocks;
    return block;
}

void PoolAllocator::Deallocate(void* ptr, std::size_t /*size*/, std::size_t /*alignment*/) noexcept
{
    if (ptr == nullptr || m_buffer == nullptr || m_blockStride == 0U)
    {
        return;
    }

    const auto address = reinterpret_cast<std::uintptr_t>(ptr);
    const auto base = reinterpret_cast<std::uintptr_t>(m_buffer);
    const std::uintptr_t end = base + (m_blockCount * m_blockStride);
    if (address < base || address >= end || ((address - base) % m_blockStride) != 0U)
    {
        return;
    }

    auto* node = static_cast<FreeNode*>(ptr);
    node->next = m_freeHead;
    m_freeHead = node;
    if (m_usedBlocks > 0U)
    {
        --m_usedBlocks;
    }
}

void PoolAllocator::Reset() noexcept
{
    InitializeFreeList();
}

bool PoolAllocator::IsValid() const noexcept
{
    return m_buffer != nullptr && m_blockCount > 0U;
}

std::size_t PoolAllocator::GetBlockSize() const noexcept
{
    return m_blockSize;
}

std::size_t PoolAllocator::GetBlockAlignment() const noexcept
{
    return m_blockAlignment;
}

std::size_t PoolAllocator::GetBlockCount() const noexcept
{
    return m_blockCount;
}

std::size_t PoolAllocator::GetUsedBlockCount() const noexcept
{
    return m_usedBlocks;
}

void PoolAllocator::InitializeFreeList() noexcept
{
    m_freeHead = nullptr;
    m_usedBlocks = 0U;
    if (m_buffer == nullptr || m_blockCount == 0U || m_blockStride == 0U)
    {
        return;
    }

    for (std::size_t i = m_blockCount; i > 0U; --i)
    {
        const std::size_t offset = (i - 1U) * m_blockStride;
        auto* node = reinterpret_cast<FreeNode*>(m_buffer + offset);
        node->next = m_freeHead;
        m_freeHead = node;
    }
}
} // namespace MJQ::Core
