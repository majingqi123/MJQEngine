---
Title: 环境需求清单
Summary: 定义开发、构建、测试和 CI 所需的工具与版本要求
ReadWhen: 配置新的开发机器时；新增或升级开发工具时；环境相关的构建或测试失败时
Status: Approved
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-22
Related: ../Project/ProjectOverview.md
---

# 环境需求清单

> 本文档定义所有开发机器和 CI 必须满足的环境要求。由于项目会在多台电脑上开发，环境以本文档为准，不以某一台机器的现状为准。具体的安装步骤，在阶段 1 写入 `BuildAndRun.md`。

## 1. 已确定的环境要求

| 编号 | 项目 | 要求 | 说明 |
|---|---|---|---|
| E01 | 操作系统 | Windows 10 22H2 或 Windows 11，x64 | 覆盖主流开发机器 |
| E02 | IDE 与编译器 | Visual Studio 2022 17.14（MSVC 14.44）为基准，工程兼容 VS2026；不承诺兼容 VS2019 | 必装组件：“使用 C++ 的桌面开发”工作负载、Windows SDK（见 E04）、“适用于 Windows 的 C++ CMake 工具”；CI 以 VS2022 17.14 编译 |
| E03 | CMake | 最低 3.27 | 支持现代 CMakePresets 和 C++20 |
| E04 | Windows SDK | 固定一个版本（如 10.0.22621 或更高） | 具体版本号在阶段 1 搭建工程时确定，确保各机器构建一致，并为后续 DX12 后端做准备 |
| E05 | Git 与文本规范 | Git 2.40+；换行符统一 LF（由 `.gitattributes` 控制）；文件编码 UTF-8（无 BOM），MSVC 使用 `/utf-8` 编译；Git LFS 暂不启用 | 出现大型二进制资源时再决定是否启用 Git LFS |
| E06 | 代码托管与 GitHub CLI | 仓库：`https://github.com/majingqi123/MJQEngine.git`；安装 GitHub CLI（`gh`） | AI 使用 `gh` 进行推送、PR 等操作仍受 `AI/Workflow.md` 的 L3 权限控制 |
| E07 | 自动化脚本语言 | Python 3.11 或更高 | 用于文档检查、索引生成、代码检查、截图比对等；第三方包通过 `requirements.txt` 固定版本，推荐安装至 `.venv` 虚拟环境 |
| E08 | 代码格式化与静态检查 | `clang-format==23.1.4` + `clang-tidy==23.1.4`（PyPI `ssciwr` wheel） | 通过根目录 `requirements.txt` 精确锁同版安装至 `.venv`；IDE 格式化器应指向 `.venv\Scripts\clang-format.exe` 以防版本错位；具体规则见 `CodingStandards.md` 与 `ADR-0002`（升级 VS/STL 触发 `STL1000` 检查时须同步评估升级） |
| E09 | 显卡与驱动 | 最低 OpenGL 4.3 Core（默认 4.3 非 DSA 路径；用户配置后可切换 OpenGL 4.5+ Core 启用 DSA 与核心 `glClipControl`）；使用显卡厂商最新正式版驱动 | 4.6 的 SPIR-V 可作为可选功能；已由 `ADR-0007` 确定；测试报告须记录驱动版本 |
| E10 | CI 渲染测试 | GitHub 托管 Windows CI 上使用 Mesa 软件渲染（`llvmpipe`，OpenGL 4.5） | 保持独立后续任务，用于渲染回归测试；真实显卡表现由本地和人工测试覆盖 |
| E11 | 图形调试工具 | 必装 RenderDoc（最新正式版）；可选显卡厂商性能分析工具（NVIDIA Nsight Graphics、AMD Radeon GPU Profiler 等） | — |

## 2. 已由 REQ-0001 / ADR-0001 决定的事项

以下原待定事项已通过 REQ-0001 调研与 `ADR-0001-BuildAndDependencyManagement.md` 正式确定，无需额外安装 `vcpkg` 或独立 `Ninja`：

- **依赖管理方式**：采用仓库内 `ThirdParty/` 精简归档（默认源码入库随引擎构型编译；仅对纯 C ABI 或体量极大且官方同时提供可用 `Debug` + `Release` 预编译包的特定库，经专项 `ThirdPartyEvaluation` 批准后允许以 `IMPORTED` 目标接入 `.lib`/`.dll`）。系统级 SDK（`Windows SDK`、`Vulkan SDK`、`DX12`）仍走本机安装与 `find_package`。
- **CMake 生成器与预设**：主生成器采用 `Ninja Multi-Config`（直接使用 E02 必装组件“适用于 Windows 的 C++ CMake 工具”内置的 `ninja.exe`），统一通过 `CMakePresets.json` 管理 `Debug` / `Release` / `RelWithDebInfo` 构型与 `windows-msvc` / `windows-msvc-shared` 预设；命令行与 CI 须先初始化 MSVC 环境（`vcvarsall.bat`）。
- **测试框架**：选用 `Catch2 v3`（`v3.16.1`，`BSL-1.0`），托管于 `ThirdParty/Catch2/`，静态编译并仅限 `Tests/` 目标链接，通过 `catch_discover_tests()` 接入 CTest。

## 3. 以后再决定的事项

| 事项 | 需要的时间点 |
|---|---|
| Doxygen 版本 | 开始生成 API 文档时（阶段 2～3） |
| Vulkan SDK 版本 | 开始做 Vulkan 后端时 |
| DX12 相关的 SDK 与调试工具 | 开始做 DX12 后端时 |
| AI 工具 | 不作统一要求。各机器使用的 AI 工具都通过 `AGENTS.md` 获得规则 |

## 4. 环境一致性

- 本文档是环境要求的唯一来源。新增或升级工具时，先修改本文档并经批准。
- 环境检查脚本已落地为 `Scripts/CheckEnvironment.py`（本地运行检测 E01～E10，CI 通过 `--ci` 运行，详见 `ADR-0003`）。
- 测试报告中记录实际使用的编译器、驱动等版本。

## 5. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-09 | 初版批准。E01～E11 全部确定；以 VS2022 17.14 为基准（不承诺兼容 VS2019）；CMake 最低 3.27；GitHub 仓库 `https://github.com/majingqi123/MJQEngine.git`。 |
| 2026-12-14 | 依据已批准的 `ADR-0001` 更新第 2 节，确认依赖管理、Ninja Multi-Config 生成器与 Catch2 v3 选型结果，未新增额外必需安装工具（已随 REQ-0001 关卡 4 验收确认）。 |
| 2026-12-15 | 依据已批准的 `ADR-0002` 更新 E07/E08，确定 `requirements.txt` 精确锁定 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`（`.venv` 安装、IDE 指向与 `STL1000` 重评条件）。 |
| 2026-12-16 | 依据已批准的 `ADR-0003` 更新第 4 节，记录环境预检脚本 `Scripts/CheckEnvironment.py` 已落地。 |
| 2026-12-22 | 依据已批准的 `ADR-0007` 更新 E09，将 OpenGL 基线确立为最低 4.3 Core（默认 4.3、可配置 4.5+），E10 Mesa 保持不变。 |
