---
Title: Glad 上游来源与预生成说明
Summary: 记录 ThirdParty/Glad 的官方版本、Commit SHA、归档校验和、离线生成命令、生成与入库 LF 字节/哈希及本地补丁状态
ReadWhen: 核验或升级 ThirdParty/Glad 时
Status: Approved
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: PROP-0008, ADR-0007, ADR-0001
---

# Glad 上游来源与预生成说明

## 基本信息

| 项目 | 内容 |
|---|---|
| 库名称 | glad / glad2 |
| 上游仓库 | `https://github.com/Dav1dde/glad` |
| 引入类型 | 离线预生成纯 C99 源码归档（`gl:core=4.6 --mx`，`OBJECT` 库归并编译） |
| 版本 Tag | `v2.0.8` |
| 上游 Commit | `73db193f853e2ee079bf3ca8a64aa2eaf6459043` |
| 官方归档地址 | `https://github.com/Dav1dde/glad/archive/refs/tags/v2.0.8.zip` |
| 官方归档大小 | `775,648` 字节（约 0.74 MB） |
| 官方归档 SHA-256 | `471886D363EA2B7E2F92081266C4775DE91EE971A10359BD33559F1C5A1CBB92` |
| 许可证 | 生成器源码 `MIT`；生成代码 `SPDX-License-Identifier: (WTFPL OR CC0-1.0) AND Apache-2.0`；`KHR/khrplatform.h` 为 `MIT`（见本目录 `LICENSE`） |

## 生成环境与命令

- **生成日期**：2026-12-22
- **Python**：`3.14.10`（系统解释器创建的临时 venv，未修改仓库 `.venv` 与 `requirements.txt`）
- **jinja2**：`3.1.6`
- **glad 生成器**：从上述官方归档解压后的 `glad 2.0.8`（`PYTHONPATH` 指向解压目录）
- **精确命令**：

```text
python -m glad --reproducible --out-path <out> --api "gl:core=4.6" --extensions "GL_ARB_clip_control,GL_ARB_direct_state_access,GL_ARB_buffer_storage,GL_ARB_texture_storage,GL_ARB_vertex_attrib_binding,GL_KHR_debug,GL_EXT_texture_filter_anisotropic" c --mx
```

- **未生成**：`wgl.h` / `wgl.c`（WGL 扩展由 `RHI` 的 `Device::Impl` 自行加载）。

## 生成字节与入库 LF 规范化记录

Windows 下生成器对 `include/glad/gl.h` 与 `src/gl.c` 写出了 CRLF；入库前按仓库 `.gitattributes`（`* text=auto eol=lf`）规范化为 LF。`include/KHR/khrplatform.h` 生成时已是 LF。

| 文件 | 生成字节 | 生成 SHA-256 | 入库 LF 字节 | 入库 LF SHA-256 |
|---|---:|---|---:|---|
| `include/glad/gl.h` | `172,260` | `35A8B7568A5197B786D353105DDC8FF9FA602EB07A1184D710078AB67791605A` | `169,256` | `4EA9D24BDD989C52C0A0ECB4EF3951822CFE1D3494713ECFCCBFD5DDB66B88D0` |
| `include/KHR/khrplatform.h` | `11,131` | `7B1E01AAA7AD8F6FC34B5C7BDF79EBF5189BB09E2C4D2E79FC5D350623D11E83` | `11,131` | `7B1E01AAA7AD8F6FC34B5C7BDF79EBF5189BB09E2C4D2E79FC5D350623D11E83` |
| `src/gl.c` | `92,505` | `36C9490F2CC1B17A14238294C43C2214E00C114D3FE21C6CD6142A9AECEFCF2E` | `91,412` | `926853BDB55FCBD73D2596546F1DF0581B14F1E52EEA9D34C5DDF8872E7C9ADC` |
| **合计（3 个生成文件）** | **`275,896`** | — | **`271,799`** | — |

## 裁剪与体积记录

- **保留内容**：预生成的 `include/glad/gl.h`、`include/KHR/khrplatform.h`、`src/gl.c`，以及上游 `LICENSE`、本仓库最小 `CMakeLists.txt` 与本说明文件。
- **剔除内容**：生成器 Python 源码、Khronos XML、示例、测试、CMake 上游脚本及其他 API（EGL/GLX/VK/WGL）产物。
- **入库体积**：3 个生成文件 LF 规范化后合计 `271,799` 字节（约 0.26 MB），低于单库 `15 MB` 重新评估门槛；无任何预编译二进制文件。

## 本地补丁记录

- 无本地补丁（原样预生成源码，仅做 LF 规范化）。
