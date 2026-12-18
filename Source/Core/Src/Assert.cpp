#include <MJQ/Core/Assert.h>

#include <cstdio>
#include <cstdlib>

namespace MJQ::Core
{
namespace
{
[[nodiscard]] const char* AssertLevelToString(AssertLevel level) noexcept
{
    switch (level)
    {
        case AssertLevel::DebugAssert:
            return "ASSERT";
        case AssertLevel::Verify:
            return "VERIFY";
        case AssertLevel::Unreachable:
            return "UNREACHABLE";
    }
    return "ASSERT";
}
} // namespace

void ReportAssertionFailure(AssertLevel level, const char* expression, const char* message, const char* file,
                            std::uint32_t line) noexcept
{
    const char* safeExpr = expression != nullptr ? expression : "<none>";
    const char* safeMsg = message != nullptr ? message : "";
    const char* safeFile = file != nullptr ? file : "<unknown>";

    std::fprintf(stderr, "[MJQ %s] %s:%u: (%s) %s\n", AssertLevelToString(level), safeFile, line, safeExpr, safeMsg);
    std::fflush(stderr);
    std::abort();
}
} // namespace MJQ::Core
