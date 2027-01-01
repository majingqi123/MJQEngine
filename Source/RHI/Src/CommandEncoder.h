#pragma once

#include <MJQ/Core/Memory.h>
#include <MJQ/RHI/Barrier.h>
#include <MJQ/RHI/Pipeline.h>
#include <MJQ/RHI/RenderPass.h>
#include <MJQ/RHI/RhiHandles.h>
#include <MJQ/RHI/RhiTypes.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace MJQ::RHI
{
enum class CommandOpcode : std::uint16_t
{
    BeginRenderPass = 1,
    EndRenderPass = 2,
    SetViewport = 3,
    SetScissor = 4,
    SetGraphicsPipeline = 5,
    SetBindGroup = 6,
    SetVertexBuffer = 7,
    SetIndexBuffer = 8,
    Draw = 9,
    DrawIndexed = 10,
    BeginDebugGroup = 11,
    EndDebugGroup = 12,
    ResourceBarrier = 13
};

struct CommandHeader
{
    CommandOpcode opcode = CommandOpcode::EndRenderPass;
    std::uint16_t reserved = 0U;
    std::uint32_t payloadBytes = 0U;
};
static_assert(sizeof(CommandHeader) == 8U);

struct ResourceBarrierPayload
{
    std::uint32_t textureBarrierCount = 0U;
    std::uint32_t bufferBarrierCount = 0U;
};

struct SetBindGroupPayload
{
    std::uint32_t groupIndex = 0U;
    BindGroupHandle group{};
    std::uint32_t dynamicOffsetCount = 0U;
};

struct SetVertexBufferPayload
{
    std::uint32_t slot = 0U;
    BufferHandle buffer{};
    std::uint64_t offset = 0U;
};

struct SetIndexBufferPayload
{
    BufferHandle buffer{};
    IndexType type = IndexType::Uint16;
    std::uint64_t offset = 0U;
};

struct DrawPayload
{
    std::uint32_t vertexCount = 0U;
    std::uint32_t instanceCount = 1U;
    std::uint32_t firstVertex = 0U;
    std::uint32_t firstInstance = 0U;
};

struct DrawIndexedPayload
{
    std::uint32_t indexCount = 0U;
    std::uint32_t instanceCount = 1U;
    std::uint32_t firstIndex = 0U;
    std::int32_t vertexOffset = 0;
    std::uint32_t firstInstance = 0U;
};

class CommandEncoder
{
public:
    explicit CommandEncoder(Core::Allocator& allocator) noexcept;
    ~CommandEncoder() noexcept;

    CommandEncoder(const CommandEncoder&) = delete;
    CommandEncoder& operator=(const CommandEncoder&) = delete;
    CommandEncoder(CommandEncoder&&) = delete;
    CommandEncoder& operator=(CommandEncoder&&) = delete;

    [[nodiscard]] bool Reserve(std::size_t additionalBytes) noexcept;
    void ResetCursor() noexcept;
    void Release() noexcept;

    [[nodiscard]] bool WriteBeginRenderPass(const RenderPassBeginDesc& desc) noexcept;
    [[nodiscard]] bool WriteEndRenderPass() noexcept;
    [[nodiscard]] bool WriteSetViewport(const Viewport& viewport) noexcept;
    [[nodiscard]] bool WriteSetScissor(const ScissorRect& rect) noexcept;
    [[nodiscard]] bool WriteSetGraphicsPipeline(GraphicsPipelineHandle pipeline) noexcept;
    [[nodiscard]] bool WriteSetBindGroup(std::uint32_t groupIndex, BindGroupHandle group,
                                         std::span<const std::uint32_t> dynamicOffsets) noexcept;
    [[nodiscard]] bool WriteSetVertexBuffer(std::uint32_t slot, BufferHandle buffer, std::uint64_t offset) noexcept;
    [[nodiscard]] bool WriteSetIndexBuffer(BufferHandle buffer, IndexType type, std::uint64_t offset) noexcept;
    [[nodiscard]] bool WriteDraw(const DrawPayload& payload) noexcept;
    [[nodiscard]] bool WriteDrawIndexed(const DrawIndexedPayload& payload) noexcept;
    [[nodiscard]] bool WriteBeginDebugGroup(std::string_view label) noexcept;
    [[nodiscard]] bool WriteEndDebugGroup() noexcept;
    [[nodiscard]] bool WriteResourceBarrier(std::span<const TextureBarrier> textureBarriers,
                                            std::span<const BufferBarrier> bufferBarriers) noexcept;

    [[nodiscard]] const std::byte* GetData() const noexcept
    {
        return m_data;
    }

    [[nodiscard]] std::size_t GetSizeBytes() const noexcept
    {
        return m_sizeBytes;
    }

    [[nodiscard]] std::uint32_t GetCommandCount() const noexcept
    {
        return m_commandCount;
    }

private:
    [[nodiscard]] bool WriteCommand(CommandOpcode opcode, const void* payload, std::uint32_t payloadBytes) noexcept;
    [[nodiscard]] bool WriteBytes(const void* data, std::size_t sizeBytes) noexcept;

    Core::Allocator* m_allocator = nullptr;
    std::byte* m_data = nullptr;
    std::size_t m_capacityBytes = 0U;
    std::size_t m_sizeBytes = 0U;
    std::uint32_t m_commandCount = 0U;
};
} // namespace MJQ::RHI
