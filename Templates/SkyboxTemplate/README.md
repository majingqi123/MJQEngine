# SkyboxTemplate

独立于 MJQEngine 源码树的天空盒项目模板，仅通过 `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`。运行后显示纯色蓝天天空盒、地面调试网格与世界坐标轴，按 `ESC` 退出。

## 环境要求

- Windows x64（OpenGL 4.3+ 驱动）
- Visual Studio 2022 17.14（MSVC `14.44`）或兼容工具链
- CMake ≥ 3.27 与 Ninja
- MSVC 运行库：`MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`（`/MDd` Debug、`/MD` Release）
- **不可混用**：静态 SDK 与共享（DLL）SDK 须分开解压至独立目录，不要覆盖在同一前缀下

## 配置、编译与运行

请在 **Developer PowerShell for VS 2022**（或已执行 `vcvars64.bat` 的终端）中执行：

```powershell
# 假设已将 MJQEngine SDK 解压到 C:\SDK\MJQEngine-SDK-0.1.0-windows-x64-static
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/SDK/MJQEngine-SDK-0.1.0-windows-x64-static"
cmake --build build
.\build\SkyboxTemplate.exe
```

- 构型为 `Debug` 时将 `-DCMAKE_BUILD_TYPE=Debug`。
- 构建完成后，`POST_BUILD` 会自动将 `Shaders/` 拷贝至 `SkyboxTemplate.exe` 同目录；若消费共享（DLL）SDK，还会自动拷贝 `MJQEngine.dll`（或 `MJQEngined.dll`）至可执行文件同目录，无需手动修改 `PATH`。

## 资源根目录解析约定

`Main.cpp` 在启动时按以下确定性顺序解析 `config.resource.assetRoot`：

1. 调用 `MJQ::Platform::FileSystem::GetExecutableDirectory()` 获取可执行文件目录；
2. 若其下存在 `Shaders/` 目录，则使用可执行文件目录作为 `assetRoot`（双击、VS 调试器或任意工作目录启动均可找到内置着色器）；
3. 若上述查询失败或 `Shaders/` 不存在，则回退为 `"."`（当前工作目录）。

> 保存可执行文件目录的 `MJQ::Platform::Utf8String` 在 `main()` 中驻留至 `MJQ::Runtime::Run()` 返回之后，避免 `assetRoot` 借用指针悬垂。
