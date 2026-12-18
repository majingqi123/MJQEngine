#include <MJQ/Core/BuildInfo.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <concepts>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

namespace
{
template <typename T>
concept Arithmetic = std::integral<T> || std::floating_point<T>;

template <Arithmetic T> constexpr T AddValues(T a, T b) noexcept
{
    return a + b;
}
} // namespace

TEST_CASE("Engine build metadata matches C++20 and linkage mode", "[core][build]")
{
    const auto info = MJQ::Core::GetBuildInfo();

    REQUIRE(std::strcmp(MJQ::Core::GetEngineName(), "MJQEngine") == 0);
    REQUIRE(std::strcmp(MJQ::Core::GetEngineVersionString(), "0.1.0") == 0);
    REQUIRE(info.majorVersion == 0U);
    REQUIRE(info.minorVersion == 1U);
    REQUIRE(info.patchVersion == 0U);
    REQUIRE(info.cppStandard >= 202002L);

    const bool expectedShared = (MJQ_TEST_EXPECT_SHARED != 0);
    REQUIRE(info.isSharedBuild == expectedShared);
}

TEST_CASE("C++20 concepts, Catch2 generators, and floating matchers work", "[cpp20][catch2]")
{
    STATIC_REQUIRE(AddValues(2, 3) == 5);

    const auto input = GENERATE(1.0F, 2.5F, -3.25F);
    CHECK_THAT(AddValues(input, 0.5F), Catch::Matchers::WithinRel(input + 0.5F, 1e-5F));
}

TEST_CASE("UTF-8 source literals compile and preserve bytes", "[utf8]")
{
    const std::string utf8Text(reinterpret_cast<const char*>(u8"MJQEngine-中文编码验证"));
    REQUIRE(utf8Text.starts_with("MJQEngine-"));
    REQUIRE(utf8Text.size() > std::string("MJQEngine-").size());
}

TEST_CASE("Multi-threaded CHECK assertions follow ADR-0001 rules", "[threading]")
{
    std::vector<std::thread> workers;
    workers.reserve(4);
    for (int index = 0; index < 4; ++index)
    {
        workers.emplace_back(
            [index]()
            {
                const auto info = MJQ::Core::GetBuildInfo();
                CHECK(info.cppStandard >= 202002L);
                CHECK(AddValues(index, 1) == index + 1);
            });
    }

    for (auto& worker : workers)
    {
        worker.join();
    }
}
