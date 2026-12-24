---
Title: cgltf 第三方库评估
Summary: 基于官方一手实核数据评估引入 cgltf v1.15 单头文件纯 C99 glTF 2.0 解析库的可行性、许可证、替代品对比与零导出符号隔离策略
ReadWhen: 审批 PROP-0010 引入 cgltf 时；后续扩展 OBJ/FBX 或升级/替换 glTF 解析库时
Status: Final
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0010, PROP-0010, ADR-0001, ADR-0004, ../../Docs/Standards/ThirdPartyPolicy.md
---

# cgltf 第三方库评估

> 本评估作为 [PROP-0010](PROP-0010-ResourceModule.md) 的附件，随方案一起审批；存放于 `Work/Proposals/PROP-0010-ThirdParty-Cgltf.md`，接入要求详见 `Docs/Standards/ThirdPartyPolicy.md`。

## 1. 用途

为 MJQEngine Layer 2 `Resource` 模块提供 **glTF 2.0（`.gltf` + `.glb`）** 的 CPU 侧解析能力，挂接在 `Source/Resource/Src/Decoders/` 内部可插拔 `ModelDecoder` 分发层下，提取顶点/索引/子网格/材质/节点层级及内嵌或外部纹理引用。

**为什么不自研**：glTF 2.0 包含 JSON 结构、Base64 数据 URI、GLB 二进制块对齐、稀疏 accessor、材质扩展及规范校验逻辑。手写完整解析器易错且重复造轮子；Google Filament `gltfio` 等成熟引擎均直接选用 `cgltf` 作为 glTF 2.0 解析底座。

## 2. 基本信息

以下版本、Tag、Commit SHA、归档大小与 SHA-256 均为 2026-12-23 通过 `git ls-remote` 与下载官方归档/文件实核的**事实（Fact）**：

| 项目 | 内容 |
|---|---|
| 名称与仓库地址 | `cgltf`（`https://github.com/jkuhlmann/cgltf`） |
| 建议版本（官方实核 Tag / Commit SHA / 归档 SHA-256） | Tag **`v1.15`**（annotated tag `bbeb5b0b070ddacddac6852fb72143eb68454937`），Peeled Commit SHA：**`360db1a95480fe102ae9c69b27c5d101167ff5ba`**。<br>- 官方源码归档 `v1.15.zip`：**`52,799` 字节（约 `51.6 KB`）**，SHA-256：**`A2F5F6DB978FD269A107E9284F4A7BAC5D1132CD7CC5E6464E60C8AFF81001D1`**<br>- 单头文件 `cgltf.h`：**`202,865` 字节（约 `198.1 KB`）**，SHA-256：**`E378A21C084BF1F288BB799DE827BB26906EFB024255F1ECF1705EA13F11C6EC`** |
| 许可证 | **MIT License** |
| 语言与标准 | 纯 C99（MSVC/Clang/GCC 均原生兼容），零 C++ 异常与 RTTI（100% 兼容 `ADR-0002` E1） |
| 体积 | 入库仅包含 `cgltf.h`、`LICENSE`、最小 `CMakeLists.txt` 与 `Upstream.md`，合计约 **`0.20 MB`**（不足 `ADR-0001` 单库 `15 MB` 门槛的 `1.4%`） |
| 依赖 | **零第三方依赖**（仅包含标准 C 头） |
| 维护状况 | 稳定活跃（2025 年 2 月发布 `v1.15`），被 Google Filament 等引擎生产环境使用 |
| 平台支持 | Windows / Linux / macOS 全平台 |

## 3. 许可证检查

- **是否允许以 SDK 形式分发**：**是**。MIT 许可允许商业闭源、静态链接、动态链接及引擎 SDK 再分发。
- **分发时的义务**：保留 `ThirdParty/Cgltf/LICENSE` 并在阶段 3 打包时统一汇总至 SDK `ThirdPartyNotices`。
- **是否为 GPL 类许可证**：**否**（完全无传染性）。

## 4. 替代品对比

| 库 | 许可证 | 优点 | 缺点 |
|---|---|---|---|
| **`cgltf v1.15`**（推荐） | MIT | 单头文件极轻量（`0.20 MB`），零外部依赖，纯 C99 100% 兼容 E1；原生提供 `memory` 分配器与 `file` 读取回调（无缝对接 `Core::Allocator` 与 `Platform::FileSystem`）及 `cgltf_validate` 规范校验 | 仅解析 glTF 2.0（后续 OBJ/FBX 需在 `ModelDecoder` 注册表按需挂接 `fast_obj`/`ufbx`）；不自带法线/切线生成等后处理 |
| **`fastgltf v1.0.3`** | MIT | 解析吞吐量极高，C++20 接口现代 | 需额外引入 `simdjson` 与 `simdutf`（共 3 个第三方库），维护与评估成本高；1.0 场景下收益不突出 |
| **`tinygltf`** | MIT | API 较直观，自带文档丰富 | 依赖 `nlohmann/json` 且默认捆绑 `stb_image`，容易引起依赖重复与体积膨胀 |
| **`Assimp v6.x`** | BSD-3-Clause | 开箱支持 40+ 模型格式与丰富后处理 | **广泛依赖 C++ 异常与 RTTI，与 E1 冲突**；体量常 > 15 MB 触发 `ADR-0001` 重评；编译耗时与 DLL 体积膨胀明显 |

## 5. 集成方式

- **裁剪与入库**：仅从官方 `v1.15` 归档提取 `cgltf.h` 与 `LICENSE` 至 `ThirdParty/Cgltf/`，配最小 `CMakeLists.txt`（`INTERFACE` 目标 `cgltf` 暴露 `SYSTEM` 头路径）与 `Upstream.md`（记录 Tag、Commit SHA、原始与 LF 规范化后哈希）。
- **CMake 隔离**：在 `CMake/Dependencies.cmake` 的 `if(NOT TARGET cgltf)` + `block(SCOPE_FOR VARIABLES)` 内设置 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 后调用 `add_subdirectory(... SYSTEM)`。
- **封装与回调桥接**：仅在 `Source/Resource/Src/Decoders/CgltfModelDecoder.cpp` 内定义 `CGLTF_IMPLEMENTATION` 并编译（响应交叉评审 R13：`cgltf` 未加 `dllexport`，其函数为**未导出的外部符号**而非内部链接；动态库 `MJQEngine[d].dll` 导出表零 `cgltf_*` 符号为硬性验收门槛，静态库构型中符号留存于 `MJQResource.lib` 内，实施期可进一步核实 `v1.15` 是否支持 `static` 宏收窄）：
  - 通过 `cgltf_options.memory` 将内部分配桥接至 `Core::Allocator`（并统计分配/防止泄漏）；
  - 通过 `cgltf_options.file` 将外部 `.bin` 缓冲读取桥接至 `Platform::FileSystem` + 虚拟路径安全校验（拦截绝对路径与 `..` 目录穿越）；
  - 解析后强制调用 `cgltf_validate(data)` 校验缓冲与索引边界。
- **零泄漏约束**：严禁在 `Source/Resource/Include/MJQ/Resource/**` 中包含 `cgltf.h`；安装树（`out/i/`）零 `cgltf` 头文件；`MJQEngine[d].dll` 导出表零 `cgltf_*` 符号。

## 6. 风险

1. **外部 URI 路径穿越与畸形索引越界**：通过自定义 `cgltf_options.file.read` 强制经过 `ResourceManager` 虚拟路径安全规范化（拒绝 `..` 越出 `assetRoot`），并通过 `cgltf_validate` 与手动索引范围检查双重防护。
2. **缺少内置后处理（法线/切线/三角化）**：在 `CgltfModelDecoder.cpp` 内实现轻量缺省兜底（无索引生成顺序索引、无 `NORMAL` 生成平直面法线、无 `TANGENT` 填 `(1,0,0,1)`、无 `TEXCOORD_0` 填 `(0,0)`；非三角形图元返回 `UnsupportedFormat`）。
3. **MSVC `/W4 /WX` 警告隔离**：仅在 `CgltfModelDecoder.cpp` 中经 `SYSTEM` 路径引入，必要时在 `#include <cgltf.h>` 局部前后使用 `#pragma warning(push/pop)` 屏蔽第三方警告。

## 7. 结论

**推荐引入 `cgltf v1.15`（Commit `360db1a95480fe102ae9c69b27c5d101167ff5ba`）**。体积仅 `0.20 MB`，零外部依赖，MIT 许可，纯 C99 100% 兼容 E1，回调机制与本项目 `Core::Allocator` / `Platform::FileSystem` 无缝契合；配合内部 `ModelDecoder` 分发层，未来可按需低成本扩展 `fast_obj`（OBJ）与 `ufbx`（FBX）。
