#pragma once

#include <MJQ/Core/Format.h>
#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/Geometry.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Math/Matrix.h>
#include <MJQ/Core/Math/Quaternion.h>
#include <MJQ/Core/Math/Vector.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Debug/DebugDrawTypes.h>
#include <MJQ/Debug/DebugStatsTypes.h>
#include <MJQ/Debug/DebugTypes.h>
#include <MJQ/EngineExport.h>

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace MJQ::Debug
{
/**
 * @brief Explicit Layer 2 debug host for frame stats, CPU scopes, and debug geometry snapshots.
 *
 * DebugContext is not thread-safe in 1.0 and must be used only from the logic/main thread.
 * A default-constructed or moved-from instance is uninitialized (IsValid() == false).
 *
 * @note Thread safety: Not thread-safe; logic/main thread only.
 */
class MJQ_ENGINE_API DebugContext final
{
public:
    /**
     * @brief Creates a DebugContext with bounded preallocated buffers.
     * @param config Creation parameters and capacities.
     * @return Active DebugContext, or Core::Error on invalid config or allocation failure.
     * @note Thread safety: Thread-safe with respect to other Create calls.
     * @note Errors: Returns InvalidConfig or OutOfMemory; noexcept. Failed Create rolls back all allocations.
     */
    [[nodiscard]] static Core::Result<DebugContext> Create(const DebugConfig& config = {}) noexcept;

    /**
     * @brief Constructs an empty, uninitialized DebugContext.
     * @note Errors: Never fails; noexcept.
     */
    DebugContext() noexcept = default;

    /**
     * @brief Releases all preallocated buffers owned by this context.
     * @note Thread safety: Logic/main thread only.
     * @note Errors: Never fails; noexcept.
     */
    ~DebugContext() noexcept;

    DebugContext(const DebugContext&) = delete;
    DebugContext& operator=(const DebugContext&) = delete;

    /**
     * @brief Move-constructs from another context, leaving the source uninitialized.
     * @param other Source context to move from.
     * @note Errors: Never fails; noexcept.
     */
    DebugContext(DebugContext&& other) noexcept;

    /**
     * @brief Move-assigns from another context, leaving the source uninitialized.
     * @param other Source context to move from.
     * @return Reference to *this.
     * @note Errors: Never fails; noexcept.
     */
    DebugContext& operator=(DebugContext&& other) noexcept;

    /**
     * @brief Checks whether this context owns a live implementation.
     * @return True if initialized; false if default-constructed or moved-from.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsValid() const noexcept;

    /**
     * @brief Enables or disables all debug collection.
     * @param enabled True to enable collection.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void SetEnabled(bool enabled) noexcept;

    /**
     * @brief Returns whether debug collection is enabled.
     * @return True if initialized and enabled; otherwise false.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsEnabled() const noexcept;

    /**
     * @brief Enables or disables debug geometry collection.
     * @param enabled True to enable drawing collection.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void SetDrawEnabled(bool enabled) noexcept;

    /**
     * @brief Returns whether debug geometry collection is enabled.
     * @return True if initialized and draw collection is enabled; otherwise false.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsDrawEnabled() const noexcept;

    /**
     * @brief Enables or disables frame statistics collection.
     * @param enabled True to enable stats collection.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void SetStatsEnabled(bool enabled) noexcept;

    /**
     * @brief Returns whether frame statistics collection is enabled.
     * @return True if initialized and stats collection is enabled; otherwise false.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] bool IsStatsEnabled() const noexcept;

    /**
     * @brief Begins a new debug frame, decaying timed primitives and incrementing frameIndex.
     * @param deltaSeconds Frame delta time in seconds; clamped to [0, maxDeltaSeconds].
     * @note If already InFrame, archives the previous frame first (equivalent to EndFrame()).
     * @note The first BeginFrame() after Create() or Reset() sets frameIndex to 1.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void BeginFrame(double deltaSeconds) noexcept;

    /**
     * @brief Archives the current frame statistics snapshot and returns to Idle.
     * @note Errors: No-op when uninitialized or already Idle; noexcept.
     */
    void EndFrame() noexcept;

    /**
     * @brief Clears draw buffers, the active frame, history, and archived snapshots.
     * @note After Reset(), frameIndex returns to 0 and the next BeginFrame() sets it to 1.
     * @note Errors: No-op when uninitialized; noexcept.
     */
    void Reset() noexcept;

    /**
     * @brief Begins a named CPU timing scope for the current frame.
     * @param name Scope name sanitized to printable ASCII.
     * @note Overflow increments droppedScopes and ignoredScopeDepth to keep the parent stack balanced.
     * @note If collection is disabled while a parent scope is still open, ignoredScopeDepth is incremented
     *       so the matching EndScope() cannot pop the parent.
     * @note Errors: No-op when uninitialized or outside InFrame; noexcept.
     */
    void BeginScope(std::string_view name) noexcept;

    /**
     * @brief Ends the innermost CPU timing scope.
     * @note If ignoredScopeDepth > 0, only decrements that counter and does not pop a parent scope.
     * @note Remains paired with BeginScope() even if stats collection is toggled during the frame.
     * @note Errors: No-op when uninitialized, outside InFrame, or the stack is empty; noexcept.
     */
    void EndScope() noexcept;

    /**
     * @brief Appends a counter metric for the current frame.
     * @param category Metric category sanitized to printable ASCII.
     * @param name Metric name sanitized to printable ASCII.
     * @param value Counter value stored as double.
     * @note Same-name metrics are appended in O(1) without aggregation.
     * @note Legal throughout BeginFrame..EndFrame, including after ExtractDrawSnapshot().
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void RecordCounter(std::string_view category, std::string_view name, std::int64_t value) noexcept;

    /**
     * @brief Appends a gauge metric for the current frame.
     * @param category Metric category sanitized to printable ASCII.
     * @param name Metric name sanitized to printable ASCII.
     * @param value Gauge value.
     * @note Same-name metrics are appended in O(1) without aggregation.
     * @note Legal throughout BeginFrame..EndFrame, including after ExtractDrawSnapshot().
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void RecordGauge(std::string_view category, std::string_view name, double value) noexcept;

    /**
     * @brief Appends a timing metric in milliseconds for the current frame.
     * @param category Metric category sanitized to printable ASCII.
     * @param name Metric name sanitized to printable ASCII.
     * @param milliseconds Timing value in milliseconds.
     * @note Same-name metrics are appended in O(1) without aggregation.
     * @note Legal throughout BeginFrame..EndFrame, including after ExtractDrawSnapshot().
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void RecordTimingMs(std::string_view category, std::string_view name, double milliseconds) noexcept;

    /**
     * @brief Submits one debug line segment.
     * @param start Line start position.
     * @param end Line end position.
     * @param options Color, duration, and depth-test options.
     * @note Non-finite coordinates are ignored. Capacity overflow drops the whole primitive.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawLine(const Core::Math::Vec3& start, const Core::Math::Vec3& end,
                  const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits a ray expanded to one line segment.
     * @param origin Ray origin.
     * @param direction Ray direction (normalized internally).
     * @param length Ray length; must be > 0.
     * @param options Color, duration, and depth-test options.
     * @note Non-finite inputs, length <= 0, or near-zero direction are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawRay(const Core::Math::Vec3& origin, const Core::Math::Vec3& direction, float length,
                 const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits an axis-aligned box expanded to 12 line segments.
     * @param aabb Axis-aligned bounding box.
     * @param options Color, duration, and depth-test options.
     * @note Invalid or non-finite AABBs are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawAabb(const Core::Math::Aabb& aabb, const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits an oriented box expanded to 12 line segments.
     * @param center Box center.
     * @param halfExtents Positive half-extents along local axes.
     * @param rotation Box orientation.
     * @param options Color, duration, and depth-test options.
     * @note Non-finite inputs, any negative half-extent, or a near-zero quaternion are ignored.
     *       Non-unit rotations are normalized before expansion.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawBox(const Core::Math::Vec3& center, const Core::Math::Vec3& halfExtents, const Core::Math::Quat& rotation,
                 const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits a transformed unit cube [-0.5, 0.5]^3 expanded to 12 line segments.
     * @param worldTransform World transform applied to the unit cube.
     * @param options Color, duration, and depth-test options.
     * @note Any non-finite matrix element is ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawBox(const Core::Math::Mat4& worldTransform, const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits a sphere expanded to three orthogonal great circles.
     * @param center Sphere center.
     * @param radius Sphere radius; must be > 0.
     * @param segments Circle tessellation clamped to [8, 64] (default 16).
     * @param options Color, duration, and depth-test options.
     * @note Line count is 3 * clamped segments. Non-finite inputs or radius <= 0 are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawSphere(const Core::Math::Vec3& center, float radius, std::uint32_t segments = 16U,
                    const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits a circle expanded to line segments.
     * @param center Circle center.
     * @param normal Circle plane normal.
     * @param radius Circle radius; must be > 0.
     * @param segments Tessellation clamped to [8, 64] (default 24).
     * @param options Color, duration, and depth-test options.
     * @note Non-finite inputs, radius <= 0, or a near-zero normal are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawCircle(const Core::Math::Vec3& center, const Core::Math::Vec3& normal, float radius,
                    std::uint32_t segments = 24U, const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits RGB axis lines transformed by the given matrix.
     * @param transform World transform whose origin and axes are drawn.
     * @param axisLength Axis length; must be > 0 (default 1).
     * @param durationSeconds Lifetime in seconds; <= 0 is single-frame.
     * @param depthTest True to write the depth-tested bucket; false for overlay.
     * @note +X is red, +Y is green, +Z is blue. Non-finite inputs or axisLength <= 0 are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawAxes(const Core::Math::Mat4& transform, float axisLength = 1.0F, float durationSeconds = 0.0F,
                  bool depthTest = true) noexcept;

    /**
     * @brief Submits an XZ-plane grid expanded to line segments.
     * @param origin Grid origin.
     * @param cellSize Cell size; must be > 0.
     * @param halfCellCount Half-extent in cells, clamped to [1, 128].
     * @param options Color, duration, and depth-test options.
     * @note Line count is 2 * (2 * clampedHalfCellCount + 1). Non-finite inputs or cellSize <= 0 are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawGrid(const Core::Math::Vec3& origin, float cellSize, std::uint32_t halfCellCount,
                  const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Submits a view frustum reconstructed from an inverse view-projection matrix.
     * @param inverseViewProjection Inverse of the view-projection matrix.
     * @param depthMode Clip-space depth convention used to choose near/far NDC Z.
     * @param options Color, duration, and depth-test options.
     * @note Expands to 12 edges. Non-finite matrices or abs(w) < kEpsilon after unprojection are ignored.
     * @note Errors: No-op when uninitialized, disabled, or outside InFrame; noexcept.
     */
    void DrawFrustum(const Core::Math::Mat4& inverseViewProjection, Core::Math::ClipDepthMode depthMode,
                     const DebugDrawOptions& options = {}) noexcept;

    /**
     * @brief Clears collected debug primitives for the current frame.
     * @param includeTimed When true, also clears timed primitives.
     * @note Errors: No-op when uninitialized or outside InFrame; noexcept.
     */
    void ClearDrawPrimitives(bool includeTimed = true) noexcept;

    /**
     * @brief Copies currently visible line segments into the frozen draw snapshot.
     * @return Frozen LineList snapshot. Pointers remain valid until the next ExtractDrawSnapshot(), Reset(), or destruction.
     * @note Idempotent. In Idle, extracts remaining timed lines only.
     * @note Errors: Returns an empty snapshot when uninitialized; noexcept.
     */
    [[nodiscard]] DebugDrawSnapshot ExtractDrawSnapshot() noexcept;

    /**
     * @brief Returns the last frozen draw snapshot without recopying.
     * @return Last extracted snapshot, or an empty snapshot if none has been extracted.
     * @note Errors: Returns an empty snapshot when uninitialized; noexcept.
     */
    [[nodiscard]] DebugDrawSnapshot GetDrawSnapshot() const noexcept;

    /**
     * @brief Returns the last EndFrame() archived statistics snapshot.
     * @return Archived stats snapshot. Pointers remain valid until the next EndFrame(), Reset(), or destruction.
     * @note Errors: Returns an empty snapshot when uninitialized; noexcept.
     */
    [[nodiscard]] DebugStatsSnapshot GetStatsSnapshot() const noexcept;

    /**
     * @brief Formats the last archived statistics summary into a caller-owned buffer.
     * @param outBuffer Destination character buffer.
     * @param outCapacity Capacity of outBuffer in bytes, including the trailing null terminator.
     * @return Bytes written excluding the trailing '\\0'. Returns 0 if outBuffer is null or outCapacity is 0.
     * @note Overflow follows Core::FormatBuffer semantics: truncate and append "...".
     * @note Uninitialized contexts return 0. Idle and InFrame emit the last archived summary.
     * @note Errors: Never fails; noexcept.
     */
    std::size_t FormatSummary(char* outBuffer, std::size_t outCapacity) const noexcept;

    /**
     * @brief Formats the last archived statistics summary into a Core::FormatBuffer.
     * @tparam Capacity FormatBuffer capacity in bytes.
     * @param outBuffer Destination buffer; cleared before writing.
     * @return Bytes written into outBuffer excluding the trailing '\\0'.
     * @note Overflow truncates with "..." and sets outBuffer.IsTruncated().
     * @note Errors: Never fails; noexcept.
     */
    template <std::size_t Capacity> std::size_t FormatSummary(Core::FormatBuffer<Capacity>& outBuffer) const noexcept
    {
        outBuffer.Clear();
        char temp[Capacity + 1U]{};
        const std::size_t written = FormatSummary(temp, Capacity + 1U);
        outBuffer.AppendRaw(std::string_view(temp, written));
        return outBuffer.Size();
    }

    /**
     * @brief Formats the last archived summary and emits it through the injected logger.
     * @param level Log severity.
     * @param category Log category passed through to Logger::LogMessage.
     * @note Uses Core::FormatBuffer<1024U> and Logger::LogMessage so user names are never reparsed as "{}" templates.
     * @note No-op when uninitialized or logger is null.
     * @note Errors: Never fails; noexcept.
     */
    void LogSummary(Core::LogLevel level = Core::LogLevel::Info, std::string_view category = "Debug") const noexcept;

private:
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::Debug
