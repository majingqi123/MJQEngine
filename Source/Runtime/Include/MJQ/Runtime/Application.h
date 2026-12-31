#pragma once

#include <MJQ/Core/Result.h>
#include <MJQ/EngineExport.h>
#include <MJQ/Runtime/EngineContext.h>
#include <MJQ/Runtime/RuntimeTypes.h>

namespace MJQ::Runtime
{
/**
 * @brief Application callback interface hosted by Runtime::Run (mode A lifecycle).
 *
 * All callbacks are noexcept and receive an explicit EngineContext reference valid for the duration of Run().
 * If OnInitialize returns an error, the main loop is skipped and neither OnUpdate nor OnShutdown is invoked.
 */
class MJQ_ENGINE_API Application
{
public:
    virtual ~Application() noexcept = default;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;

    /**
     * @brief Called once after all engine subsystems have been initialized.
     * @param context Active runtime context.
     * @return Result<void>::Ok() to enter the main loop, or an error to roll back engine initialization.
     * @note Errors: Must not throw; noexcept.
     */
    [[nodiscard]] virtual Core::Result<void> OnInitialize(EngineContext& context) noexcept = 0;

    /**
     * @brief Called once per frame during the logic update phase.
     * @param context Active runtime context.
     * @param deltaSeconds Clamped frame delta time in seconds.
     * @note Errors: Must not throw; noexcept.
     */
    virtual void OnUpdate(EngineContext& context, float deltaSeconds) noexcept = 0;

    /**
     * @brief Called once after exiting the main loop and before engine subsystems are torn down.
     * @param context Active runtime context.
     * @note Errors: Must not throw; noexcept.
     */
    virtual void OnShutdown(EngineContext& context) noexcept = 0;

protected:
    Application() noexcept = default;
};

/**
 * @brief Initializes all engine subsystems, runs the 5-stage frame loop, and tears down in reverse order.
 *
 * Re-entrant or concurrent calls within the same process are rejected with RuntimeError::AlreadyRunning.
 *
 * @param config Engine configuration controlling window, RHI, subsystem limits, and headless mode.
 * @param application Non-owned application callbacks.
 * @return Exit code recorded by EngineContext::RequestExit on graceful exit, or Core::Error on failure.
 * @note Thread safety: Main thread only.
 * @note Errors: Returns RuntimeError or propagated subsystem Core::Error; noexcept.
 */
[[nodiscard]] MJQ_ENGINE_API Core::Result<int> Run(const EngineConfig& config, Application& application) noexcept;
} // namespace MJQ::Runtime
