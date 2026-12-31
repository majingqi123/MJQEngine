---
Title: MJQEngine SDK 快速入门
Summary: 指导从解压 MJQEngine 1.0.0 SDK 到配置、编译并运行 SkyboxTemplate 的完整步骤
ReadWhen: 首次使用 MJQEngine SDK 创建或构建应用程序时
Status: Approved
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-31
Related: ApiOverview.md, KnownLimitations.md, ../Project/FeatureCapabilities.md, ../Decisions/ADR-0013-SdkPackagingAndTemplate.md
---

# MJQEngine SDK 快速入门（v1.0.0）

> 本文档面向使用 MJQEngine 二进制 SDK 的应用开发者与 AI 代理。当前 SDK 版本为 `1.0.0`（对应仓库 `CMakeLists.txt` 的 `PROJECT_VERSION`）。

## 1. 环境要求

| 项目 | 要求 |
|---|---|
| 操作系统 | Windows x64 |
| 编译器 | Visual Studio 2022 17.14（MSVC `14.44`）或兼容 MSVC 工具链 |
| 构建工具 | CMake ≥ 3.27、Ninja |
| 图形驱动 | 支持 OpenGL 4.3+ Core Profile 的显卡与驱动 |
| MSVC 运行库 | `MultiThreaded$<$<CONFIG:Debug>:Debug>DLL`（Debug 为 `/MDd`，Release 为 `/MD`） |

**注意**：静态 SDK（`MJQEngine-SDK-1.0.0-windows-x64-static.zip`）与共享 DLL SDK（`MJQEngine-SDK-1.0.0-windows-x64-shared.zip`）**不可混用**，请分别解压到独立目录。

## 2. 从模板创建新项目

1. 将下载或打包生成的 `.zip` 解压到不含冲突的独立目录，例如 `C:\SDK\MJQEngine-SDK-1.0.0-windows-x64-static`。
   - **快捷体验**：直接用 Visual Studio 打开解压目录内的 `templates/SkyboxTemplate/` 时，模板会自动定位上两级的 SDK 根目录，**无需手动设置 `CMAKE_PREFIX_PATH`** 即可按 **F5** 运行。
2. 若要创建自己的独立工程，复制 SDK 内的模板目录 `templates/SkyboxTemplate/`（仓库内对应路径为 `Templates/SkyboxTemplate/`）到你的工作目录，例如 `C:\Projects\MySkyboxApp`。拷贝到 SDK 外部后需手动指定 `CMAKE_PREFIX_PATH`（命令行或 VS `CMakeSettings.json`）。
3. 模板目录包含：
   - `CMakeLists.txt`：仅通过 `find_package(MJQEngine REQUIRED)` 链接 `MJQ::Engine`；
   - `Main.cpp`：固定引导入口（解析默认 `Shaders/`、设置默认窗口配置、调用 `app.Configure(config)` 并启动引擎），开发时通常无需修改；
   - `UserApp.h` / `UserApp.cpp`：用户应用代码（自定义窗口配置与纯色天空盒、地面网格、世界坐标轴、`ESC` 退出逻辑）；
   - `README.md`：模板使用与资源根目录解析说明。

## 3. 配置、编译与运行

请在 **Developer PowerShell for VS 2022**（或已执行 `vcvars64.bat` 的终端）中执行：

```powershell
# 配置 Release（如需 Debug 请将 Release 改为 Debug）
cmake -S C:\Projects\MySkyboxApp -B C:\Projects\MySkyboxApp\build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/SDK/MJQEngine-SDK-1.0.0-windows-x64-static"

# 编译
cmake --build C:\Projects\MySkyboxApp\build

# 运行（按 ESC 退出）
C:\Projects\MySkyboxApp\build\SkyboxTemplate.exe
```

## 4. 自动部署说明

- `MJQEngineConfig.cmake`（位于 `lib/cmake/MJQEngine/`）导出了可重定位变量 `MJQEngine_DATA_DIR`、`MJQEngine_SHADERS_DIR` 与 `MJQEngine_IS_SHARED`。
- 模板 `CMakeLists.txt` 通过 `POST_BUILD` 自动将 `Shaders/` 拷贝至可执行文件同目录。
- 使用共享 DLL SDK 时，模板还会自动拷贝 `MJQEngine.dll`（或 `MJQEngined.dll`）至可执行文件同目录，**无需手动修改 `PATH`**。
- 模板 `Main.cpp` 优先读取可执行文件目录下的 `Shaders/`，因此无论双击 `.exe` 还是从 IDE 调试器启动均可正常加载内置着色器。

## 5. 在自己的 CMake 工程中集成

在 `CMakeLists.txt` 中只需链接唯一官方入口 `MJQ::Engine`：

```cmake
cmake_minimum_required(VERSION 3.27)
project(MyApp LANGUAGES CXX)

find_package(MJQEngine REQUIRED)

add_executable(MyApp Main.cpp)
set_target_properties(MyApp PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(MyApp PRIVATE MJQ::Engine)
```

> 不要直接链接静态 SDK 内部传递闭包目标（如 `MJQ::Core`、`MJQ::Platform` 等）。链接 `MJQ::Engine` 会自动向 MSVC 消费者传播 `/Zc:preprocessor`（以支撑公共日志宏 `MJQ_LOG_*` 中的 `__VA_OPT__`）。更多契约说明见 [ApiOverview.md](ApiOverview.md)。
