#pragma once

#include <MJQ/Core/Error.h>

#include <cstdlib>
#include <new>
#include <type_traits>
#include <utility>

namespace MJQ::Core
{
/**
 * @brief Concept constraining value types stored inside Result<T> under the E1 no-exception contract.
 * @tparam T Candidate value type.
 */
template <typename T>
concept ResultValue =
    !std::is_reference_v<T> && std::is_nothrow_destructible_v<T> && std::is_nothrow_move_constructible_v<T>;

/**
 * @brief Zero-exception expected/error return type for engine public APIs.
 * @tparam T Value type satisfying ResultValue, or void.
 */
template <typename T> class [[nodiscard]] Result
{
    static_assert(ResultValue<T>, "Result<T> requires non-reference nothrow-destructible and nothrow-movable T.");

public:
    /**
     * @brief Constructs a successful Result holding a copy of value.
     * @param value Value to copy into storage.
     * @note Errors: Never fails; noexcept.
     */
    Result(const T& value) noexcept // NOLINT(google-explicit-constructor)
        requires std::is_nothrow_copy_constructible_v<T>
        : m_hasValue(true)
    {
        ::new (StoragePtr()) T(value);
    }

    /**
     * @brief Constructs a successful Result by moving value into storage.
     * @param value Value to move into storage.
     * @note Errors: Never fails; noexcept.
     */
    Result(T&& value) noexcept // NOLINT(google-explicit-constructor)
        : m_hasValue(true)
    {
        ::new (StoragePtr()) T(std::move(value));
    }

    /**
     * @brief Constructs a failed Result holding an Error.
     * @param error Error descriptor (if ErrorCode::Ok is passed, normalizes to ErrorCode::Unknown).
     * @note Errors: Never fails; noexcept.
     */
    Result(const Error& error) noexcept // NOLINT(google-explicit-constructor)
        : m_error(error.IsError() ? error : MakeError(ErrorCode::Unknown)), m_hasValue(false)
    {
    }

    /**
     * @brief Copy-constructs from another Result when T is nothrow copy-constructible.
     * @param other Source Result.
     * @note Errors: Never fails; noexcept.
     */
    Result(const Result& other) noexcept
        requires std::is_nothrow_copy_constructible_v<T>
        : m_error(other.m_error), m_hasValue(other.m_hasValue)
    {
        if (m_hasValue)
        {
            ::new (StoragePtr()) T(*other.ValuePtr());
        }
    }

    /**
     * @brief Move-constructs from another Result, leaving source in ErrorCode::InvalidState.
     * @param other Source Result to move from.
     * @note Errors: Never fails; noexcept.
     */
    Result(Result&& other) noexcept : m_error(other.m_error), m_hasValue(other.m_hasValue)
    {
        if (m_hasValue)
        {
            ::new (StoragePtr()) T(std::move(*other.ValuePtr()));
            other.DestroyValue();
            other.m_hasValue = false;
            other.m_error = MakeError(ErrorCode::InvalidState);
        }
    }

    /**
     * @brief Copy-assigns from another Result when T is nothrow copy-constructible.
     * @param other Source Result.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    Result& operator=(const Result& other) noexcept
        requires std::is_nothrow_copy_constructible_v<T>
    {
        if (this == &other)
        {
            return *this;
        }
        DestroyValueIfPresent();
        m_hasValue = other.m_hasValue;
        m_error = other.m_error;
        if (m_hasValue)
        {
            ::new (StoragePtr()) T(*other.ValuePtr());
        }
        return *this;
    }

    /**
     * @brief Move-assigns from another Result, leaving source in ErrorCode::InvalidState.
     * @param other Source Result to move from.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    Result& operator=(Result&& other) noexcept
    {
        if (this == &other)
        {
            return *this;
        }
        DestroyValueIfPresent();
        m_hasValue = other.m_hasValue;
        m_error = other.m_error;
        if (m_hasValue)
        {
            ::new (StoragePtr()) T(std::move(*other.ValuePtr()));
            other.DestroyValue();
            other.m_hasValue = false;
            other.m_error = MakeError(ErrorCode::InvalidState);
        }
        return *this;
    }

    /**
     * @brief Destroys the contained value if present.
     * @note Errors: Never fails; noexcept.
     */
    ~Result() noexcept
    {
        DestroyValueIfPresent();
    }

    /**
     * @brief Checks whether the Result holds a value.
     * @return True if successful; false if holding an error.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool HasValue() const noexcept
    {
        return m_hasValue;
    }

    /**
     * @brief Checks whether the Result holds an error.
     * @return True if failed; false if holding a value.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool HasError() const noexcept
    {
        return !m_hasValue;
    }

    /**
     * @brief Boolean conversion equivalent to HasValue().
     * @return True if holding a value.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] explicit operator bool() const noexcept
    {
        return m_hasValue;
    }

    /**
     * @brief Returns a const reference to the contained value; aborts if in error state.
     * @return Const reference to T.
     * @pre HasValue() is true.
     * @note Errors: Calls std::abort() in all build configurations when HasValue() is false.
     */
    [[nodiscard]] const T& Value() const& noexcept
    {
        if (!m_hasValue)
        {
            std::abort();
        }
        return *ValuePtr();
    }

    /**
     * @brief Returns a mutable reference to the contained value; aborts if in error state.
     * @return Mutable reference to T.
     * @pre HasValue() is true.
     * @note Errors: Calls std::abort() in all build configurations when HasValue() is false.
     */
    [[nodiscard]] T& Value() & noexcept
    {
        if (!m_hasValue)
        {
            std::abort();
        }
        return *ValuePtr();
    }

    /**
     * @brief Moves out the contained value; aborts if in error state.
     * @return Moved T value.
     * @pre HasValue() is true.
     * @note Errors: Calls std::abort() in all build configurations when HasValue() is false.
     */
    [[nodiscard]] T Value() && noexcept
    {
        if (!m_hasValue)
        {
            std::abort();
        }
        return std::move(*ValuePtr());
    }

    /**
     * @brief Returns the contained Error descriptor (ErrorCode::Ok when HasValue() is true).
     * @return Const reference to Error.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] const Error& GetError() const noexcept
    {
        return m_error;
    }

    /**
     * @brief Returns the contained value or a caller-provided fallback when in error state.
     * @param fallback Value to return if HasError() is true.
     * @return Contained value or fallback.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] T ValueOr(T fallback) const noexcept
        requires std::is_nothrow_copy_constructible_v<T>
    {
        return m_hasValue ? *ValuePtr() : std::move(fallback);
    }

private:
    void* StoragePtr() noexcept
    {
        return static_cast<void*>(m_storage);
    }

    const void* StoragePtr() const noexcept
    {
        return static_cast<const void*>(m_storage);
    }

    T* ValuePtr() noexcept
    {
        return std::launder(static_cast<T*>(StoragePtr()));
    }

    const T* ValuePtr() const noexcept
    {
        return std::launder(static_cast<const T*>(StoragePtr()));
    }

    void DestroyValue() noexcept
    {
        ValuePtr()->~T();
    }

    void DestroyValueIfPresent() noexcept
    {
        if (m_hasValue)
        {
            DestroyValue();
            m_hasValue = false;
        }
    }

    alignas(T) unsigned char m_storage[sizeof(T)]{};
    Error m_error{};
    bool m_hasValue = false;
};

/**
 * @brief Specialization of Result for operations with no return payload.
 */
template <> class [[nodiscard]] Result<void>
{
public:
    /**
     * @brief Constructs a successful Result<void>.
     * @return Successful Result<void>.
     * @note Errors: Never fails; noexcept.
     */
    static constexpr Result Ok() noexcept
    {
        return Result{};
    }

    /**
     * @brief Constructs a successful Result<void>.
     * @note Errors: Never fails; noexcept.
     */
    constexpr Result() noexcept = default;

    /**
     * @brief Constructs a failed Result<void> holding an Error.
     * @param error Error descriptor (if ErrorCode::Ok is passed, normalizes to ErrorCode::Unknown).
     * @note Errors: Never fails; noexcept.
     */
    constexpr Result(const Error& error) noexcept // NOLINT(google-explicit-constructor)
        : m_error(error.IsError() ? error : MakeError(ErrorCode::Unknown))
    {
    }

    /**
     * @brief Checks whether the operation succeeded.
     * @return True if no error is stored.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool HasValue() const noexcept
    {
        return !m_error.IsError();
    }

    /**
     * @brief Checks whether the operation failed.
     * @return True if an error is stored.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr bool HasError() const noexcept
    {
        return m_error.IsError();
    }

    /**
     * @brief Boolean conversion equivalent to HasValue().
     * @return True if successful.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] explicit constexpr operator bool() const noexcept
    {
        return HasValue();
    }

    /**
     * @brief Returns the stored Error descriptor (ErrorCode::Ok when successful).
     * @return Const reference to Error.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] constexpr const Error& GetError() const noexcept
    {
        return m_error;
    }

private:
    Error m_error{};
};
} // namespace MJQ::Core
