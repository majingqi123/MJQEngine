#include <MJQ/RHI/CommandList.h>

#include <MJQ/Core/Error.h>
#include <MJQ/RHI/Pipeline.h>
#include <MJQ/RHI/RhiError.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <utility>

#include "CommandEncoder.h"
#include "CommandListInternal.h"

namespace MJQ::RHI
{
namespace
{
constexpr std::size_t kInitialCommandBufferBytes = 4096U;

struct DefaultAllocatorHolder
{
    static Core::SystemAllocator s_instance;
};

Core::SystemAllocator DefaultAllocatorHolder::s_instance;

[[nodiscard]] Core::Allocator* ResolveAllocator(Core::Allocator* allocator) noexcept
{
    return allocator != nullptr ? allocator : &DefaultAllocatorHolder::s_instance;
}

enum class CommandListState : std::uint8_t
{
    Idle = 0,
    Recording = 1,
    Ended = 2
};
} // namespace

CommandEncoder::CommandEncoder(Core::Allocator& allocator) noexcept : m_allocator(&allocator) {}

CommandEncoder::~CommandEncoder() noexcept
{
    Release();
}

bool CommandEncoder::Reserve(std::size_t additionalBytes) noexcept
{
    if (m_allocator == nullptr)
    {
        return false;
    }
    if (additionalBytes > (std::numeric_limits<std::size_t>::max() - m_sizeBytes))
    {
        return false;
    }

    const std::size_t requiredBytes = m_sizeBytes + additionalBytes;
    if (requiredBytes <= m_capacityBytes)
    {
        return true;
    }

    std::size_t newCapacity = m_capacityBytes == 0U ? kInitialCommandBufferBytes : m_capacityBytes;
    while (newCapacity < requiredBytes)
    {
        if (newCapacity > (std::numeric_limits<std::size_t>::max() / 2U))
        {
            newCapacity = requiredBytes;
            break;
        }
        newCapacity *= 2U;
    }

    void* newMemory = m_allocator->Allocate(newCapacity, alignof(std::max_align_t));
    if (newMemory == nullptr)
    {
        return false;
    }

    auto* newData = static_cast<std::byte*>(newMemory);
    if (m_data != nullptr && m_sizeBytes > 0U)
    {
        std::memcpy(newData, m_data, m_sizeBytes);
    }
    if (m_data != nullptr)
    {
        m_allocator->Deallocate(m_data, m_capacityBytes, alignof(std::max_align_t));
    }

    m_data = newData;
    m_capacityBytes = newCapacity;
    return true;
}

void CommandEncoder::ResetCursor() noexcept
{
    m_sizeBytes = 0U;
    m_commandCount = 0U;
}

void CommandEncoder::Release() noexcept
{
    if (m_allocator != nullptr && m_data != nullptr)
    {
        m_allocator->Deallocate(m_data, m_capacityBytes, alignof(std::max_align_t));
    }
    m_data = nullptr;
    m_capacityBytes = 0U;
    m_sizeBytes = 0U;
    m_commandCount = 0U;
}

bool CommandEncoder::WriteBytes(const void* data, std::size_t sizeBytes) noexcept
{
    if (sizeBytes == 0U)
    {
        return true;
    }
    if (data == nullptr || !Reserve(sizeBytes))
    {
        return false;
    }
    std::memcpy(m_data + m_sizeBytes, data, sizeBytes);
    m_sizeBytes += sizeBytes;
    return true;
}

bool CommandEncoder::WriteCommand(CommandOpcode opcode, const void* payload, std::uint32_t payloadBytes) noexcept
{
    const CommandHeader header{.opcode = opcode, .payloadBytes = payloadBytes};
    if (!WriteBytes(&header, sizeof(header)))
    {
        return false;
    }
    if (payloadBytes > 0U && !WriteBytes(payload, payloadBytes))
    {
        return false;
    }
    ++m_commandCount;
    return true;
}

bool CommandEncoder::WriteBeginRenderPass(const RenderPassBeginDesc& desc) noexcept
{
    return WriteCommand(CommandOpcode::BeginRenderPass, &desc, static_cast<std::uint32_t>(sizeof(desc)));
}

bool CommandEncoder::WriteEndRenderPass() noexcept
{
    return WriteCommand(CommandOpcode::EndRenderPass, nullptr, 0U);
}

bool CommandEncoder::WriteSetViewport(const Viewport& viewport) noexcept
{
    return WriteCommand(CommandOpcode::SetViewport, &viewport, static_cast<std::uint32_t>(sizeof(viewport)));
}

bool CommandEncoder::WriteSetScissor(const ScissorRect& rect) noexcept
{
    return WriteCommand(CommandOpcode::SetScissor, &rect, static_cast<std::uint32_t>(sizeof(rect)));
}

bool CommandEncoder::WriteSetGraphicsPipeline(GraphicsPipelineHandle pipeline) noexcept
{
    return WriteCommand(CommandOpcode::SetGraphicsPipeline, &pipeline, static_cast<std::uint32_t>(sizeof(pipeline)));
}

bool CommandEncoder::WriteSetBindGroup(std::uint32_t groupIndex, BindGroupHandle group,
                                       std::span<const std::uint32_t> dynamicOffsets) noexcept
{
    if (dynamicOffsets.size() > std::numeric_limits<std::uint32_t>::max())
    {
        return false;
    }

    const SetBindGroupPayload payload{.groupIndex = groupIndex,
                                      .group = group,
                                      .dynamicOffsetCount = static_cast<std::uint32_t>(dynamicOffsets.size())};
    const std::size_t extraBytes = dynamicOffsets.size() * sizeof(std::uint32_t);
    if (extraBytes > (std::numeric_limits<std::uint16_t>::max() - sizeof(payload)))
    {
        return false;
    }

    const auto payloadBytes = static_cast<std::uint32_t>(sizeof(payload) + extraBytes);
    const CommandHeader header{.opcode = CommandOpcode::SetBindGroup, .payloadBytes = payloadBytes};
    if (!WriteBytes(&header, sizeof(header)) || !WriteBytes(&payload, sizeof(payload)))
    {
        return false;
    }
    if (extraBytes > 0U && !WriteBytes(dynamicOffsets.data(), extraBytes))
    {
        return false;
    }
    ++m_commandCount;
    return true;
}

bool CommandEncoder::WriteSetVertexBuffer(std::uint32_t slot, BufferHandle buffer, std::uint64_t offset) noexcept
{
    const SetVertexBufferPayload payload{.slot = slot, .buffer = buffer, .offset = offset};
    return WriteCommand(CommandOpcode::SetVertexBuffer, &payload, static_cast<std::uint32_t>(sizeof(payload)));
}

bool CommandEncoder::WriteSetIndexBuffer(BufferHandle buffer, IndexType type, std::uint64_t offset) noexcept
{
    const SetIndexBufferPayload payload{.buffer = buffer, .type = type, .offset = offset};
    return WriteCommand(CommandOpcode::SetIndexBuffer, &payload, static_cast<std::uint32_t>(sizeof(payload)));
}

bool CommandEncoder::WriteDraw(const DrawPayload& payload) noexcept
{
    return WriteCommand(CommandOpcode::Draw, &payload, static_cast<std::uint32_t>(sizeof(payload)));
}

bool CommandEncoder::WriteDrawIndexed(const DrawIndexedPayload& payload) noexcept
{
    return WriteCommand(CommandOpcode::DrawIndexed, &payload, static_cast<std::uint32_t>(sizeof(payload)));
}

bool CommandEncoder::WriteBeginDebugGroup(std::string_view label) noexcept
{
    if (label.size() > std::numeric_limits<std::uint16_t>::max())
    {
        return false;
    }
    const auto payloadBytes = static_cast<std::uint32_t>(label.size());
    const CommandHeader header{.opcode = CommandOpcode::BeginDebugGroup, .payloadBytes = payloadBytes};
    if (!WriteBytes(&header, sizeof(header)))
    {
        return false;
    }
    if (payloadBytes > 0U && !WriteBytes(label.data(), payloadBytes))
    {
        return false;
    }
    ++m_commandCount;
    return true;
}

bool CommandEncoder::WriteEndDebugGroup() noexcept
{
    return WriteCommand(CommandOpcode::EndDebugGroup, nullptr, 0U);
}

bool CommandEncoder::WriteResourceBarrier(std::span<const TextureBarrier> textureBarriers,
                                          std::span<const BufferBarrier> bufferBarriers) noexcept
{
    if (textureBarriers.size() > std::numeric_limits<std::uint32_t>::max() ||
        bufferBarriers.size() > std::numeric_limits<std::uint32_t>::max())
    {
        return false;
    }

    const auto texCount = static_cast<std::uint32_t>(textureBarriers.size());
    const auto bufCount = static_cast<std::uint32_t>(bufferBarriers.size());
    constexpr std::uint32_t kMaxPayloadBytes =
        std::numeric_limits<std::uint32_t>::max() - static_cast<std::uint32_t>(sizeof(ResourceBarrierPayload));
    if (texCount > (kMaxPayloadBytes / static_cast<std::uint32_t>(sizeof(TextureBarrier))))
    {
        return false;
    }
    const std::uint32_t texBytes = texCount * static_cast<std::uint32_t>(sizeof(TextureBarrier));
    if (bufCount > ((kMaxPayloadBytes - texBytes) / static_cast<std::uint32_t>(sizeof(BufferBarrier))))
    {
        return false;
    }
    const std::uint32_t bufBytes = bufCount * static_cast<std::uint32_t>(sizeof(BufferBarrier));
    const std::uint32_t payloadBytes = static_cast<std::uint32_t>(sizeof(ResourceBarrierPayload)) + texBytes + bufBytes;

    const CommandHeader header{.opcode = CommandOpcode::ResourceBarrier, .reserved = 0U, .payloadBytes = payloadBytes};
    const ResourceBarrierPayload payload{.textureBarrierCount = texCount, .bufferBarrierCount = bufCount};
    if (!Reserve(sizeof(header) + payloadBytes))
    {
        return false;
    }
    if (!WriteBytes(&header, sizeof(header)) || !WriteBytes(&payload, sizeof(payload)))
    {
        return false;
    }
    if (texBytes > 0U && !WriteBytes(textureBarriers.data(), texBytes))
    {
        return false;
    }
    if (bufBytes > 0U && !WriteBytes(bufferBarriers.data(), bufBytes))
    {
        return false;
    }
    ++m_commandCount;
    return true;
}

struct CommandList::Impl
{
    Core::Allocator* allocator = nullptr;
    CommandEncoder encoder;
    CommandListState state = CommandListState::Idle;
    bool stickyInvalid = false;
    bool inRenderPass = false;
    bool pipelineBound = false;
    bool indexBufferBound = false;

    explicit Impl(Core::Allocator& allocatorIn) noexcept : allocator(&allocatorIn), encoder(allocatorIn) {}

    void MarkInvalid() noexcept
    {
        stickyInvalid = true;
    }

    [[nodiscard]] bool EnsureRecording() noexcept
    {
        if (state != CommandListState::Recording || stickyInvalid)
        {
            stickyInvalid = true;
            return false;
        }
        return true;
    }
};

Core::Result<CommandList> CommandList::Create(Core::Allocator* allocator) noexcept
{
    Core::Allocator* resolved = ResolveAllocator(allocator);
    void* memory = resolved->Allocate(sizeof(Impl), alignof(Impl));
    if (memory == nullptr)
    {
        return Core::MakeError(Core::ErrorCode::OutOfMemory);
    }

    CommandList commandList;
    commandList.m_impl = new (memory) Impl(*resolved);
    return commandList;
}

CommandList::~CommandList() noexcept
{
    if (m_impl != nullptr)
    {
        Core::Allocator* allocator = m_impl->allocator;
        m_impl->~Impl();
        allocator->Deallocate(m_impl, sizeof(Impl), alignof(Impl));
        m_impl = nullptr;
    }
}

CommandList::CommandList(CommandList&& other) noexcept : m_impl(other.m_impl)
{
    other.m_impl = nullptr;
}

CommandList& CommandList::operator=(CommandList&& other) noexcept
{
    if (this != &other)
    {
        if (m_impl != nullptr)
        {
            Core::Allocator* allocator = m_impl->allocator;
            m_impl->~Impl();
            allocator->Deallocate(m_impl, sizeof(Impl), alignof(Impl));
        }
        m_impl = other.m_impl;
        other.m_impl = nullptr;
    }
    return *this;
}

Core::Result<void> CommandList::Begin() noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    if (m_impl->state == CommandListState::Recording)
    {
        m_impl->stickyInvalid = true;
        return MakeRhiError(RhiError::CommandListInvalidState);
    }

    m_impl->encoder.ResetCursor();
    m_impl->state = CommandListState::Recording;
    m_impl->stickyInvalid = false;
    m_impl->inRenderPass = false;
    m_impl->pipelineBound = false;
    m_impl->indexBufferBound = false;
    return Core::Result<void>::Ok();
}

Core::Result<void> CommandList::End() noexcept
{
    if (m_impl == nullptr || m_impl->state != CommandListState::Recording)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    if (m_impl->inRenderPass)
    {
        m_impl->stickyInvalid = true;
    }

    m_impl->state = CommandListState::Ended;
    if (m_impl->stickyInvalid)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    return Core::Result<void>::Ok();
}

void CommandList::Reset() noexcept
{
    if (m_impl == nullptr)
    {
        return;
    }
    m_impl->encoder.ResetCursor();
    m_impl->state = CommandListState::Idle;
    m_impl->stickyInvalid = false;
    m_impl->inRenderPass = false;
    m_impl->pipelineBound = false;
    m_impl->indexBufferBound = false;
}

void CommandList::BeginRenderPass(const RenderPassBeginDesc& desc) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteBeginRenderPass(desc))
    {
        m_impl->stickyInvalid = true;
        return;
    }
    m_impl->inRenderPass = true;
    m_impl->pipelineBound = false;
    m_impl->indexBufferBound = false;
}

void CommandList::EndRenderPass() noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteEndRenderPass())
    {
        m_impl->stickyInvalid = true;
        return;
    }
    m_impl->inRenderPass = false;
}

void CommandList::ResourceBarrier(std::span<const TextureBarrier> textureBarriers,
                                  std::span<const BufferBarrier> bufferBarriers) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (textureBarriers.empty() && bufferBarriers.empty())
    {
        return;
    }
    if (!m_impl->encoder.WriteResourceBarrier(textureBarriers, bufferBarriers))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::SetViewport(const Viewport& viewport) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetViewport(viewport))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::SetScissor(const ScissorRect& rect) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetScissor(rect))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::SetGraphicsPipeline(GraphicsPipelineHandle pipeline) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetGraphicsPipeline(pipeline))
    {
        m_impl->stickyInvalid = true;
        return;
    }
    m_impl->pipelineBound = pipeline.IsValid();
}

void CommandList::SetBindGroup(std::uint32_t groupIndex, BindGroupHandle group,
                               std::span<const std::uint32_t> dynamicOffsets) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass || groupIndex >= kMaxBindGroups)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetBindGroup(groupIndex, group, dynamicOffsets))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::SetVertexBuffer(std::uint32_t slot, BufferHandle buffer, std::uint64_t offset) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetVertexBuffer(slot, buffer, offset))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::SetIndexBuffer(BufferHandle buffer, IndexType type, std::uint64_t offset) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    if (!m_impl->encoder.WriteSetIndexBuffer(buffer, type, offset))
    {
        m_impl->stickyInvalid = true;
        return;
    }
    m_impl->indexBufferBound = buffer.IsValid();
}

void CommandList::Draw(std::uint32_t vertexCount, std::uint32_t instanceCount, std::uint32_t firstVertex,
                       std::uint32_t firstInstance) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass || !m_impl->pipelineBound)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    const DrawPayload payload{.vertexCount = vertexCount,
                              .instanceCount = instanceCount,
                              .firstVertex = firstVertex,
                              .firstInstance = firstInstance};
    if (!m_impl->encoder.WriteDraw(payload))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::DrawIndexed(std::uint32_t indexCount, std::uint32_t instanceCount, std::uint32_t firstIndex,
                              std::int32_t vertexOffset, std::uint32_t firstInstance) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()) || !m_impl->inRenderPass || !m_impl->pipelineBound ||
        !m_impl->indexBufferBound)
    {
        if (m_impl != nullptr)
        {
            m_impl->MarkInvalid();
        }
        return;
    }
    const DrawIndexedPayload payload{.indexCount = indexCount,
                                     .instanceCount = instanceCount,
                                     .firstIndex = firstIndex,
                                     .vertexOffset = vertexOffset,
                                     .firstInstance = firstInstance};
    if (!m_impl->encoder.WriteDrawIndexed(payload))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::BeginDebugGroup(std::string_view label) noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()))
    {
        return;
    }
    if (!m_impl->encoder.WriteBeginDebugGroup(label))
    {
        m_impl->stickyInvalid = true;
    }
}

void CommandList::EndDebugGroup() noexcept
{
    if ((m_impl == nullptr || !m_impl->EnsureRecording()))
    {
        return;
    }
    if (!m_impl->encoder.WriteEndDebugGroup())
    {
        m_impl->stickyInvalid = true;
    }
}

std::uint32_t CommandList::GetRecordedCommandCount() const noexcept
{
    return m_impl != nullptr ? m_impl->encoder.GetCommandCount() : 0U;
}

bool CommandListAccess::TryGetEncodedCommandStream(const CommandList& commandList,
                                                   EncodedCommandStream& outStream) noexcept
{
    outStream = EncodedCommandStream{};
    const CommandList::Impl* impl = commandList.m_impl;
    if (impl == nullptr)
    {
        return false;
    }
    outStream.data = impl->encoder.GetData();
    outStream.sizeBytes = impl->encoder.GetSizeBytes();
    outStream.commandCount = impl->encoder.GetCommandCount();
    outStream.hasStickyError = impl->stickyInvalid;
    outStream.isEnded = impl->state == CommandListState::Ended;
    return true;
}

bool TryGetEncodedCommandStream(const CommandList& commandList, EncodedCommandStream& outStream) noexcept
{
    return CommandListAccess::TryGetEncodedCommandStream(commandList, outStream);
}
} // namespace MJQ::RHI
