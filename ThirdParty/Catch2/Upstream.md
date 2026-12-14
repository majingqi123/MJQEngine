---
Title: Catch2 上游来源与裁剪说明
Summary: 记录 ThirdParty/Catch2 的官方版本、归档校验和、裁剪清单、入库体积及本地补丁状态
ReadWhen: 核验或升级 ThirdParty/Catch2 时
Status: Approved
Owner: MJQ
Created: 2026-12-14
Updated: 2026-12-14
Related: PROP-0001, ADR-0001
---

# Catch2 上游来源与裁剪说明

## 基本信息

| 项目 | 内容 |
|---|---|
| 库名称 | Catch2 |
| 上游仓库 | `https://github.com/catchorg/Catch2` |
| 引入类型 | 源码归档（精简 Vendoring） |
| 版本 Tag | `v3.16.1` |
| 上游 Commit | `5010924c4d8e912e64fd64a11819eecacf572c06` |
| 官方归档地址 | `https://github.com/catchorg/Catch2/archive/refs/tags/v3.16.1.zip` |
| 官方归档大小 | `1,544,640` 字节（约 1.47 MB） |
| 官方归档 SHA-256 | `7509086E230246C393E82A4065B0C2B3B934C3F9E0572B7AB4927A74CF50EFC0` |
| 许可证 | Boost Software License 1.0（`BSL-1.0`，见本目录 `LICENSE.txt`） |

## 裁剪与体积记录

- **未裁剪解压体积**：`9,125,803` 字节（约 8.70 MB），已先用原始 `CMakeLists.txt` 试配置通过。
- **保留内容**：`src/`、`CMake/`、`extras/`、`CMakeLists.txt`、`LICENSE.txt`。
- **剔除内容**：`benchmarks/`、`data/`、`docs/`、`examples/`、`fuzzing/`、`tests/`、`third_party/`、`tools/`、`.conan/`、`.github/` 及非 CMake 构建/配置文件（`.bazelrc`、`BUILD.bazel`、`MODULE.bazel`、`meson.build`、`conanfile.py`、`Doxyfile` 等）。
- **裁剪后入库体积**：`2,314,025` 字节（约 2.21 MB，不含本说明文件），共 `313` 个上游文件，低于单库 `15 MB` 重新评估阈值；无任何预编译二进制文件。
- **裁剪后独立试配置结果**：使用 VS 2022 17.14 (`MSVC 19.44.35230.0`) + `Ninja Multi-Config` 配置通过（耗时 1.5s）。

## 本地补丁记录

- 无本地补丁（原样精简源码）。
