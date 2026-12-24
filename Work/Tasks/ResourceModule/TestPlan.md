---
Title: Resource 模块 测试计划
Summary: 定义 REQ-0010 Resource 模块的自动化单元测试、消费端验证、符号隔离核验与通过标准
ReadWhen: 编写或执行本功能的测试时
Status: Active
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0010, PROP-0010, ADR-0009
---

# Resource 模块 测试计划

## 1. 测试范围

对应 `REQ-0010` v2 第 4 节验收标准第 3～6 条，以及 `PROP-0010` v2 第 7 节与 `ADR-0009` 全部契约。

## 2. 自动化测试（AI 独立完成）

| 用例 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| TC-01 生命周期与移动语义 | 单元 | `Create`/`Shutdown`、禁拷贝、可 `noexcept` 移动、`Shutdown()` 后调用返回 `NotInitialized` | AC-4, AC-6 |
| TC-02 路径规范化与拒绝清单 | 单元 | 拒绝绝对路径、`C:foo` 盘符相对、UNC、`..` 越界、保留设备名（`NUL`/`CON` 等）、尾随点/空格、`%20` 解码与绝对 URL（返回 `PathEscapeDenied`/`InvalidPath`） | AC-6 |
| TC-03 Blob 与 Shader 加载 | 单元 | 原始字节块读取、`.glsl/.vert/.frag/.comp/.spv/.dxil` 扩展名推断、`stageHint` 覆盖、不支持扩展名返回 `UnsupportedFormat`、超限文件 `Stat` 预检返回 `AssetTooLarge` | AC-6 |
| TC-04 缓存去重、引用计数与防下溢 | 单元 | 同路径多次 `Load*` 递增 `refCount` 与 `cacheHitCount`；`AddRef` 行为；归零后旧世代访问与重复 `Unload` 均返回 `InvalidHandle` 不下溢 | AC-6 |
| TC-05 延迟回收 `retireList` 与世代退役 | 单元 | `Unload`/`Reload` 后旧缓冲保留至 `FlushRetired()`/`Shutdown()`；模拟 `generation` 耗尽后槽位永久退役并计入 `retiredSlotCount` | AC-6 |
| TC-06 槽位合并事件队列 | 单元 | `Loaded`/`Reloaded`/`Unloaded` 事件顺序；`Loaded/Reloaded → Unloaded` 合并；大量快速变更绝不溢出丢事件；`DrainEvents(out, cap)` 分批出队 | AC-6 |
| TC-07 图片解码与格式规整 | 资源加载 | PNG/JPEG/BMP/TGA 真实夹具解码、top-down 行序校验、紧密 `rowPitchBytes == width * channels`、16 位降 8 位、`forceRgba=true` 与 `forceRgba=false`（含 3 通道自动补 Alpha=255 升 `RGBA8`） | AC-6 |
| TC-08 图片缓存键与内嵌限制 | 单元 | 同一图片不同 `forceRgba`/`srgb` 选项不冲突、返回独立句柄与正确 `isSrgb`/`format`；内嵌图片单独调用 `ReloadImage` 返回 `InvalidArgument` | AC-6 |
| TC-09 glTF 2.0 `.gltf`/`.glb` 解析与左手转换 | 资源加载 | 外部 `.bin`/纹理 + `data:` URI + `.glb` 内嵌 `buffer_view` 纹理；位置/法线/切线/矩阵 $M'=SMS$/索引 `(i0,i2,i1)` CW 绕序/UV 不翻转；父先于子拓扑序；负缩放 `hasNegativeScale == true`；稀疏 `accessor`；缺省平滑法线/切线/UV/索引兜底 | AC-6 |
| TC-10 glTF 拒绝矩阵与损坏防护 | 资源加载 | `extensionsRequired` 不支持扩展、非 `TRIANGLES` 图元（点/线/条带/扇）、截断 `.glb`/错误对齐、损坏图片与超大头预检均安全返回错误码且零内存泄漏 | AC-6 |
| TC-11 `ReloadModel` 交换式提交 | 集成 | `ReloadModel` 增删纹理依赖时不断开未变纹理引用、旧依赖释放、句柄不变与 `contentVersion` 递增；Reload 目标文件损坏时保留旧数据与旧依赖 | AC-6 |
| TC-12 静态/动态全构型 ABI 与导出检查 | 集成 | `windows-msvc` 与 `windows-msvc-shared` Debug/Release/RelWithDebInfo 零警告构建与 `ctest` 全通过；`Tests/ConsumerTest` 通过；安装树零 `stb_image`/`cgltf` 头；`dumpbin /EXPORTS` 确认 `MJQEngine[d].dll` 零 `stbi_*`/`cgltf_*` 符号 | AC-3, AC-4, AC-6 |
| TC-13 静态检查与文档门禁 | 门禁 | `Scripts/CheckCode.py --all`、`Scripts/CheckDocs.py`、`Scripts/GenerateDocIndex.py --check` 全部通过；公共头文件 100% 纯 ASCII 核验 | AC-5, AC-6 |

## 3. 自动化辅助测试（AI 执行并分析）

不涉及 GPU 渲染画面比对（`Resource` 为纯 CPU 模块）；运行期间检查零异常退出、零断言触发与零泄漏告警日志。

## 4. 人工测试（负责人）

无强制视觉/交互人工测试；负责人仅需在关卡 4 复核自动化测试报告、独立代码审查闭环记录及 `Docs/Architecture/Modules/Resource.md` 契约完整性。

## 5. 性能测试

1.0 无硬性吞吐量目标，重点保证：同路径缓存命中均摊 O(1)、`Stat` 与 `stbi_info_from_memory` 预检拦截超大输入不引发 OOM。

## 6. 测试环境

- Windows 10/11 x64，Visual Studio 2022（MSVC 14.44+），CMake ≥ 3.27，Ninja Multi-Config。
- 预设：`windows-msvc`（静态）与 `windows-msvc-shared`（单聚合动态库），构型：`Debug`、`Release`、`RelWithDebInfo`。
- Python `.venv`（运行 `CheckCode.py`、`CheckDocs.py`、`GenerateDocIndex.py`）。
