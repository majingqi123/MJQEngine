#pragma once

#include <MJQ/Core/Memory.h>
#include <MJQ/Core/Result.h>
#include <MJQ/Core/Types.h>
#include <MJQ/EngineExport.h>
#include <MJQ/RHI/Barrier.h>
#include <MJQ/RHI/Pipeline.h>
#include <MJQ/RHI/RenderPass.h>
#include <MJQ/RHI/RhiError.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/RHI/RhiTypes.h>

#include <cstdint>
#include <span>
#include <string_view>

namespace MJQ::RHI
{
/**
 * @brief CPU-side deferred command recorder.
 *
 * Recording never touches the graphics API. A single CommandList instance is not thread-safe.
 * Misuse sets a sticky CommandListInvalidState that End() and Device::Submit() report.
 *
 * @note Thread safety: Any thread may create and record, but one instance must be used by only one thread at a time.
 */
class MJQ_ENGINE_API CommandList
{
public:
    /**
     * @brief Creates an empty command list.
     * @param allocator Optional allocator; nullptr selects the process default allocator.
     * @return Active CommandList, or Core::Error on allocation failure.
     * @note Thread safety: Thread-safe with respect to other Create calls.
     * @note Errors: Returns OutOfMemory; noexcept.
     */
    [[nodiscard]] static Core::Result<CommandList> Create(Core::Allocator* allocator = nullptr) noexcept;

    /**
     * @brief Constructs an empty, invalid CommandList.
     * @note Errors: Never fails; noexcept.
     */
    CommandList() noexcept = default;

    /**
     * @brief Destroys the command list and releases its CPU buffer.
     * @note Errors: Never fails; noexcept.
     */
    ~CommandList() noexcept;

    CommandList(const CommandList&) = delete;
    CommandList& operator=(const CommandList&) = delete;

    /**
     * @brief Move-constructs from another CommandList, leaving other empty.
     * @param other Source command list.
     * @note Errors: Never fails; noexcept.
     */
    CommandList(CommandList&& other) noexcept;

    /**
     * @brief Move-assigns from another CommandList, leaving other empty.
     * @param other Source command list.
     * @return Reference to this command list.
     * @note Errors: Never fails; noexcept.
     */
    CommandList& operator=(CommandList&& other) noexcept;

    /**
     * @brief Starts a new recording, resetting the command cursor for reuse.
     * @return Success, or CommandListInvalidState / OutOfMemory.
     * @note Errors: Returns CommandListInvalidState or OutOfMemory; noexcept.
     */
    [[nodiscard]] Core::Result<void> Begin() noexcept;

    /**
     * @brief Finishes recording.
     * @return Success, or CommandListInvalidState if recording was invalid or not begun.
     * @note Errors: Returns CommandListInvalidState; noexcept.
     */
    [[nodiscard]] Core::Result<void> End() noexcept;

    /**
     * @brief Clears recorded commands and sticky error state so the list can Begin() again.
     * @note Errors: Never fails; noexcept.
     */
    void Reset() noexcept;

    /**
     * @brief Records the start of a dynamic render pass.
     * @param desc Pass targets, load/store ops, and clear values.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void BeginRenderPass(const RenderPassBeginDesc& desc) noexcept;

    /**
     * @brief Records the end of the current render pass.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void EndRenderPass() noexcept;

    /**
     * @brief Records a batch of explicit texture and buffer state transitions outside a render pass.
     *
     * For buffer-only barriers, pass an empty first span: ResourceBarrier({}, bufferBarriers).
     * State validation (Recording and outside any render pass) runs before checking for empty spans,
     * so calling with empty spans while not recording or inside a render pass still sets sticky
     * CommandListInvalidState. When valid and both spans are empty, the call is a no-op.
     *
     * @param textureBarriers Texture barrier batch; borrowed only for this call.
     * @param bufferBarriers Buffer barrier batch; borrowed only for this call.
     * @note Errors: Misuse or encoding overflow/OOM sets sticky CommandListInvalidState; noexcept.
     */
    void ResourceBarrier(std::span<const TextureBarrier> textureBarriers,
                         std::span<const BufferBarrier> bufferBarriers = {}) noexcept;

    /**
     * @brief Records a viewport using a top-left origin.
     * @param viewport Viewport rectangle and depth range.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetViewport(const Viewport& viewport) noexcept;

    /**
     * @brief Records a scissor rectangle using a top-left origin.
     * @param rect Scissor rectangle.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetScissor(const ScissorRect& rect) noexcept;

    /**
     * @brief Records the graphics pipeline to use for subsequent draws.
     * @param pipeline Pipeline handle.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetGraphicsPipeline(GraphicsPipelineHandle pipeline) noexcept;

    /**
     * @brief Records a bind group and optional dynamic uniform offsets.
     * @param groupIndex Bind group index in [0, 4).
     * @param group Bind group handle.
     * @param dynamicOffsets Dynamic uniform buffer offsets; borrowed only for this call.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetBindGroup(std::uint32_t groupIndex, BindGroupHandle group,
                      std::span<const std::uint32_t> dynamicOffsets = {}) noexcept;

    /**
     * @brief Records a vertex buffer binding.
     * @param slot Vertex buffer slot.
     * @param buffer Buffer handle.
     * @param offset Byte offset into the buffer.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetVertexBuffer(std::uint32_t slot, BufferHandle buffer, std::uint64_t offset = 0U) noexcept;

    /**
     * @brief Records an index buffer binding.
     * @param buffer Buffer handle.
     * @param type Index element type.
     * @param offset Byte offset into the buffer.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void SetIndexBuffer(BufferHandle buffer, IndexType type, std::uint64_t offset = 0U) noexcept;

    /**
     * @brief Records a non-indexed draw.
     * @param vertexCount Number of vertices.
     * @param instanceCount Number of instances.
     * @param firstVertex First vertex index.
     * @param firstInstance First instance index.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void Draw(std::uint32_t vertexCount, std::uint32_t instanceCount = 1U, std::uint32_t firstVertex = 0U,
              std::uint32_t firstInstance = 0U) noexcept;

    /**
     * @brief Records an indexed draw.
     * @param indexCount Number of indices.
     * @param instanceCount Number of instances.
     * @param firstIndex First index.
     * @param vertexOffset Value added to each index.
     * @param firstInstance First instance index.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void DrawIndexed(std::uint32_t indexCount, std::uint32_t instanceCount = 1U, std::uint32_t firstIndex = 0U,
                     std::int32_t vertexOffset = 0, std::uint32_t firstInstance = 0U) noexcept;

    /**
     * @brief Records a debug group begin marker.
     * @param label Debug label; borrowed only for this call.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void BeginDebugGroup(std::string_view label) noexcept;

    /**
     * @brief Records a debug group end marker.
     * @note Errors: Misuse sets sticky CommandListInvalidState; noexcept.
     */
    void EndDebugGroup() noexcept;

    /**
     * @brief Returns the number of commands recorded since the last Begin().
     * @return Recorded command count.
     * @note Thread safety: Not thread-safe; the caller must not concurrently mutate this instance.
     * @note Errors: Never fails; noexcept.
     */
    [[nodiscard]] std::uint32_t GetRecordedCommandCount() const noexcept;

private:
    friend struct CommandListAccess;
    struct Impl;
    Impl* m_impl = nullptr;
};
} // namespace MJQ::RHI
