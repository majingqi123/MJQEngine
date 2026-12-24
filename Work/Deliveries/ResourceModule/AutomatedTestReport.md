---
Title: Resource 模块自动测试报告
Summary: 记录 REQ-0010（MJQ::Resource）最终版代码在静态/动态 6 组构型下的构建、ctest、ConsumerTest、DLL 导出检查、安装树扫描及代码/文档门禁实际结果
ReadWhen: 验收 Resource 模块时；排查 Resource 相关测试失败时
Status: Final
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: REQ-0010, PROP-0010, ADR-0009
---

# Resource 模块自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）与 Shared（`windows-msvc-shared`） × `Debug` / `Release` / `RelWithDebInfo`（共 6 组构型）
- **编译器与工具链**：Visual Studio 2022 Community（MSVC `14.44.35207`）、Windows SDK `10.0.26100.0`、Ninja Multi-Config、LLVM `clang-format` / `clang-tidy` `23.1.4`（`.venv`）
- **执行命令**：
  - `cmake --build --preset windows-msvc-{debug,release,relwithdebinfo}`
  - `cmake --build --preset windows-msvc-shared-{debug,release,relwithdebinfo}`
  - `ctest --preset test-{debug,release}` 与 `ctest --preset test-shared-{debug,release}`
  - `ctest --test-dir out/b/windows-msvc -C RelWithDebInfo --output-on-failure`
  - `ctest --test-dir out/b/windows-msvc-shared -C RelWithDebInfo --output-on-failure`
  - `out\consumer\windows-msvc-Debug\MJQConsumerTest.exe` 与 `out\consumer\windows-msvc-shared-Debug\MJQConsumerTest.exe`
  - `dumpbin /EXPORTS out\b\windows-msvc-shared\bin\{Debug\MJQEngined.dll,Release\MJQEngine.dll} | findstr /I "stbi_ cgltf_"`
  - 安装树 `out/i/` 文件名扫描与 `Source/Resource/Include/MJQ/Resource/*.h` 纯 ASCII 字节扫描
  - `.venv\Scripts\python.exe Scripts/CheckCode.py --all --jobs 4 --build-dir out/b/windows-msvc --config Debug`
  - `.venv\Scripts\python.exe Scripts/CheckDocs.py` 与 `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| 全量回归单测（Static × Debug/Release/RelWithDebInfo，每组 67 项） | 201 | 201 | 0 | 0 |
| 全量回归单测（Shared × Debug/Release/RelWithDebInfo，每组 67 项） | 201 | 201 | 0 | 0 |
| SDK 消费端测试（`ConsumerTest` Static/Shared Debug） | 2 | 2 | 0 | 0 |
| DLL 导出表检查（`MJQEngined.dll` / `MJQEngine.dll`） | 2 | 2 | 0 | 0 |
| 安装树零第三方头扫描 & 公共头文件纯 ASCII 扫描 | 2 | 2 | 0 | 0 |
| 静态与文档门禁（`CheckCode` / `CheckDocs` / `GenerateDocIndex`） | 3 | 3 | 0 | 0 |
| 自动化辅助测试 / GPU 渲染比对 | — | — | — | 不适用（纯 CPU 模块） |

## 3. 明细

| 用例 / 门禁 | 结果 | 说明 |
|---|---|---|
| `TC-01`–`TC-06` 生命周期、路径安全、Blob/Shader、缓存/防下溢、`retireList`、槽位合并队列 | 通过 | 6 组构型全量 `ctest` 均 `67/67` 通过 |
| `TC-07`–`TC-08` 图片解码、通道规整、缓存键与内嵌图片拒绝重载 | 通过 | PNG/JPEG/BMP/TGA 夹具、top-down 紧密排列与 3 通道补 Alpha 均通过 |
| `TC-09`–`TC-11` glTF 解析、左手系转换、拒绝矩阵、`ReloadModel` 交换式提交 | 通过 | 含本次新增的**缺省平滑法线方向强断言**（`n.x≈0, n.y<-0.7, n.z<-0.7`）与 **`dup.gltf` `ReloadModel` 回归** |
| `ConsumerTest`（Static Debug） | 通过 | `ConsumerTest OK \| Shared=OFF`（退出码 `0`） |
| `ConsumerTest`（Shared Debug） | 通过 | `ConsumerTest OK \| Shared=ON`（退出码 `0`） |
| `dumpbin /EXPORTS`（Debug & Release DLL） | 通过 | `DEBUG_DLL_CLEAN`、`RELEASE_DLL_CLEAN`，零 `stbi_*`/`cgltf_*` 符号 |
| 安装树扫描 & 公共头文件纯 ASCII 扫描 | 通过 | `Install tree leaked files: 0`；`Non-ASCII headers: 0` |
| `CheckCode.py --all --jobs 4` | 通过 | 110 目标文件：`clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`（退出码 `0`） |
| `CheckDocs.py` / `GenerateDocIndex.py --check` | 通过 | 退出码均为 `0` |

## 4. 失败分析

最终版代码无失败项。

## 5. 原始输出摘要

- `windows-msvc` / `windows-msvc-shared` × `Debug` / `Release` / `RelWithDebInfo`：`100% tests passed, 0 tests failed out of 67`（6 组全部退出码 `0`）
- `ConsumerTest`：`ConsumerTest OK | Shared=OFF`、`ConsumerTest OK | Shared=ON`
- `dumpbin /EXPORTS`：`DEBUG_DLL_CLEAN`、`RELEASE_DLL_CLEAN`
- 安装树扫描：`Install tree leaked files: 0`
- `CheckCode.py --all --jobs 4 --build-dir out/b/windows-msvc --config Debug`：`clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (43 entries up-to-date).`
