---
Title: 环境需求清单
Summary: 定义开发、构建、测试和 CI 所需的工具与版本要求
ReadWhen: 配置新的开发机器时；新增或升级开发工具时；环境相关的构建或测试失败时
Status: Approved
Owner: MJQ
Created: 2026-12-09
Updated: 2026-12-09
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
| E07 | 自动化脚本语言 | Python 3.11 或更高 | 用于文档检查、索引生成、截图比对等；第三方包通过 `requirements.txt` 固定版本 |
| E08 | 代码格式化与静态检查 | `clang-format` + `clang-tidy`，固定一个 LLVM 版本 | 可通过 Python 包统一安装，保证各机器格式一致；具体规则见 `CodingStandards.md`（待编写） |
| E09 | 显卡与驱动 | 最低 OpenGL 4.5（支持 DSA）；使用显卡厂商最新正式版驱动 | 4.6 的 SPIR-V 可作为可选功能；最终在 RHI 的 ADR 中确定；测试报告须记录驱动版本 |
| E10 | CI 渲染测试 | GitHub 托管 Windows CI 上使用 Mesa 软件渲染（`llvmpipe`，OpenGL 4.5） | 用于渲染回归测试；真实显卡表现由本地和人工测试覆盖 |
| E11 | 图形调试工具 | 必装 RenderDoc（最新正式版）；可选显卡厂商性能分析工具（NVIDIA Nsight Graphics、AMD Radeon GPU Profiler 等） | — |

## 2. 由 REQ-0001 调研决定的事项

以下事项与工程组织密切相关，作为 REQ-0001（第三方库管理与 CMake 工程组织）的一部分，通过方案调研决定，不在本清单中直接决定：

- 依赖管理方式（vcpkg、CPM/FetchContent、git submodule 等），以及是否需要额外安装工具（例如 vcpkg）；
- CMake 生成器（Visual Studio 生成器还是 Ninja），以及 CMakePresets 的组织方式；
- 测试框架。

## 3. 以后再决定的事项

| 事项 | 需要的时间点 |
|---|---|
| Doxygen 版本 | 开始生成 API 文档时（阶段 2～3） |
| Vulkan SDK 版本 | 开始做 Vulkan 后端时 |
| DX12 相关的 SDK 与调试工具 | 开始做 DX12 后端时 |
| AI 工具 | 不作统一要求。各机器使用的 AI 工具都通过 `AGENTS.md` 获得规则 |

## 4. 环境一致性

- 本文档是环境要求的唯一来源。新增或升级工具时，先修改本文档并经批准。
- 阶段 1 编写环境检查脚本，自动检查当前机器是否满足本文档的要求。
- 测试报告中记录实际使用的编译器、驱动等版本。

## 5. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-09 | 初版批准。E01～E11 全部确定；以 VS2022 17.14 为基准（不承诺兼容 VS2019）；CMake 最低 3.27；GitHub 仓库 `https://github.com/majingqi123/MJQEngine.git`。 |
