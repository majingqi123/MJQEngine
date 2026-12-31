---
Title: Renderer 模块 任务列表
Summary: REQ-0012 Renderer 模块的任务拆分、依赖、允许修改文件范围与当前进度
ReadWhen: 实施 Renderer 模块时；中断后恢复工作时
Status: Completed
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-27
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。关卡 3 已授予 L2 权限，按 T01 → T07 顺序实施。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 公共头文件与 CMake 静动态构建/安装骨架 | 无 | Done |
| T02 | 内置 GLSL `#version 430 core` 着色器集（6 文件） | T01 | Done |
| T03 | `GpuResourceCache`、网格/材质世代池与 `DrainEvents` 同步 | T01, T02 | Done |
| T04 | `ForwardPipeline` 4 阶段录制与 `RenderSystem::RenderFrame` | T03 | Done |
| T05 | 纯 CPU 单测与 `GL43`/`GL45` 离屏像素读回单测 | T04 | Done |
| T06 | `ConsumerTest` 安装树验证与全量静动态门禁 | T05 | Done |
| T07 | 独立代码审查闭环、模块文档与交付归档 | T06 | Done |

## 任务详情

### T01 公共头文件与 CMake 静动态构建/安装骨架

- **输入**：`ADR-0011` §5、`PROP-0012` v3 §6.1–6.2、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
- **输出**：7 个纯 ASCII 公共头文件（`RendererError.h`、`RendererHandles.h`、`RendererTypes.h`、`Material.h`、`RenderSceneView.h`、`RenderSystem.h`、`Renderer.h`）、`RendererError.cpp`、`MakeViewMatrixFromWorld` 与 `RenderSystem` 最小骨架及 CMake 目标接入
- **允许修改的文件**：`Source/Renderer/Include/MJQ/Renderer/*.h`、`Source/Renderer/Src/{RendererInternal.h,RendererError.cpp,RenderSystem.cpp}`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`
- **验收标准**：静态/动态 Debug 零警告零 `C4251` 编译通过；`PUBLIC` 仅链接 `MJQCore`、`MJQRHI`、`MJQResource`、`MJQDebug`；公共头文件 100% 纯 ASCII、自包含且具备合规英文 Doxygen 注释。
- **备注**：静态/动态 Debug 已编译通过 `MJQRenderer` / `MJQEngine`。T01 `Create()` 完成配置校验与 Impl 分配；着色器加载与 GPU 资源在 T03 接入。

### T02 内置 GLSL `#version 430 core` 着色器集（6 文件）

- **输入**：`ADR-0011` §5.3–5.5、`PROP-0012` v3 §6.4–6.6
- **输出**：`Shaders/{ForwardPbr.vert,ForwardPbr.frag,Skybox.vert,Skybox.frag,DebugLine.vert,DebugLine.frag}`
- **允许修改的文件**：`Shaders/*.vert`、`Shaders/*.frag`
- **验收标准**：纯 ASCII GLSL 430 core；`layout(std140, binding = group * 8 + binding)` 与 C++ 端 `static_assert` 结构体严格对齐；覆盖 Cook-Torrance PBR + `KHR_lights_punctual`、`Unlit`、顶点/偏导双路切线与双面背面翻转、全屏三角形远平面 Skybox 及 `HardwareSrgb`/`ManualSrgb`/`LinearHdr` 三类目标色彩编码。
- **备注**：—

### T03 `GpuResourceCache`、网格/材质世代池与 `DrainEvents` 同步

- **输入**：T01、T02、`ADR-0011` §5.3–5.4
- **输出**：`shaderPathPrefix` 校验与 6 个内置着色器严格加载/回滚、1×1 占位纹理与采样器、2D 纹理（含灰度扩展与 Mipmap）及 8 槽 LRU Cubemap（`uvOriginBottomLeft` 预翻转 + 专属 `Group 1`）缓存、模型节点累积矩阵与全顶点 `(1,0,0,1)` 确定性切线哨兵判定、`CreateMesh`/`CreateMaterial` 世代退役池、按附件签名懒缓存 PSO、`ProcessResourceEvents()` 三向失效清理
- **允许修改的文件**：`Source/Renderer/Src/{RendererInternal.h,GpuResourceCache.cpp,RenderSystem.cpp}`
- **验收标准**：`Create()` 半途失败逆序零泄漏回滚；世代耗尽槽位永久退役；`Image` 卸载/重载同步清理 2D 双子槽、8 槽 Cubemap 与关联脏材质 `BindGroup`；内置 `Shader` 重载失败保留旧管线。
- **备注**：静态 Debug `MJQRenderer` 已编译通过。

### T04 `ForwardPipeline` 4 阶段录制与 `RenderSystem::RenderFrame`

- **输入**：T03、`ADR-0011` §5.2/§5.4/§5.5
- **输出**：5 种 `colorFormat` 与深度格式白名单校验、最小化 `{0,0}` 安全空操作、相机奇异矩阵拦截与 `cameraMirrored` 绕序合成、坏绘制项/坏光源软跳过、永久 `Group 0` + 材质 `Group 1` + 单次合并对齐 `DynamicUniformBuffer` `Group 2`、Opaque+Mask 64 位键排序、远平面 Skybox、Blend 后往前稳定排序、Debug 双桶前后不重叠缓冲绘制、CPU `ManualSrgb` 清屏编码及 `RendererStats`/`DebugContext` 记录
- **允许修改的文件**：`Source/Renderer/Src/{RendererInternal.h,ForwardPipeline.cpp,RenderSystem.cpp}`
- **验收标准**：渲染热路径零未预期堆分配；同一 `Submit` 前零缓冲区间覆写；`RenderFrame` 不调用 `Present`；`GetStats()` 精确反映当帧与缓存状态。
- **备注**：—

### T05 纯 CPU 单测与 `GL43`/`GL45` 离屏像素读回单测

- **输入**：T04、`Work/Tasks/RendererModule/TestPlan.md`
- **输出**：`Tests/Renderer/RendererCpuTests.cpp`、`Tests/Renderer/RendererGpuTests.cpp`、`Tests/CMakeLists.txt` 更新
- **允许修改的文件**：`Tests/Renderer/**`、`Tests/CMakeLists.txt`（及修复单测暴露缺陷时的 `Source/Renderer/**`、`Shaders/**`）
- **验收标准**：覆盖 `TestPlan.md` 全部 CPU 与 `GL43`/`GL45` 离屏像素读回用例并 100% 通过。
- **备注**：用例已编写。第 2 轮独立审查认定 `TestPlan.md` 覆盖仍有必须修改缺口（R07），待补齐强断言后再标 `Done`。2026-12-27 已按 R07 ①–⑥ 与建议项 R15/R16 补测试和公共注释；静态 `windows-msvc` Debug 下 `MJQRendererTests` 13 用例通过。第 3 轮独立审查仍认定 R07 ① 未用定向受光偏移锁住，且 `UnloadImage` 后未断言 Skybox 回退。同日负责人授权在第 3 轮不通过后继续整改。实现会话已改为固定采样点上的定向受光断言，覆盖真实 `TANGENT` 网格与绕 Y 轴 45° 无 `TANGENT` 立方体的正/负几何缩放、负缩放相机和 `doubleSided` 正背面；`UnloadImage` 后同时断言 2D 白色回退与 Skybox 回退。第 4 轮独立审查书面结论为 `修改后通过`，未列出必须修改项。负责人已于 2026-12-27 确认接受审查结论，T05 标为 `Done`。

### T06 `ConsumerTest` 安装树验证与全量静动态门禁

- **输入**：T05
- **输出**：`Tests/ConsumerTest` 接入 `<MJQ/Renderer/Renderer.h>` 与安装树 `<install>/share/MJQEngine` 着色器加载验证；静动态 6 构型编译、`ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部实跑通过
- **允许修改的文件**：`Tests/ConsumerTest/**`（及门禁告警修复涉及的 `Source/Renderer/**`、`Tests/Renderer/**`）
- **验收标准**：6 个 test 预设、静动态 `ConsumerTest`、`CheckCode.py --all`（格式 + E1 词法 + `clang-tidy`）、`CheckDocs.py`、`GenerateDocIndex.py --check` 全部 0 错误 0 警告。
- **备注**：2026-12-25 实跑通过。静/动态 Debug、Release、RelWithDebInfo 六构型 `ctest` 均为 98/98；安装后 `ConsumerTest` 静态 `Shared=OFF`、动态 `Shared=ON`（`assetRoot` 为 `<install>/share/MJQEngine`）；`CheckCode.py --all --jobs 2`（145 文件）、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。门禁期间修复 `Tests/Renderer` 的 `clang-tidy` 告警（`TempAssetRoot` 特殊成员/析构与像素偏移乘法拓宽）。静态 RelWithDebInfo 首次全量 `ctest` 中既有用例 `RHI.SwapChainAndVsync` 出现一次 `SIGSEGV`，单测复跑与随后全量复跑均通过。

### T07 独立代码审查闭环、模块文档与交付归档

- **输入**：T06 全部实跑证据
- **输出**：异源模型/独立新会话七维度代码审查与整改闭环（临时中转文件闭环后删除）、`Docs/Architecture/Modules/Renderer.md`、`Work/Deliveries/RendererModule/{DevelopmentReport.md,AutomatedTestReport.md,ManualTestGuide.md}`，验收通过后更新 `FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md`（`TD-0002`）与 `AGENTS.md`
- **允许修改的文件**：`Work/Tasks/RendererModule/.CodeReview-RendererModule.md`（临时）、`Docs/Architecture/Modules/Renderer.md`、`Work/Deliveries/RendererModule/**`、`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`、`AGENTS.md`
- **验收标准**：发起审查前告知负责人并获同意；所有“必须修改”项修复复测并复审通过；通过关卡 4 验收。
- **备注**：2026-12-25 负责人同意启动独立审查，并明确由负责人自行新开独立会话执行。审查中转文件：`Work/Tasks/RendererModule/.CodeReview-RendererModule.md`（临时，审查闭环后删除）。
  - 第 1 轮结论：`不通过`。必须修改 R01–R07；建议修改 R08–R12；仅供参考 R13–R14。
  - 第 1 轮整改后，实现会话只跑静态 `windows-msvc` Debug：`MJQRendererTests` 33844 assertions / 13 cases 通过；`ctest --preset test-debug` 102/102；静态 Debug `ConsumerTest` 输出 `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行。
  - 第 2 轮独立审查结论：`不通过`。R01–R06 已确认修复；R08–R12 已采纳。R07 仅为部分修复，仍为必须修改。审查者复跑静态 Debug：构建成功；`MJQRendererTests` 33844 assertions / 13 cases；`ctest --preset test-debug` 102/102；静态 Debug `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all --build-dir out/b/windows-msvc --config Debug --jobs 2`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行，不得记为通过。
  - R07 待补齐的 TestPlan 缺口：① 法线贴图在 45° 旋转、负几何缩放、负缩放相机、`doubleSided` 背面须用受光偏移强断言，且 TestPlan 要求绕 Y 轴 45° 的无 `TANGENT` 多面体；② 上下双色 Cubemap 须覆盖 `±X/±Y/±Z` 六朝向正立；③ `ColorSpaceEquivalence` 须覆盖 PBR、Skybox、不透明 DebugLine 与 `BGRA8Unorm`；④ 断言 `skyboxExposure` 生效；⑤ 同一帧前景几何不被天空盒遮挡；⑥ 5 种合法 `colorFormat` 接受与深度格式失配拒绝。建议修改 R15（`skippedDrawItemCount` 公共注释）、R16（金属度/粗糙度与合批统计断言）。仅供参考 R13（`AGENTS.md` 进度文案）、R14（其他构型 `RHI.SwapChainAndVsync`）、R17（占位纹理字节估算）。
  - 下一步：实现会话按 R07 补测试与必要实现后复测，再由负责人新开独立会话做第 3 轮复审。实现会话不自审。`Docs/Architecture/Modules/Renderer.md` 与 `Work/Deliveries/RendererModule/` 待审查闭环后再写。`FeatureCapabilities.md` 仍记 Renderer 未实现；`TD-0002` 仍为待处理。验收未通过前不更新 `Docs/` 台账。
  - 2026-12-27 第 2 轮整改（实现会话，不自审）：已补 R07 ① 法线贴图受光偏移强断言与绕 Y 轴 45° 无 `TANGENT` 立方体；② 上下双色 Cubemap `±X/±Y/±Z` 六朝向正立；③ `ColorSpaceEquivalence` 覆盖 PBR、Skybox、不透明 DebugLine 与 `BGRA8Unorm`；④ `skyboxExposure`；⑤ 前景不被天空盒遮挡；⑥ 5 种合法 `colorFormat` 接受与深度格式失配拒绝。已采纳 R15、R16。`DebugLinesDualBucket` 改为在中心邻域定位 1 像素 overlay 线后再断言穿透/遮挡，避免本机 GPU 把水平线光栅化到相邻行。实现者实跑静态 Debug：`MJQRendererTests` 227267 assertions / 13 cases 通过；`ctest --preset test-debug` 为 101/102，失败项是既有 `RHI.RenderPassAndReadback` 在 8×8 目标中心采样 `LineList` 水平线，与本任务 Diff 无关，独立复跑仍失败；静态 Debug `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行。T05/T07 仍为 `InProgress`，待负责人新开独立会话做第 3 轮复审。
  - 第 3 轮独立审查结论：`不通过`。R07 ②–⑥ 已确认修复；R07 ① 仍为必须修改（最亮像素 + 双向亮度差，且 45° 无 `TANGENT` 多面体与真实 `TANGENT` 网格未在负缩放、镜像相机、背面下做定向受光断言）；`UnloadImage` 后未断言 Skybox 回退。建议修改 R18（`ColorSpaceEquivalence` 先证明 DebugLine 可见）。仅供参考 R19（既有 `RHI.RenderPassAndReadback`）。审查者复跑静态 Debug：`MJQRendererTests` 227267 assertions / 13 cases；`ctest --preset test-debug` 101/102；静态 Debug `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行。
  - 2026-12-27 第 3 轮整改（实现会话，不自审；负责人授权在第 3 轮不通过后继续修改）：`PbrLightsAndTbnMatrix` 改为固定采样点，用 ± 方向光下平坦/倾斜法线的定向亮度差做强断言；真实 `TANGENT` 平面与绕 Y 轴 45° 无 `TANGENT` 立方体均覆盖正/负几何缩放、负缩放相机和 `doubleSided` 正背面。负几何缩放后定向符号按 UV 镜像翻转。立方体背面用反绕序且法线内翻的网格，迫使 `doubleSided` 走背面 TBN 翻转。`FillCube` 修正 `+X`/`-X` 面绕序，使单面剔除与正面一致。`UnloadImage` 后断言 2D 回退白色、Skybox 中心 RGB 均 `<= 8`（实现侧 `EnsureCubemap` 失败时跳过天空盒，清屏保持黑色）。已采纳 R18。实现者实跑静态 Debug：`MJQRendererTests` 166459 assertions / 13 cases 通过；`ctest --preset test-debug` 仍为 101/102，失败项仍是既有 `RHI.RenderPassAndReadback`；静态 Debug `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行。T05/T07 仍为 `InProgress`，待负责人新开独立会话复审。
  - 第 4 轮独立审查书面结论：`修改后通过`。审查模型为独立会话（Antigravity / Gemini）。R07 ①、`UnloadImage` 后 Skybox 回退与 R18 均记为已修复；本轮未发现新问题。审查者复跑静态 Debug：`MJQRendererTests` 166459 assertions / 13 cases；`ctest --preset test-debug` 101/102，失败项仍是既有 `RHI.RenderPassAndReadback`；静态 Debug `ConsumerTest OK | Shared=OFF`；`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check` 通过。其余五构型与动态 `ConsumerTest` 未执行，不得记为通过。审查结果曾被误写入第 1–3 轮章节，实现会话已删除重复副本并保留第 4 轮原文，未改审查结论。
  - 2026-12-27 负责人确认接受第 4 轮审查结论：T05 标为 `Done`；已删除临时中转文件 `.CodeReview-RendererModule.md`；已生成 `Docs/Architecture/Modules/Renderer.md` 与 `Work/Deliveries/RendererModule/{DevelopmentReport.md, AutomatedTestReport.md, ManualTestGuide.md}`。
  - 2026-12-27 负责人批准关卡 4 验收并授予 L3 提交推送权限：`Renderer.md` 转为 `Approved`，`DevelopmentReport.md` 转为 `Accepted`，已更新 `FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md`（`TD-0002` 已解决，新增 `TD-0004`）与 `AGENTS.md`，T07 标为 `Done`，TaskList 设为 `Completed`。
