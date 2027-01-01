#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Core/Types.h>
#include <MJQ/RHI/RhiError.h>

#include <cstdint>
#include <cstring>

#include "CommandEncoder.h"
#include "OpenGLDevice.h"

namespace MJQ::RHI
{
namespace
{
constexpr std::uint32_t kInitialFramebufferCacheCapacity = 8U;

[[nodiscard]] bool HasUsageBits(std::uint32_t usage, std::uint32_t flag) noexcept
{
    return (usage & flag) != 0U;
}

[[nodiscard]] std::uint32_t MipDimension(std::uint32_t size, std::uint32_t mipLevel) noexcept
{
    const std::uint32_t shifted = size >> mipLevel;
    return shifted == 0U ? 1U : shifted;
}

[[nodiscard]] GLenum MapCompareOp(CompareOp op) noexcept
{
    switch (op)
    {
        case CompareOp::Never:
            return GL_NEVER;
        case CompareOp::Less:
            return GL_LESS;
        case CompareOp::Equal:
            return GL_EQUAL;
        case CompareOp::LessEqual:
            return GL_LEQUAL;
        case CompareOp::Greater:
            return GL_GREATER;
        case CompareOp::NotEqual:
            return GL_NOTEQUAL;
        case CompareOp::GreaterEqual:
            return GL_GEQUAL;
        case CompareOp::AlwaysPass:
            return GL_ALWAYS;
        default:
            return GL_LEQUAL;
    }
}

[[nodiscard]] GLenum MapBlendFactor(BlendFactor factor) noexcept
{
    switch (factor)
    {
        case BlendFactor::Zero:
            return GL_ZERO;
        case BlendFactor::One:
            return GL_ONE;
        case BlendFactor::SrcAlpha:
            return GL_SRC_ALPHA;
        case BlendFactor::OneMinusSrcAlpha:
            return GL_ONE_MINUS_SRC_ALPHA;
        case BlendFactor::DstAlpha:
            return GL_DST_ALPHA;
        case BlendFactor::OneMinusDstAlpha:
            return GL_ONE_MINUS_DST_ALPHA;
        default:
            return GL_ONE;
    }
}

[[nodiscard]] GLenum MapBlendOp(BlendOp op) noexcept
{
    switch (op)
    {
        case BlendOp::Subtract:
            return GL_FUNC_SUBTRACT;
        case BlendOp::ReverseSubtract:
            return GL_FUNC_REVERSE_SUBTRACT;
        case BlendOp::Add:
        default:
            return GL_FUNC_ADD;
    }
}

[[nodiscard]] GLenum MapTopology(PrimitiveTopology topology) noexcept
{
    switch (topology)
    {
        case PrimitiveTopology::TriangleStrip:
            return GL_TRIANGLE_STRIP;
        case PrimitiveTopology::LineList:
            return GL_LINES;
        case PrimitiveTopology::LineStrip:
            return GL_LINE_STRIP;
        case PrimitiveTopology::TriangleList:
        default:
            return GL_TRIANGLES;
    }
}

[[nodiscard]] std::uint32_t CountDynamicUniformBindings(const BindGroupLayoutDesc& layout) noexcept
{
    std::uint32_t count = 0U;
    for (std::uint32_t index = 0U; index < layout.entryCount; ++index)
    {
        if (layout.entries[index].type == BindingType::DynamicUniformBuffer)
        {
            ++count;
        }
    }
    return count;
}

[[nodiscard]] constexpr std::uint32_t GetArrayLayerCount(const TextureDesc& desc) noexcept
{
    switch (desc.dimension)
    {
        case TextureDimension::TexCube:
            return 6U;
        case TextureDimension::Tex2D:
        default:
            return 1U;
    }
}

[[nodiscard]] constexpr bool IsValidTextureBarrierState(ResourceState state) noexcept
{
    switch (state)
    {
        case ResourceState::ColorAttachment:
        case ResourceState::DepthStencilWrite:
        case ResourceState::DepthStencilRead:
        case ResourceState::ShaderRead:
        case ResourceState::CopySrc:
        case ResourceState::CopyDst:
            return true;
        case ResourceState::Undefined:
        case ResourceState::Present:
        case ResourceState::VertexBuffer:
        case ResourceState::IndexBuffer:
        case ResourceState::UniformBuffer:
        default:
            return false;
    }
}

[[nodiscard]] constexpr bool IsValidBufferBarrierState(ResourceState state) noexcept
{
    switch (state)
    {
        case ResourceState::VertexBuffer:
        case ResourceState::IndexBuffer:
        case ResourceState::UniformBuffer:
        case ResourceState::CopySrc:
        case ResourceState::CopyDst:
            return true;
        case ResourceState::Undefined:
        case ResourceState::ColorAttachment:
        case ResourceState::DepthStencilWrite:
        case ResourceState::DepthStencilRead:
        case ResourceState::ShaderRead:
        case ResourceState::Present:
        default:
            return false;
    }
}

[[nodiscard]] bool IsTextureStateCompatible(ResourceState state, const TextureDesc& desc,
                                            const FormatInfo& formatInfo) noexcept
{
    const auto usage = static_cast<std::uint32_t>(desc.usage);
    switch (state)
    {
        case ResourceState::ColorAttachment:
            return !formatInfo.isDepth &&
                   HasUsageBits(usage, static_cast<std::uint32_t>(TextureUsage::RenderAttachment));
        case ResourceState::DepthStencilWrite:
        case ResourceState::DepthStencilRead:
            return formatInfo.isDepth &&
                   HasUsageBits(usage, static_cast<std::uint32_t>(TextureUsage::RenderAttachment));
        case ResourceState::ShaderRead:
            return HasUsageBits(usage, static_cast<std::uint32_t>(TextureUsage::Sampled));
        case ResourceState::CopySrc:
            return HasUsageBits(usage, static_cast<std::uint32_t>(TextureUsage::CopySrc));
        case ResourceState::CopyDst:
            return HasUsageBits(usage, static_cast<std::uint32_t>(TextureUsage::CopyDst));
        default:
            return false;
    }
}

[[nodiscard]] bool IsBufferStateCompatible(ResourceState state, BufferUsage bufferUsage) noexcept
{
    const auto usage = static_cast<std::uint32_t>(bufferUsage);
    switch (state)
    {
        case ResourceState::VertexBuffer:
            return HasUsageBits(usage, static_cast<std::uint32_t>(BufferUsage::Vertex));
        case ResourceState::IndexBuffer:
            return HasUsageBits(usage, static_cast<std::uint32_t>(BufferUsage::Index));
        case ResourceState::UniformBuffer:
            return HasUsageBits(usage, static_cast<std::uint32_t>(BufferUsage::Uniform));
        case ResourceState::CopySrc:
            return HasUsageBits(usage, static_cast<std::uint32_t>(BufferUsage::CopySrc));
        case ResourceState::CopyDst:
            return HasUsageBits(usage, static_cast<std::uint32_t>(BufferUsage::CopyDst));
        default:
            return false;
    }
}

[[nodiscard]] constexpr bool IsWriteResourceState(ResourceState state) noexcept
{
    switch (state)
    {
        case ResourceState::ColorAttachment:
        case ResourceState::DepthStencilWrite:
        case ResourceState::CopyDst:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] constexpr GLbitfield ComputeTextureBarrierBits(ResourceState beforeState,
                                                             ResourceState afterState) noexcept
{
    if (!IsWriteResourceState(beforeState) || beforeState == afterState)
    {
        return 0U;
    }
    switch (afterState)
    {
        case ResourceState::ShaderRead:
            return GL_TEXTURE_FETCH_BARRIER_BIT;
        case ResourceState::ColorAttachment:
        case ResourceState::DepthStencilWrite:
        case ResourceState::DepthStencilRead:
            return GL_FRAMEBUFFER_BARRIER_BIT;
        case ResourceState::CopySrc:
        case ResourceState::CopyDst:
            return GL_TEXTURE_UPDATE_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT;
        default:
            return 0U;
    }
}

[[nodiscard]] constexpr GLbitfield ComputeBufferBarrierBits(ResourceState beforeState,
                                                            ResourceState afterState) noexcept
{
    if (!IsWriteResourceState(beforeState) || beforeState == afterState)
    {
        return 0U;
    }
    switch (afterState)
    {
        case ResourceState::VertexBuffer:
            return GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT;
        case ResourceState::IndexBuffer:
            return GL_ELEMENT_ARRAY_BARRIER_BIT;
        case ResourceState::UniformBuffer:
            return GL_UNIFORM_BARRIER_BIT;
        case ResourceState::CopySrc:
        case ResourceState::CopyDst:
            return GL_BUFFER_UPDATE_BARRIER_BIT;
        default:
            return 0U;
    }
}

static_assert(ComputeTextureBarrierBits(ResourceState::Undefined, ResourceState::ShaderRead) == 0U);
static_assert(ComputeTextureBarrierBits(ResourceState::ShaderRead, ResourceState::CopySrc) == 0U);
static_assert(ComputeTextureBarrierBits(ResourceState::ColorAttachment, ResourceState::ColorAttachment) == 0U);
static_assert(ComputeTextureBarrierBits(ResourceState::DepthStencilWrite, ResourceState::DepthStencilWrite) == 0U);
static_assert(ComputeTextureBarrierBits(ResourceState::CopyDst, ResourceState::CopyDst) == 0U);
static_assert(ComputeTextureBarrierBits(ResourceState::ColorAttachment, ResourceState::ShaderRead) ==
              GL_TEXTURE_FETCH_BARRIER_BIT);
static_assert(ComputeTextureBarrierBits(ResourceState::DepthStencilWrite, ResourceState::DepthStencilRead) ==
              GL_FRAMEBUFFER_BARRIER_BIT);
static_assert(ComputeTextureBarrierBits(ResourceState::ColorAttachment, ResourceState::CopySrc) ==
              (GL_TEXTURE_UPDATE_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT));
static_assert(ComputeTextureBarrierBits(ResourceState::CopyDst, ResourceState::ColorAttachment) ==
              GL_FRAMEBUFFER_BARRIER_BIT);

static_assert(ComputeBufferBarrierBits(ResourceState::Undefined, ResourceState::VertexBuffer) == 0U);
static_assert(ComputeBufferBarrierBits(ResourceState::CopySrc, ResourceState::UniformBuffer) == 0U);
static_assert(ComputeBufferBarrierBits(ResourceState::CopyDst, ResourceState::CopyDst) == 0U);
static_assert(ComputeBufferBarrierBits(ResourceState::CopyDst, ResourceState::VertexBuffer) ==
              GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
static_assert(ComputeBufferBarrierBits(ResourceState::CopyDst, ResourceState::IndexBuffer) ==
              GL_ELEMENT_ARRAY_BARRIER_BIT);
static_assert(ComputeBufferBarrierBits(ResourceState::CopyDst, ResourceState::UniformBuffer) == GL_UNIFORM_BARRIER_BIT);
static_assert(ComputeBufferBarrierBits(ResourceState::CopyDst, ResourceState::CopySrc) == GL_BUFFER_UPDATE_BARRIER_BIT);

[[nodiscard]] bool DecodeBarrierCounts(const std::byte* payload, std::uint32_t payloadBytes,
                                       ResourceBarrierPayload& outCounts) noexcept
{
    if (payloadBytes < sizeof(ResourceBarrierPayload))
    {
        return false;
    }
    std::memcpy(&outCounts, payload, sizeof(outCounts));
    const std::uint32_t remaining = payloadBytes - static_cast<std::uint32_t>(sizeof(ResourceBarrierPayload));
    if (outCounts.textureBarrierCount > (remaining / static_cast<std::uint32_t>(sizeof(TextureBarrier))))
    {
        return false;
    }
    const std::uint32_t texBytes = outCounts.textureBarrierCount * static_cast<std::uint32_t>(sizeof(TextureBarrier));
    const std::uint32_t afterTex = remaining - texBytes;
    if (outCounts.bufferBarrierCount > (afterTex / static_cast<std::uint32_t>(sizeof(BufferBarrier))))
    {
        return false;
    }
    const std::uint32_t bufBytes = outCounts.bufferBarrierCount * static_cast<std::uint32_t>(sizeof(BufferBarrier));
    return bufBytes == afterTex;
}

[[nodiscard]] bool DecodeHeader(const EncodedCommandStream& stream, std::size_t& cursor, CommandHeader& header,
                                const std::byte*& payload) noexcept
{
    if (cursor + sizeof(CommandHeader) > stream.sizeBytes)
    {
        return false;
    }
    std::memcpy(&header, stream.data + cursor, sizeof(CommandHeader));
    if (header.reserved != 0U)
    {
        return false;
    }
    cursor += sizeof(CommandHeader);
    if (header.payloadBytes > (stream.sizeBytes - cursor))
    {
        return false;
    }
    payload = stream.data + cursor;
    cursor += header.payloadBytes;
    return true;
}

[[nodiscard]] Core::Error ValidatePipelineCompatibility(const PipelineSlot& pipeline,
                                                        const PassSignature& pass) noexcept
{
    if (pipeline.desc.colorFormatCount != pass.colorFormatCount)
    {
        return MakeRhiError(RhiError::IncompatiblePipeline);
    }
    for (std::uint32_t index = 0U; index < pass.colorFormatCount; ++index)
    {
        if (pipeline.desc.colorFormats[index] != pass.colorFormats[index])
        {
            return MakeRhiError(RhiError::IncompatiblePipeline);
        }
    }
    if (pipeline.desc.depthStencilFormat != pass.depthStencilFormat)
    {
        return MakeRhiError(RhiError::IncompatiblePipeline);
    }
    return Core::Error{};
}

void ResetClearState(GladGLContext& gl) noexcept
{
    gl.Disable(GL_SCISSOR_TEST);
    gl.ColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl.DepthMask(GL_TRUE);
    gl.StencilMask(0xFF);
}

void ApplyViewport(GladGLContext& gl, const Viewport& viewport, std::uint32_t targetHeight) noexcept
{
    const float glY = static_cast<float>(targetHeight) - (viewport.y + viewport.height);
    gl.Viewport(static_cast<GLint>(viewport.x), static_cast<GLint>(glY), static_cast<GLsizei>(viewport.width),
                static_cast<GLsizei>(viewport.height));
    gl.DepthRange(static_cast<GLdouble>(viewport.minDepth), static_cast<GLdouble>(viewport.maxDepth));
}

void ApplyScissor(GladGLContext& gl, const ScissorRect& rect, std::uint32_t targetHeight) noexcept
{
    const GLint glY = static_cast<GLint>(targetHeight) - static_cast<GLint>(rect.y + rect.height);
    gl.Enable(GL_SCISSOR_TEST);
    gl.Scissor(rect.x, glY, static_cast<GLsizei>(rect.width), static_cast<GLsizei>(rect.height));
}

void ApplyDefaultPassState(GladGLContext& gl, const PassSignature& pass) noexcept
{
    Viewport viewport{};
    viewport.width = static_cast<float>(pass.width);
    viewport.height = static_cast<float>(pass.height);
    viewport.maxDepth = 1.0F;
    ApplyViewport(gl, viewport, pass.height);
    ScissorRect scissor{};
    scissor.width = pass.width;
    scissor.height = pass.height;
    ApplyScissor(gl, scissor, pass.height);
}

[[nodiscard]] bool CacheEntryMatches(const FramebufferCacheEntry& entry, std::uint64_t key, const GLuint* colorIds,
                                     const GLint* colorMips, const GLint* colorLayers, std::uint32_t colorCount,
                                     GLuint depthId, GLint depthMip, GLint depthLayer) noexcept
{
    if (!entry.occupied || entry.key != key || entry.colorCount != colorCount || entry.depthId != depthId ||
        entry.depthMip != depthMip || entry.depthLayer != depthLayer)
    {
        return false;
    }
    for (std::uint32_t index = 0U; index < colorCount; ++index)
    {
        if (entry.colorIds[index] != colorIds[index] || entry.colorMips[index] != colorMips[index] ||
            entry.colorLayers[index] != colorLayers[index])
        {
            return false;
        }
    }
    return true;
}
} // namespace

void Device::Impl::DestroyFramebufferCache() noexcept
{
    if (framebufferCache != nullptr)
    {
        if (gl.DeleteFramebuffers != nullptr)
        {
            for (std::uint32_t index = 0U; index < framebufferCacheCapacity; ++index)
            {
                if (framebufferCache[index].occupied && framebufferCache[index].fbo != 0U)
                {
                    gl.DeleteFramebuffers(1, &framebufferCache[index].fbo);
                }
            }
        }
        if (allocator != nullptr)
        {
            allocator->Deallocate(framebufferCache,
                                  static_cast<std::size_t>(framebufferCacheCapacity) * sizeof(FramebufferCacheEntry),
                                  alignof(FramebufferCacheEntry));
        }
    }
    framebufferCache = nullptr;
    framebufferCacheCapacity = 0U;
    framebufferCacheCount = 0U;
}

void Device::Impl::EvictFramebuffersForTexture(GLuint textureId) noexcept
{
    if (framebufferCache == nullptr || textureId == 0U)
    {
        return;
    }
    for (std::uint32_t index = 0U; index < framebufferCacheCapacity; ++index)
    {
        FramebufferCacheEntry& entry = framebufferCache[index];
        if (!entry.occupied)
        {
            continue;
        }
        bool matches = entry.depthId == textureId;
        for (std::uint32_t color = 0U; color < entry.colorCount; ++color)
        {
            matches = matches || entry.colorIds[color] == textureId;
        }
        if (!matches)
        {
            continue;
        }
        if (entry.fbo != 0U && gl.DeleteFramebuffers != nullptr)
        {
            gl.DeleteFramebuffers(1, &entry.fbo);
        }
        entry = FramebufferCacheEntry{};
        if (framebufferCacheCount > 0U)
        {
            --framebufferCacheCount;
        }
    }
}

GLuint Device::Impl::AcquireFramebuffer(const RenderPassBeginDesc& desc) noexcept
{
    std::uint64_t key = 0U;
    GLuint colorIds[4] = {};
    GLint colorMips[4] = {};
    GLint colorLayers[4] = {};
    GLenum colorTargets[4] = {};
    bool colorIsCube[4] = {};
    for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
    {
        TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, desc.colorAttachments[index].texture);
        if (texture == nullptr)
        {
            return 0U;
        }
        colorIds[index] = texture->id;
        colorMips[index] = static_cast<GLint>(desc.colorAttachments[index].mipLevel);
        colorLayers[index] = static_cast<GLint>(desc.colorAttachments[index].arrayLayer);
        colorTargets[index] = texture->target;
        colorIsCube[index] = texture->desc.dimension == TextureDimension::TexCube;
        key = Core::HashCombine(key, texture->id);
        key = Core::HashCombine(key, desc.colorAttachments[index].mipLevel);
        key = Core::HashCombine(key, desc.colorAttachments[index].arrayLayer);
    }
    GLuint depthId = 0U;
    GLint depthMip = 0;
    GLint depthLayer = 0;
    bool depthIsCube = false;
    if (desc.hasDepthStencil)
    {
        TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, desc.depthStencilAttachment.texture);
        if (texture == nullptr)
        {
            return 0U;
        }
        depthId = texture->id;
        depthMip = static_cast<GLint>(desc.depthStencilAttachment.mipLevel);
        depthLayer = static_cast<GLint>(desc.depthStencilAttachment.arrayLayer);
        depthIsCube = texture->desc.dimension == TextureDimension::TexCube;
        key = Core::HashCombine(key, depthId);
        key = Core::HashCombine(key, desc.depthStencilAttachment.mipLevel);
        key = Core::HashCombine(key, desc.depthStencilAttachment.arrayLayer);
    }
    key = Core::HashCombine(key, desc.colorAttachmentCount);

    if (framebufferCache != nullptr)
    {
        for (std::uint32_t index = 0U; index < framebufferCacheCapacity; ++index)
        {
            if (CacheEntryMatches(framebufferCache[index], key, colorIds, colorMips, colorLayers,
                                  desc.colorAttachmentCount, depthId, depthMip, depthLayer))
            {
                return framebufferCache[index].fbo;
            }
        }
    }

    if (framebufferCache == nullptr || framebufferCacheCount >= framebufferCacheCapacity)
    {
        const std::uint32_t newCapacity =
            framebufferCacheCapacity == 0U ? kInitialFramebufferCacheCapacity : framebufferCacheCapacity * 2U;
        void* memory = allocator->Allocate(static_cast<std::size_t>(newCapacity) * sizeof(FramebufferCacheEntry),
                                           alignof(FramebufferCacheEntry));
        if (memory == nullptr)
        {
            return 0U;
        }
        auto* newEntries = static_cast<FramebufferCacheEntry*>(memory);
        for (std::uint32_t index = 0U; index < newCapacity; ++index)
        {
            newEntries[index] = FramebufferCacheEntry{};
        }
        if (framebufferCache != nullptr)
        {
            for (std::uint32_t index = 0U; index < framebufferCacheCapacity; ++index)
            {
                newEntries[index] = framebufferCache[index];
            }
            allocator->Deallocate(framebufferCache,
                                  static_cast<std::size_t>(framebufferCacheCapacity) * sizeof(FramebufferCacheEntry),
                                  alignof(FramebufferCacheEntry));
        }
        framebufferCache = newEntries;
        framebufferCacheCapacity = newCapacity;
    }
    if (framebufferCache == nullptr)
    {
        return 0U;
    }

    GLuint fbo = 0U;
    gl.GenFramebuffers(1, &fbo);
    gl.BindFramebuffer(GL_FRAMEBUFFER, fbo);
    GLenum drawBuffers[4] = {GL_NONE, GL_NONE, GL_NONE, GL_NONE};
    for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
    {
        const GLenum attachment = static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index);
        if (colorIsCube[index])
        {
            gl.FramebufferTextureLayer(GL_FRAMEBUFFER, attachment, colorIds[index], colorMips[index],
                                       colorLayers[index]);
        }
        else
        {
            gl.FramebufferTexture2D(GL_FRAMEBUFFER, attachment, colorTargets[index], colorIds[index], colorMips[index]);
        }
        drawBuffers[index] = attachment;
    }
    if (desc.colorAttachmentCount == 0U)
    {
        gl.DrawBuffer(GL_NONE);
        gl.ReadBuffer(GL_NONE);
    }
    else
    {
        gl.DrawBuffers(static_cast<GLsizei>(desc.colorAttachmentCount), drawBuffers);
    }
    if (desc.hasDepthStencil)
    {
        TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, desc.depthStencilAttachment.texture);
        const FormatInfo formatInfo = GetFormatInfo(texture->desc.format);
        const GLenum attachment = formatInfo.isStencil ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT;
        if (depthIsCube)
        {
            gl.FramebufferTextureLayer(GL_FRAMEBUFFER, attachment, depthId, depthMip, depthLayer);
        }
        else
        {
            gl.FramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, depthId, depthMip);
        }
    }

    const GLenum status = gl.CheckFramebufferStatus(GL_FRAMEBUFFER);
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0U);
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        gl.DeleteFramebuffers(1, &fbo);
        return 0U;
    }

    for (std::uint32_t index = 0U; index < framebufferCacheCapacity; ++index)
    {
        if (!framebufferCache[index].occupied)
        {
            framebufferCache[index].occupied = true;
            framebufferCache[index].key = key;
            framebufferCache[index].fbo = fbo;
            framebufferCache[index].colorCount = desc.colorAttachmentCount;
            framebufferCache[index].depthId = depthId;
            framebufferCache[index].depthMip = depthMip;
            framebufferCache[index].depthLayer = depthLayer;
            for (std::uint32_t color = 0U; color < desc.colorAttachmentCount; ++color)
            {
                framebufferCache[index].colorIds[color] = colorIds[color];
                framebufferCache[index].colorMips[color] = colorMips[color];
                framebufferCache[index].colorLayers[color] = colorLayers[color];
            }
            ++framebufferCacheCount;
            break;
        }
    }
    return fbo;
}

Core::Error Device::Impl::ValidateRenderPass(const RenderPassBeginDesc& desc, PassSignature& outPass) noexcept
{
    outPass = PassSignature{};
    if (desc.swapChain.IsValid())
    {
        if (desc.colorAttachmentCount != 0U || desc.hasDepthStencil)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        SwapChainSlot* swapChain = FindSwapChain(desc.swapChain);
        if (swapChain == nullptr)
        {
            return MakeRhiError(RhiError::InvalidHandle);
        }
        outPass.isSwapChain = true;
        outPass.isMinimized = swapChain->isMinimized;
        outPass.width = swapChain->width;
        outPass.height = swapChain->height;
        outPass.colorFormats[0] = swapChain->colorFormat;
        outPass.colorFormatCount = 1U;
        outPass.depthStencilFormat = swapChain->depthStencilFormat;
        outPass.isSrgb = GetFormatInfo(swapChain->colorFormat).isSrgb;
        return Core::Error{};
    }

    if (desc.colorAttachmentCount == 0U && !desc.hasDepthStencil)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    if (desc.colorAttachmentCount > 4U)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }

    std::uint32_t width = 0U;
    std::uint32_t height = 0U;
    for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
    {
        TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, desc.colorAttachments[index].texture);
        if (texture == nullptr)
        {
            return MakeRhiError(RhiError::InvalidHandle);
        }
        if (!HasUsageBits(static_cast<std::uint32_t>(texture->desc.usage),
                          static_cast<std::uint32_t>(TextureUsage::RenderAttachment)))
        {
            return MakeRhiError(RhiError::IncompatiblePipeline);
        }
        const FormatInfo formatInfo = GetFormatInfo(texture->desc.format);
        if (formatInfo.isDepth || formatInfo.bytesPerPixel == 0U)
        {
            return MakeRhiError(RhiError::IncompatiblePipeline);
        }
        if (desc.colorAttachments[index].mipLevel >= texture->desc.mipLevels)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        if (texture->desc.dimension == TextureDimension::TexCube)
        {
            if (desc.colorAttachments[index].arrayLayer >= 6U)
            {
                return MakeRhiError(RhiError::CommandListInvalidState);
            }
        }
        else if (desc.colorAttachments[index].arrayLayer != 0U)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        const std::uint32_t mipWidth = MipDimension(texture->desc.width, desc.colorAttachments[index].mipLevel);
        const std::uint32_t mipHeight = MipDimension(texture->desc.height, desc.colorAttachments[index].mipLevel);
        if (index == 0U)
        {
            width = mipWidth;
            height = mipHeight;
            outPass.isSrgb = formatInfo.isSrgb;
        }
        else if (mipWidth != width || mipHeight != height)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        outPass.colorFormats[index] = texture->desc.format;
    }
    outPass.colorFormatCount = desc.colorAttachmentCount;
    if (desc.hasDepthStencil)
    {
        TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, desc.depthStencilAttachment.texture);
        if (texture == nullptr)
        {
            return MakeRhiError(RhiError::InvalidHandle);
        }
        if (!HasUsageBits(static_cast<std::uint32_t>(texture->desc.usage),
                          static_cast<std::uint32_t>(TextureUsage::RenderAttachment)))
        {
            return MakeRhiError(RhiError::IncompatiblePipeline);
        }
        const FormatInfo formatInfo = GetFormatInfo(texture->desc.format);
        if (!formatInfo.isDepth)
        {
            return MakeRhiError(RhiError::IncompatiblePipeline);
        }
        if (desc.depthStencilAttachment.mipLevel >= texture->desc.mipLevels)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        if (texture->desc.dimension == TextureDimension::TexCube)
        {
            if (desc.depthStencilAttachment.arrayLayer >= 6U)
            {
                return MakeRhiError(RhiError::CommandListInvalidState);
            }
        }
        else if (desc.depthStencilAttachment.arrayLayer != 0U)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        const std::uint32_t mipWidth = MipDimension(texture->desc.width, desc.depthStencilAttachment.mipLevel);
        const std::uint32_t mipHeight = MipDimension(texture->desc.height, desc.depthStencilAttachment.mipLevel);
        if (desc.colorAttachmentCount == 0U)
        {
            width = mipWidth;
            height = mipHeight;
        }
        else if (mipWidth != width || mipHeight != height)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        outPass.depthStencilFormat = texture->desc.format;
    }
    outPass.width = width;
    outPass.height = height;
    return Core::Error{};
}

Core::Error Device::Impl::PrevalidateSubmit(const EncodedCommandStream& stream, FenceHandle signalFence) noexcept
{
    if (!stream.isEnded || stream.hasStickyError)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    if (signalFence.IsValid())
    {
        FenceSlot* fence = FindSlot<FenceSlot, FenceTag>(fences, signalFence);
        if (fence == nullptr)
        {
            return MakeRhiError(RhiError::InvalidHandle);
        }
        LatchFence(*fence);
        if (fence->signaled)
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
    }

    ReplayState state{};
    std::size_t cursor = 0U;
    std::uint32_t decoded = 0U;
    while (cursor < stream.sizeBytes)
    {
        CommandHeader header{};
        const std::byte* payload = nullptr;
        if (!DecodeHeader(stream, cursor, header, payload))
        {
            return MakeRhiError(RhiError::CommandListInvalidState);
        }
        ++decoded;
        switch (header.opcode)
        {
            case CommandOpcode::BeginRenderPass:
            {
                if (state.inPass || header.payloadBytes != sizeof(RenderPassBeginDesc))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                RenderPassBeginDesc desc{};
                std::memcpy(&desc, payload, sizeof(desc));
                const Core::Error passError = ValidateRenderPass(desc, state.pass);
                if (passError.IsError())
                {
                    return passError;
                }
                state.inPass = true;
                state.pipeline = nullptr;
                state.indexBuffer = nullptr;
                for (std::uint32_t groupIndex = 0U; groupIndex < kMaxBindGroups; ++groupIndex)
                {
                    state.bindGroups[groupIndex] = nullptr;
                }
                for (std::uint32_t slot = 0U; slot < 4U; ++slot)
                {
                    state.vertexBuffers[slot] = nullptr;
                }
                break;
            }
            case CommandOpcode::EndRenderPass:
                if (!state.inPass || header.payloadBytes != 0U)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                state.inPass = false;
                break;
            case CommandOpcode::SetViewport:
                if (!state.inPass || header.payloadBytes != sizeof(Viewport))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                break;
            case CommandOpcode::SetScissor:
                if (!state.inPass || header.payloadBytes != sizeof(ScissorRect))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                break;
            case CommandOpcode::SetGraphicsPipeline:
            {
                if (!state.inPass || header.payloadBytes != sizeof(GraphicsPipelineHandle))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                GraphicsPipelineHandle handle{};
                std::memcpy(&handle, payload, sizeof(handle));
                PipelineSlot* pipeline = FindSlot<PipelineSlot, GraphicsPipelineTag>(pipelines, handle);
                if (pipeline == nullptr)
                {
                    return MakeRhiError(RhiError::InvalidHandle);
                }
                const Core::Error compatible = ValidatePipelineCompatibility(*pipeline, state.pass);
                if (compatible.IsError())
                {
                    return compatible;
                }
                state.pipeline = pipeline;
                break;
            }
            case CommandOpcode::SetBindGroup:
            {
                if (!state.inPass || state.pipeline == nullptr || header.payloadBytes < sizeof(SetBindGroupPayload))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                SetBindGroupPayload bindPayload{};
                std::memcpy(&bindPayload, payload, sizeof(bindPayload));
                const std::size_t expectedBytes =
                    sizeof(SetBindGroupPayload) +
                    (static_cast<std::size_t>(bindPayload.dynamicOffsetCount) * sizeof(std::uint32_t));
                if (header.payloadBytes != expectedBytes)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                if (bindPayload.groupIndex >= kMaxBindGroups ||
                    bindPayload.groupIndex >= state.pipeline->desc.bindGroupLayoutCount)
                {
                    return MakeRhiError(RhiError::IncompatiblePipeline);
                }
                BindGroupSlot* group = FindSlot<BindGroupSlot, BindGroupTag>(bindGroups, bindPayload.group);
                if (group == nullptr)
                {
                    return MakeRhiError(RhiError::InvalidHandle);
                }
                BindGroupLayoutSlot* expected = FindSlot<BindGroupLayoutSlot, BindGroupLayoutTag>(
                    bindGroupLayouts, state.pipeline->desc.bindGroupLayouts[bindPayload.groupIndex]);
                if (expected == nullptr ||
                    group->desc.layout != state.pipeline->desc.bindGroupLayouts[bindPayload.groupIndex])
                {
                    return MakeRhiError(RhiError::IncompatiblePipeline);
                }
                const std::uint32_t expectedDynamic = CountDynamicUniformBindings(expected->desc);
                if (bindPayload.dynamicOffsetCount != expectedDynamic)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                const auto* offsets = reinterpret_cast<const std::uint32_t*>(payload + sizeof(SetBindGroupPayload));
                std::uint32_t dynamicIndex = 0U;
                for (std::uint32_t entryIndex = 0U; entryIndex < group->desc.entryCount; ++entryIndex)
                {
                    const BindGroupEntry& entry = group->desc.entries[entryIndex];
                    BindingType type = BindingType::UniformBuffer;
                    bool found = false;
                    for (std::uint32_t layoutIndex = 0U; layoutIndex < expected->desc.entryCount; ++layoutIndex)
                    {
                        if (expected->desc.entries[layoutIndex].binding == entry.binding)
                        {
                            type = expected->desc.entries[layoutIndex].type;
                            found = true;
                            break;
                        }
                    }
                    if (!found)
                    {
                        return MakeRhiError(RhiError::IncompatiblePipeline);
                    }
                    if (type == BindingType::TextureSampler)
                    {
                        if (FindSlot<TextureSlot, TextureTag>(textures, entry.texture) == nullptr ||
                            FindSlot<SamplerSlot, SamplerTag>(samplers, entry.sampler) == nullptr)
                        {
                            return MakeRhiError(RhiError::InvalidHandle);
                        }
                    }
                    else
                    {
                        BufferSlot* buffer = FindSlot<BufferSlot, BufferTag>(buffers, entry.buffer);
                        if (buffer == nullptr)
                        {
                            return MakeRhiError(RhiError::InvalidHandle);
                        }
                        if (!HasUsageBits(static_cast<std::uint32_t>(buffer->usage),
                                          static_cast<std::uint32_t>(BufferUsage::Uniform)))
                        {
                            return MakeRhiError(RhiError::CommandListInvalidState);
                        }
                        if (entry.bufferOffset > buffer->sizeBytes)
                        {
                            return MakeRhiError(RhiError::CommandListInvalidState);
                        }
                    }
                }
                for (std::uint32_t entryIndex = 0U; entryIndex < expected->desc.entryCount; ++entryIndex)
                {
                    if (expected->desc.entries[entryIndex].type != BindingType::DynamicUniformBuffer)
                    {
                        continue;
                    }
                    const std::uint32_t offset = offsets[dynamicIndex++];
                    if (capabilities.uniformBufferOffsetAlignment != 0U &&
                        (offset % capabilities.uniformBufferOffsetAlignment) != 0U)
                    {
                        return MakeRhiError(RhiError::CommandListInvalidState);
                    }
                }
                state.bindGroups[bindPayload.groupIndex] = group;
                break;
            }
            case CommandOpcode::SetVertexBuffer:
            {
                if (!state.inPass || header.payloadBytes != sizeof(SetVertexBufferPayload))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                SetVertexBufferPayload vertexPayload{};
                std::memcpy(&vertexPayload, payload, sizeof(vertexPayload));
                if (vertexPayload.slot >= 4U)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                BufferSlot* buffer = FindSlot<BufferSlot, BufferTag>(buffers, vertexPayload.buffer);
                if (buffer == nullptr)
                {
                    return MakeRhiError(RhiError::InvalidHandle);
                }
                if (!HasUsageBits(static_cast<std::uint32_t>(buffer->usage),
                                  static_cast<std::uint32_t>(BufferUsage::Vertex)) ||
                    vertexPayload.offset > buffer->sizeBytes)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                state.vertexBuffers[vertexPayload.slot] = buffer;
                break;
            }
            case CommandOpcode::SetIndexBuffer:
            {
                if (!state.inPass || header.payloadBytes != sizeof(SetIndexBufferPayload))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                SetIndexBufferPayload indexPayload{};
                std::memcpy(&indexPayload, payload, sizeof(indexPayload));
                BufferSlot* buffer = FindSlot<BufferSlot, BufferTag>(buffers, indexPayload.buffer);
                if (buffer == nullptr)
                {
                    return MakeRhiError(RhiError::InvalidHandle);
                }
                if (!HasUsageBits(static_cast<std::uint32_t>(buffer->usage),
                                  static_cast<std::uint32_t>(BufferUsage::Index)) ||
                    indexPayload.offset > buffer->sizeBytes)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                state.indexBuffer = buffer;
                break;
            }
            case CommandOpcode::Draw:
                if (!state.inPass || state.pipeline == nullptr || header.payloadBytes != sizeof(DrawPayload))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                for (std::uint32_t slot = 0U; slot < state.pipeline->desc.vertexBufferCount; ++slot)
                {
                    if (state.vertexBuffers[slot] == nullptr)
                    {
                        return MakeRhiError(RhiError::CommandListInvalidState);
                    }
                }
                for (std::uint32_t groupIndex = 0U; groupIndex < state.pipeline->desc.bindGroupLayoutCount;
                     ++groupIndex)
                {
                    if (state.bindGroups[groupIndex] == nullptr)
                    {
                        return MakeRhiError(RhiError::CommandListInvalidState);
                    }
                }
                break;
            case CommandOpcode::DrawIndexed:
                if (!state.inPass || state.pipeline == nullptr || state.indexBuffer == nullptr ||
                    header.payloadBytes != sizeof(DrawIndexedPayload))
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                for (std::uint32_t slot = 0U; slot < state.pipeline->desc.vertexBufferCount; ++slot)
                {
                    if (state.vertexBuffers[slot] == nullptr)
                    {
                        return MakeRhiError(RhiError::CommandListInvalidState);
                    }
                }
                for (std::uint32_t groupIndex = 0U; groupIndex < state.pipeline->desc.bindGroupLayoutCount;
                     ++groupIndex)
                {
                    if (state.bindGroups[groupIndex] == nullptr)
                    {
                        return MakeRhiError(RhiError::CommandListInvalidState);
                    }
                }
                break;
            case CommandOpcode::ResourceBarrier:
            {
                if (state.inPass)
                {
                    SetDiagnostic("ResourceBarrier cannot be recorded inside a render pass.");
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                ResourceBarrierPayload counts{};
                if (!DecodeBarrierCounts(payload, header.payloadBytes, counts))
                {
                    SetDiagnostic("ResourceBarrier payload size is invalid.");
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                std::size_t offset = sizeof(ResourceBarrierPayload);
                for (std::uint32_t index = 0U; index < counts.textureBarrierCount; ++index)
                {
                    TextureBarrier barrier{};
                    std::memcpy(&barrier, payload + offset, sizeof(barrier));
                    offset += sizeof(barrier);
                    TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, barrier.texture);
                    if (texture == nullptr)
                    {
                        SetDiagnostic("TextureBarrier references an invalid or destroyed texture handle.");
                        return MakeRhiError(RhiError::InvalidHandle);
                    }
                    if ((barrier.beforeState != ResourceState::Undefined &&
                         !IsValidTextureBarrierState(barrier.beforeState)) ||
                        !IsValidTextureBarrierState(barrier.afterState))
                    {
                        SetDiagnostic("TextureBarrier specifies an invalid ResourceState.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    const FormatInfo formatInfo = GetFormatInfo(texture->desc.format);
                    if ((barrier.beforeState != ResourceState::Undefined &&
                         !IsTextureStateCompatible(barrier.beforeState, texture->desc, formatInfo)) ||
                        !IsTextureStateCompatible(barrier.afterState, texture->desc, formatInfo))
                    {
                        SetDiagnostic("TextureBarrier state is incompatible with texture format or usage.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    const TextureSubresourceRange& range = barrier.subresourceRange;
                    if (range.baseMipLevel >= texture->desc.mipLevels)
                    {
                        SetDiagnostic("TextureBarrier baseMipLevel is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    if (range.mipLevelCount != kAllMipLevels &&
                        (range.mipLevelCount == 0U ||
                         range.mipLevelCount > (texture->desc.mipLevels - range.baseMipLevel)))
                    {
                        SetDiagnostic("TextureBarrier mipLevelCount is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    const std::uint32_t layerCount = GetArrayLayerCount(texture->desc);
                    if (range.baseArrayLayer >= layerCount)
                    {
                        SetDiagnostic("TextureBarrier baseArrayLayer is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    if (range.arrayLayerCount != kAllArrayLayers &&
                        (range.arrayLayerCount == 0U || range.arrayLayerCount > (layerCount - range.baseArrayLayer)))
                    {
                        SetDiagnostic("TextureBarrier arrayLayerCount is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                }
                for (std::uint32_t index = 0U; index < counts.bufferBarrierCount; ++index)
                {
                    BufferBarrier barrier{};
                    std::memcpy(&barrier, payload + offset, sizeof(barrier));
                    offset += sizeof(barrier);
                    BufferSlot* buffer = FindSlot<BufferSlot, BufferTag>(buffers, barrier.buffer);
                    if (buffer == nullptr)
                    {
                        SetDiagnostic("BufferBarrier references an invalid or destroyed buffer handle.");
                        return MakeRhiError(RhiError::InvalidHandle);
                    }
                    if ((barrier.beforeState != ResourceState::Undefined &&
                         !IsValidBufferBarrierState(barrier.beforeState)) ||
                        !IsValidBufferBarrierState(barrier.afterState))
                    {
                        SetDiagnostic("BufferBarrier specifies an invalid ResourceState.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    if ((barrier.beforeState != ResourceState::Undefined &&
                         !IsBufferStateCompatible(barrier.beforeState, buffer->usage)) ||
                        !IsBufferStateCompatible(barrier.afterState, buffer->usage))
                    {
                        SetDiagnostic("BufferBarrier state is incompatible with buffer usage.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    if (buffer->sizeBytes == 0U || barrier.offset >= buffer->sizeBytes)
                    {
                        SetDiagnostic("BufferBarrier offset is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                    if (barrier.sizeBytes != kWholeBufferSize &&
                        (barrier.sizeBytes == 0U || barrier.sizeBytes > (buffer->sizeBytes - barrier.offset)))
                    {
                        SetDiagnostic("BufferBarrier sizeBytes is out of range.");
                        return MakeRhiError(RhiError::InvalidBarrier);
                    }
                }
                break;
            }
            case CommandOpcode::BeginDebugGroup:
            case CommandOpcode::EndDebugGroup:
                if (header.opcode == CommandOpcode::EndDebugGroup && header.payloadBytes != 0U)
                {
                    return MakeRhiError(RhiError::CommandListInvalidState);
                }
                break;
            default:
                return MakeRhiError(RhiError::CommandListInvalidState);
        }
    }
    if (state.inPass || decoded != stream.commandCount)
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    return Core::Error{};
}

void Device::Impl::ApplyClipDepth(Core::Math::ClipDepthMode mode) noexcept
{
    if (gl.ClipControl == nullptr)
    {
        return;
    }
    if (mode == Core::Math::ClipDepthMode::MinusOneToOne)
    {
        gl.ClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE);
        gl.DepthRange(0.0, 1.0);
    }
    else
    {
        gl.ClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
        gl.DepthRange(0.0, 1.0);
    }
}

void Device::Impl::ApplyPipeline(PipelineSlot& pipeline) noexcept
{
    gl.UseProgram(pipeline.program);
    gl.BindVertexArray(pipeline.vao);
    ApplyClipDepth(pipeline.desc.clipDepthMode);

    if (pipeline.desc.rasterizer.cullMode == CullMode::Disabled)
    {
        gl.Disable(GL_CULL_FACE);
    }
    else
    {
        gl.Enable(GL_CULL_FACE);
        gl.CullFace(pipeline.desc.rasterizer.cullMode == CullMode::Front ? GL_FRONT : GL_BACK);
    }
    gl.FrontFace(pipeline.desc.rasterizer.frontFace == FrontFace::Clockwise ? GL_CW : GL_CCW);
    gl.PolygonMode(GL_FRONT_AND_BACK, pipeline.desc.rasterizer.polygonMode == PolygonMode::Line ? GL_LINE : GL_FILL);
    if (pipeline.desc.rasterizer.depthClampEnable)
    {
        gl.Enable(GL_DEPTH_CLAMP);
    }
    else
    {
        gl.Disable(GL_DEPTH_CLAMP);
    }

    if (pipeline.desc.depthStencil.depthTestEnable)
    {
        gl.Enable(GL_DEPTH_TEST);
        gl.DepthFunc(MapCompareOp(pipeline.desc.depthStencil.depthCompareOp));
    }
    else
    {
        gl.Disable(GL_DEPTH_TEST);
    }
    gl.DepthMask(pipeline.desc.depthStencil.depthWriteEnable ? GL_TRUE : GL_FALSE);

    if (pipeline.desc.blend.blendEnable)
    {
        gl.Enable(GL_BLEND);
        gl.BlendFuncSeparate(MapBlendFactor(pipeline.desc.blend.srcColor), MapBlendFactor(pipeline.desc.blend.dstColor),
                             MapBlendFactor(pipeline.desc.blend.srcAlpha),
                             MapBlendFactor(pipeline.desc.blend.dstAlpha));
        gl.BlendEquationSeparate(MapBlendOp(pipeline.desc.blend.colorOp), MapBlendOp(pipeline.desc.blend.alphaOp));
    }
    else
    {
        gl.Disable(GL_BLEND);
    }
}

void Device::Impl::BindGroupResources(std::uint32_t groupIndex, const BindGroupSlot& group,
                                      const std::uint32_t* dynamicOffsets, std::uint32_t dynamicOffsetCount) noexcept
{
    BindGroupLayoutSlot* layout =
        FindSlot<BindGroupLayoutSlot, BindGroupLayoutTag>(bindGroupLayouts, group.desc.layout);
    if (layout == nullptr)
    {
        return;
    }
    std::uint32_t dynamicIndex = 0U;
    for (std::uint32_t entryIndex = 0U; entryIndex < group.desc.entryCount; ++entryIndex)
    {
        const BindGroupEntry& entry = group.desc.entries[entryIndex];
        const std::uint32_t slot = (groupIndex * kMaxBindingsPerGroup) + entry.binding;
        BindingType type = BindingType::UniformBuffer;
        for (std::uint32_t layoutIndex = 0U; layoutIndex < layout->desc.entryCount; ++layoutIndex)
        {
            if (layout->desc.entries[layoutIndex].binding == entry.binding)
            {
                type = layout->desc.entries[layoutIndex].type;
                break;
            }
        }
        if (type == BindingType::TextureSampler)
        {
            TextureSlot* texture = FindSlot<TextureSlot, TextureTag>(textures, entry.texture);
            SamplerSlot* sampler = FindSlot<SamplerSlot, SamplerTag>(samplers, entry.sampler);
            if (texture == nullptr || sampler == nullptr)
            {
                continue;
            }
            gl.ActiveTexture(GL_TEXTURE0 + slot);
            gl.BindTexture(texture->target, texture->id);
            gl.BindSampler(slot, sampler->id);
        }
        else
        {
            BufferSlot* buffer = FindSlot<BufferSlot, BufferTag>(buffers, entry.buffer);
            if (buffer == nullptr)
            {
                continue;
            }
            std::uint64_t offset = entry.bufferOffset;
            if (type == BindingType::DynamicUniformBuffer && dynamicIndex < dynamicOffsetCount)
            {
                offset += dynamicOffsets[dynamicIndex++];
            }
            const std::uint64_t size =
                entry.bufferSize == 0U ? (buffer->sizeBytes - entry.bufferOffset) : entry.bufferSize;
            gl.BindBufferRange(GL_UNIFORM_BUFFER, slot, buffer->id, static_cast<GLintptr>(offset),
                               static_cast<GLsizeiptr>(size));
        }
    }
}

void Device::Impl::BindVertexBuffers(const ReplayState& state) noexcept
{
    if (state.pipeline == nullptr)
    {
        return;
    }
    for (std::uint32_t slot = 0U; slot < state.pipeline->desc.vertexBufferCount; ++slot)
    {
        BufferSlot* buffer = state.vertexBuffers[slot];
        if (buffer == nullptr)
        {
            continue;
        }
        gl.BindVertexBuffer(slot, buffer->id, static_cast<GLintptr>(state.vertexOffsets[slot]),
                            static_cast<GLsizei>(state.pipeline->desc.vertexBuffers[slot].stride));
    }
    if (state.indexBuffer != nullptr)
    {
        gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, state.indexBuffer->id);
    }
}

bool Device::Impl::BeginPass(const RenderPassBeginDesc& desc, ReplayState& state) noexcept
{
    const Core::Error passError = ValidateRenderPass(desc, state.pass);
    if (passError.IsError())
    {
        return false;
    }
    state.passDesc = desc;
    state.skipPass = state.pass.isMinimized;
    if (state.skipPass)
    {
        return true;
    }

    if (state.pass.isSwapChain)
    {
        SwapChainSlot* swapChain = FindSwapChain(desc.swapChain);
        if (swapChain == nullptr || !MakeCurrent(swapChain->hdc))
        {
            return false;
        }
        gl.BindFramebuffer(GL_FRAMEBUFFER, 0U);
    }
    else
    {
        if (!MakeCurrentDummy())
        {
            return false;
        }
        const GLuint fbo = AcquireFramebuffer(desc);
        if (fbo == 0U)
        {
            return false;
        }
        gl.BindFramebuffer(GL_FRAMEBUFFER, fbo);
    }

    if (state.pass.isSrgb)
    {
        gl.Enable(GL_FRAMEBUFFER_SRGB);
    }
    else
    {
        gl.Disable(GL_FRAMEBUFFER_SRGB);
    }

    ApplyDefaultPassState(gl, state.pass);

    GLenum dontCareAttachments[6] = {};
    GLsizei dontCareCount = 0;
    if (state.pass.isSwapChain)
    {
        if (desc.swapChainColorLoadOp == LoadOp::DontCare)
        {
            dontCareAttachments[dontCareCount++] = GL_COLOR;
        }
        if (state.pass.depthStencilFormat != Format::Undefined && desc.swapChainDepthLoadOp == LoadOp::DontCare)
        {
            dontCareAttachments[dontCareCount++] = GL_DEPTH;
            if (GetFormatInfo(state.pass.depthStencilFormat).isStencil)
            {
                dontCareAttachments[dontCareCount++] = GL_STENCIL;
            }
        }
    }
    else
    {
        for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
        {
            if (desc.colorAttachments[index].loadOp == LoadOp::DontCare)
            {
                dontCareAttachments[dontCareCount++] = static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index);
            }
        }
        if (desc.hasDepthStencil && desc.depthStencilAttachment.depthLoadOp == LoadOp::DontCare)
        {
            dontCareAttachments[dontCareCount++] = GetFormatInfo(state.pass.depthStencilFormat).isStencil
                                                       ? GL_DEPTH_STENCIL_ATTACHMENT
                                                       : GL_DEPTH_ATTACHMENT;
        }
    }
    if (dontCareCount > 0 && gl.InvalidateFramebuffer != nullptr)
    {
        gl.InvalidateFramebuffer(GL_FRAMEBUFFER, dontCareCount, dontCareAttachments);
    }

    if (state.pass.isSwapChain)
    {
        if (state.pass.colorFormatCount > 0U && desc.swapChainColorLoadOp == LoadOp::Clear)
        {
            ResetClearState(gl);
            const ClearColor& clearColor = desc.swapChainClearColor;
            gl.ClearColor(clearColor.r, clearColor.g, clearColor.b, clearColor.a);
            gl.Clear(GL_COLOR_BUFFER_BIT);
        }
    }
    else if (state.pass.colorFormatCount > 0U)
    {
        bool anyColorClear = false;
        for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
        {
            if (desc.colorAttachments[index].loadOp == LoadOp::Clear)
            {
                anyColorClear = true;
                break;
            }
        }
        if (anyColorClear)
        {
            ResetClearState(gl);
            for (std::uint32_t index = 0U; index < desc.colorAttachmentCount; ++index)
            {
                if (desc.colorAttachments[index].loadOp != LoadOp::Clear)
                {
                    continue;
                }
                const ClearColor& color = desc.colorAttachments[index].clearValue;
                const GLint drawBuffer = static_cast<GLint>(index);
                gl.ClearBufferfv(GL_COLOR, drawBuffer, &color.r);
            }
        }
    }
    const LoadOp depthLoad =
        state.pass.isSwapChain ? desc.swapChainDepthLoadOp : desc.depthStencilAttachment.depthLoadOp;
    const ClearDepthStencil clearDepth =
        state.pass.isSwapChain ? desc.swapChainClearDepth : desc.depthStencilAttachment.clearValue;
    if (state.pass.depthStencilFormat != Format::Undefined && depthLoad == LoadOp::Clear)
    {
        ResetClearState(gl);
        if (GetFormatInfo(state.pass.depthStencilFormat).isStencil)
        {
            gl.ClearBufferfi(GL_DEPTH_STENCIL, 0, clearDepth.depth, static_cast<GLint>(clearDepth.stencil));
        }
        else
        {
            gl.ClearBufferfv(GL_DEPTH, 0, &clearDepth.depth);
        }
    }
    ApplyDefaultPassState(gl, state.pass);
    return true;
}

void Device::Impl::EndPass(ReplayState& state) noexcept
{
    if (state.skipPass)
    {
        return;
    }

    GLenum discardAttachments[6] = {};
    GLsizei discardCount = 0;
    if (!state.pass.isSwapChain)
    {
        for (std::uint32_t index = 0U; index < state.passDesc.colorAttachmentCount; ++index)
        {
            if (state.passDesc.colorAttachments[index].storeOp == StoreOp::DontCare)
            {
                discardAttachments[discardCount++] = static_cast<GLenum>(GL_COLOR_ATTACHMENT0 + index);
            }
        }
        if (state.passDesc.hasDepthStencil && state.passDesc.depthStencilAttachment.depthStoreOp == StoreOp::DontCare)
        {
            discardAttachments[discardCount++] = GetFormatInfo(state.pass.depthStencilFormat).isStencil
                                                     ? GL_DEPTH_STENCIL_ATTACHMENT
                                                     : GL_DEPTH_ATTACHMENT;
        }
    }
    if (discardCount > 0 && gl.InvalidateFramebuffer != nullptr)
    {
        gl.InvalidateFramebuffer(GL_FRAMEBUFFER, discardCount, discardAttachments);
    }

    gl.BindFramebuffer(GL_FRAMEBUFFER, 0U);
    (void)MakeCurrentDummy();
}

bool Device::Impl::ReplaySubmit(const EncodedCommandStream& stream) noexcept
{
    ReplayState state{};
    std::size_t cursor = 0U;
    while (cursor < stream.sizeBytes)
    {
        CommandHeader header{};
        const std::byte* payload = nullptr;
        if (!DecodeHeader(stream, cursor, header, payload))
        {
            return false;
        }
        switch (header.opcode)
        {
            case CommandOpcode::BeginRenderPass:
            {
                RenderPassBeginDesc desc{};
                std::memcpy(&desc, payload, sizeof(desc));
                state.inPass = true;
                if (!BeginPass(desc, state))
                {
                    return false;
                }
                break;
            }
            case CommandOpcode::EndRenderPass:
                EndPass(state);
                state.inPass = false;
                state.skipPass = false;
                break;
            case CommandOpcode::SetViewport:
            {
                if (state.skipPass)
                {
                    break;
                }
                Viewport viewport{};
                std::memcpy(&viewport, payload, sizeof(viewport));
                ApplyViewport(gl, viewport, state.pass.height);
                break;
            }
            case CommandOpcode::SetScissor:
            {
                if (state.skipPass)
                {
                    break;
                }
                ScissorRect rect{};
                std::memcpy(&rect, payload, sizeof(rect));
                ApplyScissor(gl, rect, state.pass.height);
                break;
            }
            case CommandOpcode::SetGraphicsPipeline:
            {
                GraphicsPipelineHandle handle{};
                std::memcpy(&handle, payload, sizeof(handle));
                state.pipeline = FindSlot<PipelineSlot, GraphicsPipelineTag>(pipelines, handle);
                if (!state.skipPass && state.pipeline != nullptr)
                {
                    ApplyPipeline(*state.pipeline);
                }
                break;
            }
            case CommandOpcode::SetBindGroup:
            {
                SetBindGroupPayload bindPayload{};
                std::memcpy(&bindPayload, payload, sizeof(bindPayload));
                BindGroupSlot* group = FindSlot<BindGroupSlot, BindGroupTag>(bindGroups, bindPayload.group);
                state.bindGroups[bindPayload.groupIndex] = group;
                state.dynamicOffsetCounts[bindPayload.groupIndex] = bindPayload.dynamicOffsetCount;
                if (bindPayload.dynamicOffsetCount > 0U)
                {
                    std::memcpy(state.dynamicOffsets[bindPayload.groupIndex], payload + sizeof(SetBindGroupPayload),
                                bindPayload.dynamicOffsetCount * sizeof(std::uint32_t));
                }
                if (!state.skipPass && group != nullptr)
                {
                    BindGroupResources(bindPayload.groupIndex, *group, state.dynamicOffsets[bindPayload.groupIndex],
                                       bindPayload.dynamicOffsetCount);
                }
                break;
            }
            case CommandOpcode::SetVertexBuffer:
            {
                SetVertexBufferPayload vertexPayload{};
                std::memcpy(&vertexPayload, payload, sizeof(vertexPayload));
                state.vertexBuffers[vertexPayload.slot] =
                    FindSlot<BufferSlot, BufferTag>(buffers, vertexPayload.buffer);
                state.vertexOffsets[vertexPayload.slot] = vertexPayload.offset;
                break;
            }
            case CommandOpcode::SetIndexBuffer:
            {
                SetIndexBufferPayload indexPayload{};
                std::memcpy(&indexPayload, payload, sizeof(indexPayload));
                state.indexBuffer = FindSlot<BufferSlot, BufferTag>(buffers, indexPayload.buffer);
                state.indexType = indexPayload.type;
                state.indexOffset = indexPayload.offset;
                if (!state.skipPass && state.indexBuffer != nullptr)
                {
                    gl.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, state.indexBuffer->id);
                }
                break;
            }
            case CommandOpcode::Draw:
            {
                if (state.skipPass || state.pipeline == nullptr)
                {
                    break;
                }
                DrawPayload draw{};
                std::memcpy(&draw, payload, sizeof(draw));
                BindVertexBuffers(state);
                gl.DrawArraysInstancedBaseInstance(MapTopology(state.pipeline->desc.topology),
                                                   static_cast<GLint>(draw.firstVertex),
                                                   static_cast<GLsizei>(draw.vertexCount),
                                                   static_cast<GLsizei>(draw.instanceCount), draw.firstInstance);
                break;
            }
            case CommandOpcode::DrawIndexed:
            {
                if (state.skipPass || state.pipeline == nullptr)
                {
                    break;
                }
                DrawIndexedPayload draw{};
                std::memcpy(&draw, payload, sizeof(draw));
                BindVertexBuffers(state);
                const GLenum indexType = state.indexType == IndexType::Uint32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT;
                const std::uint32_t indexSize = state.indexType == IndexType::Uint32 ? 4U : 2U;
                const std::uint64_t indexByteOffset =
                    state.indexOffset + (static_cast<std::uint64_t>(draw.firstIndex) * indexSize);
                // NOLINTNEXTLINE(performance-no-int-to-ptr) -- OpenGL DrawElements uses a byte offset as the index pointer.
                const void* indexPtr = reinterpret_cast<const void*>(static_cast<std::uintptr_t>(indexByteOffset));
                gl.DrawElementsInstancedBaseVertexBaseInstance(
                    MapTopology(state.pipeline->desc.topology), static_cast<GLsizei>(draw.indexCount), indexType,
                    indexPtr, static_cast<GLsizei>(draw.instanceCount), draw.vertexOffset, draw.firstInstance);
                break;
            }
            case CommandOpcode::BeginDebugGroup:
                if (!state.skipPass && gl.PushDebugGroup != nullptr)
                {
                    gl.PushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 1U, static_cast<GLsizei>(header.payloadBytes),
                                      reinterpret_cast<const GLchar*>(payload));
                }
                break;
            case CommandOpcode::ResourceBarrier:
            {
                ResourceBarrierPayload counts{};
                if (!DecodeBarrierCounts(payload, header.payloadBytes, counts))
                {
                    return false;
                }
                GLbitfield barrierBits = 0U;
                std::size_t offset = sizeof(ResourceBarrierPayload);
                for (std::uint32_t index = 0U; index < counts.textureBarrierCount; ++index)
                {
                    TextureBarrier barrier{};
                    std::memcpy(&barrier, payload + offset, sizeof(barrier));
                    offset += sizeof(barrier);
                    barrierBits |= ComputeTextureBarrierBits(barrier.beforeState, barrier.afterState);
                }
                for (std::uint32_t index = 0U; index < counts.bufferBarrierCount; ++index)
                {
                    BufferBarrier barrier{};
                    std::memcpy(&barrier, payload + offset, sizeof(barrier));
                    offset += sizeof(barrier);
                    barrierBits |= ComputeBufferBarrierBits(barrier.beforeState, barrier.afterState);
                }
                if (barrierBits != 0U && gl.MemoryBarrier != nullptr)
                {
                    gl.MemoryBarrier(barrierBits);
                }
                break;
            }
            case CommandOpcode::EndDebugGroup:
                if (!state.skipPass && gl.PopDebugGroup != nullptr)
                {
                    gl.PopDebugGroup();
                }
                break;
            default:
                return false;
        }
    }
    return true;
}

Core::Result<void> Device::Submit(const CommandList& commandList, FenceHandle signalFence) noexcept
{
    if (m_impl == nullptr)
    {
        return MakeRhiError(RhiError::InvalidHandle);
    }
    m_impl->CheckOwnerThread("Submit");
    EncodedCommandStream stream{};
    if (!TryGetEncodedCommandStream(commandList, stream))
    {
        return MakeRhiError(RhiError::CommandListInvalidState);
    }
    const Core::Error validation = m_impl->PrevalidateSubmit(stream, signalFence);
    if (validation.IsError())
    {
        return validation;
    }
    if (!m_impl->MakeCurrentDummy())
    {
        return MakeRhiError(RhiError::DeviceLost);
    }
    if (!m_impl->ReplaySubmit(stream))
    {
        return MakeRhiError(RhiError::DeviceLost);
    }
    if (signalFence.IsValid() && m_impl->fences.slots != nullptr)
    {
        const std::uint32_t fenceIndex = signalFence.Index();
        if (fenceIndex < m_impl->fences.capacity)
        {
            FenceSlot& fence = m_impl->fences.slots[fenceIndex];
            if (fence.occupied && fence.generation == signalFence.Generation())
            {
                if (fence.sync != nullptr)
                {
                    m_impl->gl.DeleteSync(fence.sync);
                }
                fence.sync = m_impl->gl.FenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
                fence.signaled = false;
                m_impl->gl.Flush();
            }
        }
    }
    return Core::Result<void>::Ok();
}
} // namespace MJQ::RHI
