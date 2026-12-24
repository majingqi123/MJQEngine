#include <MJQ/Core/Log.h>
#include <MJQ/Resource/Resource.h>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ResourceTestSupport.h"

TEST_CASE("TC-01 ResourceManager lifecycle and move semantics", "[resource][lifecycle]")
{
    MjqResourceTest::TempAssetRoot root;
    auto created = MJQ::Resource::ResourceManager::Create({.assetRoot = root.CStr()});
    REQUIRE(created.HasValue());
    MJQ::Resource::ResourceManager manager = std::move(created.Value());
    REQUIRE(manager.IsInitialized());

    MJQ::Resource::ResourceManager moved = std::move(manager);
    REQUIRE(moved.IsInitialized());
    // NOLINTBEGIN(bugprone-use-after-move,clang-analyzer-cplusplus.Move) -- Intentionally testing moved-from ResourceManager contract.
    REQUIRE_FALSE(manager.IsInitialized());
    REQUIRE(manager.LoadBlob("a.bin").HasError());
    MjqResourceTest::RequireError(manager.LoadBlob("a.bin").GetError(), MJQ::Resource::ResourceError::NotInitialized);
    // NOLINTEND(bugprone-use-after-move,clang-analyzer-cplusplus.Move)

    moved.Shutdown();
    REQUIRE_FALSE(moved.IsInitialized());
    MjqResourceTest::RequireError(moved.LoadBlob("a.bin").GetError(), MJQ::Resource::ResourceError::NotInitialized);
    REQUIRE(moved.DrainEvents(nullptr, 0U) == 0U);
}

TEST_CASE("TC-04 cache dedup refcount and underflow protection", "[resource][cache]")
{
    MjqResourceTest::TempAssetRoot root;
    root.WriteText("mesh.bin", "abcd");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);

    auto first = manager.LoadBlob("mesh.bin");
    auto second = manager.LoadBlob("mesh.bin");
    REQUIRE(first.HasValue());
    REQUIRE(second.HasValue());
    REQUIRE(first.Value().raw == second.Value().raw);
    REQUIRE(manager.GetStats().cacheHitCount >= 1U);
    REQUIRE(manager.AddRef(first.Value()).HasValue());
    REQUIRE(manager.UnloadBlob(first.Value()).HasValue());
    REQUIRE(manager.IsValid(second.Value()));
    REQUIRE(manager.UnloadBlob(second.Value()).HasValue());
    REQUIRE(manager.UnloadBlob(second.Value()).HasValue());
    REQUIRE_FALSE(manager.IsValid(first.Value()));
    MjqResourceTest::RequireError(manager.UnloadBlob(first.Value()).GetError(),
                                  MJQ::Resource::ResourceError::InvalidHandle);
    MjqResourceTest::RequireError(manager.GetBlob(first.Value()).GetError(),
                                  MJQ::Resource::ResourceError::InvalidHandle);
}

TEST_CASE("TC-05 retire list keeps old buffers until FlushRetired", "[resource][retire]")
{
    MjqResourceTest::TempAssetRoot root;
    root.WriteText("blob.bin", "one");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root);
    auto loaded = manager.LoadBlob("blob.bin");
    REQUIRE(loaded.HasValue());
    const auto view = manager.GetBlob(loaded.Value());
    REQUIRE(view.HasValue());
    const std::byte* oldPtr = view.Value().data;
    REQUIRE(oldPtr != nullptr);

    root.WriteText("blob.bin", "two-two");
    REQUIRE(manager.ReloadBlob(loaded.Value()).HasValue());
    const auto reloaded = manager.GetBlob(loaded.Value());
    REQUIRE(reloaded.HasValue());
    REQUIRE(reloaded.Value().contentVersion == 2U);
    REQUIRE(reloaded.Value().sizeBytes == 7U);
    REQUIRE(manager.GetStats().retiredCpuBytes >= 3U);
    manager.FlushRetired();
    REQUIRE(manager.GetStats().retiredCpuBytes == 0U);

    const std::uint32_t generation = loaded.Value().Generation();
    REQUIRE(manager.UnloadBlob(loaded.Value()).HasValue());
    REQUIRE_FALSE(manager.IsValid(loaded.Value()));
    MJQ::Resource::ResourceEvent drained[4]{};
    REQUIRE(manager.DrainEvents(drained, 4U) >= 1U);
    auto again = manager.LoadBlob("blob.bin");
    REQUIRE(again.HasValue());
    REQUIRE(again.Value().Generation() != generation);

    auto held = manager.LoadBlob("blob.bin");
    REQUIRE(held.HasValue());
    const auto heldView = manager.GetBlob(held.Value());
    REQUIRE(heldView.HasValue());
    REQUIRE(heldView.Value().virtualPath != nullptr);
    const std::string savedPath = heldView.Value().virtualPath;
    REQUIRE(manager.UnloadBlob(held.Value()).HasValue());
    MJQ::Resource::ResourceEvent drainHeld[4]{};
    REQUIRE(manager.DrainEvents(drainHeld, 4U) >= 1U);
    root.WriteText("other.bin", "other");
    REQUIRE(manager.LoadBlob("other.bin").HasValue());
    REQUIRE(heldView.Value().virtualPath != nullptr);
    REQUIRE(std::string(heldView.Value().virtualPath) == savedPath);
    manager.FlushRetired();
}

TEST_CASE("TC-06 slot coalescing event queue never drops events", "[resource][events]")
{
    MjqResourceTest::TempAssetRoot root;
    MJQ::Resource::ResourceConfig config{};
    config.maxResourceCount = 8U;
    root.WriteText("a.bin", "a");
    root.WriteText("b.bin", "b");
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root, config);

    auto a = manager.LoadBlob("a.bin");
    auto b = manager.LoadBlob("b.bin");
    REQUIRE(a.HasValue());
    REQUIRE(b.HasValue());
    REQUIRE(manager.GetPendingEventCount() == 2U);

    root.WriteText("a.bin", "aa");
    REQUIRE(manager.ReloadBlob(a.Value()).HasValue());
    REQUIRE(manager.UnloadBlob(a.Value()).HasValue());

    MJQ::Resource::ResourceEvent events[8]{};
    const std::size_t firstBatch = manager.DrainEvents(events, 1U);
    REQUIRE(firstBatch == 1U);
    const std::size_t rest = manager.DrainEvents(events + 1, 7U);
    REQUIRE(firstBatch + rest == 2U);

    bool sawUnloadedA = false;
    bool sawLoadedB = false;
    for (std::size_t i = 0U; i < firstBatch + rest; ++i)
    {
        if (events[i].handle.kind == MJQ::Resource::ResourceKind::Blob && events[i].handle.raw == a.Value().raw &&
            events[i].type == MJQ::Resource::ResourceEventType::Unloaded)
        {
            sawUnloadedA = true;
        }
        if (events[i].handle.raw == b.Value().raw && events[i].type == MJQ::Resource::ResourceEventType::Loaded)
        {
            sawLoadedB = true;
        }
    }
    REQUIRE(sawUnloadedA);
    REQUIRE(sawLoadedB);

    for (std::uint32_t i = 0U; i < 32U; ++i)
    {
        auto handle = manager.LoadBlob("b.bin");
        REQUIRE(handle.HasValue());
        REQUIRE(manager.UnloadBlob(handle.Value()).HasValue());
    }
    REQUIRE(manager.GetPendingEventCount() <= config.maxResourceCount);
    MJQ::Resource::ResourceEvent drain[8]{};
    const std::size_t drained = manager.DrainEvents(drain, 8U);
    REQUIRE(drained <= 8U);
    REQUIRE(manager.GetPendingEventCount() == 0U);
}

namespace
{
class CountingLogSink final : public MJQ::Core::LogSink
{
public:
    CountingLogSink() noexcept = default;
    ~CountingLogSink() noexcept override = default;

    CountingLogSink(const CountingLogSink&) = delete;
    CountingLogSink& operator=(const CountingLogSink&) = delete;
    CountingLogSink(CountingLogSink&&) = delete;
    CountingLogSink& operator=(CountingLogSink&&) = delete;

    void Write(const MJQ::Core::LogRecord&) noexcept override
    {
        ++writes;
    }

    void Flush() noexcept override {}

    std::uint32_t writes = 0U;
};
} // namespace

TEST_CASE("injected logger records resource load failures", "[resource][log]")
{
    MjqResourceTest::TempAssetRoot root;
    MJQ::Core::Logger logger;
    CountingLogSink sink;
    REQUIRE(logger.AddSink(&sink));
    logger.SetLevel(MJQ::Core::LogLevel::Warning);

    MJQ::Resource::ResourceConfig config{};
    config.logger = &logger;
    MJQ::Resource::ResourceManager manager = MjqResourceTest::MakeManager(root, config);
    REQUIRE(manager.LoadBlob("missing.bin").HasError());
    REQUIRE(sink.writes >= 1U);
    REQUIRE(logger.RemoveSink(&sink));
}
