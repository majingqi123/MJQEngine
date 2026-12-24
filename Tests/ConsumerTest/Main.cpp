#include <MJQ/Core/BuildInfo.h>
#include <MJQ/Debug/Debug.h>
#include <MJQ/Platform/Platform.h>
#include <MJQ/RHI/RHI.h>
#include <MJQ/Resource/Resource.h>

#include <cstring>
#include <iostream>
#include <string_view>

int main()
{
    const auto info = MJQ::Core::GetBuildInfo();
    if (std::strcmp(MJQ::Core::GetEngineName(), "MJQEngine") != 0)
    {
        return 1;
    }
    if (info.cppStandard < 202002L)
    {
        return 2;
    }

    const std::uint64_t ts = MJQ::Platform::Clock::GetMonotonicNanoseconds();
    if (ts == 0U)
    {
        return 3;
    }

    auto normResult = MJQ::Platform::FileSystem::NormalizePath("A/B/../C/Shader.glsl");
    if (normResult.HasError() || std::string_view{normResult.Value().CStr()} != "A/C/Shader.glsl")
    {
        return 4;
    }

    auto sysResult = MJQ::Platform::PlatformSystem::Create({.backend = MJQ::Platform::PlatformBackend::Null});
    if (sysResult.HasError())
    {
        return 5;
    }
    MJQ::Platform::PlatformSystem system = std::move(sysResult.Value());

    auto winResult =
        MJQ::Platform::Window::Create(system, {.title = "Consumer", .width = 160U, .height = 120U, .visible = false});
    if (winResult.HasError())
    {
        return 6;
    }
    system.PollEvents();

    if (!MJQ::RHI::Device::IsBackendSupported(MJQ::RHI::BackendType::OpenGL))
    {
        return 7;
    }
    auto commandResult = MJQ::RHI::CommandList::Create();
    if (commandResult.HasError())
    {
        return 8;
    }
    MJQ::RHI::CommandList commands = std::move(commandResult.Value());
    if (commands.Begin().HasError() || commands.End().HasError())
    {
        return 9;
    }

    auto debugResult = MJQ::Debug::DebugContext::Create();
    if (debugResult.HasError())
    {
        return 10;
    }
    MJQ::Debug::DebugContext debugContext = std::move(debugResult.Value());
    debugContext.BeginFrame(0.016);
    debugContext.DrawLine(MJQ::Core::Math::Vec3::Zero(), MJQ::Core::Math::Vec3::UnitX());
    const auto debugSnapshot = debugContext.ExtractDrawSnapshot();
    if (debugSnapshot.depthTestedVertexCount != 2U)
    {
        return 11;
    }
    debugContext.EndFrame();

    auto resourceResult = MJQ::Resource::ResourceManager::Create({.assetRoot = "."});
    if (resourceResult.HasError())
    {
        return 12;
    }
    MJQ::Resource::ResourceManager resources = std::move(resourceResult.Value());
    if (!resources.IsInitialized())
    {
        return 13;
    }
    resources.Shutdown();

    std::cout << "ConsumerTest OK | Shared=" << (info.isSharedBuild ? "ON" : "OFF") << '\n';
    return 0;
}
