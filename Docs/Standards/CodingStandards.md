---
Title: C++ 编码规范
Summary: 规定 MJQEngine 的 C++20 排版格式、头文件组织、语言特性边界、异常与 RTTI 契约（E1）、动态 ABI 约束、Doxygen 注释及自动检查规则
ReadWhen: 编写、修改或审查任何 C++ 源码、头文件、测试或示例代码时
Status: Approved
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: NamingConventions.md, DocumentationRules.md, ../Decisions/ADR-0001-BuildAndDependencyManagement.md, ../Decisions/ADR-0002-CodingStandardsAndChecks.md, ../Environment/EnvironmentRequirements.md
---

# C++ 编码规范

> 本文档规定 MJQEngine 所有自有 C++20 代码（`Source/`、`Tests/`、`Examples/`）的编码规则。命名细则见 [NamingConventions.md](NamingConventions.md)。`ThirdParty/**` 第三方源码豁免本规范（见 `ADR-0001` 第 5.1 节）。

## 1. 文本与排版

以下规则由仓库根目录的 `.clang-format` 与 `.editorconfig` 强制执行：

- **编码与换行**：UTF-8（无 BOM），换行符 LF，文件末尾保留一个空行。公共头文件（`Include/`）**仅限纯 ASCII 字符**（`ADR-0001` 第 5.4 节）。
- **大括号**：`Allman` 风格（左/右大括号各占一行）；控制语句始终使用大括号（`InsertBraces: true`）。
- **缩进与列宽**：4 空格，禁止 Tab；最大列宽 `120` 字符。
- **命名空间**：使用原生 C++17+ 嵌套命名空间语法，**内部零缩进**（`NamespaceIndentation: None`），末尾保留 `} // namespace MJQ::<Module>` 注释。**禁止**使用宏隐藏命名空间 `{` / `}`。

```cpp
namespace MJQ::Core
{
class EngineContext
{
public:
    bool Initialize() noexcept;

private:
    bool m_isInitialized = false;
};
} // namespace MJQ::Core
```

- **指针与引用**：类型左对齐（`const char* name`、`Vertex& vertex`）。
- **访问限定符**：`public:` / `protected:` / `private:` 相对 `class` 顶格对齐（`AccessModifierOffset: -4`）。

## 2. 头文件与 `#include` 顺序

- 头文件保护统一使用 `#pragma once`。
- `.cpp` 文件首行 `#include` 其对应的头文件（尖括号形式 `<MJQ/...>`，由 `MainIncludeChar: AngleBracket` 保证）。
- 其余 `#include` 按以下四组顺序排列，组间空一行、组内按字典序升序：
  1. 项目公共头文件：`<MJQ/...>`
  2. 第三方库头文件（含 `/` 或文件扩展名）
  3. C/C++ 标准库头文件
  4. 引号局部头文件（如有）
- 公共头文件**禁止**直接包含平台原生头文件（`<windows.h>`、`<GL/...>` 等），并须保持自包含（单独被首个 `#include` 时可独立编译）。
- 公共头文件中**禁止**出现 `using namespace ...;`。

## 3. C++20 语言特性与架构约定

- 优先使用 `concepts`、`std::span`、`std::string_view`、`std::array`、`constexpr`/`consteval`、`[[nodiscard]]`、指定初始化器及强类型 `enum class`。
- 避免可变全局状态与隐式单例依赖（`Scope.md` 第 2 节）。
- 单参数构造函数（除明确允许隐式转换外）须标记 `explicit`。
- 动态库公共 ABI（`MJQ_ENGINE_API` 导出的类）避免直接暴露 STL 成员，不全局屏蔽 MSVC `C4251`（`ADR-0001` 第 5.4 节）。

## 4. 异常与 RTTI 契约（E1）

为保证实时 3D 运行时的确定性延迟与 `ADR-0001`（`/MD[d]` + `Catch2 v3`）的兼容性，本项目采用以下契约（`ADR-0002` E1）：

1. **`Source/` 运行时代码禁止使用** `throw`、`try`、`catch`、`dynamic_cast`、`typeid`。错误通过错误码、`Result` 类型或断言处理；该约束由 `Scripts/CheckCode.py` 词法扫描自动拦截。
2. **第三方适配层例外**：仅位于 `ThirdPartyAdapters/` 目录下或带受控白名单注释 `// MJQ_ALLOW_EXCEPTIONS_OR_RTTI` 的适配层文件允许 `try`/`catch`，用于将第三方异常转换为引擎错误码；异常**不得**离开适配层。
3. **STL 异常与致命错误**：`std::bad_alloc`、`at()` 越界等 STL 异常视为致命错误，在 `noexcept` 接口中触发 `std::terminate`。`clang-tidy` 的 `bugprone-exception-escape` 负责检查非预期异常逃逸。
4. **DLL 边界与用户回调**：引擎公共 API 原则上一律标注 `noexcept`；用户传入回调须为 `noexcept`，异常穿越 `MJQEngine.dll` 边界属于未定义契约。
5. **测试与示例**：`Tests/` 目标允许测试代码使用异常相关断言（如 Catch2 `REQUIRE_THROWS`）；多线程测试工作线程仅使用 `CHECK` 系列断言（`ADR-0001` 第 5.3 节）。`Examples/` 建议遵守无异常风格。

## 5. 枚举与平台宏冲突防护

1. 强制使用 `enum class`（禁止无作用域 `enum`）。
2. 公共头文件隔离平台原生头文件，配合 `ADR-0001` 已定义的 `NOMINMAX` / `WIN32_LEAN_AND_MEAN`。
3. 枚举值避开 Windows / X11 已知宏高危词（禁止全大写，慎用 `None`、`Error`、`Success`、`Status`、`Transparent`、`Delete` 等）。
4. 跨 ABI、序列化或渲染描述体中的 `enum class` 显式指定底层类型（如 `: std::uint8_t` 或 `: std::uint32_t`）。
5. 标志位枚举的位运算辅助宏或模板后续由 Core 模块统一提供。

## 6. 公共 API 注释（Doxygen 风格）

按 `DocumentationRules.md` 第 9 节，所有公共 API 必须编写英文 Doxygen 注释（`/** ... */`），固定标签如下：

- `@brief`：一句话说明用途（必填）
- `@param <name>`：参数说明（有参数时必填，`-Wdocumentation` 自动校验参数名一致）
- `@return`：返回值说明（非 `void` 时必填）
- `@pre`：前置条件（如有）
- `@note Thread safety: ...`：线程安全性说明（如适用）
- `@note Errors: ...`：错误行为说明（如适用）

```cpp
/**
 * @brief Returns build metadata for the linked MJQEngine target.
 * @return Populated BuildInfo value.
 * @note Thread safety: Thread-safe; reads only compile-time constants.
 * @note Errors: Never fails; noexcept.
 */
MJQ_ENGINE_API BuildInfo GetBuildInfo() noexcept;
```

## 7. 自动检查与豁免

- 唯一入口脚本：`python Scripts/CheckCode.py`（使用 `.venv` 中固定的 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`）。
- 常用命令：
  - 全量检查：`python Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`
  - 仅格式检查 / 自动修复：`python Scripts/CheckCode.py --format` / `--fix`
  - 仅检查相对 `HEAD` 变更：`python Scripts/CheckCode.py --changed`
  - 负例自检：`python Scripts/CheckCode.py --self-test`
- Windows 下执行 `--tidy` 须在 Developer PowerShell for VS 2022（或已执行 `vcvars64.bat` 的终端）中进行。脚本会自动按单一构型过滤 `compile_commands.json` 并追加 `--extra-arg-before=--driver-mode=cl` 与 `--extra-arg=/WX-`，统一由 `.clang-tidy` 的 `WarningsAsErrors` 判定失败。
- `.clang-tidy` 明确豁免的高噪音规则：`bugprone-easily-swappable-parameters`、`performance-enum-size`、`modernize-use-trailing-return-type`、`cppcoreguidelines-avoid-magic-numbers`、`readability-magic-numbers`、`cppcoreguidelines-pro-type-reinterpret-cast`。
- 局部豁免必须使用精确规则名的 `// NOLINT(<check-name>)` 并附简短理由，**禁止**裸 `// NOLINT` 或无理由压制警告。

## 8. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-15 | 初版批准（随 REQ-0002 / PROP-0002 / ADR-0002 生效）。 |
| 2026-12-18 | 同步更新第 6 节 Doxygen 示例为 `BuildInfo` / `GetBuildInfo()`（随 REQ-0006 / PROP-0006 关卡 2 批准）。 |
