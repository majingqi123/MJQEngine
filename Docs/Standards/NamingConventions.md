---
Title: 代码命名规范
Summary: 规定 MJQEngine 的 C++ 标识符、宏、文件与 Python 脚本命名规则，以及与 clang-tidy readability-identifier-naming 的映射和豁免清单
ReadWhen: 编写、修改或审查任何 C++ 代码、新增头文件/源文件或维护 .clang-tidy 命名规则时
Status: Approved
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: CodingStandards.md, DocumentationRules.md, ../Decisions/ADR-0001-BuildAndDependencyManagement.md, ../Decisions/ADR-0002-CodingStandardsAndChecks.md
---

# 代码命名规范

> 本文档规定 MJQEngine 自有代码中的命名规则，全部代码标识符使用英文。目录与 Markdown 文档命名见 [DocumentationRules.md](DocumentationRules.md) 第 3 节。`ThirdParty/**` 第三方源码豁免本规范。

## 1. 标识符命名总表

| 对象 | 规则 | 示例 | 说明与豁免 |
|---|---|---|---|
| 命名空间 | `MJQ::<Module>`（大写/PascalCase） | `MJQ::Core`、`MJQ::RHI`、`MJQ::Renderer` | 与 CMake 导出目标（如 `MJQ::Core`）对齐；允许全大写缩写（`MJQ`/`RHI`/`API`/`GL`/`DX12`/`UI`/`IO`） |
| 类 / 结构体 / 接口 | `PascalCase`（无前缀） | `EngineBuildInfo`、`CommandList` | 不使用 `C`/`F`/`I` 前缀 |
| Concept / 类型别名 | `PascalCase` | `Arithmetic`、`VertexSpan` | 豁免 STL 兼容类型别名（`value_type`、`iterator`、`size_type`、`promise_type` 等） |
| 函数 / 方法 | `PascalCase` | `GetEngineBuildInfo()`、`Initialize()` | 豁免 `main`、`begin`/`end`/`size`/`data`/`swap` 及协程约定方法名 |
| 局部变量 / 参数 / 局部 `const` | `camelCase` | `vertexCount`、`deltaTime`、`info` | — |
| `public` 数据成员 | `camelCase`（无前缀） | `majorVersion` | 约定：含 `private` 成员的类型不得同时含 `public` 数据成员 |
| `private` / `protected` 数据成员 | `m_` + `camelCase` | `m_device`、`m_isInitialized` | 由 `clang-tidy` 按访问级别检查 |
| 静态成员变量（非 `constexpr`） | `s_` + `camelCase` | `s_instanceCount` | — |
| `constexpr` 变量 / 全局与类作用域常量 | `k` + `PascalCase` | `kMaxFramesInFlight` | `static constexpr` 成员优先使用 `k` 前缀（而非 `s_`） |
| 枚举类型 / 枚举值 | `enum class`，均为 `PascalCase` | `enum class CullMode : std::uint8_t { Disabled, Back }` | 禁止无作用域 `enum`；避开 Windows/X11 宏高危词（详见 `CodingStandards.md` 第 5 节） |
| 宏 | `MJQ_` + `UPPER_SNAKE_CASE` | `MJQ_ENGINE_API`、`MJQ_ASSERT` | 豁免 `ADR-0001` 的 `MJQENGINE_STATIC_DEFINE` 与 `generate_export_header` 生成宏 |
| 模板参数 | `PascalCase` | `T`、`VertexType` | 单字母大写（如 `T`、`U`）允许 |
| 匿名命名空间可变静态变量 | `g_` + `camelCase` | `g_debugCounter` | 原则上避免使用；人工审查约束 |

## 2. 文件与脚本命名

| 对象 | 规范 | 示例 |
|---|---|---|
| C++ 公共/私有头文件 | `PascalCase.h` | `EngineInfo.h`、`EngineExport.h` |
| C++ 源文件 | `PascalCase.cpp` | `EngineInfo.cpp`、`SmokeTests.cpp` |
| 入口文件 | `Main.cpp`（行业惯例 `main.cpp` 可保留） | `Examples/MinimalApp/Main.cpp` |
| Python 脚本 | `PascalCase.py` | `Scripts/CheckCode.py` |

## 3. 专有名词与缩写

- 专有名词按习惯大小写，不强行拆写：`RHI`、`OpenGL`、`DirectX12`、`API`、`GPU`、`CPU`、`UTF8`、`glTF`。
- 与 `.clang-tidy` 中 `readability-identifier-naming` 校验配合，缩写豁免统一维护在根目录 `.clang-tidy` 的 `*IgnoredRegexp` 中。

## 4. 审批记录

| 日期 | 内容 |
|---|---|
| 2026-12-15 | 初版批准（随 REQ-0002 / PROP-0002 / ADR-0002 生效）。 |
