---
Title: Resource 模块 实施计划
Summary: 按 ADR-0009 实施 Layer 2 MJQResource 模块（stb_image/cgltf 裁剪隔离、6 个公共头、槽位合并事件队列、延迟回收、图片与 glTF 2.0 解码器、测试与交付）
ReadWhen: 实施本功能时；中断后恢复工作时
Status: Active
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0010, PROP-0010, ADR-0009
---

# Resource 模块 实施计划

## 1. 依据

- **需求**：`REQ-0010`（版本 2，`Confirmed`）
- **方案**：`PROP-0010`（版本 2，`Approved`）
- **决策**：`ADR-0009`（`Approved`）
- **授权**：**关卡 3 已确认**（2026-12-23 授予 L2 开发权限；允许修改范围以第 3 节与 `TaskList.md` 为准）。

## 2. 实施步骤

具体任务输入、输出、依赖与允许修改的文件范围见 [TaskList.md](TaskList.md)：

1. **T01 第三方库裁剪入库与 CMake 隔离**：将实核版 `stb_image v2.34` 与 `cgltf v1.15` 裁剪入库至 `ThirdParty/StbImage/`、`ThirdParty/Cgltf/`（含 `LICENSE`、`CMakeLists.txt`、`Upstream.md`），在 `CMake/Dependencies.cmake` 完成变量与 `SYSTEM` 隔离，接入 `Source/CMakeLists.txt` 与 `CMake/PackageConfig.cmake`。
2. **T02 公共头文件与错误映射**：新增 `Source/Resource/Include/MJQ/Resource/` 下 6 个纯 ASCII、零 STL 成员的公共头文件及 `Source/Resource/Src/ResourceError.cpp`。
3. **T03 `ResourceManager` 核心与 Blob/Shader 加载**：实现路径安全规范化与拒绝清单、缓存键哈希表、64 位世代池与退役机制、显式引用计数（`AddRef`/防下溢）、槽位合并事件队列、`retireList` 延迟回收、`FlushRetired()` 及 `LoadBlob`/`LoadShader`（含扩展名推断）。
4. **T04 图片解码器（`StbImageDecoder`）**：实现私有 `ImageDecoder` 分发接口与 `StbImageDecoder.cpp`（`STB_IMAGE_STATIC`/`STBI_NO_STDIO`/`STBI_ONLY_{PNG,JPEG,BMP,TGA}`、像素上限预检、top-down 紧密排列、3 通道自动补 Alpha 升 `RGBA8`、16 位降 8 位、拷贝至 `Core::Allocator` 缓冲后释放），接入 `LoadImage`/`ReloadImage`/`UnloadImage`（含内嵌图片拒绝单独重载）。
5. **T05 glTF 2.0 模型解码器（`CgltfModelDecoder`）**：实现私有 `ModelDecoder` 分发接口与 `CgltfModelDecoder.cpp`（`memory`/`file` 回调桥接、路径安全与 `%XX` 解码、`cgltf_validate`、特性支持/忽略/拒绝矩阵、左手系与 CW 绕序转换、负缩放 `hasNegativeScale`、面积加权平滑法线兜底、内嵌/外部纹理依赖与 `ReloadModel` 交换式提交）。
6. **T06 单元测试、`ConsumerTest` 与全门禁验证**：编写 `Tests/Resource/` 全部 Catch2 用例与小型测试资产夹具，更新 `Tests/ConsumerTest/`，执行 `windows-msvc` 与 `windows-msvc-shared` 全构型构建与 `ctest`、`CheckCode.py --all`、安装树零第三方头与 `MJQEngine[d].dll` 导出表零 `stbi_*`/`cgltf_*` 符号检查。
7. **T07 独立代码审查与交付归档**：经负责人同意后发起异源模型/独立新会话七维度代码审查并完成整改闭环，交付 `Work/Deliveries/ResourceModule/`、`Docs/Architecture/Modules/Resource.md`，同步更新 `FeatureCapabilities.md`、`Glossary.md`、`TechDebt.md` 与 `AGENTS.md`。

## 3. 修改范围

| 类型 | 路径 | 说明 |
|---|---|---|
| 新增 | `ThirdParty/StbImage/{stb_image.h, LICENSE, CMakeLists.txt, Upstream.md}` | 裁剪入库 `stb_image v2.34` |
| 新增 | `ThirdParty/Cgltf/{cgltf.h, LICENSE, CMakeLists.txt, Upstream.md}` | 裁剪入库 `cgltf v1.15` |
| 新增 | `Source/Resource/Include/MJQ/Resource/{ResourceError.h, ResourceTypes.h, ResourceHandles.h, ResourceData.h, ResourceManager.h, Resource.h}` | Layer 2 `Resource` 公共 API（6 个纯 ASCII 头文件） |
| 新增 | `Source/Resource/Src/{ResourceError.cpp, ResourceInternal.h, ResourceManager.cpp}` | 资源管理器核心、槽位合并队列与延迟回收 |
| 新增 | `Source/Resource/Src/Decoders/{ImageDecoder.h, StbImageDecoder.cpp, ModelDecoder.h, CgltfModelDecoder.cpp}` | 私有可插拔解码器分发层与 1.0 实现 |
| 新增 | `Tests/Resource/**` | Catch2 单元测试与小型测试资产夹具 |
| 修改 | `CMake/Dependencies.cmake` | 隔离接入 `stb_image` 与 `cgltf` |
| 修改 | `Source/CMakeLists.txt` | 新增 `MJQResource` / `MJQ::Resource` 目标并合入 `MJQEngine` |
| 修改 | `CMake/PackageConfig.cmake` | 保持 `MJQ::Engine` 唯一对外安装入口并包含 `MJQ/Resource` 头文件安装 |
| 修改 | `Tests/CMakeLists.txt`、`Tests/ConsumerTest/` | 注册 `Tests/Resource/` 并补充最小消费验证 |
| 新增 | `Docs/Architecture/Modules/Resource.md`、`Work/Deliveries/ResourceModule/**` | 交付时编写（验收通过后生效） |
| 修改 | `Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`、`AGENTS.md` | 验收通过后同步台账与文档索引 |

不在此表中的文件不得修改；确需修改时，先停下来说明原因。

## 4. 接口变化

新增 Layer 2 `MJQ::Resource` 公共 API（6 个头文件，全部 `noexcept`、零 `C4251`、零 `std::span` 成员），详见 `ADR-0009` 与 `PROP-0010` v2 第 6.1–6.3 节。**不修改** `Core`/`Platform`/`RHI`/`Debug` 已有公共 API 或 ABI。

## 5. 测试

详细测试用例与通过标准见 [TestPlan.md](TestPlan.md)。

## 6. 风险与回退

- **第三方编译警告或符号泄漏**：`SYSTEM` + `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 局部隔离；动态库导出表自动化核验 `stbi_*`/`cgltf_*` 为 0；如发现导出泄漏立即排查宏配置。
- **glTF 边界复杂或测试夹具失效**：以最小手写/确定性生成的 `.gltf`/`.glb` 覆盖核心矩阵与绕序；发现 `ADR-0009` 假设与现实不符时立即停止并上报负责人。
- **回退**：因本任务仅新增 `Source/Resource/`、`ThirdParty/{StbImage,Cgltf}/` 与 `Tests/Resource/` 且未修改下层模块公共 API，未提交前可安全通过定点回退恢复基线（严禁影响非本任务已有改动）。

## 7. 文档影响预估

- 交付时新增：`Docs/Architecture/Modules/Resource.md`、`Work/Deliveries/ResourceModule/{DevelopmentReport.md, AutomatedTestReport.md}`。
- 验收通过后更新：`Docs/Project/FeatureCapabilities.md`、`Docs/Project/Glossary.md`、`Docs/Project/TechDebt.md`（记录无 `TANGENT` 缺省占位与自旋锁异步演进等技术债）、`AGENTS.md`（自动文档索引与当前任务）。
