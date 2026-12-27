---
Title: Renderer 模块自动测试报告
Summary: 记录 REQ-0012（MJQ::Renderer）最终版代码在静态 Debug 构型下的实跑测试/门禁结果、未执行构型说明及既有 RHI 失败项分析
ReadWhen: 验收 Renderer 模块时；排查 Renderer 相关测试失败时
Status: Final
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块自动测试报告

> 只记录实际执行过的测试。未执行的测试必须写明“未执行”及原因，不得标为通过。

## 1. 执行环境

- **构建配置**：Static（`windows-msvc`）× `Debug`（最终版代码复测仅运行此构型）
- **编译器与工具链**：Visual Studio 2022（MSVC 14.44）、CMake 3.31.6-msvc6、Ninja Multi-Config、Catch2 v3.16.1、LLVM `clang-format` / `clang-tidy` `23.1.4`（`.venv`）
- **执行命令（2026-12-27，VS 2022 `vcvars64.bat` 环境）**：
  - `cmake --build --preset windows-msvc-debug`
  - `out\b\windows-msvc\bin\Debug\MJQRendererTests.exe --reporter compact`
  - `ctest --preset test-debug --output-on-failure`
  - `out\b\windows-msvc\bin\Debug\MJQRHITests.exe RHI.RenderPassAndReadback --reporter compact`
  - 静态 Debug 临时安装并配置/编译/运行 `Tests/ConsumerTest`
  - `.venv\Scripts\python.exe Scripts\CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 2`
  - `.venv\Scripts\python.exe Scripts\CheckDocs.py` 与 `.venv\Scripts\python.exe Scripts\GenerateDocIndex.py --check`

## 2. 结果汇总

| 类别 | 总数 | 通过 | 失败 | 未执行 |
|---|---|---|---|---|
| `MJQRendererTests.exe`（Static Debug，最终版） | 13 用例 / 166459 断言 | 13 / 166459 | 0 | 0 |
| 全量 `ctest --preset test-debug`（Static Debug，最终版） | 102 | 101 | 1（既有 `RHI.RenderPassAndReadback`） | 0 |
| 其余五构型 `ctest`（Static Release/RelWithDebInfo、Shared Debug/Release/RelWithDebInfo） | 5 构型 | — | — | 5 构型（未重跑最终版） |
| SDK 消费端测试 `ConsumerTest`（Static Debug，最终版） | 1 | 1 | 0 | 0 |
| SDK 消费端测试 `ConsumerTest`（Shared，最终版） | 1 | — | — | 1（未重跑最终版） |
| 代码与文档门禁（`CheckCode` / `CheckDocs` / `GenerateDocIndex`） | 3 | 3 | 0 | 0 |

> **前序初版参考记录（非最终版）**：2026-12-25 T06 初版实现曾完成静/动态 Debug、Release、RelWithDebInfo 六构型 `ctest`（当时均为 98/98）与静态 `Shared=OFF` / 动态 `Shared=ON` 两组 `ConsumerTest`（见 `Work/Tasks/RendererModule/TaskList.md`）。第 2–4 轮整改后按负责人单构型指令仅复跑静态 Debug，上述其余五构型与动态 `ConsumerTest` 不得视为最终版已通过。

## 3. 明细

| 用例 / 门禁 | 结果 | 说明 |
|---|---|---|
| `RendererErrorAndConfig` | 通过 | 错误码 `1536..1548`、非法配置/路径前缀、`PipelineType::Deferred` 拒绝 |
| `BuiltinShaderStrictLoad` | 通过 | 空目录/缺失 `.vert`/损坏 GLSL 严格报错，计数分配器 `LiveAllocations() == 0` |
| `ViewValidationAndSorting`（2 用例） | 通过 | 5 种合法 `colorFormat`、深度格式/句柄失配、无深度 `Undefined`、`{0,0}` 最小化、透明稳定排序、坏绘制项/坏光源软跳过、光与展开绘制截断 |
| `StableFrameAllocation` | 通过 | 预热后零新增堆分配、`estimatedGpuTextureBytes > 0`、合批切换次数断言 |
| `ColorSpaceEquivalence`（`GL43`+`GL45`） | 通过 | 清屏/Unlit/PBR/Skybox/可见不透明 DebugLine 在 `RGBA8Srgb`/`RGBA8Unorm`/`BGRA8Unorm` ±1 LSB 一致性，及 `RGBA16Float` 线性读回 |
| `TextureUvAndSkyboxCube`（`GL43`+`GL45`） | 通过 | 四象限 2D UV、6 面纯色与双色上下正立 `±X/±Y/±Z` 六朝向、`skyboxExposure`、前景不被天空盒遮挡、非 RGBA 拒绝 |
| `DepthModesAndAlpha`（`GL43`+`GL45`） | 通过 | 正/反向深度遮挡、`Opaque`/`Mask` 共用 PSO 镂空、`Blend` 混合与同深度稳定排序 |
| `PbrLightsAndTbnMatrix`（`GL43`+`GL45`） | 通过 | 方向/点/聚光灯、金属度/粗糙度/AO/自发光/`tintColor`、真实 `TANGENT`/哨兵平面与绕 Y 轴 45° 立方体在正/负几何缩放、负缩放相机、`doubleSided` 正背面下的固定采样点定向受光断言 |
| `ResourceEventsAndHandles`（`GL43`+`GL45`） | 通过 | 2D 与 Skybox 共享 `ImageHandle` 双侧 `ReloadImage`/`UnloadImage` 回退、`Model` `Reload`、`materialIndex == -1` 默认材质、内置 `Shader` `Reload` |
| `DebugLinesDualBucket`（2 用例） | 通过 | `overlay` 穿透与 `depthTested` 遮挡（同像素）、偶顶点超限截断计数 |
| `Pipeline cache overflow skips draws without failing the frame` | 通过 | 溢出软跳过计数且整帧不失败、`cachedPipelineCount <= 16` |
| `RHI.RenderPassAndReadback` | 失败（既有） | 非本任务改动；详见第 4 节 |
| `ConsumerTest`（Static Debug） | 通过 | `ConsumerTest OK \| Shared=OFF`，安装树包含 `share/MJQEngine/Shaders` 下 6 个着色器 |
| `CheckCode.py --all --jobs 2`（145 文件） | 通过 | `clang-format: OK`、`Lexical scan: OK`、`clang-tidy: OK`（`Tests/ConsumerTest/Main.cpp` 不在过滤后 `compile_commands.json` 中被跳过） |
| `CheckDocs.py` / `GenerateDocIndex.py --check` | 通过 | 文档检查 0 问题，索引最新 |

## 4. 失败分析

- **`RHI.RenderPassAndReadback`（既有问题，R19）**：
  - 现象：`Tests/RHI/RhiOpenGLTests.cpp(118): failed: pixel[1] + 8U >= g`，`assertions: 29 | 28 passed | 1 failed`。8×8 离屏目标在 `(4, 4)` 采样 `LineList` 水平绿线未读到绿色。
  - 归属确认：`git status` 显示 `Source/RHI/` 与 `Tests/RHI/` 零改动，本机独立复跑两次均稳定复现。
  - 处理情况：不构成本任务缺陷，未擅自修改 `Tests/RHI/`；建议作为既有 RHI 问题单独登记跟踪。

## 5. 原始输出

- `cmake --build --preset windows-msvc-debug`：`ninja: no work to do.`
- `MJQRendererTests.exe --reporter compact`：`All tests passed (166459 assertions in 13 test cases)`
- `ctest --preset test-debug --output-on-failure`：`99% tests passed, 1 tests failed out of 102`（`36 - RHI.RenderPassAndReadback (Failed)`）
- `MJQRHITests.exe RHI.RenderPassAndReadback --reporter compact`：`test cases: 1 | 0 passed | 1 failed`，`assertions: 29 | 28 passed | 1 failed`
- Static Debug `ConsumerTest`：`ConsumerTest OK | Shared=OFF`
- `CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 2`：`clang-format: OK` / `Lexical scan: OK` / `clang-tidy: OK`
- `CheckDocs.py`：`CheckDocs PASSED: 0 issues found.`
- `GenerateDocIndex.py --check`：`GenerateDocIndex: OK (47 entries up-to-date).`
