#pragma once

#include <MJQ/EngineExport.h>

#include <cstddef>

namespace MJQ::Core
{
/**
 * @brief Abstract memory allocator interface (zero-exception, explicit alignment).
 *
 * @note Thread safety: Thread safety is implementation-defined; see derived classes.
 * @note Errors: Allocate returns nullptr on failure; never throws.
 */
class MJQ_ENGINE_API Allocator
{
public:
    virtual ~Allocator() noexcept = default;

    Allocator(const Allocator&) = delete;
    Allocator& operator=(const Allocator&) = delete;
    Allocator(Allocator&&) = delete;
    Allocator& operator=(Allocator&&) = delete;

    /**
     * @brief Allocates a memory block of at least size bytes aligned to alignment.
     * @param size Byte count to allocate (must be > 0).
     * @param alignment Required alignment in bytes (must be a power of two).
     * @return Pointer to allocated memory, or nullptr if allocation fails or arguments are invalid.
     * @note Errors: Returns nullptr on failure; noexcept.
     */
    [[nodiscard]] virtual void* Allocate(std::size_t size,
                                         std::size_t alignment = alignof(std::max_align_t)) noexcept = 0;

    /**
     * @brief Deallocates a memory block previously returned by Allocate on the same allocator instance.
     * @param ptr Pointer previously returned by Allocate (nullptr is a safe no-op).
     * @param size Exact size passed to Allocate.
     * @param alignment Exact alignment passed to Allocate.
     * @pre ptr must be nullptr or have been allocated by this exact Allocator instance with matching size and
     *      alignment. Never pass pointers to std::free or global delete.
     * @note Errors: Never fails; noexcept.
     */
    virtual void Deallocate(void* ptr, std::size_t size,
                            std::size_t alignment = alignof(std::max_align_t)) noexcept = 0;

protected:
    Allocator() noexcept = default;
};

/**
 * @brief Thread-safe system heap allocator using non-throwing aligned C++17 allocation.
 */
class MJQ_ENGINE_API SystemAllocator final : public Allocator
{
public:
    SystemAllocator() noexcept = default;
    ~SystemAllocator() noexcept override = default;

    SystemAllocator(const SystemAllocator&) = delete;
    SystemAllocator& operator=(const SystemAllocator&) = delete;
    SystemAllocator(SystemAllocator&&) = delete;
    SystemAllocator& operator=(SystemAllocator&&) = delete;

    /**
     * @brief Allocates aligned memory from the system heap using std::nothrow.
     * @param size Byte count (> 0).
     * @param alignment Power-of-two alignment in bytes.
     * @return Aligned pointer, or nullptr on invalid arguments or out-of-memory.
     * @note Thread safety: Thread-safe.
     * @note Errors: Returns nullptr on failure; noexcept.
     */
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept override;

    /**
     * @brief Frees aligned memory previously allocated by this SystemAllocator.
     * @param ptr Pointer to free (nullptr is a no-op).
     * @param size Byte count passed to Allocate.
     * @param alignment Alignment passed to Allocate.
     * @note Thread safety: Thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    void Deallocate(void* ptr, std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept override;
};

/**
 * @brief Fast bump-pointer linear (arena) allocator for temporary or per-frame allocations.
 *
 * @note Deallocate is a no-op. Reset() rewinds the offset to 0 without invoking object destructors.
 * @note Thread safety: Not thread-safe; external synchronization is required.
 */
class MJQ_ENGINE_API LinearAllocator final : public Allocator
{
public:
    /**
     * @brief Constructs a LinearAllocator over a caller-owned external buffer.
     * @param externalBuffer Non-null backing buffer (not owned; must outlive this allocator).
     * @param capacityBytes Capacity of externalBuffer in bytes.
     * @pre externalBuffer must be valid for capacityBytes bytes and aligned at least to the maximum expected
     *      allocation alignment.
     */
    LinearAllocator(void* externalBuffer, std::size_t capacityBytes) noexcept;

    /**
     * @brief Constructs a LinearAllocator backed by a buffer allocated from parentAllocator.
     * @param parentAllocator Parent allocator (must outlive this allocator).
     * @param capacityBytes Capacity to allocate from parentAllocator in bytes.
     * @param bufferAlignment Alignment of the backing buffer (must be a power of two).
     */
    LinearAllocator(Allocator& parentAllocator, std::size_t capacityBytes,
                    std::size_t bufferAlignment = alignof(std::max_align_t)) noexcept;

    ~LinearAllocator() noexcept override;

    LinearAllocator(const LinearAllocator&) = delete;
    LinearAllocator& operator=(const LinearAllocator&) = delete;
    LinearAllocator(LinearAllocator&&) = delete;
    LinearAllocator& operator=(LinearAllocator&&) = delete;

    /**
     * @brief Allocates aligned memory by advancing the linear offset.
     * @param size Byte count (> 0).
     * @param alignment Power-of-two alignment in bytes.
     * @return Aligned pointer, or nullptr if invalid or remaining capacity is insufficient.
     * @note Thread safety: Not thread-safe.
     * @note Errors: Returns nullptr on failure; noexcept.
     */
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept override;

    /**
     * @brief No-op for linear allocators; individual blocks cannot be freed independently.
     * @param ptr Ignored.
     * @param size Ignored.
     * @param alignment Ignored.
     * @note Errors: Never fails; noexcept.
     */
    void Deallocate(void* ptr, std::size_t size, std::size_t alignment = alignof(std::max_align_t)) noexcept override;

    /**
     * @brief Rewinds the arena offset to zero without calling destructors on stored objects.
     * @note Errors: Never fails; noexcept.
     */
    void Reset() noexcept;

    /**
     * @brief Checks whether the linear allocator holds a valid backing buffer.
     * @return True if initialized with non-zero capacity.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsValid() const noexcept;

    /**
     * @brief Returns total capacity of the backing buffer in bytes.
     * @return Capacity in bytes.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetCapacity() const noexcept;

    /**
     * @brief Returns currently allocated byte offset.
     * @return Used bytes from the start of the buffer.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetUsedBytes() const noexcept;

    /**
     * @brief Returns remaining unallocated bytes in the arena.
     * @return Remaining capacity in bytes.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetRemainingBytes() const noexcept;

private:
    std::byte* m_buffer = nullptr;
    Allocator* m_parentAllocator = nullptr;
    std::size_t m_capacity = 0;
    std::size_t m_offset = 0;
    std::size_t m_bufferAlignment = alignof(std::max_align_t);
};

/**
 * @brief Fixed-size block pool allocator using an intrusive free list.
 *
 * @note Block size must be >= sizeof(void*) and block alignment must be a power of two >= alignof(void*).
 * @note Thread safety: Not thread-safe; external synchronization is required.
 */
class MJQ_ENGINE_API PoolAllocator final : public Allocator
{
public:
    /**
     * @brief Constructs a PoolAllocator over a caller-owned external buffer.
     * @param externalBuffer Non-null backing buffer (not owned; must outlive this allocator).
     * @param bufferBytes Total size of externalBuffer in bytes.
     * @param blockSize Size of each fixed block in bytes (>= sizeof(void*)).
     * @param blockAlignment Alignment of each block (power of two >= alignof(void*)).
     * @pre externalBuffer must be aligned to at least blockAlignment.
     */
    PoolAllocator(void* externalBuffer, std::size_t bufferBytes, std::size_t blockSize,
                  std::size_t blockAlignment = alignof(void*)) noexcept;

    /**
     * @brief Constructs a PoolAllocator backed by a buffer allocated from parentAllocator.
     * @param parentAllocator Parent allocator (must outlive this allocator).
     * @param blockCount Number of fixed blocks to allocate.
     * @param blockSize Size of each fixed block in bytes (>= sizeof(void*)).
     * @param blockAlignment Alignment of each block (power of two >= alignof(void*)).
     */
    PoolAllocator(Allocator& parentAllocator, std::size_t blockCount, std::size_t blockSize,
                  std::size_t blockAlignment = alignof(void*)) noexcept;

    ~PoolAllocator() noexcept override;

    PoolAllocator(const PoolAllocator&) = delete;
    PoolAllocator& operator=(const PoolAllocator&) = delete;
    PoolAllocator(PoolAllocator&&) = delete;
    PoolAllocator& operator=(PoolAllocator&&) = delete;

    /**
     * @brief Pops one fixed-size block from the free list.
     * @param size Requested size (must be > 0 and <= GetBlockSize()).
     * @param alignment Requested alignment (must be power of two and <= GetBlockAlignment()).
     * @return Pointer to block, or nullptr if pool is exhausted or request exceeds block contract.
     * @note Thread safety: Not thread-safe.
     * @note Errors: Returns nullptr on failure; noexcept.
     */
    [[nodiscard]] void* Allocate(std::size_t size, std::size_t alignment = alignof(void*)) noexcept override;

    /**
     * @brief Pushes a block previously allocated by this PoolAllocator back onto the free list.
     * @param ptr Block pointer (nullptr is a no-op).
     * @param size Size passed to Allocate.
     * @param alignment Alignment passed to Allocate.
     * @note Thread safety: Not thread-safe.
     * @note Errors: Never fails; noexcept.
     */
    void Deallocate(void* ptr, std::size_t size, std::size_t alignment = alignof(void*)) noexcept override;

    /**
     * @brief Rebuilds the intrusive free list across all pool blocks without calling destructors.
     * @note Errors: Never fails; noexcept.
     */
    void Reset() noexcept;

    /**
     * @brief Checks whether the pool allocator holds a valid backing buffer.
     * @return True if initialized with at least one block.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsValid() const noexcept;

    /**
     * @brief Returns the fixed size of each block in bytes.
     * @return Block size in bytes.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetBlockSize() const noexcept;

    /**
     * @brief Returns the alignment of each block in bytes.
     * @return Power-of-two block alignment.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetBlockAlignment() const noexcept;

    /**
     * @brief Returns total number of blocks in the pool.
     * @return Total block count.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetBlockCount() const noexcept;

    /**
     * @brief Returns number of currently allocated blocks.
     * @return Active allocated block count.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::size_t GetUsedBlockCount() const noexcept;

private:
    struct FreeNode
    {
        FreeNode* next = nullptr;
    };

    void InitializeFreeList() noexcept;

    std::byte* m_buffer = nullptr;
    Allocator* m_parentAllocator = nullptr;
    FreeNode* m_freeHead = nullptr;
    std::size_t m_bufferBytes = 0;
    std::size_t m_blockSize = 0;
    std::size_t m_blockAlignment = alignof(void*);
    std::size_t m_blockStride = 0;
    std::size_t m_blockCount = 0;
    std::size_t m_usedBlocks = 0;
};
} // namespace MJQ::Core
