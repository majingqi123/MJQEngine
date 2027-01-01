#include <MJQ/Core/Log.h>
#include <MJQ/Core/Math/MathCommon.h>
#include <MJQ/Platform/Platform.h>
#include <MJQ/RHI/RHI.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace
{
constexpr char kColorVertexShader[] = "#version 430 core\n"
                                      "layout(location = 0) in vec3 aPos;\n"
                                      "void main() { gl_Position = vec4(aPos, 1.0); }\n";
constexpr char kFullscreenVertexShader[] = "#version 430 core\n"
                                           "void main() {\n"
                                           "  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);\n"
                                           "  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);\n"
                                           "}\n";
constexpr char kGreenFragmentShader[] = "#version 430 core\n"
                                        "layout(location = 0) out vec4 oColor;\n"
                                        "void main() { oColor = vec4(0.0, 1.0, 0.0, 1.0); }\n";
constexpr char kCubeFragmentShader[] = "#version 430 core\n"
                                       "layout(binding = 0) uniform samplerCube uCube;\n"
                                       "layout(std140, binding = 1) uniform Params { vec4 direction; };\n"
                                       "layout(location = 0) out vec4 oColor;\n"
                                       "void main() { oColor = texture(uCube, direction.xyz); }\n";
constexpr char kDepthVertexShader[] = "#version 430 core\n"
                                      "layout(location = 0) in vec3 aPos;\n"
                                      "void main() { gl_Position = vec4(aPos, 1.0); }\n";
constexpr char kDepthFragmentShader[] = "#version 430 core\n"
                                        "layout(location = 0) out vec4 oColor;\n"
                                        "layout(std140, binding = 0) uniform Params { vec4 color; };\n"
                                        "void main() { oColor = color; }\n";
constexpr char kMrtFragmentShader[] = "#version 430 core\n"
                                      "layout(location = 0) out vec4 oColor0;\n"
                                      "layout(location = 1) out vec4 oColor1;\n"
                                      "void main() {\n"
                                      "  oColor0 = vec4(0.0, 1.0, 0.0, 1.0);\n"
                                      "  oColor1 = vec4(0.0, 0.0, 1.0, 1.0);\n"
                                      "}\n";
constexpr char kGrayFragmentShader[] = "#version 430 core\n"
                                       "layout(location = 0) out vec4 oColor;\n"
                                       "void main() { oColor = vec4(0.5, 0.5, 0.5, 1.0); }\n";

class CountingLogSink final : public MJQ::Core::LogSink
{
public:
    void Write(const MJQ::Core::LogRecord& record) noexcept override
    {
        if (record.level == MJQ::Core::LogLevel::Critical || record.level == MJQ::Core::LogLevel::Fatal)
        {
            ++m_errorCount;
        }
    }

    void Flush() noexcept override {}

    [[nodiscard]] std::uint32_t GetErrorCount() const noexcept
    {
        return m_errorCount;
    }

private:
    std::uint32_t m_errorCount = 0U;
};

[[nodiscard]] MJQ::RHI::TextureUsage RenderAndCopyUsage() noexcept
{
    using MJQ::Core::operator|;
    return MJQ::RHI::TextureUsage::RenderAttachment | MJQ::RHI::TextureUsage::CopySrc |
           MJQ::RHI::TextureUsage::Sampled | MJQ::RHI::TextureUsage::CopyDst;
}

[[nodiscard]] MJQ::RHI::Device CreateDeviceOrSkip(MJQ::RHI::OpenGLVersion version, MJQ::Core::Logger* logger = nullptr,
                                                  bool headless = true)
{
    MJQ::RHI::DeviceDesc desc{};
    desc.openGLVersion = version;
    desc.headless = headless;
    desc.enableValidation = logger != nullptr;
    desc.logger = logger;
    auto created = MJQ::RHI::Device::Create(desc);
    if (!created)
    {
        const MJQ::Core::ErrorCode code = created.GetError().code;
        if (code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::ContextCreationFailed) ||
            code == MJQ::RHI::ToErrorCode(MJQ::RHI::RhiError::UnsupportedVersion))
        {
            SKIP("OpenGL device creation is unavailable on this host");
        }
        FAIL("Device::Create failed with unexpected error");
    }
    return static_cast<MJQ::RHI::Device&&>(created.Value());
}

[[nodiscard]] MJQ::RHI::ShaderHandle CreateShaderOrFail(MJQ::RHI::Device& device, MJQ::RHI::ShaderStage stage,
                                                        const char* source)
{
    MJQ::RHI::ShaderDesc desc{};
    desc.stage = stage;
    desc.code = reinterpret_cast<const std::byte*>(source);
    desc.codeSize = std::strlen(source);
    auto created = device.CreateShader(desc);
    REQUIRE(created.HasValue());
    return created.Value();
}

void RequirePixelNear(const std::uint8_t* pixel, std::uint8_t r, std::uint8_t g, std::uint8_t b)
{
    REQUIRE(pixel[0] + 8U >= r);
    REQUIRE(pixel[0] <= r + 8U);
    REQUIRE(pixel[1] + 8U >= g);
    REQUIRE(pixel[1] <= g + 8U);
    REQUIRE(pixel[2] + 8U >= b);
    REQUIRE(pixel[2] <= b + 8U);
}
} // namespace

TEST_CASE("RHI.DeviceLifecycleAndWGL", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);

    {
        Device device = CreateDeviceOrSkip(version);
        const DeviceInfo& info = device.GetInfo();
        const DeviceCapabilities& caps = device.GetCapabilities();
        REQUIRE(info.backend == BackendType::OpenGL);
        REQUIRE(info.apiMajor == 4U);
        if (version == OpenGLVersion::GL43)
        {
            REQUIRE(info.apiMinor == 3U);
            REQUIRE(!caps.usesDirectStateAccess);
        }
        else
        {
            REQUIRE(info.apiMinor >= 5U);
            REQUIRE(caps.usesDirectStateAccess);
        }
        REQUIRE(caps.uvOriginBottomLeft);
        REQUIRE(caps.maxBindGroups == 4U);
        REQUIRE(caps.maxBindingsPerGroup == 8U);
    }

    Device first = CreateDeviceOrSkip(version);
    Device second = CreateDeviceOrSkip(version);
    REQUIRE(first.GetInfo().apiMajor == 4U);
    REQUIRE(second.GetInfo().apiMajor == 4U);
}

TEST_CASE("RHI.SwapChainAndVsync", "[RHI][GPU]")
{
    using namespace MJQ;
    const auto version = GENERATE(RHI::OpenGLVersion::GL43, RHI::OpenGLVersion::GL45);

    auto systemResult = Platform::PlatformSystem::Create({.backend = Platform::PlatformBackend::Win32});
    REQUIRE(systemResult.HasValue());
    Platform::PlatformSystem system = std::move(systemResult.Value());
    auto windowResult =
        Platform::Window::Create(system, {.title = "RHI Swap", .width = 64U, .height = 64U, .visible = false});
    REQUIRE(windowResult.HasValue());
    Platform::Window window = std::move(windowResult.Value());

    RHI::Device device = CreateDeviceOrSkip(version, nullptr, false);
    RHI::Device headlessDevice = CreateDeviceOrSkip(version);
    RHI::SwapChainDesc swapDesc{};
    swapDesc.window = window.GetNativeHandle();
    swapDesc.width = 64U;
    swapDesc.height = 64U;
    swapDesc.vsync = false;
    auto headlessSwap = headlessDevice.CreateSwapChain(swapDesc);
    REQUIRE(headlessSwap.HasError());
    REQUIRE(headlessSwap.GetError().code == RHI::ToErrorCode(RHI::RhiError::SwapChainCreationFailed));

    auto swapResult = device.CreateSwapChain(swapDesc);
    REQUIRE(swapResult.HasValue());

    auto duplicate = device.CreateSwapChain(swapDesc);
    REQUIRE(duplicate.HasError());
    REQUIRE(duplicate.GetError().code == RHI::ToErrorCode(RHI::RhiError::SwapChainCreationFailed));

    RHI::SwapChainDesc badFormat = swapDesc;
    badFormat.colorFormat = RHI::Format::Depth24Plus;
    auto badWindowResult =
        Platform::Window::Create(system, {.title = "RHI Bad", .width = 32U, .height = 32U, .visible = false});
    REQUIRE(badWindowResult.HasValue());
    Platform::Window badWindow = std::move(badWindowResult.Value());
    badFormat.window = badWindow.GetNativeHandle();
    auto badSwap = device.CreateSwapChain(badFormat);
    REQUIRE(badSwap.HasError());
    REQUIRE(badSwap.GetError().code == RHI::ToErrorCode(RHI::RhiError::UnsupportedFormat));

    REQUIRE(device.SetSwapChainVsync(swapResult.Value(), true).HasValue());
    REQUIRE(device.ResizeSwapChain(swapResult.Value(), 0U, 0U).HasValue());

    auto commandResult = RHI::CommandList::Create();
    REQUIRE(commandResult.HasValue());
    RHI::CommandList commands = static_cast<RHI::CommandList&&>(commandResult.Value());
    REQUIRE(commands.Begin().HasValue());
    RHI::RenderPassBeginDesc pass{};
    pass.swapChain = swapResult.Value();
    commands.BeginRenderPass(pass);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    REQUIRE(device.Present(swapResult.Value()).HasValue());

    REQUIRE(device.ResizeSwapChain(swapResult.Value(), 64U, 64U).HasValue());
    REQUIRE(device.Present(swapResult.Value()).HasValue());
    device.DestroySwapChain(swapResult.Value());
}

TEST_CASE("RHI.ResourcesAndShaders", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    Device device = CreateDeviceOrSkip(version);

    BufferDesc bufferDesc{};
    bufferDesc.sizeBytes = 16U;
    bufferDesc.usage = BufferUsage::Vertex;
    auto bufferResult = device.CreateBuffer(bufferDesc);
    REQUIRE(bufferResult.HasValue());
    const std::byte payload[16] = {};
    REQUIRE(device.UpdateBuffer(bufferResult.Value(), 0U, payload).HasValue());

    TextureDesc textureDesc{};
    textureDesc.width = 2U;
    textureDesc.height = 2U;
    textureDesc.format = Format::RGBA8Unorm;
    textureDesc.usage = RenderAndCopyUsage();
    auto textureResult = device.CreateTexture(textureDesc);
    REQUIRE(textureResult.HasValue());
    const std::uint8_t topDown[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255};
    TextureDataRegion region{};
    region.data = topDown;
    region.sizeBytes = sizeof(topDown);
    region.width = 2U;
    region.height = 2U;
    REQUIRE(device.UpdateTexture(textureResult.Value(), region).HasValue());
    std::uint8_t readback[16] = {};
    REQUIRE(device
                .ReadbackTexture(textureResult.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(readback), sizeof(readback)))
                .HasValue());
    REQUIRE(std::memcmp(readback, topDown, sizeof(topDown)) == 0);

    TextureDesc cubeDesc{};
    cubeDesc.width = 2U;
    cubeDesc.height = 2U;
    cubeDesc.dimension = TextureDimension::TexCube;
    cubeDesc.format = Format::RGBA8Unorm;
    cubeDesc.usage = RenderAndCopyUsage();
    auto cubeResult = device.CreateTexture(cubeDesc);
    REQUIRE(cubeResult.HasValue());
    for (std::uint32_t face = 0U; face < 6U; ++face)
    {
        std::uint8_t facePixels[16] = {};
        for (std::uint32_t i = 0U; i < 4U; ++i)
        {
            facePixels[(i * 4U) + 0U] = static_cast<std::uint8_t>(face * 40U);
            facePixels[(i * 4U) + 1U] = static_cast<std::uint8_t>(255U - (face * 20U));
            facePixels[(i * 4U) + 2U] = static_cast<std::uint8_t>(face * 10U);
            facePixels[(i * 4U) + 3U] = 255U;
        }
        facePixels[0] = 1U;
        facePixels[4] = 2U;
        facePixels[8] = 3U;
        facePixels[12] = 4U;
        TextureDataRegion faceRegion{};
        faceRegion.data = facePixels;
        faceRegion.sizeBytes = sizeof(facePixels);
        faceRegion.arrayLayer = face;
        faceRegion.width = 2U;
        faceRegion.height = 2U;
        REQUIRE(device.UpdateTexture(cubeResult.Value(), faceRegion).HasValue());
        std::uint8_t faceReadback[16] = {};
        REQUIRE(
            device
                .ReadbackTexture(cubeResult.Value(), 0U, face,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(faceReadback), sizeof(faceReadback)))
                .HasValue());
        REQUIRE(std::memcmp(faceReadback, facePixels, sizeof(facePixels)) == 0);
    }

    SamplerDesc samplerDesc{};
    auto samplerResult = device.CreateSampler(samplerDesc);
    REQUIRE(samplerResult.HasValue());

    const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);

    ShaderDesc badShader{};
    badShader.stage = ShaderStage::Vertex;
    badShader.code = reinterpret_cast<const std::byte*>("not glsl");
    badShader.codeSize = 8U;
    auto badCompile = device.CreateShader(badShader);
    REQUIRE(badCompile.HasError());
    REQUIRE(badCompile.GetError().code == ToErrorCode(RhiError::ShaderCompileFailed));

    ShaderDesc spirvShader{};
    spirvShader.format = ShaderFormat::Spirv;
    spirvShader.code = reinterpret_cast<const std::byte*>(kFullscreenVertexShader);
    spirvShader.codeSize = std::strlen(kFullscreenVertexShader);
    auto spirv = device.CreateShader(spirvShader);
    REQUIRE(spirv.HasError());
    REQUIRE(spirv.GetError().code == ToErrorCode(RhiError::UnsupportedFormat));

    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroySampler(samplerResult.Value());
    device.DestroyTexture(cubeResult.Value());
    device.DestroyTexture(textureResult.Value());
    device.DestroyBuffer(bufferResult.Value());
}

TEST_CASE("RHI.SubmitPreValidation", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    Device device = CreateDeviceOrSkip(version);
    Device other = CreateDeviceOrSkip(version);

    TextureDesc textureDesc{};
    textureDesc.width = 4U;
    textureDesc.height = 4U;
    textureDesc.format = Format::RGBA8Unorm;
    textureDesc.usage = RenderAndCopyUsage();
    auto textureResult = device.CreateTexture(textureDesc);
    REQUIRE(textureResult.HasValue());

    const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);
    GraphicsPipelineDesc pipelineDesc{};
    pipelineDesc.vertexShader = vertexShader;
    pipelineDesc.fragmentShader = fragmentShader;
    pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
    pipelineDesc.depthStencil.depthTestEnable = false;
    pipelineDesc.depthStencil.depthWriteEnable = false;
    pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    pipelineDesc.colorFormatCount = 1U;
    auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
    REQUIRE(pipelineResult.HasValue());

    GraphicsPipelineDesc mismatchDesc = pipelineDesc;
    mismatchDesc.colorFormats[0] = Format::RGBA8Srgb;
    auto mismatchPipeline = device.CreateGraphicsPipeline(mismatchDesc);
    REQUIRE(mismatchPipeline.HasValue());

    auto otherTexture = other.CreateTexture(textureDesc);
    REQUIRE(otherTexture.HasValue());

    auto commandResult = CommandList::Create();
    REQUIRE(commandResult.HasValue());
    CommandList commands = static_cast<CommandList&&>(commandResult.Value());
    auto fenceResult = device.CreateFence(false);
    REQUIRE(fenceResult.HasValue());

    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = otherTexture.Value();
    pass.colorAttachmentCount = 1U;
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(pipelineResult.Value());
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    auto crossDevice = device.Submit(commands, fenceResult.Value());
    REQUIRE(crossDevice.HasError());
    REQUIRE(crossDevice.GetError().code == ToErrorCode(RhiError::InvalidHandle));
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Unsignaled);
    device.DestroyTexture(otherTexture.Value());
    std::uint8_t livePixels[4U * 4U * 4U] = {};
    REQUIRE(other
                .ReadbackTexture(otherTexture.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(livePixels), sizeof(livePixels)))
                .HasValue());

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    pass.colorAttachments[0].texture = textureResult.Value();
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(mismatchPipeline.Value());
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    auto mismatch = device.Submit(commands, fenceResult.Value());
    REQUIRE(mismatch.HasError());
    REQUIRE(mismatch.GetError().code == ToErrorCode(RhiError::IncompatiblePipeline));
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Unsignaled);

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(pipelineResult.Value());
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands, fenceResult.Value()).HasValue());
    auto waitResult = device.WaitForFence(fenceResult.Value());
    REQUIRE(waitResult.HasValue());
    REQUIRE(waitResult.Value());

    auto unreset = device.Submit(commands, fenceResult.Value());
    REQUIRE(unreset.HasError());
    REQUIRE(unreset.GetError().code == ToErrorCode(RhiError::CommandListInvalidState));
    REQUIRE(device.ResetFence(fenceResult.Value()).HasValue());

    device.DestroyFence(fenceResult.Value());
    device.DestroyGraphicsPipeline(mismatchPipeline.Value());
    device.DestroyGraphicsPipeline(pipelineResult.Value());
    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroyTexture(textureResult.Value());
    other.DestroyTexture(otherTexture.Value());
}

TEST_CASE("RHI.RenderPassAndReadback", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    CountingLogSink sink;
    MJQ::Core::Logger logger;
    REQUIRE(logger.AddSink(&sink));
    logger.SetLevel(MJQ::Core::LogLevel::Trace);

    std::vector<std::uint8_t> versionPixels[2];
    const OpenGLVersion versions[2] = {OpenGLVersion::GL43, OpenGLVersion::GL45};
    for (std::uint32_t versionIndex = 0U; versionIndex < 2U; ++versionIndex)
    {
        Device device = CreateDeviceOrSkip(versions[versionIndex], &logger);

        TextureDesc textureDesc{};
        textureDesc.width = 8U;
        textureDesc.height = 8U;
        textureDesc.format = Format::RGBA8Unorm;
        textureDesc.usage = RenderAndCopyUsage();
        auto textureResult = device.CreateTexture(textureDesc);
        REQUIRE(textureResult.HasValue());
        auto depthResult = [&]()
        {
            TextureDesc depthDesc = textureDesc;
            depthDesc.format = Format::Depth24Plus;
            return device.CreateTexture(depthDesc);
        }();
        REQUIRE(depthResult.HasValue());

        const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
        const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);
        GraphicsPipelineDesc pipelineDesc{};
        pipelineDesc.vertexShader = vertexShader;
        pipelineDesc.fragmentShader = fragmentShader;
        pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
        pipelineDesc.rasterizer.frontFace = FrontFace::Clockwise;
        pipelineDesc.depthStencil.depthTestEnable = false;
        pipelineDesc.depthStencil.depthWriteEnable = false;
        pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
        pipelineDesc.colorFormatCount = 1U;
        auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
        REQUIRE(pipelineResult.HasValue());

        auto commandResult = CommandList::Create();
        REQUIRE(commandResult.HasValue());
        CommandList commands = static_cast<CommandList&&>(commandResult.Value());
        REQUIRE(commands.Begin().HasValue());
        RenderPassBeginDesc pass{};
        pass.colorAttachments[0].texture = textureResult.Value();
        pass.colorAttachments[0].clearValue = ClearColor{1.0F, 0.0F, 0.0F, 1.0F};
        pass.colorAttachmentCount = 1U;
        commands.BeginRenderPass(pass);
        commands.SetGraphicsPipeline(pipelineResult.Value());
        commands.Draw(3U);
        commands.EndRenderPass();
        REQUIRE(commands.End().HasValue());
        REQUIRE(device.Submit(commands).HasValue());
        device.WaitIdle();

        versionPixels[versionIndex].assign(static_cast<std::size_t>(8U) * 8U * 4U, 0U);
        REQUIRE(
            device
                .ReadbackTexture(textureResult.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(versionPixels[versionIndex].data()),
                                                      versionPixels[versionIndex].size()))
                .HasValue());
        RequirePixelNear(versionPixels[versionIndex].data() + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U,
                         0U);

        GraphicsPipelineDesc lineDesc = pipelineDesc;
        lineDesc.topology = PrimitiveTopology::LineList;
        lineDesc.rasterizer.polygonMode = PolygonMode::Line;
        auto linePipeline = device.CreateGraphicsPipeline(lineDesc);
        REQUIRE(linePipeline.HasValue());

        // Align horizontal line to OpenGL row 3 pixel center (y_win = 3.5 on an 8x8 target),
        // which maps to readback row 4 after ReadbackTexture's top-down FlipRows,
        // avoiding boundary tie-breaking across GPU drivers under OpenGL's diamond-exit rule.
        const float lineVertices[6] = {-1.0F, -0.125F, 0.0F, 1.0F, -0.125F, 0.0F};
        BufferDesc vertexDesc{};
        vertexDesc.sizeBytes = sizeof(lineVertices);
        vertexDesc.usage = BufferUsage::Vertex;
        vertexDesc.initialData = lineVertices;
        auto vertexBuffer = device.CreateBuffer(vertexDesc);
        REQUIRE(vertexBuffer.HasValue());

        const ShaderHandle lineVS = CreateShaderOrFail(device, ShaderStage::Vertex, kColorVertexShader);
        const ShaderHandle lineFS = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);
        lineDesc.vertexShader = lineVS;
        lineDesc.fragmentShader = lineFS;
        lineDesc.vertexBuffers[0].stride = 12U;
        lineDesc.vertexBufferCount = 1U;
        lineDesc.vertexAttributes[0] =
            VertexAttribute{.location = 0U, .bufferSlot = 0U, .format = VertexFormat::Float3};
        lineDesc.vertexAttributeCount = 1U;
        device.DestroyGraphicsPipeline(linePipeline.Value());
        linePipeline = device.CreateGraphicsPipeline(lineDesc);
        REQUIRE(linePipeline.HasValue());

        commands.Reset();
        REQUIRE(commands.Begin().HasValue());
        pass.colorAttachments[0].clearValue = ClearColor{0.0F, 0.0F, 0.0F, 1.0F};
        commands.BeginRenderPass(pass);
        commands.SetGraphicsPipeline(linePipeline.Value());
        commands.SetVertexBuffer(0U, vertexBuffer.Value());
        commands.Draw(2U);
        commands.EndRenderPass();
        REQUIRE(commands.End().HasValue());
        REQUIRE(device.Submit(commands).HasValue());
        device.WaitIdle();
        std::uint8_t linePixels[8U * 8U * 4U] = {};
        REQUIRE(device
                    .ReadbackTexture(textureResult.Value(), 0U, 0U,
                                     std::span<std::byte>(reinterpret_cast<std::byte*>(linePixels), sizeof(linePixels)))
                    .HasValue());
        RequirePixelNear(linePixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U, 0U);

        TextureDesc cubeDesc{};
        cubeDesc.width = 1U;
        cubeDesc.height = 1U;
        cubeDesc.dimension = TextureDimension::TexCube;
        cubeDesc.format = Format::RGBA8Unorm;
        cubeDesc.usage = RenderAndCopyUsage();
        auto cubeResult = device.CreateTexture(cubeDesc);
        REQUIRE(cubeResult.HasValue());
        const std::uint8_t faceColors[6][4] = {{255, 0, 0, 255},   {0, 255, 0, 255},   {0, 0, 255, 255},
                                               {255, 255, 0, 255}, {255, 0, 255, 255}, {0, 255, 255, 255}};
        for (std::uint32_t face = 0U; face < 6U; ++face)
        {
            TextureDataRegion faceRegion{};
            faceRegion.data = faceColors[face];
            faceRegion.sizeBytes = 4U;
            faceRegion.arrayLayer = face;
            faceRegion.width = 1U;
            faceRegion.height = 1U;
            REQUIRE(device.UpdateTexture(cubeResult.Value(), faceRegion).HasValue());
        }
        SamplerDesc samplerDesc{};
        samplerDesc.minFilter = FilterMode::Nearest;
        samplerDesc.magFilter = FilterMode::Nearest;
        samplerDesc.mipFilter = FilterMode::Nearest;
        auto samplerResult = device.CreateSampler(samplerDesc);
        REQUIRE(samplerResult.HasValue());

        BindGroupLayoutDesc layoutDesc{};
        layoutDesc.entries[0] = BindGroupLayoutEntry{.binding = 0U, .type = BindingType::TextureSampler};
        layoutDesc.entries[1] = BindGroupLayoutEntry{.binding = 1U, .type = BindingType::UniformBuffer};
        layoutDesc.entryCount = 2U;
        auto layoutResult = device.CreateBindGroupLayout(layoutDesc);
        REQUIRE(layoutResult.HasValue());

        const ShaderHandle cubeVS = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
        const ShaderHandle cubeFS = CreateShaderOrFail(device, ShaderStage::Fragment, kCubeFragmentShader);
        GraphicsPipelineDesc cubePipelineDesc = pipelineDesc;
        cubePipelineDesc.vertexShader = cubeVS;
        cubePipelineDesc.fragmentShader = cubeFS;
        cubePipelineDesc.bindGroupLayouts[0] = layoutResult.Value();
        cubePipelineDesc.bindGroupLayoutCount = 1U;
        auto cubePipeline = device.CreateGraphicsPipeline(cubePipelineDesc);
        REQUIRE(cubePipeline.HasValue());

        const float directions[6][4] = {{1.0F, 0.0F, 0.0F, 0.0F}, {-1.0F, 0.0F, 0.0F, 0.0F},
                                        {0.0F, 1.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F, 0.0F},
                                        {0.0F, 0.0F, 1.0F, 0.0F}, {0.0F, 0.0F, -1.0F, 0.0F}};
        for (std::uint32_t face = 0U; face < 6U; ++face)
        {
            BufferDesc uniformDesc{};
            uniformDesc.sizeBytes = 16U;
            uniformDesc.usage = BufferUsage::Uniform;
            uniformDesc.initialData = directions[face];
            auto uniformBuffer = device.CreateBuffer(uniformDesc);
            REQUIRE(uniformBuffer.HasValue());

            BindGroupDesc bindDesc{};
            bindDesc.layout = layoutResult.Value();
            bindDesc.entries[0].binding = 0U;
            bindDesc.entries[0].texture = cubeResult.Value();
            bindDesc.entries[0].sampler = samplerResult.Value();
            bindDesc.entries[1].binding = 1U;
            bindDesc.entries[1].buffer = uniformBuffer.Value();
            bindDesc.entries[1].bufferSize = 16U;
            bindDesc.entryCount = 2U;
            auto bindResult = device.CreateBindGroup(bindDesc);
            REQUIRE(bindResult.HasValue());

            commands.Reset();
            REQUIRE(commands.Begin().HasValue());
            pass.colorAttachments[0].clearValue = ClearColor{0.0F, 0.0F, 0.0F, 1.0F};
            commands.BeginRenderPass(pass);
            commands.SetGraphicsPipeline(cubePipeline.Value());
            commands.SetBindGroup(0U, bindResult.Value());
            commands.Draw(3U);
            commands.EndRenderPass();
            REQUIRE(commands.End().HasValue());
            REQUIRE(device.Submit(commands).HasValue());
            device.WaitIdle();
            std::uint8_t cubePixels[8U * 8U * 4U] = {};
            REQUIRE(
                device
                    .ReadbackTexture(textureResult.Value(), 0U, 0U,
                                     std::span<std::byte>(reinterpret_cast<std::byte*>(cubePixels), sizeof(cubePixels)))
                    .HasValue());
            RequirePixelNear(cubePixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, faceColors[face][0],
                             faceColors[face][1], faceColors[face][2]);

            device.DestroyBindGroup(bindResult.Value());
            device.DestroyBuffer(uniformBuffer.Value());
        }

        device.DestroyGraphicsPipeline(cubePipeline.Value());
        device.DestroyShader(cubeFS);
        device.DestroyShader(cubeVS);
        device.DestroyBindGroupLayout(layoutResult.Value());
        device.DestroySampler(samplerResult.Value());
        device.DestroyTexture(cubeResult.Value());
        device.DestroyGraphicsPipeline(linePipeline.Value());
        device.DestroyShader(lineFS);
        device.DestroyShader(lineVS);
        device.DestroyBuffer(vertexBuffer.Value());
        device.DestroyGraphicsPipeline(pipelineResult.Value());
        device.DestroyShader(fragmentShader);
        device.DestroyShader(vertexShader);
        device.DestroyTexture(depthResult.Value());
        device.DestroyTexture(textureResult.Value());
    }

    REQUIRE(versionPixels[0].size() == versionPixels[1].size());
    REQUIRE(versionPixels[0] == versionPixels[1]);
    REQUIRE(sink.GetErrorCount() == 0U);
    REQUIRE(logger.RemoveSink(&sink));
}

TEST_CASE("RHI.ClipDepthModes", "[RHI][GPU]")
{
    using namespace MJQ;
    const auto version = GENERATE(RHI::OpenGLVersion::GL43, RHI::OpenGLVersion::GL45);
    RHI::Device device = CreateDeviceOrSkip(version);

    RHI::TextureDesc colorDesc{};
    colorDesc.width = 8U;
    colorDesc.height = 8U;
    colorDesc.format = RHI::Format::RGBA8Unorm;
    colorDesc.usage = RenderAndCopyUsage();
    auto colorResult = device.CreateTexture(colorDesc);
    REQUIRE(colorResult.HasValue());
    RHI::TextureDesc depthDesc = colorDesc;
    depthDesc.format = RHI::Format::Depth24Plus;
    auto depthResult = device.CreateTexture(depthDesc);
    REQUIRE(depthResult.HasValue());

    const float fullscreen[9] = {-1.0F, -1.0F, 0.0F, 3.0F, -1.0F, 0.0F, -1.0F, 3.0F, 0.0F};
    auto makeDepthBuffer = [&](float z)
    {
        float vertices[9];
        std::memcpy(vertices, fullscreen, sizeof(fullscreen));
        vertices[2] = z;
        vertices[5] = z;
        vertices[8] = z;
        RHI::BufferDesc desc{};
        desc.sizeBytes = sizeof(vertices);
        desc.usage = RHI::BufferUsage::Vertex;
        desc.initialData = vertices;
        return device.CreateBuffer(desc);
    };

    const RHI::ShaderHandle vertexShader = CreateShaderOrFail(device, RHI::ShaderStage::Vertex, kDepthVertexShader);
    const RHI::ShaderHandle fragmentShader =
        CreateShaderOrFail(device, RHI::ShaderStage::Fragment, kDepthFragmentShader);

    auto drawDepthPair =
        [&](Core::Math::ClipDepthMode mode, RHI::CompareOp compareOp, float farZ, float nearZ, float clearDepth)
    {
        RHI::GraphicsPipelineDesc pipelineDesc{};
        pipelineDesc.vertexShader = vertexShader;
        pipelineDesc.fragmentShader = fragmentShader;
        pipelineDesc.rasterizer.cullMode = RHI::CullMode::Disabled;
        pipelineDesc.depthStencil.depthTestEnable = true;
        pipelineDesc.depthStencil.depthWriteEnable = true;
        pipelineDesc.depthStencil.depthCompareOp = compareOp;
        pipelineDesc.clipDepthMode = mode;
        pipelineDesc.colorFormats[0] = RHI::Format::RGBA8Unorm;
        pipelineDesc.colorFormatCount = 1U;
        pipelineDesc.depthStencilFormat = RHI::Format::Depth24Plus;
        pipelineDesc.vertexBuffers[0].stride = 12U;
        pipelineDesc.vertexBufferCount = 1U;
        pipelineDesc.vertexAttributes[0] =
            RHI::VertexAttribute{.location = 0U, .bufferSlot = 0U, .format = RHI::VertexFormat::Float3};
        pipelineDesc.vertexAttributeCount = 1U;
        pipelineDesc.bindGroupLayouts[0] = [&]()
        {
            RHI::BindGroupLayoutDesc layoutDesc{};
            layoutDesc.entries[0] = RHI::BindGroupLayoutEntry{.binding = 0U, .type = RHI::BindingType::UniformBuffer};
            layoutDesc.entryCount = 1U;
            auto layout = device.CreateBindGroupLayout(layoutDesc);
            REQUIRE(layout.HasValue());
            return layout.Value();
        }();
        pipelineDesc.bindGroupLayoutCount = 1U;
        auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
        REQUIRE(pipelineResult.HasValue());

        auto farBuffer = makeDepthBuffer(farZ);
        auto nearBuffer = makeDepthBuffer(nearZ);
        REQUIRE(farBuffer.HasValue());
        REQUIRE(nearBuffer.HasValue());

        const float red[4] = {1.0F, 0.0F, 0.0F, 1.0F};
        const float green[4] = {0.0F, 1.0F, 0.0F, 1.0F};
        RHI::BufferDesc uniformDesc{};
        uniformDesc.sizeBytes = 16U;
        uniformDesc.usage = RHI::BufferUsage::Uniform;
        uniformDesc.initialData = red;
        auto redUniform = device.CreateBuffer(uniformDesc);
        uniformDesc.initialData = green;
        auto greenUniform = device.CreateBuffer(uniformDesc);
        REQUIRE(redUniform.HasValue());
        REQUIRE(greenUniform.HasValue());

        RHI::BindGroupDesc redBind{};
        redBind.layout = pipelineDesc.bindGroupLayouts[0];
        redBind.entries[0].binding = 0U;
        redBind.entries[0].buffer = redUniform.Value();
        redBind.entries[0].bufferSize = 16U;
        redBind.entryCount = 1U;
        auto redGroup = device.CreateBindGroup(redBind);
        redBind.entries[0].buffer = greenUniform.Value();
        auto greenGroup = device.CreateBindGroup(redBind);
        REQUIRE(redGroup.HasValue());
        REQUIRE(greenGroup.HasValue());

        auto commandResult = RHI::CommandList::Create();
        REQUIRE(commandResult.HasValue());
        RHI::CommandList commands = static_cast<RHI::CommandList&&>(commandResult.Value());
        REQUIRE(commands.Begin().HasValue());
        RHI::RenderPassBeginDesc pass{};
        pass.colorAttachments[0].texture = colorResult.Value();
        pass.colorAttachments[0].clearValue = RHI::ClearColor{0.0F, 0.0F, 1.0F, 1.0F};
        pass.colorAttachmentCount = 1U;
        pass.hasDepthStencil = true;
        pass.depthStencilAttachment.texture = depthResult.Value();
        pass.depthStencilAttachment.clearValue.depth = clearDepth;
        commands.BeginRenderPass(pass);
        commands.SetGraphicsPipeline(pipelineResult.Value());
        commands.SetVertexBuffer(0U, farBuffer.Value());
        commands.SetBindGroup(0U, redGroup.Value());
        commands.Draw(3U);
        commands.SetVertexBuffer(0U, nearBuffer.Value());
        commands.SetBindGroup(0U, greenGroup.Value());
        commands.Draw(3U);
        commands.EndRenderPass();
        REQUIRE(commands.End().HasValue());
        REQUIRE(device.Submit(commands).HasValue());
        device.WaitIdle();

        std::uint8_t pixels[8U * 8U * 4U] = {};
        REQUIRE(device
                    .ReadbackTexture(colorResult.Value(), 0U, 0U,
                                     std::span<std::byte>(reinterpret_cast<std::byte*>(pixels), sizeof(pixels)))
                    .HasValue());
        RequirePixelNear(pixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U, 0U);

        device.DestroyBindGroup(greenGroup.Value());
        device.DestroyBindGroup(redGroup.Value());
        device.DestroyBuffer(greenUniform.Value());
        device.DestroyBuffer(redUniform.Value());
        device.DestroyBuffer(nearBuffer.Value());
        device.DestroyBuffer(farBuffer.Value());
        device.DestroyGraphicsPipeline(pipelineResult.Value());
        device.DestroyBindGroupLayout(pipelineDesc.bindGroupLayouts[0]);
    };

    drawDepthPair(Core::Math::ClipDepthMode::MinusOneToOne, RHI::CompareOp::LessEqual, 0.5F, -0.5F, 1.0F);

    if (device.GetCapabilities().supportsZeroToOneClipDepth)
    {
        drawDepthPair(Core::Math::ClipDepthMode::ReversedZeroToOne, RHI::CompareOp::GreaterEqual, 0.2F, 0.8F, 0.0F);
    }
    else
    {
        RHI::GraphicsPipelineDesc unsupported = {};
        unsupported.vertexShader = vertexShader;
        unsupported.fragmentShader = fragmentShader;
        unsupported.clipDepthMode = Core::Math::ClipDepthMode::ReversedZeroToOne;
        unsupported.colorFormats[0] = RHI::Format::RGBA8Unorm;
        unsupported.colorFormatCount = 1U;
        auto failed = device.CreateGraphicsPipeline(unsupported);
        REQUIRE(failed.HasError());
        REQUIRE(failed.GetError().code == RHI::ToErrorCode(RHI::RhiError::UnsupportedClipDepthMode));
    }

    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroyTexture(depthResult.Value());
    device.DestroyTexture(colorResult.Value());
}

TEST_CASE("RHI.FenceStatusAndReset", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    Device device = CreateDeviceOrSkip(version);

    TextureDesc textureDesc{};
    textureDesc.width = 256U;
    textureDesc.height = 256U;
    textureDesc.format = Format::RGBA8Unorm;
    textureDesc.usage = RenderAndCopyUsage();
    auto textureResult = device.CreateTexture(textureDesc);
    REQUIRE(textureResult.HasValue());

    const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);
    GraphicsPipelineDesc pipelineDesc{};
    pipelineDesc.vertexShader = vertexShader;
    pipelineDesc.fragmentShader = fragmentShader;
    pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
    pipelineDesc.depthStencil.depthTestEnable = false;
    pipelineDesc.depthStencil.depthWriteEnable = false;
    pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    pipelineDesc.colorFormatCount = 1U;
    auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
    REQUIRE(pipelineResult.HasValue());

    auto commandResult = CommandList::Create();
    REQUIRE(commandResult.HasValue());
    CommandList commands = static_cast<CommandList&&>(commandResult.Value());
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = textureResult.Value();
    pass.colorAttachmentCount = 1U;
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(pipelineResult.Value());
    for (std::uint32_t drawIndex = 0U; drawIndex < 256U; ++drawIndex)
    {
        commands.Draw(3U);
    }
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());

    auto fenceResult = device.CreateFence(false);
    REQUIRE(fenceResult.HasValue());
    REQUIRE(device.ResetFence(fenceResult.Value()).HasValue());
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Unsignaled);

    bool observedInFlightNoOp = false;
    for (std::uint32_t attempt = 0U; attempt < 64U; ++attempt)
    {
        if (device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Signaled)
        {
            const auto resetReady = device.ResetFence(fenceResult.Value());
            if (!resetReady.HasValue())
            {
                FAIL("ResetFence failed before resubmitting the in-flight probe");
            }
        }
        const auto submitted = device.Submit(commands, fenceResult.Value());
        if (!submitted.HasValue())
        {
            FAIL("Submit failed during the in-flight ResetFence probe");
        }
        const auto resetInFlight = device.ResetFence(fenceResult.Value());
        if (!resetInFlight.HasValue())
        {
            FAIL("ResetFence failed for an in-flight fence");
        }
        const auto waited = device.WaitForFence(fenceResult.Value());
        if (!waited.HasValue())
        {
            FAIL("WaitForFence failed after ResetFence");
        }
        if (waited.Value())
        {
            observedInFlightNoOp = true;
            break;
        }
    }
    REQUIRE(observedInFlightNoOp);

    device.WaitIdle();
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Signaled);
    auto reused = device.Submit(commands, fenceResult.Value());
    REQUIRE(reused.HasError());
    REQUIRE(reused.GetError().code == ToErrorCode(RhiError::CommandListInvalidState));
    REQUIRE(device.ResetFence(fenceResult.Value()).HasValue());
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Unsignaled);
    REQUIRE(device.Submit(commands, fenceResult.Value()).HasValue());
    device.WaitIdle();
    REQUIRE(device.GetFenceStatus(fenceResult.Value()) == FenceStatus::Signaled);

    device.DestroyFence(fenceResult.Value());
    device.DestroyGraphicsPipeline(pipelineResult.Value());
    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroyTexture(textureResult.Value());
}

TEST_CASE("RHI.DrawIndexedMrtAndBindings", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    Device device = CreateDeviceOrSkip(version);

    TextureDesc textureDesc{};
    textureDesc.width = 8U;
    textureDesc.height = 8U;
    textureDesc.format = Format::RGBA8Unorm;
    textureDesc.usage = RenderAndCopyUsage();
    auto color0 = device.CreateTexture(textureDesc);
    auto color1 = device.CreateTexture(textureDesc);
    REQUIRE(color0.HasValue());
    REQUIRE(color1.HasValue());

    const float fullscreen[9] = {-1.0F, -1.0F, 0.0F, 3.0F, -1.0F, 0.0F, -1.0F, 3.0F, 0.0F};
    const std::uint16_t indices[3] = {0U, 1U, 2U};
    BufferDesc vertexDesc{};
    vertexDesc.sizeBytes = sizeof(fullscreen);
    vertexDesc.usage = BufferUsage::Vertex;
    vertexDesc.initialData = fullscreen;
    auto vertexBuffer = device.CreateBuffer(vertexDesc);
    BufferDesc indexDesc{};
    indexDesc.sizeBytes = sizeof(indices);
    indexDesc.usage = BufferUsage::Index;
    indexDesc.initialData = indices;
    auto indexBuffer = device.CreateBuffer(indexDesc);
    REQUIRE(vertexBuffer.HasValue());
    REQUIRE(indexBuffer.HasValue());

    const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kColorVertexShader);
    const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kGreenFragmentShader);
    GraphicsPipelineDesc pipelineDesc{};
    pipelineDesc.vertexShader = vertexShader;
    pipelineDesc.fragmentShader = fragmentShader;
    pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
    pipelineDesc.depthStencil.depthTestEnable = false;
    pipelineDesc.depthStencil.depthWriteEnable = false;
    pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    pipelineDesc.colorFormatCount = 1U;
    pipelineDesc.vertexBuffers[0].stride = 12U;
    pipelineDesc.vertexBufferCount = 1U;
    pipelineDesc.vertexAttributes[0] =
        VertexAttribute{.location = 0U, .bufferSlot = 0U, .format = VertexFormat::Float3};
    pipelineDesc.vertexAttributeCount = 1U;
    auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
    REQUIRE(pipelineResult.HasValue());

    auto commandResult = CommandList::Create();
    REQUIRE(commandResult.HasValue());
    CommandList commands = static_cast<CommandList&&>(commandResult.Value());
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = color0.Value();
    pass.colorAttachments[0].clearValue = ClearColor{0.0F, 0.0F, 0.0F, 1.0F};
    pass.colorAttachmentCount = 1U;
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(pipelineResult.Value());
    commands.SetVertexBuffer(0U, vertexBuffer.Value());
    commands.SetIndexBuffer(indexBuffer.Value(), IndexType::Uint16);
    commands.DrawIndexed(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();
    std::uint8_t indexedPixels[8U * 8U * 4U] = {};
    REQUIRE(
        device
            .ReadbackTexture(color0.Value(), 0U, 0U,
                             std::span<std::byte>(reinterpret_cast<std::byte*>(indexedPixels), sizeof(indexedPixels)))
            .HasValue());
    RequirePixelNear(indexedPixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U, 0U);

    const ShaderHandle mrtVS = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle mrtFS = CreateShaderOrFail(device, ShaderStage::Fragment, kMrtFragmentShader);
    GraphicsPipelineDesc mrtPipelineDesc = pipelineDesc;
    mrtPipelineDesc.vertexShader = mrtVS;
    mrtPipelineDesc.fragmentShader = mrtFS;
    mrtPipelineDesc.vertexBufferCount = 0U;
    mrtPipelineDesc.vertexAttributeCount = 0U;
    mrtPipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    mrtPipelineDesc.colorFormats[1] = Format::RGBA8Unorm;
    mrtPipelineDesc.colorFormatCount = 2U;
    auto mrtPipeline = device.CreateGraphicsPipeline(mrtPipelineDesc);
    REQUIRE(mrtPipeline.HasValue());

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc mrtPass{};
    mrtPass.colorAttachments[0].texture = color0.Value();
    mrtPass.colorAttachments[0].loadOp = LoadOp::Clear;
    mrtPass.colorAttachments[0].clearValue = ClearColor{1.0F, 0.0F, 0.0F, 1.0F};
    mrtPass.colorAttachments[1].texture = color1.Value();
    mrtPass.colorAttachments[1].loadOp = LoadOp::Clear;
    mrtPass.colorAttachments[1].clearValue = ClearColor{0.0F, 0.0F, 1.0F, 1.0F};
    mrtPass.colorAttachmentCount = 2U;
    commands.BeginRenderPass(mrtPass);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    mrtPass.colorAttachments[0].loadOp = LoadOp::Load;
    mrtPass.colorAttachments[1].loadOp = LoadOp::Clear;
    mrtPass.colorAttachments[1].clearValue = ClearColor{0.0F, 1.0F, 0.0F, 1.0F};
    commands.BeginRenderPass(mrtPass);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();

    std::uint8_t mrtPixels0[8U * 8U * 4U] = {};
    std::uint8_t mrtPixels1[8U * 8U * 4U] = {};
    REQUIRE(device
                .ReadbackTexture(color0.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(mrtPixels0), sizeof(mrtPixels0)))
                .HasValue());
    REQUIRE(device
                .ReadbackTexture(color1.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(mrtPixels1), sizeof(mrtPixels1)))
                .HasValue());
    RequirePixelNear(mrtPixels0 + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 255U, 0U, 0U);
    RequirePixelNear(mrtPixels1 + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U, 0U);

    BindGroupLayoutDesc layoutDesc{};
    layoutDesc.entries[0] = BindGroupLayoutEntry{.binding = 0U, .type = BindingType::UniformBuffer};
    layoutDesc.entryCount = 1U;
    auto layoutResult = device.CreateBindGroupLayout(layoutDesc);
    REQUIRE(layoutResult.HasValue());
    GraphicsPipelineDesc boundDesc = pipelineDesc;
    boundDesc.vertexShader = vertexShader;
    boundDesc.fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kDepthFragmentShader);
    boundDesc.bindGroupLayouts[0] = layoutResult.Value();
    boundDesc.bindGroupLayoutCount = 1U;
    auto boundPipeline = device.CreateGraphicsPipeline(boundDesc);
    REQUIRE(boundPipeline.HasValue());

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(boundPipeline.Value());
    commands.SetVertexBuffer(0U, vertexBuffer.Value());
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    auto missingBind = device.Submit(commands);
    REQUIRE(missingBind.HasError());
    REQUIRE(missingBind.GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(boundPipeline.Value());
    commands.SetVertexBuffer(0U, vertexBuffer.Value());
    commands.SetIndexBuffer(indexBuffer.Value(), IndexType::Uint16);
    commands.DrawIndexed(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    auto missingIndexedBind = device.Submit(commands);
    REQUIRE(missingIndexedBind.HasError());
    REQUIRE(missingIndexedBind.GetError().code == ToErrorCode(RhiError::CommandListInvalidState));

    device.DestroyGraphicsPipeline(boundPipeline.Value());
    device.DestroyShader(boundDesc.fragmentShader);
    device.DestroyBindGroupLayout(layoutResult.Value());
    device.DestroyGraphicsPipeline(mrtPipeline.Value());
    device.DestroyShader(mrtFS);
    device.DestroyShader(mrtVS);
    device.DestroyGraphicsPipeline(pipelineResult.Value());
    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroyBuffer(indexBuffer.Value());
    device.DestroyBuffer(vertexBuffer.Value());
    device.DestroyTexture(color1.Value());
    device.DestroyTexture(color0.Value());
}

TEST_CASE("RHI.MipmapsDynamicOffsetsAndSrgb", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    Device device = CreateDeviceOrSkip(version);

    TextureDesc mipDesc{};
    mipDesc.width = 4U;
    mipDesc.height = 4U;
    mipDesc.mipLevels = 3U;
    mipDesc.format = Format::RGBA8Unorm;
    mipDesc.usage = RenderAndCopyUsage();
    auto mipTexture = device.CreateTexture(mipDesc);
    REQUIRE(mipTexture.HasValue());
    std::uint8_t mipSource[4U * 4U * 4U];
    for (std::uint32_t index = 0U; index < 16U; ++index)
    {
        mipSource[static_cast<std::size_t>(index) * 4U] = 255U;
        mipSource[static_cast<std::size_t>(index) * 4U + 1U] = 0U;
        mipSource[static_cast<std::size_t>(index) * 4U + 2U] = 0U;
        mipSource[static_cast<std::size_t>(index) * 4U + 3U] = 255U;
    }
    TextureDataRegion mipRegion{};
    mipRegion.data = mipSource;
    mipRegion.sizeBytes = sizeof(mipSource);
    mipRegion.width = 4U;
    mipRegion.height = 4U;
    REQUIRE(device.UpdateTexture(mipTexture.Value(), mipRegion).HasValue());
    REQUIRE(device.GenerateMipmaps(mipTexture.Value()).HasValue());
    std::uint8_t mipPixels[2U * 2U * 4U] = {};
    REQUIRE(device
                .ReadbackTexture(mipTexture.Value(), 1U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(mipPixels), sizeof(mipPixels)))
                .HasValue());
    RequirePixelNear(mipPixels, 255U, 0U, 0U);

    const std::uint32_t alignment = device.GetCapabilities().uniformBufferOffsetAlignment == 0U
                                        ? 256U
                                        : device.GetCapabilities().uniformBufferOffsetAlignment;
    std::vector<std::uint8_t> uniformBytes(static_cast<std::size_t>(alignment) + 16U, 0U);
    const float red[4] = {1.0F, 0.0F, 0.0F, 1.0F};
    const float green[4] = {0.0F, 1.0F, 0.0F, 1.0F};
    std::memcpy(uniformBytes.data(), red, sizeof(red));
    std::memcpy(uniformBytes.data() + alignment, green, sizeof(green));
    BufferDesc uniformDesc{};
    uniformDesc.sizeBytes = uniformBytes.size();
    uniformDesc.usage = BufferUsage::Uniform;
    uniformDesc.initialData = uniformBytes.data();
    auto uniformBuffer = device.CreateBuffer(uniformDesc);
    REQUIRE(uniformBuffer.HasValue());

    BindGroupLayoutDesc layoutDesc{};
    layoutDesc.entries[0] = BindGroupLayoutEntry{.binding = 0U, .type = BindingType::DynamicUniformBuffer};
    layoutDesc.entryCount = 1U;
    auto layoutResult = device.CreateBindGroupLayout(layoutDesc);
    REQUIRE(layoutResult.HasValue());
    BindGroupDesc bindDesc{};
    bindDesc.layout = layoutResult.Value();
    bindDesc.entries[0].binding = 0U;
    bindDesc.entries[0].buffer = uniformBuffer.Value();
    bindDesc.entries[0].bufferSize = 16U;
    bindDesc.entryCount = 1U;
    auto bindResult = device.CreateBindGroup(bindDesc);
    REQUIRE(bindResult.HasValue());

    TextureDesc colorDesc{};
    colorDesc.width = 8U;
    colorDesc.height = 8U;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.usage = RenderAndCopyUsage();
    auto colorResult = device.CreateTexture(colorDesc);
    REQUIRE(colorResult.HasValue());

    const ShaderHandle vertexShader = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle fragmentShader = CreateShaderOrFail(device, ShaderStage::Fragment, kDepthFragmentShader);
    GraphicsPipelineDesc pipelineDesc{};
    pipelineDesc.vertexShader = vertexShader;
    pipelineDesc.fragmentShader = fragmentShader;
    pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
    pipelineDesc.depthStencil.depthTestEnable = false;
    pipelineDesc.depthStencil.depthWriteEnable = false;
    pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    pipelineDesc.colorFormatCount = 1U;
    pipelineDesc.bindGroupLayouts[0] = layoutResult.Value();
    pipelineDesc.bindGroupLayoutCount = 1U;
    auto pipelineResult = device.CreateGraphicsPipeline(pipelineDesc);
    REQUIRE(pipelineResult.HasValue());

    auto commandResult = CommandList::Create();
    REQUIRE(commandResult.HasValue());
    CommandList commands = static_cast<CommandList&&>(commandResult.Value());
    const std::uint32_t dynamicOffset = alignment;
    REQUIRE(commands.Begin().HasValue());
    RenderPassBeginDesc pass{};
    pass.colorAttachments[0].texture = colorResult.Value();
    pass.colorAttachments[0].clearValue = ClearColor{0.0F, 0.0F, 0.0F, 1.0F};
    pass.colorAttachmentCount = 1U;
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(pipelineResult.Value());
    commands.SetBindGroup(0U, bindResult.Value(), std::span<const std::uint32_t>(&dynamicOffset, 1U));
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();
    std::uint8_t dynamicPixels[8U * 8U * 4U] = {};
    REQUIRE(
        device
            .ReadbackTexture(colorResult.Value(), 0U, 0U,
                             std::span<std::byte>(reinterpret_cast<std::byte*>(dynamicPixels), sizeof(dynamicPixels)))
            .HasValue());
    RequirePixelNear(dynamicPixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U, 0U, 255U, 0U);

    TextureDesc srgbDesc = colorDesc;
    srgbDesc.format = Format::RGBA8Srgb;
    auto srgbTexture = device.CreateTexture(srgbDesc);
    REQUIRE(srgbTexture.HasValue());
    const ShaderHandle grayFS = CreateShaderOrFail(device, ShaderStage::Fragment, kGrayFragmentShader);
    GraphicsPipelineDesc srgbPipelineDesc = pipelineDesc;
    srgbPipelineDesc.fragmentShader = grayFS;
    srgbPipelineDesc.bindGroupLayoutCount = 0U;
    srgbPipelineDesc.colorFormats[0] = Format::RGBA8Srgb;
    auto srgbPipeline = device.CreateGraphicsPipeline(srgbPipelineDesc);
    REQUIRE(srgbPipeline.HasValue());

    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    pass.colorAttachments[0].texture = srgbTexture.Value();
    commands.BeginRenderPass(pass);
    commands.SetGraphicsPipeline(srgbPipeline.Value());
    commands.Draw(3U);
    commands.EndRenderPass();
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();
    std::uint8_t srgbPixels[8U * 8U * 4U] = {};
    REQUIRE(device
                .ReadbackTexture(srgbTexture.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(srgbPixels), sizeof(srgbPixels)))
                .HasValue());
    const std::uint8_t* srgbCenter = srgbPixels + (static_cast<std::size_t>(4U) * 8U + 4U) * 4U;
    REQUIRE(srgbCenter[0] > 160U);
    REQUIRE(srgbCenter[1] > 160U);
    REQUIRE(srgbCenter[2] > 160U);

    device.DestroyGraphicsPipeline(srgbPipeline.Value());
    device.DestroyShader(grayFS);
    device.DestroyTexture(srgbTexture.Value());
    device.DestroyGraphicsPipeline(pipelineResult.Value());
    device.DestroyShader(fragmentShader);
    device.DestroyShader(vertexShader);
    device.DestroyTexture(colorResult.Value());
    device.DestroyBindGroup(bindResult.Value());
    device.DestroyBindGroupLayout(layoutResult.Value());
    device.DestroyBuffer(uniformBuffer.Value());
    device.DestroyTexture(mipTexture.Value());
}

TEST_CASE("RHI.OpenGL.ResourceBarrierValidPaths", "[RHI][GPU]")
{
    using namespace MJQ::RHI;
    using MJQ::Core::operator|;

    static constexpr char kSampleColorFragmentShader[] = "#version 430 core\n"
                                                         "layout(binding = 0) uniform sampler2D uTex;\n"
                                                         "layout(location = 0) out vec4 oColor;\n"
                                                         "void main() { oColor = texture(uTex, vec2(0.5, 0.5)); }\n";

    const auto version = GENERATE(OpenGLVersion::GL43, OpenGLVersion::GL45);
    INFO("OpenGL version=" << static_cast<int>(version));

    CountingLogSink sink{};
    MJQ::Core::Logger logger{};
    REQUIRE(logger.AddSink(&sink));
    logger.SetLevel(MJQ::Core::LogLevel::Trace);
    Device device = CreateDeviceOrSkip(version, &logger);

    auto cmdResult = CommandList::Create();
    REQUIRE(cmdResult.HasValue());
    CommandList& commands = cmdResult.Value();

    // Offscreen color texture (render + sampled).
    TextureDesc colorDesc{};
    colorDesc.width = 4U;
    colorDesc.height = 4U;
    colorDesc.mipLevels = 2U;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.usage = TextureUsage::RenderAttachment | TextureUsage::Sampled;
    auto colorTex = device.CreateTexture(colorDesc);
    REQUIRE(colorTex.HasValue());

    TextureDesc targetDesc = colorDesc;
    targetDesc.mipLevels = 1U;
    auto targetTex = device.CreateTexture(targetDesc);
    REQUIRE(targetTex.HasValue());

    TextureDesc depthDesc{};
    depthDesc.width = 4U;
    depthDesc.height = 4U;
    depthDesc.format = Format::Depth24PlusStencil8;
    depthDesc.usage = TextureUsage::RenderAttachment | TextureUsage::Sampled;
    auto depthTex = device.CreateTexture(depthDesc);
    REQUIRE(depthTex.HasValue());

    TextureDesc cubeDesc{};
    cubeDesc.width = 4U;
    cubeDesc.height = 4U;
    cubeDesc.mipLevels = 2U;
    cubeDesc.dimension = TextureDimension::TexCube;
    cubeDesc.format = Format::RGBA8Unorm;
    cubeDesc.usage = TextureUsage::Sampled | TextureUsage::CopySrc | TextureUsage::CopyDst;
    auto cubeTex = device.CreateTexture(cubeDesc);
    REQUIRE(cubeTex.HasValue());

    BufferDesc bufferDesc{};
    bufferDesc.sizeBytes = 256U;
    bufferDesc.usage =
        BufferUsage::Vertex | BufferUsage::Index | BufferUsage::Uniform | BufferUsage::CopySrc | BufferUsage::CopyDst;
    auto buffer = device.CreateBuffer(bufferDesc);
    REQUIRE(buffer.HasValue());

    SamplerDesc samplerDesc{};
    samplerDesc.minFilter = FilterMode::Nearest;
    samplerDesc.magFilter = FilterMode::Nearest;
    samplerDesc.mipFilter = FilterMode::Nearest;
    auto sampler = device.CreateSampler(samplerDesc);
    REQUIRE(sampler.HasValue());

    const ShaderHandle vs = CreateShaderOrFail(device, ShaderStage::Vertex, kFullscreenVertexShader);
    const ShaderHandle fs = CreateShaderOrFail(device, ShaderStage::Fragment, kSampleColorFragmentShader);

    BindGroupLayoutDesc layoutDesc{};
    layoutDesc.entryCount = 1U;
    layoutDesc.entries[0].binding = 0U;
    layoutDesc.entries[0].type = BindingType::TextureSampler;
    layoutDesc.entries[0].visibility = ShaderStage::Fragment;
    auto layout = device.CreateBindGroupLayout(layoutDesc);
    REQUIRE(layout.HasValue());

    BindGroupDesc bindDesc{};
    bindDesc.layout = layout.Value();
    bindDesc.entryCount = 1U;
    bindDesc.entries[0].binding = 0U;
    bindDesc.entries[0].texture = colorTex.Value();
    bindDesc.entries[0].sampler = sampler.Value();
    auto bindGroup = device.CreateBindGroup(bindDesc);
    REQUIRE(bindGroup.HasValue());

    GraphicsPipelineDesc pipelineDesc{};
    pipelineDesc.vertexShader = vs;
    pipelineDesc.fragmentShader = fs;
    pipelineDesc.bindGroupLayoutCount = 1U;
    pipelineDesc.bindGroupLayouts[0] = layout.Value();
    pipelineDesc.colorFormatCount = 1U;
    pipelineDesc.colorFormats[0] = Format::RGBA8Unorm;
    pipelineDesc.rasterizer.cullMode = CullMode::Disabled;
    pipelineDesc.depthStencil.depthTestEnable = false;
    pipelineDesc.depthStencil.depthWriteEnable = false;
    pipelineDesc.clipDepthMode = device.GetCapabilities().supportsZeroToOneClipDepth
                                     ? MJQ::Core::Math::ClipDepthMode::ZeroToOne
                                     : MJQ::Core::Math::ClipDepthMode::MinusOneToOne;
    auto pipeline = device.CreateGraphicsPipeline(pipelineDesc);
    REQUIRE(pipeline.HasValue());

    // Pass 1 clears colorTex to green and depthTex to default depth; barrier transitions before
    // Pass 2 samples colorTex into targetTex.
    // Note: OpenGL implicitly synchronizes FBO writes followed by sampling; this test verifies
    // the end-to-end API contract, sampling output, validation, and zero GL error state across GL 4.3 / 4.5+.
    REQUIRE(commands.Begin().HasValue());
    const TextureBarrier initBarriers[2] = {
        {.texture = colorTex.Value(),
         .beforeState = ResourceState::Undefined,
         .afterState = ResourceState::ColorAttachment},
        {.texture = depthTex.Value(),
         .beforeState = ResourceState::Undefined,
         .afterState = ResourceState::DepthStencilWrite},
    };
    commands.ResourceBarrier(initBarriers);

    RenderPassBeginDesc pass1{};
    pass1.colorAttachmentCount = 1U;
    pass1.colorAttachments[0].texture = colorTex.Value();
    pass1.colorAttachments[0].loadOp = LoadOp::Clear;
    pass1.colorAttachments[0].storeOp = StoreOp::Store;
    pass1.colorAttachments[0].clearValue = ClearColor{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    pass1.hasDepthStencil = true;
    pass1.depthStencilAttachment.texture = depthTex.Value();
    pass1.depthStencilAttachment.depthLoadOp = LoadOp::Clear;
    commands.BeginRenderPass(pass1);
    commands.EndRenderPass();

    const TextureBarrier postPassTex[4] = {
        {.texture = colorTex.Value(),
         .beforeState = ResourceState::ColorAttachment,
         .afterState = ResourceState::ShaderRead},
        {.texture = depthTex.Value(),
         .beforeState = ResourceState::DepthStencilWrite,
         .afterState = ResourceState::DepthStencilRead},
        {.texture = cubeTex.Value(),
         .beforeState = ResourceState::CopyDst,
         .afterState = ResourceState::ShaderRead,
         .subresourceRange =
             TextureSubresourceRange{
                 .baseMipLevel = 1U, .mipLevelCount = 1U, .baseArrayLayer = 2U, .arrayLayerCount = 3U}},
        // Same-state no-op transition.
        {.texture = colorTex.Value(),
         .beforeState = ResourceState::ColorAttachment,
         .afterState = ResourceState::ColorAttachment},
    };
    const BufferBarrier postPassBuf[3] = {
        {.buffer = buffer.Value(),
         .beforeState = ResourceState::CopyDst,
         .afterState = ResourceState::VertexBuffer,
         .offset = 0U,
         .sizeBytes = kWholeBufferSize},
        {.buffer = buffer.Value(),
         .beforeState = ResourceState::CopyDst,
         .afterState = ResourceState::UniformBuffer,
         .offset = 64U,
         .sizeBytes = 64U},
        {.buffer = buffer.Value(),
         .beforeState = ResourceState::CopySrc,
         .afterState = ResourceState::IndexBuffer,
         .offset = 128U,
         .sizeBytes = 32U},
    };
    commands.ResourceBarrier(postPassTex, postPassBuf);

    RenderPassBeginDesc pass2{};
    pass2.colorAttachmentCount = 1U;
    pass2.colorAttachments[0].texture = targetTex.Value();
    pass2.colorAttachments[0].loadOp = LoadOp::Clear;
    pass2.colorAttachments[0].storeOp = StoreOp::Store;
    pass2.colorAttachments[0].clearValue = ClearColor{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 1.0F};
    commands.BeginRenderPass(pass2);
    commands.SetViewport(Viewport{.width = 4.0F, .height = 4.0F});
    commands.SetScissor(ScissorRect{.width = 4U, .height = 4U});
    commands.SetGraphicsPipeline(pipeline.Value());
    commands.SetBindGroup(0U, bindGroup.Value());
    commands.Draw(3U);
    commands.EndRenderPass();

    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();

    std::uint8_t pixels[4U * 4U * 4U] = {};
    REQUIRE(device
                .ReadbackTexture(targetTex.Value(), 0U, 0U,
                                 std::span<std::byte>(reinterpret_cast<std::byte*>(pixels), sizeof(pixels)))
                .HasValue());
    const std::uint8_t* center = pixels + (static_cast<std::size_t>(2U) * 4U + 2U) * 4U;
    RequirePixelNear(center, 0U, 255U, 0U);

    // Large batch (> 64 KiB payload) also validates and submits cleanly.
    const std::vector<TextureBarrier> largeBatch(2048U, TextureBarrier{.texture = colorTex.Value(),
                                                                       .beforeState = ResourceState::ShaderRead,
                                                                       .afterState = ResourceState::ColorAttachment});
    commands.Reset();
    REQUIRE(commands.Begin().HasValue());
    commands.ResourceBarrier(largeBatch);
    REQUIRE(commands.End().HasValue());
    REQUIRE(device.Submit(commands).HasValue());
    device.WaitIdle();

    REQUIRE(sink.GetErrorCount() == 0U);

    device.DestroyGraphicsPipeline(pipeline.Value());
    device.DestroyBindGroup(bindGroup.Value());
    device.DestroyBindGroupLayout(layout.Value());
    device.DestroyShader(fs);
    device.DestroyShader(vs);
    device.DestroySampler(sampler.Value());
    device.DestroyBuffer(buffer.Value());
    device.DestroyTexture(cubeTex.Value());
    device.DestroyTexture(depthTex.Value());
    device.DestroyTexture(targetTex.Value());
    device.DestroyTexture(colorTex.Value());
}

TEST_CASE("RHI.OpenGL.ResourceBarrierValidation", "[RHI][GPU]")
{
    using namespace MJQ::RHI;

    Device device = CreateDeviceOrSkip(OpenGLVersion::GL43);
    Device otherDevice = CreateDeviceOrSkip(OpenGLVersion::GL43);

    auto cmdResult = CommandList::Create();
    REQUIRE(cmdResult.HasValue());
    CommandList& commands = cmdResult.Value();

    TextureDesc colorDesc{};
    colorDesc.width = 4U;
    colorDesc.height = 4U;
    colorDesc.mipLevels = 2U;
    colorDesc.format = Format::RGBA8Unorm;
    colorDesc.usage = TextureUsage::RenderAttachment;
    auto colorTex = device.CreateTexture(colorDesc);
    REQUIRE(colorTex.HasValue());

    auto otherTex = otherDevice.CreateTexture(colorDesc);
    REQUIRE(otherTex.HasValue());

    TextureDesc cubeDesc = colorDesc;
    cubeDesc.dimension = TextureDimension::TexCube;
    auto cubeTex = device.CreateTexture(cubeDesc);
    REQUIRE(cubeTex.HasValue());

    TextureDesc depthDesc{};
    depthDesc.width = 4U;
    depthDesc.height = 4U;
    depthDesc.format = Format::Depth24PlusStencil8;
    depthDesc.usage = TextureUsage::RenderAttachment;
    auto depthTex = device.CreateTexture(depthDesc);
    REQUIRE(depthTex.HasValue());

    BufferDesc bufferDesc{};
    bufferDesc.sizeBytes = 64U;
    bufferDesc.usage = BufferUsage::Vertex;
    auto buffer = device.CreateBuffer(bufferDesc);
    REQUIRE(buffer.HasValue());

    auto otherBuffer = otherDevice.CreateBuffer(bufferDesc);
    REQUIRE(otherBuffer.HasValue());

    auto submitExpectError = [&](std::span<const TextureBarrier> texBarriers,
                                 std::span<const BufferBarrier> bufBarriers, RhiError expectedError)
    {
        commands.Reset();
        REQUIRE(commands.Begin().HasValue());
        commands.ResourceBarrier(texBarriers, bufBarriers);
        REQUIRE(commands.End().HasValue());
        const auto res = device.Submit(commands);
        REQUIRE(res.HasError());
        REQUIRE(res.GetError().code == ToErrorCode(expectedError));
    };

    // Invalid / cross-device / destroyed texture handle.
    const TextureBarrier invalidTex{.texture = TextureHandle::Invalid(),
                                    .beforeState = ResourceState::Undefined,
                                    .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&invalidTex, 1U), {}, RhiError::InvalidHandle);

    const TextureBarrier crossDeviceTex{.texture = otherTex.Value(),
                                        .beforeState = ResourceState::Undefined,
                                        .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&crossDeviceTex, 1U), {}, RhiError::InvalidHandle);

    // Invalid / cross-device / destroyed buffer handle.
    const BufferBarrier invalidBuf{.buffer = BufferHandle::Invalid(),
                                   .beforeState = ResourceState::Undefined,
                                   .afterState = ResourceState::VertexBuffer};
    submitExpectError({}, std::span<const BufferBarrier>(&invalidBuf, 1U), RhiError::InvalidHandle);

    const BufferBarrier crossDeviceBuf{.buffer = otherBuffer.Value(),
                                       .beforeState = ResourceState::Undefined,
                                       .afterState = ResourceState::VertexBuffer};
    submitExpectError({}, std::span<const BufferBarrier>(&crossDeviceBuf, 1U), RhiError::InvalidHandle);

    auto tempBuf = device.CreateBuffer(bufferDesc);
    REQUIRE(tempBuf.HasValue());
    const BufferBarrier destroyedBuf{
        .buffer = tempBuf.Value(), .beforeState = ResourceState::Undefined, .afterState = ResourceState::VertexBuffer};
    device.DestroyBuffer(tempBuf.Value());
    submitExpectError({}, std::span<const BufferBarrier>(&destroyedBuf, 1U), RhiError::InvalidHandle);

    // Invalid texture states (afterState): afterState == Undefined, Present, out-of-range enum, format/usage mismatches.
    const TextureBarrier afterUndef{
        .texture = colorTex.Value(), .beforeState = ResourceState::Undefined, .afterState = ResourceState::Undefined};
    submitExpectError(std::span<const TextureBarrier>(&afterUndef, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier presentTex{.texture = colorTex.Value(),
                                    .beforeState = ResourceState::ColorAttachment,
                                    .afterState = ResourceState::Present};
    submitExpectError(std::span<const TextureBarrier>(&presentTex, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier bogusEnumTex{
        .texture = colorTex.Value(),
        .beforeState = ResourceState::Undefined,
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Intentionally testing out-of-range enum value.
        .afterState = static_cast<ResourceState>(0xFFFFU)};
    submitExpectError(std::span<const TextureBarrier>(&bogusEnumTex, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier depthAsColor{.texture = depthTex.Value(),
                                      .beforeState = ResourceState::Undefined,
                                      .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&depthAsColor, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier colorAsDepth{.texture = colorTex.Value(),
                                      .beforeState = ResourceState::Undefined,
                                      .afterState = ResourceState::DepthStencilWrite};
    submitExpectError(std::span<const TextureBarrier>(&colorAsDepth, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier missingSampledUsage{.texture = colorTex.Value(),
                                             .beforeState = ResourceState::ColorAttachment,
                                             .afterState = ResourceState::ShaderRead};
    submitExpectError(std::span<const TextureBarrier>(&missingSampledUsage, 1U), {}, RhiError::InvalidBarrier);

    // Invalid texture states (beforeState).
    const TextureBarrier beforePresentTex{.texture = colorTex.Value(),
                                          .beforeState = ResourceState::Present,
                                          .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&beforePresentTex, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier beforeBogusEnumTex{
        .texture = colorTex.Value(),
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange) -- Intentionally testing out-of-range enum value.
        .beforeState = static_cast<ResourceState>(0xFFFFU),
        .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&beforeBogusEnumTex, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier beforeDepthAsColor{.texture = depthTex.Value(),
                                            .beforeState = ResourceState::ColorAttachment,
                                            .afterState = ResourceState::DepthStencilWrite};
    submitExpectError(std::span<const TextureBarrier>(&beforeDepthAsColor, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier beforeMissingSampled{.texture = colorTex.Value(),
                                              .beforeState = ResourceState::ShaderRead,
                                              .afterState = ResourceState::ColorAttachment};
    submitExpectError(std::span<const TextureBarrier>(&beforeMissingSampled, 1U), {}, RhiError::InvalidBarrier);

    // Subresource bounds: baseMipLevel, mipLevelCount==0, UINT32_MAX-1 overflow sentinel, arrayLayer/arrayLayerCount.
    const TextureBarrier badBaseMip{.texture = colorTex.Value(),
                                    .beforeState = ResourceState::Undefined,
                                    .afterState = ResourceState::ColorAttachment,
                                    .subresourceRange = TextureSubresourceRange{.baseMipLevel = 2U}};
    submitExpectError(std::span<const TextureBarrier>(&badBaseMip, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier zeroMipCount{.texture = colorTex.Value(),
                                      .beforeState = ResourceState::Undefined,
                                      .afterState = ResourceState::ColorAttachment,
                                      .subresourceRange = TextureSubresourceRange{.mipLevelCount = 0U}};
    submitExpectError(std::span<const TextureBarrier>(&zeroMipCount, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier nearMaxMipCount{.texture = colorTex.Value(),
                                         .beforeState = ResourceState::Undefined,
                                         .afterState = ResourceState::ColorAttachment,
                                         .subresourceRange = TextureSubresourceRange{.mipLevelCount = 0xFFFFFFFEU}};
    submitExpectError(std::span<const TextureBarrier>(&nearMaxMipCount, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier badLayer{.texture = colorTex.Value(),
                                  .beforeState = ResourceState::Undefined,
                                  .afterState = ResourceState::ColorAttachment,
                                  .subresourceRange = TextureSubresourceRange{.baseArrayLayer = 1U}};
    submitExpectError(std::span<const TextureBarrier>(&badLayer, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier zeroLayerCount{.texture = cubeTex.Value(),
                                        .beforeState = ResourceState::Undefined,
                                        .afterState = ResourceState::ColorAttachment,
                                        .subresourceRange = TextureSubresourceRange{.arrayLayerCount = 0U}};
    submitExpectError(std::span<const TextureBarrier>(&zeroLayerCount, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier nearMaxLayerCount{.texture = cubeTex.Value(),
                                           .beforeState = ResourceState::Undefined,
                                           .afterState = ResourceState::ColorAttachment,
                                           .subresourceRange = TextureSubresourceRange{.arrayLayerCount = 0xFFFFFFFEU}};
    submitExpectError(std::span<const TextureBarrier>(&nearMaxLayerCount, 1U), {}, RhiError::InvalidBarrier);

    const TextureBarrier cubeLayerOverflow{.texture = cubeTex.Value(),
                                           .beforeState = ResourceState::Undefined,
                                           .afterState = ResourceState::ColorAttachment,
                                           .subresourceRange =
                                               TextureSubresourceRange{.baseArrayLayer = 4U, .arrayLayerCount = 3U}};
    submitExpectError(std::span<const TextureBarrier>(&cubeLayerOverflow, 1U), {}, RhiError::InvalidBarrier);

    // Buffer barrier validation: invalid afterState/beforeState, usage mismatch, offset/size bounds.
    const BufferBarrier bufShaderRead{
        .buffer = buffer.Value(), .beforeState = ResourceState::Undefined, .afterState = ResourceState::ShaderRead};
    submitExpectError({}, std::span<const BufferBarrier>(&bufShaderRead, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufWrongUsage{
        .buffer = buffer.Value(), .beforeState = ResourceState::Undefined, .afterState = ResourceState::UniformBuffer};
    submitExpectError({}, std::span<const BufferBarrier>(&bufWrongUsage, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufBeforeShaderRead{
        .buffer = buffer.Value(), .beforeState = ResourceState::ShaderRead, .afterState = ResourceState::VertexBuffer};
    submitExpectError({}, std::span<const BufferBarrier>(&bufBeforeShaderRead, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufBeforeWrongUsage{.buffer = buffer.Value(),
                                            .beforeState = ResourceState::UniformBuffer,
                                            .afterState = ResourceState::VertexBuffer};
    submitExpectError({}, std::span<const BufferBarrier>(&bufBeforeWrongUsage, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufBadOffset{.buffer = buffer.Value(),
                                     .beforeState = ResourceState::Undefined,
                                     .afterState = ResourceState::VertexBuffer,
                                     .offset = 64U};
    submitExpectError({}, std::span<const BufferBarrier>(&bufBadOffset, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufZeroSize{.buffer = buffer.Value(),
                                    .beforeState = ResourceState::Undefined,
                                    .afterState = ResourceState::VertexBuffer,
                                    .offset = 0U,
                                    .sizeBytes = 0U};
    submitExpectError({}, std::span<const BufferBarrier>(&bufZeroSize, 1U), RhiError::InvalidBarrier);

    const BufferBarrier bufOverflowSize{.buffer = buffer.Value(),
                                        .beforeState = ResourceState::Undefined,
                                        .afterState = ResourceState::VertexBuffer,
                                        .offset = 32U,
                                        .sizeBytes = 0xFFFFFFFFFFFFFFF0ULL};
    submitExpectError({}, std::span<const BufferBarrier>(&bufOverflowSize, 1U), RhiError::InvalidBarrier);

    // Destroyed texture handle rejected at Submit.
    auto tempTex = device.CreateTexture(colorDesc);
    REQUIRE(tempTex.HasValue());
    const TextureBarrier destroyedTex{.texture = tempTex.Value(),
                                      .beforeState = ResourceState::Undefined,
                                      .afterState = ResourceState::ColorAttachment};
    device.DestroyTexture(tempTex.Value());
    submitExpectError(std::span<const TextureBarrier>(&destroyedTex, 1U), {}, RhiError::InvalidHandle);

    otherDevice.DestroyBuffer(otherBuffer.Value());
    device.DestroyBuffer(buffer.Value());
    device.DestroyTexture(depthTex.Value());
    device.DestroyTexture(cubeTex.Value());
    otherDevice.DestroyTexture(otherTex.Value());
    device.DestroyTexture(colorTex.Value());
}
