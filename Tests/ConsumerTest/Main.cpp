#include <MJQ/Core/EngineInfo.hpp>

#include <cstring>
#include <iostream>

int main()
{
    const auto info = mjq::core::GetEngineBuildInfo();
    if (std::strcmp(mjq::core::GetEngineName(), "MJQEngine") != 0)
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
