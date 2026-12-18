#pragma once

#include <MJQ/EngineExport.h>

#include <cstdint>
#include <type_traits>

namespace MJQ::Core
{
/**
 * @brief Severity category for assertion and diagnostic checks.
 */
enum class AssertLevel : std::uint8_t
{
    DebugAssert = 0,
    Verify = 1,
    Unreachable = 2
};

/**
 * @brief Reports an assertion failure to stderr and terminates the process.
 * @param level Assertion category.
 * @param expression Failed boolean expression text (may be nullptr).
 * @param message Diagnostic message text (may be nullptr).
 * @param file Source file path (may be nullptr).
 * @param line Source line number.
 * @note Thread safety: Thread-safe; stateless stderr write followed by std::abort().
 * @note Errors: Terminates the process; noexcept.
 */
MJQ_ENGINE_API void ReportAssertionFailure(AssertLevel level, const char* expression, const char* message,
                                           const char* file, std::uint32_t line) noexcept;
} // namespace MJQ::Core

#if !defined(MJQ_ASSERT_REPORT_HOOK)
#define MJQ_ASSERT_REPORT_HOOK(level, expr, msg, file, line)                                                           \
    ::MJQ::Core::ReportAssertionFailure((level), (expr), (msg), (file), static_cast<std::uint32_t>(line))
#endif

#if !defined(NDEBUG)
#define MJQ_ASSERT(condition, message)                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!std::is_constant_evaluated())                                                                             \
        {                                                                                                              \
            if (!(condition))                                                                                          \
            {                                                                                                          \
                MJQ_ASSERT_REPORT_HOOK(::MJQ::Core::AssertLevel::DebugAssert, #condition, (message), __FILE__,         \
                                       __LINE__);                                                                      \
            }                                                                                                          \
        }                                                                                                              \
    } while (false)
#else
#define MJQ_ASSERT(condition, message)                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        static_cast<void>(sizeof(condition));                                                                          \
        static_cast<void>(sizeof(message));                                                                            \
    } while (false)
#endif

#define MJQ_VERIFY(condition, message)                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        const bool mjqVerifyResult = static_cast<bool>(condition);                                                     \
        if (!std::is_constant_evaluated())                                                                             \
        {                                                                                                              \
            if (!mjqVerifyResult)                                                                                      \
            {                                                                                                          \
                MJQ_ASSERT_REPORT_HOOK(::MJQ::Core::AssertLevel::Verify, #condition, (message), __FILE__, __LINE__);   \
            }                                                                                                          \
        }                                                                                                              \
    } while (false)

#if !defined(NDEBUG)
#define MJQ_UNREACHABLE()                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!std::is_constant_evaluated())                                                                             \
        {                                                                                                              \
            MJQ_ASSERT_REPORT_HOOK(::MJQ::Core::AssertLevel::Unreachable, "MJQ_UNREACHABLE",                           \
                                   "Unreachable code path reached", __FILE__, __LINE__);                               \
        }                                                                                                              \
    } while (false)
#elif defined(_MSC_VER)
#define MJQ_UNREACHABLE() __assume(0)
#else
#define MJQ_UNREACHABLE() __builtin_unreachable()
#endif
