---
Title: 技术债务台账
Summary: 登记 MJQEngine 已识别的技术债务、遗留风险与阶段性待复核事项
ReadWhen: 验收后记录遗留问题、规划重构或阶段 3 打包前复核已知待办时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2027-01-01
Related: ../Project/ProjectOverview.md, ../Standards/DocumentationRules.md, ADR-0001, ADR-0009, ADR-0011, ADR-0013, ADR-0015
---

# MJQEngine 技术债务台账

> 本台账依据 [DocumentationRules.md](../Standards/DocumentationRules.md) 第 4.3 节与第 7 节维护：仅记录真实存在的技术债务、已知缺口或明确约定在后续阶段复核的事项。已批准决策中的正常权衡差异（如 `ADR-0003` 第 6 节说明的 PR 2 组与 `main` 6 组覆盖差异）不属于未完成债务，不在此重复登记。

## 1. 登记格式

| 编号 | 登记日期 | 来源 | 所属模块 / 范围 | 问题描述 | 预期处理时机 | 状态 |
|---|---|---|---|---|---|---|
| TD-0001 | YYYY-MM-DD | ADR / 交付报告 | | | | 待处理 / 处理中 / 已解决 |

## 2. 当前记录

| 编号 | 登记日期 | 来源 | 所属模块 / 范围 | 问题描述 | 预期处理时机 | 状态 |
|---|---|---|---|---|---|---|
| TD-0001 | 2026-12-17 | `ADR-0001` §6 | `CMake/` / `SDK` | 静态 SDK 模式下后续新增私有第三方库时，须复核 `MJQEngineConfig.cmake` 对传递链接依赖的导出合并及 `ThirdPartyNotices` 汇总生成（已于 2026-12-31 随 `REQ-0014` / `ADR-0013` 完成静态导出传递依赖复核，由 `Scripts/PackageSdk.py` 生成含 4 个运行时库及官方完整 Apache-2.0 正文的 `ThirdPartyNotices.txt` 并完成双形态隔离验证） | 阶段 3（1.0 发布与 SDK 打包） | 已解决 |
| TD-0002 | 2026-12-24 | `ADR-0009` / `Resource` | `Source/Resource` / `Renderer` | 无 `TANGENT` 的 glTF 网格暂以 `(1, 0, 0, 1)` 占位，后续 `Renderer` 接入法线贴图时需使用 MikkTSpace 或片元导数切线（已于 2026-12-27 随 `REQ-0012` / `ADR-0011` 以全顶点 `(1, 0, 0, 1)` 哨兵 + 片元偏导切线闭环） | 阶段 2（`Renderer` 模块） | 已解决 |
| TD-0003 | 2026-12-24 | `ADR-0009` / `Resource` | `Source/Resource` | 1.0 `ResourceManager::DrainEvents` 采用 `std::atomic_flag` 自旋锁，未来引入后台异步加载工作线程时需评估升级为 `std::mutex` 或无锁结构 | 阶段 4（多线程与异步资源加载） | 待处理 |
| TD-0004 | 2026-12-27 | `REQ-0012` 交付报告 | `Source/RHI` / `Tests/RHI` | 既有 `RHI.RenderPassAndReadback` 在 8×8 离屏目标中心采样 `LineList` 水平绿线失败（`Tests/RHI/RhiOpenGLTests.cpp(118)`），需复核不同 GPU 驱动下的 1px 线段光栅化采样约定（已于 2026-12-31 将 8×8 离屏水平线段由边界 `y=0.0` 调整至 OpenGL 第 3 行像素中心 `y=-0.125` / `y_win=3.5`（经 `ReadbackTexture` 垂直翻转后确定对应第 4 行），消除跨 GPU 驱动菱形退出规则边界歧义并验证静态/共享全量 `ctest` 通过） | 后续 RHI 维护或阶段 3 发布前 | 已解决 |
| TD-0005 | 2027-01-01 | `ADR-0015` / `REQ-0016` 交付报告 | `Source/Renderer` | 1.1 期轻量 `Render Graph` 仅支持整资源粒度状态跟踪（`kAllMipLevels`/`kAllArrayLayers`/`kWholeBufferSize`），接入 `v1.1` CSM 多层阴影或 IBL 逐面/逐 mip 前须扩展 `(mip, layer)` 粒度跟踪；另 `ForwardPipeline` 的 `End()`/`Submit()` 失败回滚分支暂无端到端故障注入测试（可选后续补齐） | `v1.1` CSM / IBL 接入前 | 待处理 |
