---
Title: stb_image 上游来源与裁剪说明
Summary: 记录 ThirdParty/StbImage 的官方 Commit SHA、文件校验和、原始与 LF 规范化字节/哈希、裁剪清单及本地补丁状态
ReadWhen: 核验或升级 ThirdParty/StbImage 时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: PROP-0010, ADR-0009, ADR-0001
---

# stb_image 上游来源与裁剪说明

## 基本信息

| 项目 | 内容 |
|---|---|
| 库名称 | stb_image |
| 上游仓库 | `https://github.com/nothings/stb` |
| 引入类型 | 单头文件纯 C 源码（`INTERFACE` 目标，实现仅在 `Source/Resource/Src/Decoders/StbImageDecoder.cpp` 编译） |
| 版本 | `v2.34`（实查 `stb_image.h` 首行；上游仓库无 Git Tag） |
| 上游 Commit | `21866938dc8288aec83f31bb02e655a0d3847cd7`（`git ls-remote https://github.com/nothings/stb.git refs/heads/master`，2026-12-23 实核） |
| 官方文件地址 | `https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_image.h` |
| 许可证 | MIT / Public Domain（Unlicense）双许可（见本目录 `LICENSE`） |

## 原始与 LF 规范化记录

2026-12-23 从上述官方 Commit 下载原始文件。下载文件已是 LF，原始字节/哈希与入库 LF 规范化后一致。

| 文件 | 原始字节 | 原始 SHA-256 | 入库 LF 字节 | 入库 LF SHA-256 |
|---|---:|---|---:|---|
| `stb_image.h` | `278,442` | `DFC2AADDA6295F67F677587773F25E5BF8C8AD427ED0DB7C518525C91E72E020` | `278,442` | `DFC2AADDA6295F67F677587773F25E5BF8C8AD427ED0DB7C518525C91E72E020` |
| `LICENSE` | `2,588` | `EB36E45C704DD0B59730115523E089B051852625B4DB0A6FE76C991900AF20E7` | `2,588` | `EB36E45C704DD0B59730115523E089B051852625B4DB0A6FE76C991900AF20E7` |

## 裁剪与体积记录

- **保留内容**：`stb_image.h`、`LICENSE`，以及本仓库最小 `CMakeLists.txt` 与本说明文件。
- **剔除内容**：上游仓库其余 stb 单头库、示例、测试与文档。
- **入库体积**：`stb_image.h` + `LICENSE` 合计 `281,030` 字节（约 0.27 MB），低于单库 `15 MB` 重新评估门槛；无任何预编译二进制文件。
- **编译裁剪宏**（由 `StbImageDecoder.cpp` 定义，不修改本目录源码）：`STB_IMAGE_IMPLEMENTATION`、`STB_IMAGE_STATIC`、`STBI_NO_STDIO`、`STBI_ONLY_PNG`、`STBI_ONLY_JPEG`、`STBI_ONLY_BMP`、`STBI_ONLY_TGA`。

## 本地补丁记录

- 无本地补丁（原样入库官方文件，仅保持 LF）。
