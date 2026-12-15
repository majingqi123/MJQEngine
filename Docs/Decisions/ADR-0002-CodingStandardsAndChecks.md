---
ID: ADR-0002
Title: C++ 编码与命名规范及代码检查配置
Summary: 确定 C++20 编码与命名规范（MJQ::<Module> 零缩进、enum class 防护、.h/.cpp）、E1 异常/RTTI 策略及词法拦截、PyPI 同版 23.1.4 工具链、.clang-tidy 分层规则与 CheckCode.py
ReadWhen: 编写或审查 C++ 代码、配置 IDE 格式化/静态分析、修改 .clang-format/.clang-tidy 或升级 LLVM 检查工具时
Status: Approved
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: PROP-0002, REQ-0002, ADR-0001
Supersedes:
SupersededBy:
---

# ADR-0002 C++ 编码与命名规范及代码检查配置

> ADR 在方案批准后由 AI 根据方案转写，创建时即为 `Approved`。已批准的 ADR 不得修改结论；决策变更时新建 ADR 取代本文档。

## 1. 背景

在 `ADR-0001` 完成最小 CMake 工程骨架后，项目正式进入业务模块开发前须确立统一的 C++20 编码规范、代码命名规范、公共 API 注释格式及可自动化的格式/静态检查配置。

## 2. 要解决的问题

1. 统一全项目 C++20 排版、命名、文件后缀与公共 API Doxygen 注释风格。
2. 在 `ADR-0001` 确定的 `/MD[d]` + `Catch2 v3` 约束下，确定实时引擎异常与 RTTI 策略及可执行拦截手段。
3. 确定固定版本的 `clang-format` / `clang-tidy` 安装方式、规则集及 Windows MSVC `compile_commands.json` 集成方式。

## 3. 候选方案

详细对比与来源见 [PROP-0002](../../Work/Proposals/PROP-0002-CodingStandardsAndChecks.md)：

- **异常与 RTTI**：E1 规范层禁用 + 脚本词法拦截（可选变体 E1′ 对 `Source/` 启用 `/GR-`）；E2 立即对 `Source/` 关闭异常（`_HAS_EXCEPTIONS=0`）与 RTTI；E3 允许异常与 RTTI。
- **LLVM 工具安装**：T1 PyPI `ssciwr` wheel 写入 `requirements.txt` 严格锁同版 `X.Y.Z`；T2 `clang-tools` 二次安装器；T3 官方 LLVM 安装包。
- **`clang-tidy` 严格度**：S1 高信噪比基线（明确启/禁清单 + `WarningsAsErrors: '*'`）；S2 全量开启；S3 仅格式检查。

## 4. 方案对比

| 维度 | 胜出选择（E1 + T1 + S1） | 否决原因 |
|---|---|---|
| 异常与 RTTI | 规避不受官方支持的 `_HAS_EXCEPTIONS=0`，完全兼容 `/MD[d]` 与 Catch2，通过词法扫描与 `bugprone-exception-escape` 拦截 | E2 依赖官方不支持的 STL 配置；E3 不符实时引擎确定性延迟要求 |
| 工具安装 | `pip install -r requirements.txt` 一步获取完全一致的 `23.1.4` wheel（`py2.py3-none-win_amd64`），跨 Python 版本通用 | T2 增加二次下载步骤；T3 体积大且不符 Python 包优先原则 |
| 静态检查 | 精准拦截真实缺陷/性能/命名问题，豁免理由清晰，用 `--extra-arg=/WX-` 隔离 MSVC `/WX` 传染 | S2 对 3D 引擎误报极多；S3 缺乏缺陷与命名自动防线 |

## 5. 决策

- **采用**：**E1 + T1 + S1**，配合原生命名空间零缩进、`.h`/`.cpp` 统一后缀及 `Scripts/CheckCode.py`。
  1. **排版与命名**：`Allman`、4 空格、列宽 `120`、左对齐指针/引用、`AccessModifierOffset: -4`、`NamespaceIndentation: None`（原生 `namespace MJQ::<Module> { ... }`，不使用起止宏）；`PascalCase` 无前缀类型、`m_camelCase` 私有/受保护成员、`s_camelCase` 静态成员、`kPascalCase` 常量、`enum class` + 4 条宏冲突防护、自有文件 `.h`/`.cpp`、Python 脚本 `PascalCase.py`。
  2. **异常与 RTTI（E1）**：`Source/` 禁止 `throw`/`try`/`catch`/`dynamic_cast`/`typeid`（仅明确标注的第三方适配层允许 `catch` 转错误码）；由 `Scripts/CheckCode.py` 词法扫描拦截，`clang-tidy` 的 `bugprone-exception-escape` 检查 `noexcept` 逃逸；STL 异常视为致命错误并 `terminate`；公共 API 与回调一律 `noexcept`。
  3. **工具链（T1）**：`requirements.txt` 精确锁定 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`（推荐 `.venv`）。脚本校验工具版本、检查 `vcvars`（`INCLUDE`/`VCToolsInstallDir`），并从 `Ninja Multi-Config` 的 `compile_commands.json` 按单一构型生成临时过滤库，豁免 `ThirdParty/`。
  4. **检查集（S1）**：`.clang-tidy` 采用明确高信噪比清单，`HeaderFilterRegex` 兼容 Windows `[/\\]`，`WarningsAsErrors: '*'` 配合 `--extra-arg=/WX-` 统一控错。
  5. **规范与脚本**：细则正式写入 `Docs/Standards/CodingStandards.md` 与 `Docs/Standards/NamingConventions.md`；一键入口为 `Scripts/CheckCode.py`（支持 `--format`、`--fix`、`--tidy`、`--all`、`--changed`、`--jobs`、`--self-test`）。
  6. **公共 API 变更**：批准最小骨架 `mjq::core` → `MJQ::Core`、`EngineInfo.hpp`/`EngineExport.hpp` → `.h`。

## 6. 后果

- **约束**：后续所有自有 C++ 源码、头文件、测试与示例须通过 `Scripts/CheckCode.py --all`；IDE 格式化器应指向 `.venv\Scripts\clang-format.exe` 以防版本错位。
- **重新评估条件**：升级 Visual Studio / MSVC STL 触发 Clang `STL1000` 检查时，须同步评估升级 `requirements.txt` 锁定版本；核心模块成熟后如有明确体积/性能基准收益，可单独评估是否对 `Source/` 启用 `/GR-`（E1′）。

## 7. 交叉评审意见摘要

- **评审模型**：Claude Opus 5.5（Medium），独立只读审查（结论：修改后通过）。
- **关键意见及采纳**：共 R01–R23（8 项必须修改、10 项建议修改、5 项仅供参考），已在 `PROP-0002` v4 中全部核实闭环（详见 `PROP-0002` 第 8 节）。

## 8. 决策记录

- **决策人**：MJQ
- **日期**：2026-12-15
- **取代的 ADR**：无
