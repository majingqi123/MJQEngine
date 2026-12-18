#pragma once

#include <cstdint>
#include <type_traits>

namespace MJQ::Core
{
/**
 * @brief Strongly-typed generational handle (POD) for safe cross-module resource and object references.
 * @tparam Tag Phantom tag type differentiating unrelated handle domains.
 * @tparam Storage Backing unsigned integer type (default std::uint64_t: 32-bit index + 32-bit generation;
 *                 optional std::uint32_t: 20-bit index + 12-bit generation).
 */
template <typename Tag, typename Storage = std::uint64_t> struct Handle
{
    static_assert(std::is_same_v<Storage, std::uint64_t> || std::is_same_v<Storage, std::uint32_t>,
                  "Handle Storage must be std::uint64_t or std::uint32_t.");

    static constexpr bool kIs64Bit = std::is_same_v<Storage, std::uint64_t>;
    static constexpr std::uint32_t kIndexBits = kIs64Bit ? 32U : 20U;
    static constexpr std::uint32_t kGenerationBits = kIs64Bit ? 32U : 12U;
    static constexpr std::uint32_t kIndexMask = kIs64Bit ? 0xFFFFFFFFU : ((1U << 20U) - 1U);
    static constexpr std::uint32_t kGenerationMask = kIs64Bit ? 0xFFFFFFFFU : ((1U << 12U) - 1U);
    static constexpr std::uint32_t kMaxIndex = kIndexMask;
    static constexpr std::uint32_t kMaxGeneration = kGenerationMask;
    static constexpr Storage kInvalidValue = Storage{0};

    Storage raw = kInvalidValue;

    /**
     * @brief Returns the canonical invalid handle (raw value 0).
     * @return Invalid Handle instance.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static constexpr Handle Invalid() noexcept
    {
        return Handle{kInvalidValue};
    }

    /**
     * @brief Packs an index and non-zero generation into a Handle.
     * @param index Slot index within valid range.
     * @param generation Non-zero generation counter (generation 0 is reserved for invalid handles).
     * @return Packed Handle, or Invalid() if generation is 0 or index/generation exceed storage limits.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static constexpr Handle Pack(std::uint32_t index, std::uint32_t generation) noexcept
    {
        if (generation == 0U || index > kMaxIndex || generation > kMaxGeneration)
        {
            return Invalid();
        }
        const Storage packed = (static_cast<Storage>(generation) << kIndexBits) | static_cast<Storage>(index);
        return Handle{packed};
    }

    /**
     * @brief Advances a generation counter while skipping reserved generation 0.
     * @param generation Current generation value.
     * @return Next non-zero generation value within the storage bit width.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] static constexpr std::uint32_t NextGeneration(std::uint32_t generation) noexcept
    {
        const std::uint32_t next = (generation + 1U) & kGenerationMask;
        return next == 0U ? 1U : next;
    }

    /**
     * @brief Checks whether the handle is non-zero (validly packed).
     * @return True if raw != 0 and generation != 0.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool IsValid() const noexcept
    {
        return raw != kInvalidValue && Generation() != 0U;
    }

    /**
     * @brief Extracts the packed slot index.
     * @return Slot index bits.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr std::uint32_t Index() const noexcept
    {
        return static_cast<std::uint32_t>(raw & static_cast<Storage>(kIndexMask));
    }

    /**
     * @brief Extracts the packed generation counter.
     * @return Generation bits.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr std::uint32_t Generation() const noexcept
    {
        return static_cast<std::uint32_t>((raw >> kIndexBits) & static_cast<Storage>(kGenerationMask));
    }

    /**
     * @brief Compares two handles for exact raw equality.
     * @param other Handle to compare against.
     * @return True if raw values match.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool operator==(const Handle& other) const noexcept = default;
};
} // namespace MJQ::Core
