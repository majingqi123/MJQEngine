---
Title: 第三方库管理与 CMake 工程组织 自动测试报告
Summary: 记录 REQ-0001 最小 CMake 工程、双模式 6 构型构建、Catch2 单元测试、安装导出、独立使用方与耗时基线的实测结果
ReadWhen: 验收 REQ-0001 时；排查构建、安装导出或 Catch2 测试问题时
Status: Final
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: REQ-0001, PROP-0001, ADR-0001
---

# 第三方库管理与 CMake 工程组织 自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：`Ninja Multi-Config`（`Debug`、`Release`、`RelWithDebInfo`），静态预设 `windows-msvc` 与单聚合 DLL 预设 `windows-msvc-shared`
- **编译器与工具链**：Visual Studio 2022 Community `17.14.46`（MSVC `19.44.35230.0`，通过 `vcvars64.bat` 初始化）、CMake `3.27.4`、Ninja `1.12.1`、Windows SDK `10.0.26100.0`
- **硬件与显卡**：本任务无图形渲染测试，未涉及 GPU/驱动行为验证
- **执行命令**（均在最终代码与 CMake 修订之后重新执行通过）：
  - 删除 `out/` 后全量重配与构建：
    - `cmake --preset windows-msvc` 与 `cmake --build --preset windows-msvc-{debug,release,relwithdebinfo}`
    - `cmake --preset windows-msvc-shared` 与 `cmake --build --preset windows-msvc-shared-{debug,release,relwithdebinfo}`
  - `ctest --preset test-{debug,release,relwithdebinfo}` 与 `ctest --preset test-shared-{debug,release,relwithdebinfo}`
  - `cmake --install e:\MJQEngine\out\b\windows-msvc --config {Debug,Release}` 与对应 `windows-msvc-shared`
  - 独立目录 `Tests/ConsumerTest` 配置/编译/运行（静态与 DLL 安装前缀各 `Debug`/`Release`）
  - 修改 `EngineInfo.cpp` 时间戳后增量构建：`cmake --build --preset windows-msvc-debug` + `ctest --preset test-debug`
  - 前序修订前已执行的专项验证：`MJQ_EXTERNAL_APP_DIR` 挂载外部测试工程、宿主工程 `add_subdirectory` 嵌入、`MJQ_REQUIRED_WINDOWS_SDK` 匹配/不匹配校验、`MJQMinimalApp.exe` 直接运行及安装树 Catch2 零文件检查（注：`CMakeLists.txt` 规范化 `MJQ_EXTERNAL_APP_DIR` 相对路径及 `ThirdParty/` 逻辑在修订前后保持等价，已全量回归构建通过）

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 单元测试（CTest 发现的 Catch2 用例 × 6 组构型组合） | 24（4 用例 × 6 组） | 24 | 0 | 0 |
| 集成测试（`AT-01`～`AT-07`） | 7 | 7 | 0 | 0 |
| API 测试（已包含于单元测试与 `ConsumerTest` 中） | — | — | — | — |
| 着色器编译测试 | 0 | 0 | 0 | 0（本需求不涉及） |
| 资源加载测试 | 0 | 0 | 0 | 0（本需求不涉及） |
| 自动化辅助测试 | 0 | 0 | 0 | 0（本需求不涉及） |

## 3. 明细

| 用例 | 结果 | 说明 |
|---|---|---|
| `AT-01` 静态多构型构建 | 通过 | 修订后删除 `out/` 重测：`windows-msvc` 下 `Debug`、`Release`、`RelWithDebInfo` 均在 `CMAKE_COMPILE_WARNING_AS_ERROR=ON`（`/W4 /WX`）下零警告通过；产出 `out/b/windows-msvc/compile_commands.json` |
| `AT-02` 单聚合 DLL 多构型构建 | 通过 | 修订后删除 `out/` 重测：`windows-msvc-shared` 下 `Debug`、`Release`、`RelWithDebInfo`（补齐 `windows-msvc-shared-relwithdebinfo`）均零警告通过；生成 `MJQEngined.dll` 与 `MJQEngine.dll` |
| `AT-03` Catch2 单元测试与 CTest 发现 | 通过 | 修订后 `test-debug`、`test-release`、`test-relwithdebinfo`、`test-shared-debug`、`test-shared-release`、`test-shared-relwithdebinfo` 均 4/4 通过 |
| `AT-04` 安装产物与纯净度检查 | 通过 | 静态与动态分别安装 Debug+Release 至同一前缀，库文件均正确带 `d` 后缀未覆盖；安装树仅含引擎头文件、库文件、`Assets`/`Shaders` 及 `MJQEngineConfig*.cmake`，无 Catch2 产物 |
| `AT-05` 独立使用方 `find_package` 测试 | 通过 | 修订后 `Tests/ConsumerTest` 在独立构建目录分别链接静态版和 DLL 版安装树并运行 `Debug`/`Release`，均输出 `ConsumerTest OK \| Shared=OFF/ON` |
| `AT-06` `MJQ_EXTERNAL_APP_DIR` 与子工程嵌入 | 通过 | 挂载临时外部工程（DLL 模式）联合编译运行 `ExternalDebugApp.exe` 通过（测后已清理临时外部目录）；独立宿主工程 `add_subdirectory` 嵌入运行 `HostApp.exe` 通过 |
| `AT-07` 清洁重建（无网络依赖）与 SDK 校验钩子 | 通过 | `Dependencies.cmake` 全程仅使用仓库内 `ThirdParty/Catch2` 无网络请求；删除 `out/` 后全量重配、编译、测试全部通过（注：未在操作系统层物理断网，以完全无外网 CMake 配置及清缓存重构等效验证）；`MJQ_REQUIRED_WINDOWS_SDK` 失配报错、匹配通过 |

## 4. 构型耗时基线（`TestPlan.md` 第 5 节实测）

| 测量项 | 实测耗时 | 说明 |
|---|---|---|
| 干净配置（`cmake --preset windows-msvc`） | `3,207 ms`（约 3.21s） | 删除 `out/` 后首次配置 |
| 首次全量 Debug 编译（`cmake --build --preset windows-msvc-debug`） | `9,178 ms`（约 9.18s） | 含 Catch2 v3.16.1 静态库（116 个构建步骤）与引擎/测试/示例 |
| 增量修改 `EngineInfo.cpp` 后重编（`windows-msvc-debug`） | `1,380 ms`（约 1.38s） | 仅重编 `EngineInfo.cpp.obj` 并重链 `MJQCored.lib`、`MJQMinimalApp.exe`、`MJQSmokeTests.exe`（4 个构建步骤） |

## 5. 失败分析

无失败用例。

## 6. 原始输出

最终修订后复测摘录（耗时约 1 分 26 秒完成全部 6 组构型构建与测试 + 安装 + ConsumerTest）：

```text
TIMING_CLEAN_CONFIG_STATIC_MS=3207
TIMING_CLEAN_BUILD_STATIC_DEBUG_MS=9178
100% tests passed, 0 tests failed out of 4   (test-debug)
100% tests passed, 0 tests failed out of 4   (test-release)
100% tests passed, 0 tests failed out of 4   (test-relwithdebinfo)
100% tests passed, 0 tests failed out of 4   (test-shared-debug)
100% tests passed, 0 tests failed out of 4   (test-shared-release)
100% tests passed, 0 tests failed out of 4   (test-shared-relwithdebinfo)
ConsumerTest OK | Shared=OFF   (Debug & Release)
ConsumerTest OK | Shared=ON    (Debug & Release)
FULL_VERIFY_OK
FULL_VERIFY_RC=0

-- Incremental rebuild after touching EngineInfo.cpp:
[1/4] Building CXX object Source\CMakeFiles\MJQCore.dir\Debug\Core\Src\EngineInfo.cpp.obj
[2/4] Linking CXX static library lib\Debug\MJQCored.lib
[3/4] Linking CXX executable bin\Debug\MJQMinimalApp.exe
[4/4] Linking CXX executable bin\Debug\MJQSmokeTests.exe
TIMING_INCREMENTAL_ENGINEINFO_DEBUG_MS=1380
100% tests passed, 0 tests failed out of 4
Total Test time (real) = 0.85 sec
```
