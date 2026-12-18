#pragma once

#include <MJQ/Core/Error.h>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <system_error>
#include <type_traits>

namespace MJQ::Core
{
/**
 * @brief Fixed-capacity zero-allocation, zero-exception stack formatting buffer.
 * @tparam Capacity Buffer size in bytes (including null terminator; must be >= 5).
 *
 * Syntax subset:
 * - "{}" replaces sequentially with formatted arguments.
 * - "{{" and "}}" emit literal '{' and '}'.
 * - Extra placeholders beyond available arguments remain verbatim; extra arguments are ignored.
 * - Overflow truncates safely, appending "..." and guaranteeing a trailing '\0'.
 */
template <std::size_t Capacity = 512U> class FormatBuffer
{
    static_assert(Capacity >= 5U, "FormatBuffer Capacity must be at least 5 bytes.");

public:
    static constexpr std::size_t kCapacity = Capacity;

    constexpr FormatBuffer() noexcept
    {
        m_data[0] = '\0';
    }

    /**
     * @brief Clears the buffer content and truncation state.
     * @note Errors: Never fails; noexcept.
     */
    constexpr void Clear() noexcept
    {
        m_length = 0U;
        m_truncated = false;
        m_data[0] = '\0';
    }

    /**
     * @brief Appends a single character, triggering truncation if capacity is exceeded.
     * @param ch Character to append.
     * @note Errors: Never fails; noexcept.
     */
    constexpr void AppendChar(char ch) noexcept
    {
        if (m_truncated)
        {
            return;
        }
        if (m_length + 1U >= Capacity)
        {
            MarkTruncated();
            return;
        }
        m_data[m_length] = ch;
        ++m_length;
        m_data[m_length] = '\0';
    }

    /**
     * @brief Appends text by explicit length (copies embedded characters up to size()).
     * @param text String view to append.
     * @note Errors: Never fails; noexcept.
     */
    constexpr void AppendRaw(std::string_view text) noexcept
    {
        if (m_truncated || text.empty())
        {
            return;
        }
        const std::size_t maxWritable = (Capacity - 1U) - m_length;
        const std::size_t copyCount = (text.size() <= maxWritable) ? text.size() : maxWritable;
        for (std::size_t i = 0U; i < copyCount; ++i)
        {
            m_data[m_length + i] = text[i];
        }
        m_length += copyCount;
        m_data[m_length] = '\0';
        if (text.size() > maxWritable)
        {
            MarkTruncated();
        }
    }

    /**
     * @brief Marks the buffer truncated and guarantees trailing "..." and '\0'.
     * @note Errors: Never fails; noexcept.
     */
    constexpr void MarkTruncated() noexcept
    {
        m_truncated = true;
        constexpr std::size_t kEllipsisLen = 3U;
        const std::size_t maxContent = Capacity - 1U;
        const std::size_t maxBase = maxContent - kEllipsisLen;
        const std::size_t base = (m_length <= maxBase) ? m_length : maxBase;
        m_data[base] = '.';
        m_data[base + 1U] = '.';
        m_data[base + 2U] = '.';
        m_length = base + kEllipsisLen;
        m_data[m_length] = '\0';
    }

    [[nodiscard]] constexpr const char* Data() const noexcept
    {
        return m_data;
    }

    [[nodiscard]] constexpr std::size_t Size() const noexcept
    {
        return m_length;
    }

    [[nodiscard]] constexpr std::string_view View() const noexcept
    {
        return std::string_view{m_data, m_length};
    }

    [[nodiscard]] constexpr bool IsTruncated() const noexcept
    {
        return m_truncated;
    }

private:
    char m_data[Capacity]{};
    std::size_t m_length = 0U;
    bool m_truncated = false;
};

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, std::string_view value) noexcept
{
    buffer.AppendRaw(value);
}

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, const char* value) noexcept
{
    if (value == nullptr)
    {
        buffer.AppendRaw("(null)");
        return;
    }
    buffer.AppendRaw(std::string_view{value});
}

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, char value) noexcept
{
    buffer.AppendChar(value);
}

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, bool value) noexcept
{
    buffer.AppendRaw(value ? "true" : "false");
}

template <std::size_t Capacity, typename IntType>
    requires(std::is_integral_v<IntType> && !std::is_same_v<IntType, bool> && !std::is_same_v<IntType, char>)
void FormatAppend(FormatBuffer<Capacity>& buffer, IntType value) noexcept
{
    char temp[64]{};
    const auto result = std::to_chars(temp, temp + sizeof(temp), value);
    if (result.ec == std::errc{})
    {
        buffer.AppendRaw(std::string_view{temp, static_cast<std::size_t>(result.ptr - temp)});
    }
    else
    {
        buffer.MarkTruncated();
    }
}

template <std::size_t Capacity, typename FloatType>
    requires std::is_floating_point_v<FloatType>
void FormatAppend(FormatBuffer<Capacity>& buffer, FloatType value) noexcept
{
    char temp[64]{};
    const auto result = std::to_chars(temp, temp + sizeof(temp), value);
    if (result.ec == std::errc{})
    {
        buffer.AppendRaw(std::string_view{temp, static_cast<std::size_t>(result.ptr - temp)});
    }
    else
    {
        buffer.MarkTruncated();
    }
}

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, const void* value) noexcept
{
    const auto address = reinterpret_cast<std::uintptr_t>(value);
    char temp[32]{};
    temp[0] = '0';
    temp[1] = 'x';
    const auto result = std::to_chars(temp + 2, temp + sizeof(temp), address, 16);
    if (result.ec == std::errc{})
    {
        buffer.AppendRaw(std::string_view{temp, static_cast<std::size_t>(result.ptr - temp)});
    }
    else
    {
        buffer.MarkTruncated();
    }
}

template <std::size_t Capacity> void FormatAppend(FormatBuffer<Capacity>& buffer, ErrorCode value) noexcept
{
    buffer.AppendRaw(ErrorCodeToString(value));
}

namespace Detail
{
template <std::size_t Capacity>
bool AppendArgAt(FormatBuffer<Capacity>& /*buffer*/, std::size_t /*targetIndex*/, std::size_t /*currentIndex*/) noexcept
{
    return false;
}

template <std::size_t Capacity, typename First, typename... Rest>
bool AppendArgAt(FormatBuffer<Capacity>& buffer, std::size_t targetIndex, std::size_t currentIndex, const First& first,
                 const Rest&... rest) noexcept
{
    if (targetIndex == currentIndex)
    {
        FormatAppend(buffer, first);
        return true;
    }
    return AppendArgAt(buffer, targetIndex, currentIndex + 1U, rest...);
}
} // namespace Detail

/**
 * @brief Formats a message into buffer using "{}" sequential placeholders and ADL FormatAppend.
 * @tparam Capacity Destination FormatBuffer capacity.
 * @tparam Args Argument types supporting FormatAppend.
 * @param buffer Output buffer (appends to existing content).
 * @param format Format string view.
 * @param args Arguments substituted in order for each "{}".
 * @note Errors: Never fails; noexcept. Overflow truncates cleanly with "...".
 */
template <std::size_t Capacity, typename... Args>
void FormatTo(FormatBuffer<Capacity>& buffer, std::string_view format, const Args&... args) noexcept
{
    std::size_t argIndex = 0U;
    std::size_t pos = 0U;

    while (pos < format.size() && !buffer.IsTruncated())
    {
        const char ch = format[pos];
        if (ch == '{')
        {
            if (pos + 1U < format.size() && format[pos + 1U] == '{')
            {
                buffer.AppendChar('{');
                pos += 2U;
                continue;
            }
            if (pos + 1U < format.size() && format[pos + 1U] == '}')
            {
                if (argIndex < sizeof...(Args))
                {
                    Detail::AppendArgAt(buffer, argIndex, 0U, args...);
                    ++argIndex;
                    pos += 2U;
                    continue;
                }
                buffer.AppendRaw(format.substr(pos));
                return;
            }
            buffer.AppendChar('{');
            ++pos;
            continue;
        }
        if (ch == '}' && pos + 1U < format.size() && format[pos + 1U] == '}')
        {
            buffer.AppendChar('}');
            pos += 2U;
            continue;
        }
        buffer.AppendChar(ch);
        ++pos;
    }
}
} // namespace MJQ::Core
