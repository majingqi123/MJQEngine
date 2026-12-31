#include <cstdio>
#include <utility>

#include "UserApp.h"

int main()
{
    // Keep exeDir alive until MJQ::Runtime::Run returns so assetRoot never dangles.
    MJQ::Platform::Utf8String exeDir{};
    const char* assetRoot = ".";

    MJQ::Core::Result<MJQ::Platform::Utf8String> exeDirResult = MJQ::Platform::FileSystem::GetExecutableDirectory();
    if (!exeDirResult.HasError())
    {
        exeDir = std::move(exeDirResult.Value());
        const MJQ::Core::Result<MJQ::Platform::Utf8String> shadersPathResult =
            MJQ::Platform::FileSystem::JoinPath(exeDir.CStr(), "Shaders");
        if (!shadersPathResult.HasError() && MJQ::Platform::FileSystem::IsDirectory(shadersPathResult.Value().CStr()))
        {
            assetRoot = exeDir.CStr();
        }
    }

    MJQ::Runtime::EngineConfig config{};
    config.window.title = "MJQEngine Application";
    config.window.width = 1280U;
    config.window.height = 720U;
    config.resource.assetRoot = assetRoot;
    config.submitSceneDebugDraw = true;
    config.logDebugSummaryOnExit = true;

    UserApp app;
    app.Configure(config);

    const MJQ::Core::Result<int> result = MJQ::Runtime::Run(config, app);
    if (result.HasError())
    {
        std::fprintf(stderr, "Application failed: %s\n", result.GetError().GetMessage());
        return 1;
    }
    return result.Value();
}
