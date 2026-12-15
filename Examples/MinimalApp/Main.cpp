#include <MJQ/Core/EngineInfo.h>

#include <cstdio>

int main()
{
    const auto info = MJQ::Core::GetEngineBuildInfo();
    std::printf("%s v%u.%u.%u | C++=%ld | Shared=%s\n", MJQ::Core::GetEngineName(), info.majorVersion,
                info.minorVersion, info.patchVersion, info.cppStandard, info.isSharedBuild ? "ON" : "OFF");
    return 0;
}
