---
Title: 第三方库引入规范
Summary: 规定 MJQEngine 引入、评估、裁剪、补丁管理及 CMake 隔离第三方开源库的流程与硬性约束
ReadWhen: 评估、引入、升级或替换任何第三方 C++ 库时
Status: Approved
Owner: MJQ
Created: 2026-12-17
Updated: 2026-12-17
Related: ADR-0001, ADR-0003, ../Standards/DocumentationRules.md, ../../AI/Templates/ThirdPartyEvaluation.md
---

# 第三方库引入规范

> 本文档将 `ADR-0001` 第 5.1 节、第 5.3.1 节与第 5.4.3 节确定的第三方库管理规则沉淀为标准接入流程。具体数值门槛与准入条件以 `ADR-0001` 为唯一权威来源，如出现不一致，以 `ADR-0001` 为准。

## 1. 接入原则

1. **审批前置**：引入或升级任何第三方库均属 **L 级**决策，须按 `AI/Workflow.md` 提交方案与附件 `Work/Proposals/PROP-xxxx-ThirdParty-<Lib>.md`（模板见 [ThirdPartyEvaluation.md](../../AI/Templates/ThirdPartyEvaluation.md)），经交叉评审与负责人批准后方可实施。
2. **默认源码入库，特例允许预编译**：
   - 常规开源 C++ 库默认以精简源码放入 `ThirdParty/<Lib>/` 随引擎构型与 `/MD[d]` 编译，保证日常完全离线开发。
   - 仅当库为纯 C ABI 或体量极大、且官方同时提供可用的 `Debug` + `Release` 预编译包时，经专项评估批准后方可以 `IMPORTED` 目标接入 `.lib`/`.dll`（并负责将 `.dll` 自动部署至 `bin/$<CONFIG>`）。
   - 系统级 SDK（`Windows SDK`、`Vulkan SDK`、`DirectX 12`）不进仓库，仍由本机安装 + `find_package` 接入。

## 2. 标准接入 Checklist

1. **传递依赖与上游试配置**：列出全部传递依赖；先用上游原始 `CMakeLists.txt` 试配置，核实全部必需目录与构建产物路径后再执行裁剪，不得仅凭经验删除目录。
2. **双提交与补丁留痕**：
   - 第一步先原样提交裁剪后的上游源码；
   - 如需本地修改，第二步单独提交补丁并将统一补丁文件保存至 `ThirdParty/<Lib>/Patches/*.patch`。
3. **溯源文档（`Upstream.md`）**：每个接入库必须在 `ThirdParty/<Lib>/Upstream.md` 记录上游 URL、Tag、Commit、官方归档 SHA-256，以及裁剪清单（或预编译构型清单）。
4. **Git 属性标注**：在 `.gitattributes` 中为 `ThirdParty/**` 维持 `linguist-vendored` 标记。
5. **CMake 变量隔离（`ADR-0001` §5.3.1 / §5.4.3）**：
   - 绝不修改全局 `BUILD_SHARED_LIBS`；
   - 使用 `block(SCOPE_FOR VARIABLES)` 包裹 `add_subdirectory(... SYSTEM)`，将上游所需开关（如 `BUILD_SHARED_LIBS=OFF`、`CMAKE_COMPILE_WARNING_AS_ERROR=OFF`）限制在局部作用域，防止传染或外泄。
6. **菱形依赖与老旧 CMake 兼容**：
   - 关闭上游内置捆绑依赖，统一路由到 `ThirdParty/` 下的唯一一份目标；
   - 利用 `CMAKE_FIND_PACKAGE_REDIRECTS_DIR` 满足上游的 `find_package` 调用；
   - 引入前用 `if(NOT TARGET ...)` 防重；
   - 对 `cmake_minimum_required` 低于 `3.5` 的旧库打补丁升级或设置 `CMAKE_POLICY_VERSION_MINIMUM`。

## 3. 体积门槛、检查豁免与缓存

- **体积重新评估门槛**：单个第三方库入库体积 > 15 MB，或 `ThirdParty/` 总量 > 80 MB 时，必须触发重新评估（`ADR-0001` 第 6 节）。
- **检查豁免**：`ThirdParty/**` 豁免项目 PascalCase 文件命名、文档元数据、`clang-format` 与 `clang-tidy` 检查（`ADR-0001` §5.1.3、`ADR-0002`）。
- **CI 编译缓存**：第三方源码的 CI 复用与 `/Z7` 策略见 `ADR-0003`（不重复在第三方接入规则中定义）。

## 4. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-17 | 初版批准（REQ-0004）：从 `ADR-0001` §5.1/§5.3.1/§5.4.3 沉淀为标准第三方库评估、试配置裁剪、双提交补丁、隔离与体积门槛规范。 |
