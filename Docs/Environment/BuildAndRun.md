---
Title: 构建与运行指南
Summary: 从零配置 MJQEngine 开发环境（VS 2022、Python .venv、IDE 格式化）、使用 CMakePresets 构建与测试、安装与 ConsumerTest 验证及外部调试入口挂载步骤
ReadWhen: 首次搭建开发环境、执行本地配置/编译/测试/安装、配置外部调试项目或排查常见构建问题时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-27
Related: EnvironmentRequirements.md, ADR-0001, ADR-0002, ADR-0003
---

# 构建与运行指南

> 本文档提供 MJQEngine 在全新 Windows x64 环境下的配置、编译、测试、安装与调试操作步骤。各工具的最低版本与选型依据以 [EnvironmentRequirements.md](EnvironmentRequirements.md) 与 `ADR-0001` / `ADR-0002` / `ADR-0003` 为唯一权威来源。

## 1. 前置工具安装与检查

1. **安装基础工具**：按 [EnvironmentRequirements.md](EnvironmentRequirements.md) 第 1 节安装 Visual Studio 2022 17.14（MSVC `14.44`、“使用 C++ 的桌面开发”及“适用于 Windows 的 C++ CMake 工具”）、CMake（≥ 3.27）、Git（≥ 2.40）、Python（≥ 3.11），以及可选的 GitHub CLI（`gh`）。
2. **Windows SDK 说明**：按 `ADR-0001` 第 5.2 节与 `REQ-0004` 确认，阶段 1 **暂不锁定具体 Windows SDK 版本**（待接入 DirectX 12 后端时再锁定）。日常初始化终端时无需传入 `<sdk_ver>`，CMake 变量 `MJQ_REQUIRED_WINDOWS_SDK` 保持默认空值。
3. **初始化 Python 虚拟环境与检查工具**：在仓库根目录执行以下命令安装锁定的 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`：

```powershell
python -m venv .venv
.venv\Scripts\python.exe -m pip install -r requirements.txt
```

4. **IDE 格式化器指向**：在 Visual Studio / VS Code 中将 `clang-format` 可执行文件路径指向仓库内的 `.venv\Scripts\clang-format.exe`，避免与 IDE 自带版本错位（`ADR-0002`）。
5. **运行环境预检**：在已初始化 MSVC 环境的终端中运行：

```powershell
.venv\Scripts\python.exe Scripts/CheckEnvironment.py
```

## 2. 初始化 MSVC 终端环境

所有命令行配置、编译、安装与 `clang-tidy` 检查，均须在 **Developer PowerShell for VS 2022**（或已执行 `vcvars64.bat` / `vcvarsall.bat x64 -vcvars_ver=14.44` 的终端）中执行：

```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
```

## 3. 配置、编译与单元测试（CMakePresets）

仓库采用 `Ninja Multi-Config` 生成器（`CMakePresets.json`），输出目录固定为 `out/b/<preset>`：

| 链接形态 | Configure 预设 | Build 预设 | Test 预设 |
|---|---|---|---|
| 静态库（默认） | `windows-msvc` | `windows-msvc-debug` / `windows-msvc-release` / `windows-msvc-relwithdebinfo` | `test-debug` / `test-release` / `test-relwithdebinfo` |
| 单聚合动态库（`MJQEngine.dll`） | `windows-msvc-shared` | `windows-msvc-shared-debug` / `windows-msvc-shared-release` / `windows-msvc-shared-relwithdebinfo` | `test-shared-debug` / `test-shared-release` / `test-shared-relwithdebinfo` |

常用执行示例（静态 Debug 与动态 Release）：

```powershell
# 1. 静态库模式（Debug）
cmake --preset windows-msvc
cmake --build --preset windows-msvc-debug
ctest --preset test-debug

# 2. 单聚合动态库模式（Release）
cmake --preset windows-msvc-shared
cmake --build --preset windows-msvc-shared-release
ctest --preset test-shared-release
```

## 4. 安装与 ConsumerTest 端到端验证

`Tests/ConsumerTest` 是独立的单配置 CMake 工程（`project(MJQConsumerTest)`），通过 `find_package(MJQEngine REQUIRED)` 消费已安装的 SDK，**不包含在顶层 `ctest` 预设中**。安装与消费验证命令如下（以 `<Preset>` 为 `windows-msvc` 或 `windows-msvc-shared`，`<Config>` 为 `Debug` / `Release` / `RelWithDebInfo`）：

```powershell
# 安装 SDK 到 out/i/<Preset>
cmake --install out/b/<Preset> --config <Config>

# 配置并编译独立的 ConsumerTest
cmake -S Tests/ConsumerTest -B out/consumer/<Preset>-<Config> -G Ninja `
  -DCMAKE_BUILD_TYPE=<Config> `
  -DCMAKE_PREFIX_PATH="$PWD/out/i/<Preset>"
cmake --build out/consumer/<Preset>-<Config>
```

运行 `MJQConsumerTest.exe`：
- **静态与动态模式均直接运行**：`Tests/ConsumerTest/CMakeLists.txt` 已通过 `MJQEngine_DATA_DIR` 获取资源根目录，并在共享模式下通过 `POST_BUILD` 自动将 `MJQEngine[d].dll` 拷贝至 `MJQConsumerTest.exe` 同目录，无需再手动前置 `PATH`。

```powershell
.\out\consumer\windows-msvc-shared-Release\MJQConsumerTest.exe
```

### 4.1 一键打包 1.0 SDK（`Scripts/PackageSdk.py`）

按 `ADR-0013`，在已初始化 MSVC 环境的终端中执行：

```powershell
# 自测（无须编译）
.venv\Scripts\python.exe Scripts/PackageSdk.py --self-test

# 打包静态与共享双形态 SDK（Debug + Release 共存）并执行解压隔离验证
.venv\Scripts\python.exe Scripts/PackageSdk.py --variant both --configs Debug Release --verify

# 复用已有构建目录快速打包
.venv\Scripts\python.exe Scripts/PackageSdk.py --variant both --configs Debug Release --skip-build --verify
```

打包脚本会在每个 variant 的一次性干净 staging 前缀中执行安装与校验，生成 `out/sdk/MJQEngine-SDK-<version>-windows-x64-<static|shared>.zip`。

## 5. 挂载外部调试入口（MJQ_EXTERNAL_APP_DIR）

MJQEngine 为纯运行时引擎，根 `CMakeLists.txt` 提供 `MJQ_EXTERNAL_APP_DIR`（`CACHE PATH`）用于直接挂载外部应用工程进行源码级联合调试（F5 步入 `Source/`）。该外部工程**不会**进入 `install(EXPORT)`，也不受 `MJQBuildOptions` 严格警告约束，且目录内**必须包含 `CMakeLists.txt`**。

推荐在本地新建不被 Git 追踪的 `CMakeUserPresets.json` 传入该路径，或命令行指定：

```powershell
cmake --preset windows-msvc -DMJQ_EXTERNAL_APP_DIR="D:/Projects/MyTestApp"
```

## 6. 常用质量与文档检查命令

```powershell
# 环境预检
.venv\Scripts\python.exe Scripts/CheckEnvironment.py

# 代码格式、异常/RTTI 词法检查与 clang-tidy（须先配置 windows-msvc 生成 compile_commands.json）
.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug

# 文档元数据、ID/Related、命名与相对链接检查
.venv\Scripts\python.exe Scripts/CheckDocs.py

# 校验 AGENTS.md 文档索引是否与各文档头部同步（加 --check 只校验不写入）
.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check
```

## 7. 常见排查

1. **`CheckCode.py` 或 `CheckEnvironment.py` 报 `INCLUDE / VCToolsInstallDir is empty`**：未在 Developer PowerShell for VS 2022 运行或未执行 `vcvars64.bat`。
2. **`MJQConsumerTest.exe` 动态模式退出码 `-1073741515`（`STATUS_DLL_NOT_FOUND`）**：未将 `out/i/windows-msvc-shared/bin` 加入当前进程 `PATH`。
3. **`clang-format` / `clang-tidy` 版本不匹配（退出码 `2`）**：请使用 `.venv\Scripts\python.exe` 调用脚本，勿用系统全局 Python；确保 `.venv` 已按 `requirements.txt` 安装 `23.1.4`。

## 8. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-17 | 初版批准（REQ-0004）：覆盖前置工具与 Windows SDK 暂不锁定说明、MSVC 终端初始化、6 组 CMakePresets、`install` 与 `ConsumerTest`、`MJQ_EXTERNAL_APP_DIR` 及检查/排错指南。 |
| 2026-12-27 | 随 `REQ-0014` / `ADR-0013` 批准更新第 4 节：`ConsumerTest` 改为自动部署共享 DLL，补充 `Scripts/PackageSdk.py` 打包与验证命令。 |
