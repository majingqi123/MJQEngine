---
Title: GLFW 上游来源与裁剪说明
Summary: 记录 ThirdParty/GLFW 的官方版本、Commit SHA、归档校验和、裁剪清单、入库体积、试配置结果及本地补丁状态
ReadWhen: 核验或升级 ThirdParty/GLFW 时
Status: Approved
Owner: MJQ
Created: 2026-12-21
Updated: 2026-12-21
Related: PROP-0007, ADR-0006, ADR-0001
---

# GLFW 上游来源与裁剪说明

## 基本信息

| 项目 | 内容 |
|---|---|
| 库名称 | GLFW |
| 上游仓库 | `https://github.com/glfw/glfw` |
| 引入类型 | 源码归档（精简 Vendoring，`GLFW_LIBRARY_TYPE=OBJECT` 归并编译） |
| 版本 Tag | `3.5.1`（Tag 对象 SHA：`70a9bb3881fe80fd483236e2b203cb451c6ecf40`） |
| 上游 Commit | `d9d6f0f1f967807ffade6598ea9a631ebaf37a56` |
| 官方归档地址 | `https://github.com/glfw/glfw/releases/download/3.5.1/glfw-3.5.1.zip` |
| 官方归档大小 | `1,620,474` 字节（约 1.55 MB） |
| 官方归档 SHA-256 | `EA79BC5FEFFC254C87291980C2D0BCE9ACEBB68C4983B79F961DCD2CB8A611A0` |
| 许可证 | `Zlib` License（见本目录 `LICENSE.md`） |

## 裁剪与体积记录

- **未裁剪解压体积**：`7,777,650` 字节（约 7.42 MB），共 `353` 个上游文件；已先用上游原始 `CMakeLists.txt` 试配置通过。
- **保留内容**：`include/`、`src/`、`CMake/`、`deps/wayland/`（Linux Wayland 客户端协议 XML，9 个文件共 `260,339` 字节）、`CMakeLists.txt`、`LICENSE.md`。
- **剔除内容**：`docs/`、`examples/`、`tests/`、`CONTRIBUTORS.md`、`README.md` 及仅供示例/测试使用的 `deps/glad/`、`deps/nuklear.h`、`deps/nuklear_glfw_gl2.h`、`deps/stb_image_write.h`、`deps/getopt.*`、`deps/tinycthread.*`、`deps/linmath.h`。
- **裁剪后入库体积**：`1,998,826` 字节（约 1.91 MB，不含本说明文件），共 `84` 个上游文件，低于单库 `15 MB` 重新评估门槛；无任何预编译二进制文件。
- **裁剪后独立试配置结果**：使用 VS 2022 17.14 (`MSVC 14.44.35207`) + `Ninja Multi-Config`（`GLFW_LIBRARY_TYPE=OBJECT`、`GLFW_BUILD_DOCS=OFF`、`GLFW_BUILD_TESTS=OFF`、`GLFW_BUILD_EXAMPLES=OFF`、`GLFW_INSTALL=OFF`）试配置通过。

## 本地补丁记录

- 无本地补丁（原样精简源码）。
