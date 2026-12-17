---
Title: REQ-0004 自动化测试报告
Summary: 记录 REQ-0004 文档检查、索引同步校验、编码换行验证及 BuildAndRun 核心命令（Static/Shared 构建与 ConsumerTest）实测结果
ReadWhen: 验收 REQ-0004 或复核文档与构建命令一致性时
Status: Final
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: REQ-0004, PROP-0004
---

# REQ-0004 自动化测试报告

## 1. 测试环境

- **OS**：Windows 10 (10.0.19045, AMD64)
- **Compiler**：MSVC `14.44.35207` (VS 2022 Community 17.14)
- **Windows SDK**：`10.0.26100.0`
- **CMake / Ninja**：`cmake 3.27.4` / `Ninja 1.12.1`
- **Python / LLVM 工具**：`.venv` Python `3.14.10`、`clang-format 23.1.4`、`clang-tidy 23.1.4`

## 2. 执行结果汇总

| 测试项 | 命令 | 退出码 | 结果 |
|---|---|---|---|
| 文档全量检查 | `.venv\Scripts\python.exe Scripts/CheckDocs.py` | 0 | PASS（0 issues） |
| 索引生成与漂移校验 | `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check` | 0 | PASS（32 entries） |
| 编码与换行校验 | Python 校验 7 份新建文档无 BOM、无 CRLF | 0 | PASS |
| 环境预检（`vcvars64`） | `.venv\Scripts\python.exe Scripts/CheckEnvironment.py` | 0 | PASS（仅 E06 `gh` 为 `[WARN]`） |
| 代码全量检查 | `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | 0 | PASS（5 files） |
| Static/Debug 构建与 `ConsumerTest` | `cmake --preset windows-msvc` → build → `ctest --preset test-debug` (4/4) → `cmake --install` → `ConsumerTest` | 0 | PASS（`ConsumerTest OK \| Shared=OFF`） |
| Shared/Release 构建与 `ConsumerTest` | `cmake --preset windows-msvc-shared` → build → `ctest --preset test-shared-release` (4/4) → `cmake --install` → `ConsumerTest`（前置 `PATH`） | 0 | PASS（`ConsumerTest OK \| Shared=ON`） |
