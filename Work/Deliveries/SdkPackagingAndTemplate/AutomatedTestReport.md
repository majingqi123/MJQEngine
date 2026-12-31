---
Title: 1.0 SDK 打包、天空盒项目模板与配套文档 自动化测试报告
Summary: REQ-0014 阶段 4 整改后实际执行的打包自测、双形态隔离解压验证、模板与 ConsumerTest 编译运行及文档代码门禁结果
ReadWhen: 验收 REQ-0014 或排查 SDK 打包与隔离验证结果时
Status: Final
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Related: REQ-0014, PROP-0014, ADR-0013, DevelopmentReport.md
---

# 1.0 SDK 打包、天空盒项目模板与配套文档 自动化测试报告

## 1. 测试环境

- **操作系统**：Windows（x64）
- **编译器与工具链**：Visual Studio 2022 Community（MSVC `14.44.35207`，经 `vcvars64.bat` 初始化）、CMake ≥ 3.27、Ninja
- **脚本与检查工具**：`.venv` 下 Python 3.11+、LLVM `23.1.4`（`clang-format`）

## 2. 实际执行项与结果（阶段 4 整改后最终复测）

| 检查项 | 命令 | 结果 | 备注 |
|---|---|---|---|
| SDK 打包脚本自测 | `.venv\Scripts\python.exe Scripts/PackageSdk.py --self-test` | **通过**（退出码 `0`） | 验证版本号解析、构型冲突拦截、`ThirdPartyNotices` 4 库与 Apache-2.0 完整条款双向断言、`FeatureCapabilities.md` 链接重写、断链与 `../../outside.txt` 越界负例 |
| 双形态 SDK 打包与隔离验证 | `Scripts/PackageSdk.py --variant both --configs Debug Release --verify` | **通过**（退出码 `0`） | 耗时 `2m7s`，全部子项 `PASS`（见第 3 节） |
| 代码格式与 E1 词法检查 | `.venv\Scripts\python.exe Scripts/CheckCode.py --format` | **通过**（退出码 `0`） | 覆盖 160 个目标文件（含 `Templates/SkyboxTemplate/Main.cpp`），`clang-format` 与 `Source/` E1 词法扫描均 0 违规 |
| 文档检查器自测 | `.venv\Scripts\python.exe Scripts/CheckDocs.py --self-test` | **通过**（退出码 `0`） | 元数据、状态矩阵、命名与严格链接检查自测通过 |
| 全量文档检查 | `.venv\Scripts\python.exe Scripts/CheckDocs.py` | **通过**（退出码 `0`） | `0 issues found` |
| 文档索引校验 | `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check` | **通过**（退出码 `0`） | `54 entries up-to-date` |

## 3. `--verify` 与归档核查明细

| 归档 / 组合 | 检查项 | 结果 |
|---|---|---|
| `MJQEngine-SDK-0.1.0-windows-x64-static.zip` | 归档条目 / 着色器 / 残留 | `113` 项、`6` 个着色器、含空 `share/MJQEngine/Assets/`、0 DLL、0 PDB |
| `MJQEngine-SDK-0.1.0-windows-x64-static.zip` | `ThirdPartyNotices.txt` Apache-2.0 | 与官方 `LICENSE.APACHE` 原文逐字节完全一致 |
| `MJQEngine-SDK-0.1.0-windows-x64-static.zip` | `docs/**/*.md` 相对链接校验 | `PASS` |
| `static / Debug` | `SkyboxTemplate` 编译与部署 | `PASS`（自动拷贝 `Shaders/`） |
| `static / Release` | `SkyboxTemplate` 编译与部署 | `PASS`（自动拷贝 `Shaders/`） |
| `static / Debug` | `ConsumerTest` 无头运行 | `PASS`（`ConsumerTest OK \| Shared=OFF`） |
| `static / Release` | `ConsumerTest` 无头运行 | `PASS`（`ConsumerTest OK \| Shared=OFF`） |
| `MJQEngine-SDK-0.1.0-windows-x64-shared.zip` | 归档条目 / 体积 / 着色器 / 残留 | `101` 项、`1.08 MB`、`6` 个着色器、含空 `share/MJQEngine/Assets/`、仅 `MJQEngine.dll` 与 `MJQEngined.dll`、0 PDB |
| `MJQEngine-SDK-0.1.0-windows-x64-shared.zip` | `ThirdPartyNotices.txt` Apache-2.0 | 与官方 `LICENSE.APACHE` 原文逐字节完全一致 |
| `MJQEngine-SDK-0.1.0-windows-x64-shared.zip` | `docs/**/*.md` 相对链接校验 | `PASS` |
| `shared / Debug` | `SkyboxTemplate` 编译与部署 | `PASS`（自动拷贝 `Shaders/` 与 `MJQEngined.dll`） |
| `shared / Release` | `SkyboxTemplate` 编译与部署 | `PASS`（自动拷贝 `Shaders/` 与 `MJQEngine.dll`） |
| `shared / Debug` | `ConsumerTest` 无头运行 | `PASS`（`ConsumerTest OK \| Shared=ON`） |
| `shared / Release` | `ConsumerTest` 无头运行 | `PASS`（`ConsumerTest OK \| Shared=ON`） |
