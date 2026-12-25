---
Title: Renderer 模块 实施计划
Summary: 按 ADR-0011 分 7 个任务实现 Layer 3 MJQ::Renderer 模块、内置 GLSL 430 core 着色器、离屏像素读回测试、ConsumerTest 与文档交付
ReadWhen: 实施 Renderer 模块时；中断后恢复工作时
Status: Draft
Owner: MJQ
Created: 2026-12-25
Updated: 2026-12-25
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块 实施计划

## 1. 依据

- **需求**：[REQ-0012](../../Requests/REQ-0012-RendererModule.md)（版本 2，`Confirmed`）
- **方案**：[PROP-0012](../../Proposals/PROP-0012-RendererModule.md)（版本 3，`Approved`）
- **决策**：[ADR-0011](../../../Docs/Decisions/ADR-0011-RendererModule.md)（`Approved`）
- **授权**：**关卡 3 已确认**（2026-12-25 授予 L2 开发权限；允许修改范围以第 3 节与 `TaskList.md` 为准；不含 `git commit` / `git push`）。

## 2. 实施步骤

按顺序列出 7 个任务，详细依赖与验收标准见 [TaskList.md](TaskList.md)：

1. **T01 公共头文件、CMake 目标与安装导出骨架**：创建 7 个纯 ASCII、零 STL 成员、带完整英文 Doxygen 的公共头文件及最小实现桩，在 `Source/CMakeLists.txt` 与 `CMake/PackageConfig.cmake` 接入 `MJQRenderer` / `MJQ::Renderer`。
2. **T02 内置 GLSL `#version 430 core` 着色器集**：在 `Shaders/` 实现 `ForwardPbr`、`Skybox`、`DebugLine` 共 6 个着色器，落实 `std140` 布局、Cook-Torrance 直接光 PBR、顶点/偏导双路切线与三类目标色彩空间编码。
3. **T03 `GpuResourceCache`、程序化网格/标准材质池与 `DrainEvents` 同步**：实现 `shaderPathPrefix` 校验与内置着色器严格加载、1×1 占位纹理与采样器、2D/Cubemap（8 槽 LRU + 行预翻转）上传、模型节点累积矩阵与 `(1,0,0,1)` 哨兵切线识别、世代网格/材质池、按附件签名懒缓存 PSO 及 `ProcessResourceEvents()` 三向失效清理。
4. **T04 `ForwardPipeline` 4 阶段录制与 `RenderSystem::RenderFrame`**：实现目标/相机白名单强校验与负缩放相机绕序、坏绘制项/坏光源软跳过、永久 `Group 0` + 材质 `Group 1` + 单次合并对齐 `DynamicUniformBuffer` `Group 2`、Opaque/Mask 64 位键合批、远平面 Skybox、Blend 后往前稳定排序、Debug 双桶不重叠区间绘制及统计输出。
5. **T05 纯 CPU 单测与离屏 GPU 像素读回单测**：编写 `Tests/Renderer/{RendererCpuTests.cpp,RendererGpuTests.cpp}` 并注册至 `Tests/CMakeLists.txt`，覆盖 `GL43`/`GL45` 双路径与全矩阵像素断言。
6. **T06 `ConsumerTest` 安装端验证与全量静动态门禁**：更新 `Tests/ConsumerTest` 验证安装树 `share/MJQEngine/Shaders` 加载，实跑静动态 6 构型构建、`ctest`、`CheckCode.py --all`、`CheckDocs.py`、`GenerateDocIndex.py --check`。
7. **T07 独立代码审查闭环、模块文档与交付归档**：告知负责人后执行异源模型/独立新会话七维度代码审查与整改闭环，交付 `Docs/Architecture/Modules/Renderer.md` 与 `Work/Deliveries/RendererModule/` 报告，验收通过后更新台账与 `AGENTS.md`。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `Source/Renderer/Include/MJQ/Renderer/*.h` | 7 个公共头文件（`RendererError.h`、`RendererHandles.h`、`RendererTypes.h`、`Material.h`、`RenderSceneView.h`、`RenderSystem.h`、`Renderer.h`） |
| 新增 | `Source/Renderer/Src/**` | `RendererInternal.h`、`RendererError.cpp`、`GpuResourceCache.cpp`、`ForwardPipeline.cpp`、`RenderSystem.cpp` |
| 新增 | `Shaders/*.{vert,frag}` | 6 个内置 GLSL 430 core 着色器文件 |
| 新增 | `Tests/Renderer/**` | `RendererCpuTests.cpp`、`RendererGpuTests.cpp` |
| 新增 | `Docs/Architecture/Modules/Renderer.md` | Renderer 模块架构与 API 说明文档（阶段 5 交付） |
| 新增 | `Work/Deliveries/RendererModule/**` | `DevelopmentReport.md`、`AutomatedTestReport.md`、`ManualTestGuide.md` |
| 修改 | `Source/CMakeLists.txt`、`CMake/PackageConfig.cmake` | 新增 `MJQRenderer` / `MJQ::Renderer` 静动态构建目标与头文件/静态库安装导出 |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/**` | 注册 `Renderer` 单测依赖闭包（`Renderer`/`RHI`/`Resource`/`Platform`/`Debug`/`Core`）与安装树 `Shaders/` 消费验证 |
| 修改 | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`、`AGENTS.md` | 验收通过后同步功能现状、术语、`TD-0002` 状态与当前任务 |

**明确零修改**：`Source/Core/`、`Source/Platform/`、`Source/RHI/`、`Source/Debug/`、`Source/Resource/`、`Source/Scene/`、`ThirdParty/`。不在此表中的文件不得修改；确需修改时先停下来说明原因并请示负责人。

## 4. 接口变化

新增 `MJQ::Renderer` 公共头文件与 `MJQ_ENGINE_API` 导出符号（完整契约见 `ADR-0011` §5）；**零修改**任何已验收模块公共 API/ABI。

## 5. 测试

详细用例矩阵与通过标准见 [TestPlan.md](TestPlan.md)，分为无 GPU 依赖的纯 CPU 契约单测、`DeviceDesc{.headless = true}` 下 `GL43`/`GL45` 双路径离屏像素读回单测及安装后 `ConsumerTest` 端到端验证。

## 6. 风险与回退

- **风险 1**：GLSL `std140` 偏移或槽位号在驱动间不一致 → C++ 端禁用裸 `Vec3` 跨行布局，全部采用 16B 对齐 `Vec4`/`Mat4`/`uint32_t[4]` 并加 `static_assert(sizeof/offsetof)`。
- **风险 2**：延迟 `CommandList` 下动态缓冲被提前覆写 → `PerDraw` 与 `Debug` 缓冲均在 `Submit` 前单次写入不重叠区间。
- **回退**：全部新增代码隔离于 `Source/Renderer/`、`Shaders/` 与 `Tests/Renderer/`，若遇阻断可干净回滚未提交变更，零波及既有已验收模块。

## 7. 文档影响预估

- 交付与验收需新增 `Docs/Architecture/Modules/Renderer.md` 及 `Work/Deliveries/RendererModule/` 交付物；
- 验收通过后更新 `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`（将 `TD-0002` 更新为已解决）与 `AGENTS.md`（并运行 `GenerateDocIndex.py`）。
