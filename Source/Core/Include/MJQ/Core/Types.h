#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace MJQ::Core
{
/**
 * @brief Base utility class that disables copy construction and copy assignment.
 */
class NonCopyable
{
public:
    NonCopyable() = default;
    ~NonCopyable() = default;

    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;

    NonCopyable(NonCopyable&&) = default;
    NonCopyable& operator=(NonCopyable&&) = default;
};

/**
 * @brief Base utility class that disables both copy and move operations.
 */
class NonMovable
{
public:
    NonMovable() = default;
    ~NonMovable() = default;

    NonMovable(const NonMovable&) = delete;
    NonMovable& operator=(const NonMovable&) = delete;

    NonMovable(NonMovable&&) = delete;
    NonMovable& operator=(NonMovable&&) = delete;
};

/**
 * @brief Checks whether a non-zero unsigned integer is a power of two.
 * @param value Value to test.
 * @return True if value is non-zero and a power of two; otherwise false.
 * @note Thread safety: Thread-safe; pure stateless function.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr bool IsPowerOfTwo(std::size_t value) noexcept
{
    return value != 0U && (value & (value - 1U)) == 0U;
}

/**
 * @brief Rounds a value up to the next multiple of alignment.
 * @param value Value to align.
 * @param alignment Alignment boundary (must be a power of two).
 * @return Aligned value, or value unchanged if alignment is not a power of two.
 * @pre IsPowerOfTwo(alignment) is true.
 * @note Thread safety: Thread-safe; pure stateless function.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr std::size_t AlignUp(std::size_t value, std::size_t alignment) noexcept
{
    if (!IsPowerOfTwo(alignment))
    {
        return value;
    }
    const std::size_t mask = alignment - 1U;
    return (value + mask) & ~mask;
}

/**
 * @brief Rounds a value down to the previous multiple of alignment.
 * @param value Value to align.
 * @param alignment Alignment boundary (must be a power of two).
 * @return Aligned value, or value unchanged if alignment is not a power of two.
 * @pre IsPowerOfTwo(alignment) is true.
 * @note Thread safety: Thread-safe; pure stateless function.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr std::size_t AlignDown(std::size_t value, std::size_t alignment) noexcept
{
    if (!IsPowerOfTwo(alignment))
    {
        return value;
    }
    const std::size_t mask = alignment - 1U;
    return value & ~mask;
}

/**
 * @brief Combines an existing hash seed with another hash value.
 * @param seed Existing hash value to mix into.
 * @param value New hash value to combine.
 * @return Combined 64-bit hash value.
 * @note Thread safety: Thread-safe; pure stateless function.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr std::uint64_t HashCombine(std::uint64_t seed, std::uint64_t value) noexcept
{
    return seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6U) + (seed >> 2U));
}

/**
 * @brief Computes a 64-bit FNV-1a hash of a UTF-8/ASCII string view.
 * @param text Input string view.
 * @return 64-bit FNV-1a hash value.
 * @note Thread safety: Thread-safe; pure stateless function.
 * @note Errors: Never fails; noexcept.
 */
[[nodiscard]] constexpr std::uint64_t HashStringFnv1a(std::string_view text) noexcept
{
    constexpr std::uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

    std::uint64_t hash = kFnvOffsetBasis;
    for (const char ch : text)
    {
        hash ^= static_cast<std::uint64_t>(static_cast<unsigned char>(ch));
        hash *= kFnvPrime;
    }
    return hash;
}

/**
 * @brief Trait enabling bitwise operators for scoped bitmask enums.
 * @tparam EnumType Scoped enum type.
 */
template <typename EnumType> struct EnableBitmaskOperators : std::false_type
{
};

/**
 * @brief Concept satisfied by scoped enums opted into bitmask operators.
 * @tparam EnumType Candidate enum type.
 */
template <typename EnumType>
concept BitmaskEnum = std::is_enum_v<EnumType> && EnableBitmaskOperators<EnumType>::value;

/**
 * @brief Bitwise OR operator for bitmask enums.
 * @param lhs Left operand.
 * @param rhs Right operand.
 * @return Combined bitmask value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr EnumType operator|(EnumType lhs, EnumType rhs) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Bitmask enums intentionally combine flag bits.
    return static_cast<EnumType>(static_cast<Underlying>(lhs) | static_cast<Underlying>(rhs));
}

/**
 * @brief Bitwise AND operator for bitmask enums.
 * @param lhs Left operand.
 * @param rhs Right operand.
 * @return Intersected bitmask value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr EnumType operator&(EnumType lhs, EnumType rhs) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Bitmask enums intentionally combine flag bits.
    return static_cast<EnumType>(static_cast<Underlying>(lhs) & static_cast<Underlying>(rhs));
}

/**
 * @brief Bitwise XOR operator for bitmask enums.
 * @param lhs Left operand.
 * @param rhs Right operand.
 * @return Exclusive-OR bitmask value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr EnumType operator^(EnumType lhs, EnumType rhs) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Bitmask enums intentionally combine flag bits.
    return static_cast<EnumType>(static_cast<Underlying>(lhs) ^ static_cast<Underlying>(rhs));
}

/**
 * @brief Bitwise NOT operator for bitmask enums.
 * @param value Input bitmask value.
 * @return Inverted bitmask value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr EnumType operator~(EnumType value) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Bitmask enums intentionally invert flag bits.
    return static_cast<EnumType>(~static_cast<Underlying>(value));
}

/**
 * @brief Bitwise OR assignment operator for bitmask enums.
 * @param lhs Target bitmask variable.
 * @param rhs Flags to set.
 * @return Reference to lhs.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> constexpr EnumType& operator|=(EnumType& lhs, EnumType rhs) noexcept
{
    lhs = lhs | rhs;
    return lhs;
}

/**
 * @brief Bitwise AND assignment operator for bitmask enums.
 * @param lhs Target bitmask variable.
 * @param rhs Mask to intersect with.
 * @return Reference to lhs.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> constexpr EnumType& operator&=(EnumType& lhs, EnumType rhs) noexcept
{
    lhs = lhs & rhs;
    return lhs;
}

/**
 * @brief Bitwise XOR assignment operator for bitmask enums.
 * @param lhs Target bitmask variable.
 * @param rhs Mask to toggle.
 * @return Reference to lhs.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> constexpr EnumType& operator^=(EnumType& lhs, EnumType rhs) noexcept
{
    lhs = lhs ^ rhs;
    return lhs;
}

/**
 * @brief Checks whether all bits in flags are set in value.
 * @param value Combined bitmask value.
 * @param flags Flag bits to test.
 * @return True if all bits of flags are present in value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr bool HasFlag(EnumType value, EnumType flags) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    return (static_cast<Underlying>(value) & static_cast<Underlying>(flags)) == static_cast<Underlying>(flags);
}

/**
 * @brief Checks whether any bit in flags is set in value.
 * @param value Combined bitmask value.
 * @param flags Flag bits to test.
 * @return True if at least one bit of flags is present in value.
 * @note Errors: Never fails; noexcept.
 */
template <BitmaskEnum EnumType> [[nodiscard]] constexpr bool HasAnyFlag(EnumType value, EnumType flags) noexcept
{
    using Underlying = std::underlying_type_t<EnumType>;
    return (static_cast<Underlying>(value) & static_cast<Underlying>(flags)) != Underlying{0};
}
} // namespace MJQ::Core

/**
 * @brief Opts a scoped enum inside MJQ::Core or another namespace into bitmask operators.
 * @note Must be invoked at global namespace scope with a fully-qualified EnumType.
 */
#define MJQ_ENABLE_BITMASK_OPERATORS(EnumType)                                                                         \
    template <> struct MJQ::Core::EnableBitmaskOperators<EnumType> : std::true_type                                    \
    {                                                                                                                  \
    }
