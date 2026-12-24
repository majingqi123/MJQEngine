---
Title: Resource 模块开发报告
Summary: REQ-0010（MJQ::Resource Layer 2 模块）实际完成内容、改动清单、非实质实现细节、独立代码审查闭环记录及文档影响评估
ReadWhen: 验收 Resource 模块时；追溯 REQ-0010 实施过程时
Status: Accepted
Owner: MJQ
Created: 2026-12-24
Updated: 2026-12-24
Related: REQ-0010, PROP-0010, ADR-0009
---

# Resource 模块开发报告

## 1. 完成情况

| 验收标准（`REQ-0010` v2） | 结果 | 证据 |
|---|---|---|
| 1. 需求卡经负责人确认，通过关卡 1 | 满足 | `Work/Requests/REQ-0010-ResourceModule.md`（v2，`Status: Confirmed`，2026-12-23） |
| 2. 方案与第三方评估经异源交叉评审与负责人批准，并转写 `ADR-0009` | 满足 | `PROP-0010` v2（`Approved`，Claude Sonnet 5.5 交叉评审 R01–R22 全闭环）、`PROP-0010-ThirdParty-{StbImage,Cgltf}.md`（`Final`）与 `Docs/Decisions/ADR-0009-ResourceModule.md`（`Approved`） |
| 3. `Source/Resource/` 严守单向 DAG、零隐式全局可变单例、安装树与 DLL 导出表零第三方泄漏 | 满足 | `PUBLIC` 仅 `MJQCore`，`PRIVATE` 仅 `MJQPlatform` + 私有 `stb_image`/`cgltf`；安装树 `0` 泄漏文件；`MJQEngined.dll`/`MJQEngine.dll` 导出表零 `stbi_*`/`cgltf_*` |
| 4. 静态与动态全构型零警告编译（零 `C4251`、零 STL 成员、E1、全 `noexcept`） | 满足 | `windows-msvc` 与 `windows-msvc-shared` × `Debug`/`Release`/`RelWithDebInfo` 共 6 组构型构建通过；`CheckCode.py --all` 退出码 `0` |
| 5. 6 个公共头文件 100% 纯 ASCII、自包含、英文 Doxygen 注释 | 满足 | 字节扫描 `Non-ASCII headers: 0`；`clang-format` 与 `clang-tidy` OK |
| 6. 静态与动态 Catch2 单测、`ConsumerTest`、`CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py --check` 全通过 | 满足 | 详见 [AutomatedTestReport.md](AutomatedTestReport.md)（6 组构型均 67/67 通过，Static/Shared `ConsumerTest OK`） |
| 7. 交付 `Docs/Architecture/Modules/Resource.md`、更新台账与交付报告并通过关卡 4 验收 | 满足 | `Docs/Architecture/Modules/Resource.md`（`Approved`）、`FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md`、`AGENTS.md` 与本交付包已同步更新 |

## 2. 改动内容

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/StbImage/{stb_image.h, LICENSE, CMakeLists.txt, Upstream.md}` | 裁剪入库 `stb_image v2.34`（Commit `21866938dc8288aec83f31bb02e655a0d3847cd7`） |
| 新增 | `ThirdParty/Cgltf/{cgltf.h, LICENSE, CMakeLists.txt, Upstream.md}` | 裁剪入库 `cgltf v1.15`（Tag `v1.15`，Peeled Commit `360db1a95480fe102ae9c69b27c5d101167ff5ba`） |
| 新增 | `Source/Resource/Include/MJQ/Resource/{ResourceError.h, ResourceTypes.h, ResourceHandles.h, ResourceData.h, ResourceManager.h, Resource.h}` | 6 个纯 ASCII、零 `std::span`/STL 成员公共头文件 |
| 新增 | `Source/Resource/Src/{ResourceError.cpp, ResourceInternal.h, ResourceManager.cpp}` | `ResourceManager` 核心、路径拒绝清单、缓存键、槽位合并队列、`retireList` 延迟回收与交换式 `ReloadModel` |
| 新增 | `Source/Resource/Src/Decoders/{ImageDecoder.h, StbImageDecoder.cpp, ModelDecoder.h, CgltfModelDecoder.cpp}` | 私有解码器分发层、`stb_image` 与 `cgltf` 适配器（含左手系/CW 转换与缺省平滑法线） |
| 新增 | `Tests/Resource/{ResourceTestSupport.h, ResourceLifecycleTests.cpp, ResourcePathAndBlobTests.cpp, ResourceImageTests.cpp, ResourceModelTests.cpp, Fixtures/*}` | `TC-01`–`TC-11` 单元测试与真实图片夹具 |
| 修改 | `CMake/Dependencies.cmake` | `block(SCOPE_FOR VARIABLES)` + `SYSTEM` 隔离接入 `stb_image`/`cgltf` |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQResource` / `MJQ::Resource` 目标并合入 `MJQEngine` |
| 修改 | `CMake/PackageConfig.cmake` | 静态导出追加 `MJQResource`；安装 `Source/Resource/Include/` |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/Main.cpp` | 注册 `MJQResourceTests` 并补充 `<MJQ/Resource/Resource.h>` 最小消费验证 |
| 新增 | `Docs/Decisions/ADR-0009-ResourceModule.md`、`Docs/Architecture/Modules/Resource.md` | 正式 ADR（`Approved`）与模块文档（`Draft`，待验收转 `Approved`） |
| 新增 | `Work/Requests/REQ-0010-ResourceModule.md`、`Work/Proposals/PROP-0010*.md`、`Work/Tasks/ResourceModule/*` | 需求、方案、第三方评估附件及实施/任务/测试计划 |

## 3. 与方案的偏差

无实质性偏差（未改变公共 API/ABI、模块职责/依赖或验收标准）。

**内部非实质实现细节**：
- 实施核实 `cgltf v1.15` 不支持 `static` 宏，符号隔离以动态库 `MJQEngine[d].dll` 导出表零 `cgltf_*` 符号为硬性门槛（已核验通过）。
- `MJQResource` 目标骨架随首批源文件在 T02 接入（因 T01 允许范围不含 `Source/Resource/**`）。

## 4. 独立代码审查与整改记录

- **多轮独立审查历程**：
  - 第 1–3 轮独立审查（中转文件记录）：修复了 `R01`–`R05`、`R12`–`R14` 与 `R17`–`R18`（含同一图片跨 sRGB/线性槽位容量、重复缓存槽 retire 预留、`Unload*` Doxygen 错误契约及回滚错误传播）。
  - Grok 独立复审：结论为**修改后通过**，提出建议项 `R20`–`R21` 与参考项 `R22`。
  - 本会话独立代码审查：发现 **1 项必须修改 `R20`**（`CgltfModelDecoder.cpp` 在索引翻转前调用 `ComputeSmoothNormals`，导致缺省 `NORMAL` 朝向完全反了，且 `TC-09` 仅弱断言长度）及建议项 `R21`（`RecycleDrainedSlots` 在自旋锁内全表扫描并扩容）。
- **最终综合修复（2026-12-24，已全部复测通过）**：
  1. `CgltfModelDecoder.cpp`：将索引翻转 `(i0, i1, i2) → (i0, i2, i1)` 移至 `ComputeSmoothNormals` 调用之前；`ResourceModelTests.cpp` 补充方向强断言（`std::fabs(n0.x) < 1e-4F`、`n0.y < -0.7F`、`n0.z < -0.7F`）。
  2. `ResourceManager.cpp`：`RecycleDrainedSlots` 仅在 `eventLock` 内读取 `slot.pendingQueued`，将 `EnsureRetireCapacity`/`PushRetire`/回收移出锁外。
  3. `ResourceManager.cpp`：`ReleaseImageSlotRef` 新增 `expectedGeneration` 参数并经 `FindLiveSlot` 核对世代；`ModelTextureBinding` 同步记录 `generation`。
  4. `ResourceManager.cpp`：`ReloadModelAsset`/`UnloadModel` 在完成不可逆状态提交后，对已预留容量的依赖释放改用 `MJQ_ASSERT` 并返回 `Ok()`，避免违反失败保留旧数据的公共契约。
  5. `ResourceModelTests.cpp`：`dup.gltf` 用例补充 `ReloadModel` 更换为 `other.png` 的回归断言。
- 临时中转文件 `Work/Tasks/ResourceModule/.CodeReview-ResourceModule.md` 已于收尾时删除。

## 5. 文档影响评估

- **已更新**：
  - `Docs/Architecture/Modules/Resource.md`（状态已由 `Draft` 改为 `Approved`）；
  - `Docs/Project/FeatureCapabilities.md`（将 `Resource` 更新为“已实现”）；
  - `Docs/Project/Glossary.md`（补齐 `ResourceManager`、`ResourceHandle`、`ResourceEvent` 等词条）；
  - `Docs/Project/TechDebt.md`（登记 `TD-0002` 与 `TD-0003`）；
  - `AGENTS.md`（更新当前阶段、当前任务为 `REQ-0011` 及自动文档索引）。

## 6. 遗留问题与已知限制

1. 无 `TANGENT` 的 glTF 网格暂以 `(1, 0, 0, 1)` 占位，后续 `Renderer` 接入法线贴图时需使用 MikkTSpace 或片元导数切线。
2. 1.0 `DrainEvents` 采用 `std::atomic_flag` 自旋锁，未来引入后台异步加载工作线程时须评估升级为 `std::mutex` 或无锁结构。
3. retire 扩容 OOM 回滚与 `generation` 耗尽目前无故障注入分配器自动化用例，以按槽计数、先预留再改状态及退役检查代码作为审查证据。
4. `ResourceManager.cpp` 单文件偏长（约 2,960 行），后续扩展新资产格式时可酌情拆分。

## 7. 其他交付物

- 自动测试报告：[AutomatedTestReport.md](AutomatedTestReport.md)
- 人工测试说明：不适用（纯 CPU 资产层，无 UI / GPU 行为）
- 截图 / 性能报告：不适用

## 验收结论（负责人）

- **结论**：通过
- **日期**：2026-12-24
- **意见**：验收通过，同步更新台账并授予 L3 权限提交推送；下一需求为 `REQ-0011`（Scene 模块设计与实现）。
