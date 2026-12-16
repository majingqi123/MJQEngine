---
Title: REQ-0003 自动化测试报告
Summary: 记录 REQ-0003 本地实测的脚本自检、环境预检、代码检查、YAML 基础校验及 PR 矩阵构建与 ConsumerTest 结果
ReadWhen: 验收 REQ-0003 或排查相关检查/CI 失败时
Status: Final
Owner: MJQ
Created: 2026-12-16
Updated: 2026-12-16
Related: REQ-0003, PROP-0003, ADR-0003
---

# REQ-0003 自动化测试报告

## 1. 测试环境

- **OS**：Windows 10 (10.0.19045, AMD64)
- **Compiler**：MSVC `14.44.35207` (VS 2022 Community 17.14)
- **Windows SDK**：`10.0.26100.0`
- **CMake / Ninja**：`cmake 3.27.4` / `Ninja 1.12.1`
- **Git**：`2.55.0.windows.5`
- **Python / LLVM 工具**：`.venv` Python `3.14.10`、`clang-format 23.1.4`、`clang-tidy 23.1.4`

## 2. 执行结果汇总

| 测试项 | 命令 | 退出码 | 结果 |
|---|---|---|---|
| 环境预检自检 | `.venv\Scripts\python.exe Scripts/CheckEnvironment.py --self-test` | 0 | PASS |
| 本机环境预检（`vcvars64`） | `.venv\Scripts\python.exe Scripts/CheckEnvironment.py` | 0 | PASS（仅 E06 `gh` 为 `[WARN]`） |
| 文档检查自检（负例全覆盖） | `.venv\Scripts\python.exe Scripts/CheckDocs.py --self-test` | 0 | PASS |
| 仓库文档全量检查 | `.venv\Scripts\python.exe Scripts/CheckDocs.py` | 0 | PASS（0 issues） |
| 索引生成自检 | `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --self-test` | 0 | PASS |
| 索引漂移校验 | `.venv\Scripts\python.exe Scripts/GenerateDocIndex.py --check` | 0 | PASS（25 entries） |
| 代码检查自检 | `.venv\Scripts\python.exe Scripts/CheckCode.py --self-test` | 0 | PASS |
| 代码全量检查 | `.venv\Scripts\python.exe Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug` | 0 | PASS（5 files；`ConsumerTest/Main.cpp` 预期 skipped） |
| 编码/换行/SHA 锁校验 | Python 检查 4 个新增文件编码、LF、`.github/workflows/CI.yml` 全部 11 处 `uses:` 40 位 SHA | 0 | PASS |
| PR 精简腿 1（Static/Debug） | `cmake --preset windows-msvc -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded` → build → ctest → install → `ConsumerTest` | 0 | PASS |
| PR 精简腿 2（Shared/Release） | `cmake --preset windows-msvc-shared -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded` → build → ctest → install → `ConsumerTest`（前置 `PATH`） | 0 | PASS（`ConsumerTest OK \| Shared=ON`） |

## 3. 未在本地覆盖项

- GitHub Actions 远端运行（`docs-check`、`code-check`、`build-test` 全量 6 组、`ci-gate` 与 `sccache --show-stats`）待负责人授予 L3 提交推送权限后触发验证。
- 本机当前未安装 `gh`（E06 `[WARN]`），不影响本地构建与脚本运行。
