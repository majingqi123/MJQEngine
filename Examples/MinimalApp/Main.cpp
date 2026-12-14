#include <MJQ/Core/EngineInfo.hpp>

#include <iostream>

int main()
{
    const auto info = mjq::core::GetEngineBuildInfo();
    std::cout << mjq::core::GetEngineName() << " v"
              << info.majorVersion << '.' << info.minorVersion << '.' << info.patchVersion
              << " | C++=" << info.cppStandard
              << " | Shared=" << (info.isSharedBuild ? "ON" : "OFF") << '\n';
    return 0;
}

