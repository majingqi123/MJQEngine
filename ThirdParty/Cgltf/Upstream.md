---
Title: cgltf 上游来源与裁剪说明
Summary: 记录 ThirdParty/Cgltf 的官方 Tag、Peeled Commit SHA、归档与文件校验和、原始与 LF 规范化字节/哈希、裁剪清单及本地补丁状态
ReadWhen: 核验或升级 ThirdParty/Cgltf 时
Status: Approved
Owner: MJQ
Created: 2026-12-23
Updated: 2026-12-23
Related: PROP-0010, ADR-0009, ADR-0001
---

# cgltf 上游来源与裁剪说明

## 基本信息

| 项目 | 内容 |
|---|---|
| 库名称 | cgltf |
| 上游仓库 | `https://github.com/jkuhlmann/cgltf` |
| 引入类型 | 单头文件纯 C99 源码（`INTERFACE` 目标，实现仅在 `Source/Resource/Src/Decoders/CgltfModelDecoder.cpp` 编译） |
| 版本 Tag | `v1.15`（annotated tag 对象 SHA：`bbeb5b0b070ddacddac6852fb72143eb68454937`） |
| 上游 Commit | Peeled Commit SHA：`360db1a95480fe102ae9c69b27c5d101167ff5ba`（`git ls-remote --tags https://github.com/jkuhlmann/cgltf.git refs/tags/v1.15 refs/tags/v1.15^{}`，2026-12-23 实核） |
| 官方归档地址 | `https://github.com/jkuhlmann/cgltf/archive/refs/tags/v1.15.zip` |
| 官方归档大小 | `52,799` 字节（约 51.6 KB） |
| 官方归档 SHA-256 | `A2F5F6DB978FD269A107E9284F4A7BAC5D1132CD7CC5E6464E60C8AFF81001D1` |
| 许可证 | MIT License（见本目录 `LICENSE`） |

## 原始与 LF 规范化记录

2026-12-23 下载官方 `v1.15.zip` 并提取 `cgltf.h` 与 `LICENSE`；同时从 Peeled Commit 下载同名文件交叉核验，二者哈希一致。下载文件已是 LF，原始字节/哈希与入库 LF 规范化后一致。

| 文件 | 原始字节 | 原始 SHA-256 | 入库 LF 字节 | 入库 LF SHA-256 |
|---|---:|---|---:|---|
| `cgltf.h` | `202,865` | `E378A21C084BF1F288BB799DE827BB26906EFB024255F1ECF1705EA13F11C6EC` | `202,865` | `E378A21C084BF1F288BB799DE827BB26906EFB024255F1ECF1705EA13F11C6EC` |
| `LICENSE` | `1,066` | `F619925F80EF862497AAF8E8155EF218FA6A2190055129523CA3DF9119A9BA95` | `1,066` | `F619925F80EF862497AAF8E8155EF218FA6A2190055129523CA3DF9119A9BA95` |

## 符号可见性实核

- `cgltf v1.15` 的 `cgltf.h` **不提供** `CGLTF_STATIC` / `static` 收窄宏，也未标注 `dllexport`。
- 实现函数为未导出的外部符号。动态库验收门槛仍为 `MJQEngine[d].dll` 导出表零 `cgltf_*` 符号；静态库构型中符号可留存于 `MJQResource.lib` 内部。

## 裁剪与体积记录

- **保留内容**：`cgltf.h`、`LICENSE`，以及本仓库最小 `CMakeLists.txt` 与本说明文件。
- **剔除内容**：`cgltf_write.h`、`README.md`、`test/`、`fuzz/` 与 `.github/`。
- **入库体积**：`cgltf.h` + `LICENSE` 合计 `203,931` 字节（约 0.19 MB），低于单库 `15 MB` 重新评估门槛；无任何预编译二进制文件。
- **编译宏**（由 `CgltfModelDecoder.cpp` 定义，不修改本目录源码）：`CGLTF_IMPLEMENTATION`。

## 本地补丁记录

- 无本地补丁（原样入库官方文件，仅保持 LF）。
