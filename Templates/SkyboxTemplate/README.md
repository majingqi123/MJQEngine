# SkyboxTemplate

独立于 MJQEngine 源码树的天空盒项目模板，仅通过 `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`。运行后显示纯色蓝天天空盒、地面调试网格与世界坐标轴，按 `ESC` 退出。

## 文件结构

- `Main.cpp`：**固定引导入口**（任何项目通常无需修改）：负责解析可执行文件旁的 `Shaders/`、填充默认 `EngineConfig`（`1280×720`、默认标题等），调用 `app.Configure(config)` 后启动 `MJQ::Runtime::Run(config, app)`。
- `UserApp.h` / `UserApp.cpp`：**用户代码入口**：在 `Configure(config)` 中按需覆盖窗口标题、尺寸、`config.submitSceneDebugDraw` 等任意 `EngineConfig` 默认设置；在 `OnInitialize` / `OnUpdate` / `OnShutdown` 中实现自己的场景、模型加载、输入与动画逻辑。
- `CMakeLists.txt`：新增 `.cpp` 源文件时加入 `add_executable(SkyboxTemplate ...)` 即可。

## 环境要求

- Windows x64（OpenGL 4.3+ 驱动）
- Visual Studio 2022 17.14（MSVC `14.44`）或兼容工具链
- CMake ≥ 3.27 与 Ninja
- MSVC 运行库：`MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`（`/MDd` Debug、`/MD` Release）
- **不可混用**：静态 SDK 与共享（DLL）SDK 须分开解压至独立目录，不要覆盖在同一前缀下

## 配置、编译与运行

> **开箱即用**：若解压 SDK 后直接用 Visual Studio 打开 `<SDK>/templates/SkyboxTemplate/`，无需手动设置 `CMAKE_PREFIX_PATH`，CMake 会自动回退到上两级的 SDK 根目录，打开后直接按 **F5** 即可编译运行。若将模板目录拷贝到 SDK 外部，则需手动传入 `CMAKE_PREFIX_PATH`（或在 VS 的 `CMakeSettings.json` 中设置）。

请在 **Developer PowerShell for VS 2022**（或已执行 `vcvars64.bat` 的终端）中执行：

```powershell
# 假设已将 MJQEngine SDK 解压到 C:\SDK\MJQEngine-SDK-1.0.0-windows-x64-static
cmake -S . -B build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/SDK/MJQEngine-SDK-1.0.0-windows-x64-static"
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
