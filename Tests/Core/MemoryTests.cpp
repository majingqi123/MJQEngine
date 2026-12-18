#include <MJQ/Core/Memory.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

TEST_CASE("SystemAllocator honors alignment, invalid args, and null deallocation", "[core][memory]")
{
    MJQ::Core::SystemAllocator allocator;

    REQUIRE(allocator.Allocate(0U, 16U) == nullptr);
    REQUIRE(allocator.Allocate(64U, 3U) == nullptr);

    void* ptr = allocator.Allocate(128U, 64U);
    REQUIRE(ptr != nullptr);
    REQUIRE((reinterpret_cast<std::uintptr_t>(ptr) % 64U) == 0U);

    allocator.Deallocate(ptr, 128U, 64U);
    allocator.Deallocate(nullptr, 0U, 16U);
}

TEST_CASE("LinearAllocator bumps aligned offsets and resets cleanly", "[core][memory]")
{
    alignas(64) std::byte backing[256]{};
    MJQ::Core::LinearAllocator arena(backing, sizeof(backing));
    REQUIRE(arena.IsValid());
    REQUIRE(arena.GetCapacity() == 256U);

    void* p1 = arena.Allocate(12U, 16U);
    void* p2 = arena.Allocate(32U, 64U);
    REQUIRE(p1 != nullptr);
    REQUIRE(p2 != nullptr);
    REQUIRE((reinterpret_cast<std::uintptr_t>(p2) % 64U) == 0U);
    REQUIRE(arena.GetUsedBytes() > 0U);

    arena.Deallocate(p1, 12U, 16U);
    REQUIRE(arena.GetUsedBytes() > 0U);

    REQUIRE(arena.Allocate(512U, 16U) == nullptr);

    arena.Reset();
    REQUIRE(arena.GetUsedBytes() == 0U);
    REQUIRE(arena.GetRemainingBytes() == 256U);

    MJQ::Core::SystemAllocator sys;
    MJQ::Core::LinearAllocator ownedArena(sys, 128U, 32U);
    REQUIRE(ownedArena.IsValid());
    REQUIRE(ownedArena.Allocate(64U, 32U) != nullptr);
}

TEST_CASE("PoolAllocator manages fixed blocks, reuse, and exhaustion", "[core][memory]")
{
    MJQ::Core::SystemAllocator sys;
    MJQ::Core::PoolAllocator pool(sys, 4U, 32U, 16U);
    REQUIRE(pool.IsValid());
    REQUIRE(pool.GetBlockCount() == 4U);
    REQUIRE(pool.GetUsedBlockCount() == 0U);

    REQUIRE(pool.Allocate(64U, 16U) == nullptr);
    REQUIRE(pool.Allocate(16U, 32U) == nullptr);

    void* b0 = pool.Allocate(32U, 16U);
    void* b1 = pool.Allocate(32U, 16U);
    void* b2 = pool.Allocate(32U, 16U);
    void* b3 = pool.Allocate(32U, 16U);
    REQUIRE(b0 != nullptr);
    REQUIRE(b1 != nullptr);
    REQUIRE(b2 != nullptr);
    REQUIRE(b3 != nullptr);
    REQUIRE(pool.Allocate(32U, 16U) == nullptr);
    REQUIRE(pool.GetUsedBlockCount() == 4U);

    pool.Deallocate(b1, 32U, 16U);
    REQUIRE(pool.GetUsedBlockCount() == 3U);
    void* reused = pool.Allocate(32U, 16U);
    REQUIRE(reused == b1);

    pool.Reset();
    REQUIRE(pool.GetUsedBlockCount() == 0U);
}
