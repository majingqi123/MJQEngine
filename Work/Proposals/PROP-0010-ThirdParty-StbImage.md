---
Title: stb_image 第三方库评估
Summary: 基于官方一手实核数据评估引入 stb_image v2.34 单头文件纯 C 图片解码库的可行性、许可证、替代品对比与零导出符号隔离策略
ReadWhen: 审批 PROP-0010 引入 stb_image 时；后续开启 HDR 格式或升级/替换图片解码库时
Status: Final
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: REQ-0010, PROP-0010, ADR-0001, ADR-0004, ../../Docs/Standards/ThirdPartyPolicy.md
---

# stb_image 第三方库评估

> 本评估作为 [PROP-0010](PROP-0010-ResourceModule.md) 的附件，随方案一起审批；存放于 `Work/Proposals/PROP-0010-ThirdParty-StbImage.md`，接入要求详见 `Docs/Standards/ThirdPartyPolicy.md`。

## 1. 用途

为 MJQEngine Layer 2 `Resource` 模块提供常见 LDR 图片格式（**PNG、JPEG、BMP、TGA**）的 CPU 侧内存解码能力，输出规整后的 top-down 像素字节块，供下游 `Renderer` 创建与更新 `RHI` 纹理。

**为什么不自研**：`Scope.md` 第 4 节明确规定不自研图片解码等已有成熟开源方案的底层库。PNG（deflate/zlib + filter）、JPEG（DCT/Huffman）等格式规范复杂且容错成本高，采用成熟单头库更安全可靠；同时 `stb_image` 原生内置 HDR（`.hdr`）等格式解码，后续开启 HDR 时**无需引入新第三方库**。

## 2. 基本信息

以下版本、Commit SHA、字节数与 SHA-256 均为 2026-12-23 通过 `git ls-remote` 与下载官方原始文件实核的**事实（Fact）**：

| 项目 | 内容 |
|---|---|
| 名称与仓库地址 | `stb_image`（`https://github.com/nothings/stb`） |
| 建议版本（官方实核 Tag / Commit SHA / 归档 SHA-256） | 版本 **`v2.34`**（实查 `stb_image.h` 首行）。上游仓库无 Git Tag，锁定 `refs/heads/master` Commit SHA：**`21866938dc8288aec83f31bb02e655a0d3847cd7`**。<br>- `stb_image.h`：**`278,442` 字节（约 `271.9 KB`）**，SHA-256：**`DFC2AADDA6295F67F677587773F25E5BF8C8AD427ED0DB7C518525C91E72E020`**<br>- `LICENSE`：**`2,588` 字节**，SHA-256：**`EB36E45C704DD0B59730115523E089B051852625B4DB0A6FE76C991900AF20E7`** |
| 许可证 | **MIT / Public Domain（Unlicense）双许可**（任选其一，见上游 `LICENSE`） |
| 语言与标准 | 纯 C（MSVC/Clang/GCC 均原生兼容），零 C++ 异常与 RTTI（100% 兼容 `ADR-0002` E1） |
| 体积 | 入库仅包含 `stb_image.h`、`LICENSE`、最小 `CMakeLists.txt` 与 `Upstream.md`，合计约 **`0.28 MB`**（不足 `ADR-0001` 单库 `15 MB` 门槛的 `2%`） |
| 依赖 | **零第三方依赖**（仅包含标准 C 头） |
| 维护状况 | 成熟稳定，被 Google Filament、Godot、Wicked Engine 等大量 3D 引擎广泛采用 |
| 平台支持 | Windows / Linux / macOS 全平台 |

## 3. 许可证检查

- **是否允许以 SDK 形式分发**：**是**。MIT 与 Public Domain 均允许商业闭源、静态链接、动态链接及引擎 SDK 再分发。
- **分发时的义务**：若按 MIT 许可使用，保留 `ThirdParty/StbImage/LICENSE` 与 `stb_image.h` 顶部版权/许可声明，并在阶段 3 打包时统一汇总至 SDK `ThirdPartyNotices`。
- **是否为 GPL 类许可证**：**否**（完全无传染性）。

## 4. 替代品对比

| 库 | 许可证 | 优点 | 缺点 |
|---|---|---|---|
| **`stb_image v2.34`**（推荐） | MIT / Public Domain | 单头文件极轻量（`0.27 MB`），零传递依赖，纯 C 兼容 E1；原生支持内存解码与自定义分配器宏；内置 PNG/JPG/BMP/TGA/HDR，后续开 HDR 零新依赖 | 不支持 GPU 压缩纹理（KTX2/DDS）、WebP 与 EXR；需在包装层做尺寸/像素上限预检 |
| **`libpng` + `libjpeg-turbo`** | libpng / BSD-3-Clause | 解码性能极限更高、标准一致性极佳 | 需同时引入 `zlib`、`libpng`、`libjpeg-turbo` 等多个 C 库，不支持 BMP/TGA/HDR，CMake 裁剪与维护成本高 |
| **`FreeImage` / `OpenImageIO`** | GPL/FIPL 或 Apache-2.0 | 格式覆盖极广（含 EXR/TIFF/WebP） | 源码与传递依赖庞大（易超 15 MB 门槛），且 C++ 异常/RTTI 依赖与 `ADR-0002` E1 冲突 |

## 5. 集成方式

- **裁剪与入库**：仅入库 `stb_image.h` 与 `LICENSE` 至 `ThirdParty/StbImage/`，配最小 `CMakeLists.txt`（提供 `INTERFACE` 目标 `stb_image` 暴露 `SYSTEM` 头路径）与 `Upstream.md`（记录精确 Commit SHA、原始与 LF 规范化后哈希）。
- **CMake 隔离**：在 `CMake/Dependencies.cmake` 的 `if(NOT TARGET stb_image)` + `block(SCOPE_FOR VARIABLES)` 内设置 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 后调用 `add_subdirectory(... SYSTEM)`。
- **编译宏裁剪与封装**：仅在 `Source/Resource/Src/Decoders/StbImageDecoder.cpp` 内定义：
  - `STB_IMAGE_IMPLEMENTATION` 与 `STB_IMAGE_STATIC`（所有 `stbi_*` 函数为内部链接，**天然零 `MJQEngine.dll` 符号导出泄漏**）；
  - `STBI_NO_STDIO`（禁止直接文件 I/O，统一由 `Platform::FileSystem` 读入内存后调用 `stbi_load_from_memory`）；
  - `STBI_ONLY_PNG`、`STBI_ONLY_JPEG`、`STBI_ONLY_BMP`、`STBI_ONLY_TGA`（1.0 精准启用已确认格式，缩小编译体积与攻击面；后续开启 HDR 只需追加 `STBI_ONLY_HDR`）；
  - **分配器策略（响应交叉评审 R12）**：1.0 选用 `stb_image` 默认无状态 `malloc`/`free`（不通过无法携带上下文的 `STBI_MALLOC` 宏桥接全局或线程局部 `Allocator*`，以严守零隐式全局可变状态）；解码前经 `stbi_info_from_memory` 预检宽高与像素上限，解码后拷贝至 `Core::Allocator` 管理的紧致缓冲并立即 `stbi_image_free`（峰值内存为 2 倍解码缓冲）。
  - **严禁调用进程级全局状态函数**（如 `stbi_set_flip_vertically_on_load` / `stbi_set_unpremultiply_on_load`）。
- **零泄漏约束**：严禁在 `Source/Resource/Include/MJQ/Resource/**` 中包含 `stb_image.h`；安装树（`out/i/`）零 `stb_image` 头文件；`MJQEngine[d].dll` 导出表零 `stbi_*` 符号。

## 6. 风险

1. **畸形/超大图片导致内存爆炸**：通过 `stbi_info_from_memory` 预检宽高与通道数，结合 `ResourceConfig::maxImageDimension`（默认 16384）与 `maxFileSizeBytes` 拦截后再执行 `stbi_load_from_memory`。
2. **MSVC `/W4 /WX` 警告隔离**：第三方头文件仅在 `StbImageDecoder.cpp` 中经 `SYSTEM` 路径引入，必要时仅在 `#include <stb_image.h>` 局部前后使用 `#pragma warning(push/pop)` 屏蔽第三方警告，严禁放松 `Source/Resource/` 自身 `/W4 /WX`。
3. **上游无 Git Tag**：通过锁定精确 Commit SHA（`21866938dc8288aec83f31bb02e655a0d3847cd7`）与文件 SHA-256 固化于 `ThirdParty/StbImage/Upstream.md` 确保可复现。

## 7. 结论

**推荐引入 `stb_image v2.34`（Commit `21866938dc8288aec83f31bb02e655a0d3847cd7`）**。体积仅 `0.27 MB`，零传递依赖，100% 兼容 E1 无异常/RTTI，`STB_IMAGE_STATIC` 天然零符号导出泄漏，覆盖 1.0 全部 LDR 格式且为后续扩展 HDR 零成本预留。
