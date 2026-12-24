---
Title: Resource 模块 任务列表
Summary: REQ-0010 Resource 模块实施任务拆分（T01–T07）、依赖关系、允许修改范围与当前进度
ReadWhen: 实施本功能时；中断后恢复工作时
Status: Active
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-24
Related: REQ-0010, PROP-0010, ADR-0009
---

# Resource 模块 任务列表

> 每完成一个任务，立即更新状态。任务状态取值：`Todo`、`InProgress`、`Blocked`、`Done`。
> 关卡 3 已授予 L2 权限，按 T01 → T07 顺序实施。

## 总览

| ID | 任务 | 依赖 | 状态 |
|---|---|---|---|
| T01 | 第三方库裁剪入库（`stb_image`、`cgltf`）与 CMake 隔离 | 关卡 3 授权 | Done |
| T02 | 公共头文件（6 个）与 `ResourceError` 实现 | T01 | Done |
| T03 | `ResourceManager` 核心、路径安全、槽位合并队列、`retireList` 与 Blob/Shader 加载 | T02 | Done |
| T04 | 图片解码器（`StbImageDecoder`）与图片缓存键/通道规整 | T03 | Done |
| T05 | glTF 2.0 模型解码器（`CgltfModelDecoder`）、左手系转换与交换式 Reload | T04 | Done |
| T06 | Catch2 单元测试、测试资产夹具、`ConsumerTest` 与全门禁验证 | T05 | Done |
| T07 | 独立代码审查整改闭环、交付报告与 `Docs/`/`AGENTS.md` 同步 | T06 | Done |

## 任务详情

### T01 第三方库裁剪入库（`stb_image`、`cgltf`）与 CMake 隔离

- **输入**：`ADR-0009`、`PROP-0010-ThirdParty-StbImage.md`、`PROP-0010-ThirdParty-Cgltf.md`。
- **输出**：`ThirdParty/StbImage/`、`ThirdParty/Cgltf/` 与可配置的 `MJQResource` CMake 目标骨架。
- **允许修改的文件**：`ThirdParty/StbImage/**`、`ThirdParty/Cgltf/**`、`CMake/Dependencies.cmake`、`Source/CMakeLists.txt`、`CMake/PackageConfig.cmake`。
- **验收标准**：`Upstream.md` 精确记录实核 Commit SHA、原始与 LF 规范化哈希；`block(SCOPE_FOR VARIABLES)` + `SYSTEM` 隔离到位；`ThirdParty/` 总量约 `4.87 MB`。
- **备注**：已实核 `cgltf v1.15` **不支持** `static` 宏；符号隔离以动态库导出表零 `cgltf_*` 为硬门槛。`MJQResource` CMake 目标骨架改在 T02 随首批 `Source/Resource/` 源文件一并接入（T01 允许范围不含 `Source/Resource/**`，无法单独形成可配置目标）。

### T02 公共头文件（6 个）与 `ResourceError` 实现

- **输入**：`ADR-0009` 第 5 节、`PROP-0010` v2 第 6.1–6.2 节。
- **输出**：6 个纯 ASCII 公共头文件与 `ResourceError.cpp`。
- **允许修改的文件**：`Source/Resource/Include/MJQ/Resource/**`、`Source/Resource/Src/ResourceError.cpp`。
- **验收标准**：100% 纯 ASCII、自包含、零 `std::span` 成员、零 `C4251`、完整英文 Doxygen 注释、`sizeof(ModelVertex) == 48` 静态断言。
- **备注**：无。

### T03 `ResourceManager` 核心、路径安全、槽位合并队列、`retireList` 与 Blob/Shader 加载

- **输入**：T02 产出、`Platform/FileSystem.h`、`Core/Handle.h`。
- **输出**：`ResourceInternal.h`、`ResourceManager.cpp`（支持 `Create`/`Shutdown`/移动、`LoadBlob`/`LoadShader`/`Reload*`/`Unload*`/`AddRef`/`Get*`/`DrainEvents`/`FlushRetired`/`GetStats`）。
- **允许修改的文件**：`Source/Resource/Src/ResourceInternal.h`、`Source/Resource/Src/ResourceManager.cpp`。
- **验收标准**：路径拒绝清单完整生效；`Stat` 预检文件大小；槽位合并事件队列绝不溢出；`retireList` 延迟回收；世代耗尽永久退役槽位；`Shutdown()` 后调用返回 `NotInitialized`。
- **备注**：无。

### T04 图片解码器（`StbImageDecoder`）与图片缓存键/通道规整

- **输入**：T03 产出、`ThirdParty/StbImage/`。
- **输出**：`ImageDecoder.h`、`StbImageDecoder.cpp` 及 `ResourceManager.cpp` 图片路径接入。
- **允许修改的文件**：`Source/Resource/Src/Decoders/ImageDecoder.h`、`Source/Resource/Src/Decoders/StbImageDecoder.cpp`、`Source/Resource/Src/ResourceManager.cpp`。
- **验收标准**：`STB_IMAGE_STATIC`/`STBI_NO_STDIO`/`STBI_ONLY_{PNG,JPEG,BMP,TGA}`；禁调 `stb` 全局状态函数；`stbi_info_from_memory` 预检宽高/像素上限；缓存键含 `rgba`/`srgb`；3 通道自动补 Alpha 升 `RGBA8`；内嵌图片拒绝单独 `ReloadImage`。
- **备注**：无。

### T05 glTF 2.0 模型解码器（`CgltfModelDecoder`）、左手系转换与交换式 Reload

- **输入**：T04 产出、`ThirdParty/Cgltf/`。
- **输出**：`ModelDecoder.h`、`CgltfModelDecoder.cpp` 及 `ResourceManager.cpp` 模型路径接入。
- **允许修改的文件**：`Source/Resource/Src/Decoders/ModelDecoder.h`、`Source/Resource/Src/Decoders/CgltfModelDecoder.cpp`、`Source/Resource/Src/ResourceManager.cpp`。
- **验收标准**：`cgltf_options.memory`/`file` 回调桥接与 `%XX` 解码；`cgltf_validate`；glTF 特性支持/忽略/拒绝矩阵；左手系与 CW 绕序转换 + `hasNegativeScale`；面积加权平滑法线兜底；`ReloadModel` 交换式依赖提交。
- **备注**：无。

### T06 Catch2 单元测试、`ConsumerTest` 与全门禁验证

- **输入**：T05 产出、`TestPlan.md`。
- **输出**：`Tests/Resource/**` 与更新后的 `Tests/ConsumerTest/`，全部自动化验证通过记录。
- **允许修改的文件**：`Tests/Resource/**`、`Tests/CMakeLists.txt`、`Tests/ConsumerTest/**`。
- **验收标准**：`windows-msvc` 与 `windows-msvc-shared` Debug/Release/RelWithDebInfo 零警告构建与 `ctest` 全通过；`ConsumerTest` 通过；`CheckCode.py --all` 通过；安装树零第三方头、`MJQEngine[d].dll` 导出表零 `stbi_*`/`cgltf_*` 符号。
- **备注**：已实跑 6 组构型构建与 `ctest`（每组 66/66）、`ConsumerTest`（Static/Shared × Debug/Release）、`dumpbin /EXPORTS`、安装树扫描、公共头 ASCII、`CheckCode.py --all --jobs 4`、`CheckDocs.py` 与 `GenerateDocIndex.py --check`，全部通过。本机 Catch2 POST_BUILD discovery 偶发“拒绝访问”，以重试构建规避，未改测试发现机制。

### T07 独立代码审查整改闭环、交付报告与 `Docs/`/`AGENTS.md` 同步

- **输入**：T06 全部通过证据。
- **输出**：独立新会话/异源模型七维度审查闭环记录、`Work/Deliveries/ResourceModule/`、`Docs/Architecture/Modules/Resource.md`、更新后的 `FeatureCapabilities.md`/`Glossary.md`/`TechDebt.md`/`AGENTS.md`。
- **允许修改的文件**：`Work/Deliveries/ResourceModule/**`、`Docs/Architecture/Modules/Resource.md`、`Docs/Project/{FeatureCapabilities.md, Glossary.md, TechDebt.md}`、`AGENTS.md`。
- **验收标准**：所有“必须修改”清零并复核通过；`CheckDocs.py` 与 `GenerateDocIndex.py --check` 零错误；提交关卡 4 负责人验收。
- **备注**：第 1 轮不通过（R01–R05）已整改。第 2 轮不通过（R12–R14）已整改。第 3 轮不通过（R17–R18）已整改。Grok 独立复审结论为修改后通过（R20–R22）；本会话独立代码审查发现必须修改 R20（缺省平滑法线朝向翻转）及建议修改 R21（自旋锁临界区）。已完成综合修复（修复缺省平滑法线索引翻转顺序、补方向强断言、缩小 `eventLock` 临界区、`ReleaseImageSlotRef` 核对手柄世代、不可逆提交后不再把已预留内部释放错误映射为公共失败、补充 `dup.gltf` `ReloadModel` 回归用例）。已删除 `.CodeReview-ResourceModule.md`，产出 `Docs/Architecture/Modules/Resource.md` 与 `Work/Deliveries/ResourceModule/{DevelopmentReport.md, AutomatedTestReport.md}`，等待关卡 4 负责人验收。
