#include <MJQ/RHI/RHI.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <type_traits>
#include <vector>

TEST_CASE("RHI.HandlesAndTypes", "[RHI][CPU]")
{
    using namespace MJQ::RHI;

    const auto swapChain = SwapChainHandle::Pack(1U, 2U);
    const auto buffer = BufferHandle::Pack(3U, 4U);
    const auto texture = TextureHandle::Pack(5U, 6U);
    const auto sampler = SamplerHandle::Pack(7U, 8U);
    const auto shader = ShaderHandle::Pack(9U, 10U);
    const auto layout = BindGroupLayoutHandle::Pack(11U, 12U);
    const auto bindGroup = BindGroupHandle::Pack(13U, 14U);
    const auto pipeline = GraphicsPipelineHandle::Pack(15U, 16U);
    const auto fence = FenceHandle::Pack(17U, 18U);

    REQUIRE(swapChain.IsValid());
    REQUIRE(swapChain.Index() == 1U);
    REQUIRE(swapChain.Generation() == 2U);
    REQUIRE(buffer.Index() == 3U);
    REQUIRE(buffer.Generation() == 4U);
    REQUIRE(texture.Index() == 5U);
    REQUIRE(texture.Generation() == 6U);
    REQUIRE(sampler.Index() == 7U);
    REQUIRE(sampler.Generation() == 8U);
    REQUIRE(shader.Index() == 9U);
    REQUIRE(shader.Generation() == 10U);
    REQUIRE(layout.Index() == 11U);
    REQUIRE(layout.Generation() == 12U);
    REQUIRE(bindGroup.Index() == 13U);
    REQUIRE(bindGroup.Generation() == 14U);
    REQUIRE(pipeline.Index() == 15U);
    REQUIRE(pipeline.Generation() == 16U);
    REQUIRE(fence.Index() == 17U);
    REQUIRE(fence.Generation() == 18U);
    REQUIRE_FALSE(BufferHandle::Invalid().IsValid());
    REQUIRE_FALSE(TextureHandle::Pack(0U, 0U).IsValid());

    const FormatInfo rgba = GetFormatInfo(Format::RGBA8Unorm);
    REQUIRE(rgba.bytesPerPixel == 4U);
    REQUIRE_FALSE(rgba.isDepth);
    REQUIRE_FALSE(rgba.isSrgb);

    const FormatInfo srgb = GetFormatInfo(Format::RGBA8Srgb);
    REQUIRE(srgb.bytesPerPixel == 4U);
    REQUIRE(srgb.isSrgb);

    const FormatInfo depth = GetFormatInfo(Format::Depth24PlusStencil8);
    REQUIRE(depth.isDepth);
    REQUIRE(depth.isStencil);

    const FormatInfo unknown = GetFormatInfo(Format::Undefined);
    REQUIRE(unknown.bytesPerPixel == 0U);

    STATIC_REQUIRE(std::is_trivially_copyable_v<BufferDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<TextureDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<SamplerDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<BindGroupLayoutDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<GraphicsPipelineDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<RenderPassBeginDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<DeviceDesc>);
    STATIC_REQUIRE(std::is_trivially_copyable_v<SwapChainDesc>);
    STATIC_REQUIRE(std::is_standard_layout_v<ClearColor>);
    STATIC_REQUIRE(kMaxBindGroups == 4U);
    STATIC_REQUIRE(kMaxBindingsPerGroup == 8U);
    STATIC_REQUIRE(CompareOp::AlwaysPass != CompareOp::LessEqual);
    STATIC_REQUIRE(CullMode::Disabled != CullMode::Back);
}

TEST_CASE("RHI.CommandListEncoding", "[RHI][CPU]")
{
    using namespace MJQ::RHI;

    auto created = CommandList::Create();
    REQUIRE(created.HasValue());
    CommandList commands = static_cast<CommandList&&>(created.Value());

    REQUIRE(commands.Begin().HasValue());
    REQUIRE(commands.GetRecordedCommandCount() == 0U);
    commands.BeginDebugGroup("cpu");
    commands.EndDebugGroup();
    REQUIRE(commands.GetRecordedCommandCount() == 2U);
    REQUIRE(commands.End().HasValue());

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    REQUIRE(commands.GetRecordedCommandCount() == 0U);
    REQUIRE(commands.End().HasValue());

    commands.Reset();
    commands.Draw(3U);
    REQUIRE(commands.End().HasError());
    REQUIRE(commands.End().GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.Draw(3U);
    REQUIRE(commands.End().HasError());
    REQUIRE(commands.End().GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    commands.BeginRenderPass(pass);
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasError());
    REQUIRE(commands.End().GetError().code == ToErrorCode(RhiError::CommandListInvalidState));
}

TEST_CASE("RHI.BackendValidation", "[RHI][CPU]")
{
    using namespace MJQ::RHI;

    REQUIRE(Device::IsBackendSupported(BackendType::OpenGL));
    REQUIRE_FALSE(Device::IsBackendSupported(BackendType::Vulkan));
    REQUIRE_FALSE(Device::IsBackendSupported(BackendType::DirectX12));

    DeviceDesc vulkanDesc{};
    vulkanDesc.backend = BackendType::Vulkan;
    auto vulkan = Device::Create(vulkanDesc);
    REQUIRE(vulkan.HasError());
    REQUIRE(vulkan.GetError().code == ToErrorCode(RhiError::BackendUnavailable));

    DeviceDesc dx12Desc{};
    dx12Desc.backend = BackendType::DirectX12;
    auto dx12 = Device::Create(dx12Desc);
    REQUIRE(dx12.HasError());
    REQUIRE(dx12.GetError().code == ToErrorCode(RhiError::BackendUnavailable));
}

TEST_CASE("RHI.BarrierTypesAndError", "[RHI][CPU]")
{
    using namespace MJQ::RHI;

    STATIC_REQUIRE(kAllMipLevels == 0xFFFFFFFFU);
    STATIC_REQUIRE(kAllArrayLayers == 0xFFFFFFFFU);
    STATIC_REQUIRE(kWholeBufferSize == 0xFFFFFFFFFFFFFFFFULL);
    STATIC_REQUIRE(std::is_trivially_copyable_v<TextureSubresourceRange>);
    STATIC_REQUIRE(std::is_standard_layout_v<TextureSubresourceRange>);
    STATIC_REQUIRE(sizeof(TextureSubresourceRange) == 16U);
    STATIC_REQUIRE(std::is_trivially_copyable_v<TextureBarrier>);
    STATIC_REQUIRE(std::is_standard_layout_v<TextureBarrier>);
    STATIC_REQUIRE(sizeof(TextureBarrier) == 32U);
    STATIC_REQUIRE(std::is_trivially_copyable_v<BufferBarrier>);
    STATIC_REQUIRE(std::is_standard_layout_v<BufferBarrier>);
    STATIC_REQUIRE(sizeof(BufferBarrier) == 32U);

    REQUIRE(static_cast<std::uint32_t>(ToErrorCode(RhiError::InvalidBarrier)) == 526U);
    const MJQ::Core::Error err = MakeRhiError(RhiError::InvalidBarrier);
    REQUIRE(err.code == ToErrorCode(RhiError::InvalidBarrier));
    REQUIRE(err.message != nullptr);
    REQUIRE(RhiErrorToString(RhiError::InvalidBarrier) != nullptr);
}

TEST_CASE("RHI.CommandListBarrierEncoding", "[RHI][CPU]")
{
    using namespace MJQ::RHI;

    auto created = CommandList::Create();
    REQUIRE(created.HasValue());
    CommandList& commands = created.Value();

    // Calling outside Begin() (even with empty spans) sets sticky error.
    commands.ResourceBarrier({});
    REQUIRE(commands.End().HasError());
    REQUIRE(commands.End().GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    REQUIRE(commands.GetRecordedCommandCount() == 0U);

    // Valid empty batch is a safe no-op.
    commands.ResourceBarrier({}, {});
    REQUIRE(commands.GetRecordedCommandCount() == 0U);

    // Mixed texture + buffer batch records as one command.
    const TextureBarrier texBarrier{.texture = TextureHandle::Pack(1U, 1U),
                                    .beforeState = ResourceState::ColorAttachment,
                                    .afterState = ResourceState::ShaderRead};
    const BufferBarrier bufBarrier{.buffer = BufferHandle::Pack(2U, 1U),
                                   .beforeState = ResourceState::CopyDst,
                                   .afterState = ResourceState::VertexBuffer};
    commands.ResourceBarrier(std::span<const TextureBarrier>(&texBarrier, 1U),
                             std::span<const BufferBarrier>(&bufBarrier, 1U));
    REQUIRE(commands.GetRecordedCommandCount() == 1U);

    // Buffer-only batch call form.
    commands.ResourceBarrier({}, std::span<const BufferBarrier>(&bufBarrier, 1U));
    REQUIRE(commands.GetRecordedCommandCount() == 2U);

    // Large batch exceeding legacy 64 KiB payload limit (2048 * 32 = 65536 bytes).
    const std::vector<TextureBarrier> largeBatch(2048U, texBarrier);
    commands.ResourceBarrier(largeBatch);
    REQUIRE(commands.GetRecordedCommandCount() == 3U);
    REQUIRE(commands.End().HasValue());

    // Calling inside render pass (even with empty spans) sets sticky error.
    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    commands.BeginRenderPass(pass);
    commands.ResourceBarrier({}, {});
    commands.EndRenderPass();
    REQUIRE(commands.End().HasError());
    REQUIRE(commands.End().GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    // Reset clears sticky error.
    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.ResourceBarrier(std::span<const TextureBarrier>(&texBarrier, 1U));
    REQUIRE(commands.End().HasValue());
}
