#include <MJQ/Core/Error.h>
#include <MJQ/Core/Handle.h>
#include <MJQ/Core/NativeWindowHandle.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Core/Types.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <cstring>
#include <utility>

namespace
{
enum class SampleFlags : std::uint32_t
{
    NoneFlag = 0U,
    Read = 1U << 0U,
    Write = 1U << 1U,
    Execute = 1U << 2U
};
} // namespace

MJQ_ENABLE_BITMASK_OPERATORS(SampleFlags);

namespace
{
struct TextureTag
{
};

struct TrackedPayload
{
    static inline int s_liveCount = 0;

    int value = 0;

    explicit TrackedPayload(int v) noexcept : value(v)
    {
        ++s_liveCount;
    }

    TrackedPayload(const TrackedPayload& other) noexcept : value(other.value)
    {
        ++s_liveCount;
    }

    TrackedPayload(TrackedPayload&& other) noexcept : value(other.value)
    {
        other.value = -1;
        ++s_liveCount;
    }

    TrackedPayload& operator=(const TrackedPayload& other) noexcept = default;

    TrackedPayload& operator=(TrackedPayload&& other) noexcept
    {
        if (this != &other)
        {
            value = other.value;
            other.value = -1;
        }
        return *this;
    }

    ~TrackedPayload() noexcept
    {
        --s_liveCount;
    }
};
} // namespace

TEST_CASE("Types utilities and bitmask operators work correctly", "[core][types]")
{
    using namespace MJQ::Core;

    STATIC_REQUIRE(IsPowerOfTwo(1U));
    STATIC_REQUIRE(IsPowerOfTwo(64U));
    STATIC_REQUIRE(!IsPowerOfTwo(0U));
    STATIC_REQUIRE(!IsPowerOfTwo(12U));

    STATIC_REQUIRE(AlignUp(0U, 16U) == 0U);
    STATIC_REQUIRE(AlignUp(17U, 16U) == 32U);
    STATIC_REQUIRE(AlignDown(31U, 16U) == 16U);
    STATIC_REQUIRE(HashStringFnv1a("MJQEngine") == HashStringFnv1a("MJQEngine"));
    STATIC_REQUIRE(HashStringFnv1a("MJQEngine") != HashStringFnv1a("Other"));
    STATIC_REQUIRE(HashCombine(1U, 2U) != 0U);

    SampleFlags flags = SampleFlags::Read | SampleFlags::Write;
    REQUIRE(HasFlag(flags, SampleFlags::Read));
    REQUIRE(HasFlag(flags, SampleFlags::Write));
    REQUIRE(!HasFlag(flags, SampleFlags::Execute));
    REQUIRE(HasAnyFlag(flags, SampleFlags::Write | SampleFlags::Execute));

    flags &= ~SampleFlags::Read;
    REQUIRE(!HasFlag(flags, SampleFlags::Read));
    flags ^= SampleFlags::Execute;
    REQUIRE(HasFlag(flags, SampleFlags::Write | SampleFlags::Execute));
}

TEST_CASE("Handle default 64-bit and optional 32-bit packing works", "[core][handle]")
{
    using DefaultHandle = MJQ::Core::Handle<TextureTag>;
    STATIC_REQUIRE(sizeof(DefaultHandle) == 8U);
    STATIC_REQUIRE(!DefaultHandle::Invalid().IsValid());
    STATIC_REQUIRE(DefaultHandle::Invalid().raw == 0U);

    constexpr auto kH64 = DefaultHandle::Pack(42U, 7U);
    STATIC_REQUIRE(kH64.IsValid());
    STATIC_REQUIRE(kH64.Index() == 42U);
    STATIC_REQUIRE(kH64.Generation() == 7U);
    STATIC_REQUIRE(!DefaultHandle::Pack(42U, 0U).IsValid());
    STATIC_REQUIRE(DefaultHandle::NextGeneration(DefaultHandle::kMaxGeneration) == 1U);

    using CompactHandle = MJQ::Core::Handle<TextureTag, std::uint32_t>;
    STATIC_REQUIRE(sizeof(CompactHandle) == 4U);
    constexpr auto kH32 = CompactHandle::Pack(100U, 3U);
    STATIC_REQUIRE(kH32.IsValid());
    STATIC_REQUIRE(kH32.Index() == 100U);
    STATIC_REQUIRE(kH32.Generation() == 3U);
    STATIC_REQUIRE(!CompactHandle::Pack(CompactHandle::kMaxIndex + 1U, 1U).IsValid());
}

TEST_CASE("NativeWindowHandle POD validation works", "[core][window]")
{
    MJQ::Core::NativeWindowHandle handle{};
    REQUIRE(!handle.IsValid());

    int dummyWindow = 1;
    handle.system = MJQ::Core::NativeWindowSystem::Win32;
    handle.window = &dummyWindow;
    REQUIRE(handle.IsValid());
}

TEST_CASE("Error and Result<T> enforce E1 lifetime and state contracts", "[core][error][result]")
{
    using namespace MJQ::Core;

    REQUIRE(std::strcmp(ErrorCodeToString(ErrorCode::Ok), "Ok") == 0);
    REQUIRE(std::strcmp(ErrorCodeToString(ErrorCode::PlatformBase), "Platform error") == 0);
    REQUIRE(std::strcmp(ErrorCodeToString(ErrorCode::RhiBase), "RHI error") == 0);

    constexpr Error kErr = MakeError(ErrorCode::NotFound, "Missing asset");
    REQUIRE(kErr.IsError());
    REQUIRE(std::strcmp(kErr.GetMessage(), "Missing asset") == 0);
    REQUIRE(std::strcmp(MakeError(ErrorCode::OutOfMemory).GetMessage(), "Out of memory") == 0);

    TrackedPayload::s_liveCount = 0;
    {
        Result<TrackedPayload> okResult(TrackedPayload{123});
        REQUIRE(okResult.HasValue());
        REQUIRE(!okResult.HasError());
        REQUIRE(okResult.Value().value == 123);
        REQUIRE(TrackedPayload::s_liveCount == 1);

        Result<TrackedPayload> movedResult(std::move(okResult));
        REQUIRE(movedResult.HasValue());
        REQUIRE(movedResult.Value().value == 123);
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from Result contract.
        REQUIRE(okResult.HasError());
        // NOLINTNEXTLINE(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from Result contract.
        REQUIRE(okResult.GetError().code == ErrorCode::InvalidState);
        REQUIRE(TrackedPayload::s_liveCount == 1);
    }
    REQUIRE(TrackedPayload::s_liveCount == 0);

    const Result<int> errInt = MakeError(ErrorCode::InvalidArgument, "Bad input");
    REQUIRE(errInt.HasError());
    REQUIRE(errInt.ValueOr(99) == 99);

    const Result<void> okVoid = Result<void>::Ok();
    REQUIRE(okVoid.HasValue());

    const Result<void> errVoid = MakeError(ErrorCode::IoFailure);
    REQUIRE(errVoid.HasError());
    REQUIRE(errVoid.GetError().code == ErrorCode::IoFailure);
}
