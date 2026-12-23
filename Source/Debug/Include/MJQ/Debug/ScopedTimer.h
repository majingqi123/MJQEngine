#pragma once

#include <MJQ/Debug/DebugContext.h>
#include <MJQ/EngineExport.h>

#include <string_view>

namespace MJQ::Debug
{
/**
 * @brief RAII CPU scope timer that calls DebugContext::BeginScope / EndScope.
 *
 * A null context is a zero-overhead no-op. Copy and move are disabled so EndScope is paired exactly once.
 *
 * @note Thread safety: Not thread-safe; must follow the owning DebugContext thread contract.
 */
class MJQ_ENGINE_API ScopedTimer final
{
public:
    /**
     * @brief Begins a named scope on the given context.
     * @param context Target DebugContext, or nullptr for a no-op timer.
     * @param name Scope name forwarded to BeginScope.
     * @note Errors: Never fails; noexcept.
     */
    ScopedTimer(DebugContext* context, std::string_view name) noexcept;

    /**
     * @brief Ends the scope if this timer is active.
     * @note Errors: Never fails; noexcept.
     */
    ~ScopedTimer() noexcept;

    ScopedTimer(const ScopedTimer&) = delete;
    ScopedTimer& operator=(const ScopedTimer&) = delete;
    ScopedTimer(ScopedTimer&&) = delete;
    ScopedTimer& operator=(ScopedTimer&&) = delete;

private:
    DebugContext* m_context = nullptr;
    bool m_active = false;
};

/**
 * @brief Concatenates two tokens after expanding macros.
 * @note Internal helper for MJQ_DEBUG_SCOPE unique names.
 */
#define MJQ_DEBUG_SCOPE_CONCAT_INNER(a, b) a##b

/**
 * @brief Concatenates two tokens.
 * @note Internal helper for MJQ_DEBUG_SCOPE unique names.
 */
#define MJQ_DEBUG_SCOPE_CONCAT(a, b) MJQ_DEBUG_SCOPE_CONCAT_INNER(a, b)

/**
 * @brief Opens an RAII CPU timing scope on a DebugContext pointer.
 * @param debugContextPtr DebugContext pointer, or nullptr for a no-op.
 * @param scopeName Scope name forwarded to BeginScope.
 */
#define MJQ_DEBUG_SCOPE(debugContextPtr, scopeName)                                                                    \
    ::MJQ::Debug::ScopedTimer MJQ_DEBUG_SCOPE_CONCAT(mjqDebugScopeTimer_, __LINE__)((debugContextPtr), (scopeName))
} // namespace MJQ::Debug
