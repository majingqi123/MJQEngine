#include <MJQ/Core/EngineInfo.h>

#include <cstring>
#include <iostream>

int main()
{
    const auto info = MJQ::Core::GetEngineBuildInfo();
    if (std::strcmp(MJQ::Core::GetEngineName(), "MJQEngine") != 0)
    {
        return 1;
    }
    if (info.cppStandard < 202002L)
    {
        return 2;
    }
    std::cout << "ConsumerTest OK | Shared=" << (info.isSharedBuild ? "ON" : "OFF") << '\n';
    return 0;
}
