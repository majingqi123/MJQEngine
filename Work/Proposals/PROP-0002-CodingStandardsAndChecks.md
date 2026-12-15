---
ID: PROP-0002
Version: 4
Level: L
Title: C++ 编码与命名规范及代码检查配置
Summary: 确定 MJQEngine 的 C++20 编码与命名规范（MJQ::<Module> 命名空间零缩进、enum class 防护、.h/.cpp）、异常/RTTI 策略及词法拦截、固定 LLVM 版本（PyPI 精确同版）、.clang-format/.clang-tidy 规则草案及 Scripts/CheckCode.py 设计
ReadWhen: 审批 REQ-0002 / PROP-0002 方案或实施规范与检查配置任务时
Status: Approved
Owner: MJQ
Created: 2026-12-15
Updated: 2026-12-15
Related: REQ-0002, ADR-0001, ../../Docs/Standards/DocumentationRules.md, ../../Docs/Environment/EnvironmentRequirements.md, ../../Docs/Project/ProjectOverview.md, ../../Docs/Project/Scope.md
---

# PROP-0002 C++ 编码与命名规范及代码检查配置

## 1. 问题

- **对应需求**：REQ-0002（版本 2，`Confirmed`）
- **要解决的问题**：在正式开发 MJQEngine 各业务模块前，确定全项目统一的 C++20 编码规范、代码命名规范、公共 API 注释格式、异常与 RTTI 策略及执行手段、固定版本的 `clang-format`/`clang-tidy` 安装与配置方式，以及 `Scripts/CheckCode.py` 一键检查脚本的设计。
- **决策点**（本方案需要负责人最终拍板）：
  1. **排版基线推荐值**：已确认“Allman 独占一行大括号 + 4 空格缩进 + `NamespaceIndentation: None`”，请确认推荐值（列宽 `120`、指针/引用左对齐、`AccessModifierOffset: -4`、`MainIncludeChar: AngleBracket` 等）；
  2. **命名细则与机器映射**：已确认 `MJQ::<Module>` 命名空间、原生写法零缩进、`enum class` 4 条宏冲突防护、自有代码统一 `.h`/`.cpp`、`PascalCase` 无前缀类型、`m_camelCase` 成员；请确认 R08 修订后的访问级别/STL 豁免及 `.clang-tidy` 命名映射草案；
  3. **C++ 异常与 RTTI 策略（E1 vs E2 vs E3，含可选变体 E1′）**：是否采用 E1（规范层禁用 + 脚本词法拦截），或 E1′（异常按 E1、RTTI 对 `Source/` 立即启用 `/GR-`）；
  4. **LLVM Python 包与版本策略（T1 vs T2 vs T3）**：采用 `requirements.txt` 精确锁定同版本 `X.Y.Z`（如 `23.1.4`）；
  5. **`clang-tidy` 规则集与 `/WX` 隔离策略（S1 vs S2 vs S3）**：请确认 §6.3 的明确“启用 / 禁用”清单；
  6. **一次小范围公共 API / ABI 变更显式审批**：确认允许将现有最小骨架 `mjq::core` → `MJQ::Core`、`EngineInfo.hpp` / `EngineExport.hpp` → `.h`（当前无外部消费者）。

## 2. 现状分析

- **现有代码与风格现状**：
  - `Source/Core/Include/MJQ/Core/EngineInfo.hpp`、`Source/Core/Src/EngineInfo.cpp`、`Tests/SmokeTests.cpp`、`Examples/MinimalApp/Main.cpp` **除命名空间大小写（`mjq::core`）、命名空间内部 4 格缩进及头文件后缀（`.hpp`）外**，其余风格已与目标一致（`Allman` 大括号、4 空格缩进、`#pragma once`、`struct EngineBuildInfo` 无前缀 `PascalCase`、`GetEngineBuildInfo()` `PascalCase` 函数、`/** @brief ... */` Doxygen 注释）。
  - `.editorconfig` 已存在，统一 `charset = utf-8`、`end_of_line = lf`、`insert_final_newline = true`、`trim_trailing_whitespace = true`（`*.md` 豁免）；`.gitignore` 已忽略 `.venv/`。
- **相关已批准 ADR 与约束**：
  - `ADR-0001` 第 5.1 节：`ThirdParty/**` 豁免项目 PascalCase 命名、文档元数据及 `clang-format` / `clang-tidy` 检查。
  - `ADR-0001` 第 5.2 节：`Ninja Multi-Config` 并开启 `CMAKE_EXPORT_COMPILE_COMMANDS=ON`；静态分析约定指定单一构型执行。
  - `ADR-0001` 第 5.4 节：统一 `CMAKE_MSVC_RUNTIME_LIBRARY` 为 `/MD[d]`；仅在顶层对 MSVC 施加 `/utf-8`（公共头文件限纯 ASCII）；私有编译选项 `/W4`、`/Zc:__cplusplus`、`/Zc:preprocessor` 及原生 `CMAKE_COMPILE_WARNING_AS_ERROR`；动态模式公共 ABI 避免直接导出 STL 成员（不全局屏蔽 `C4251`）；仅允许 `Tests/` 链接 `Catch2::Catch2WithMain`。
  - `DocumentationRules.md` 第 3/4.3/8/9 节：文档用中文，代码标识符与公共 API 注释用英文；修改 `Approved` 规范文档须重新经负责人批准并在“审批记录”表追加一行；公共 API 须包含用途、参数、返回值、前置条件、线程安全性（如适用）、错误行为。
  - `EnvironmentRequirements.md` E07/E08：Python 3.11+（`requirements.txt` 固定第三方包版本）；`clang-format` + `clang-tidy` 固定一个 LLVM 版本。
- **本机环境现状**：已安装 `Python 3.14.10`，尚未安装全局 `clang-format` / `clang-tidy`。
- **受影响的文档与文件**：见 §7 完整清单。

## 3. 调研

关键结论均标注来源与可信度等级（按 `DocumentationRules.md` 第 11.3 节 A～D 级）：

| 结论 | 来源 | 可信度 |
|---|---|---|
| PyPI 的 `clang-format` 与 `clang-tidy` 包由社区（`github.com/ssciwr/clang-format-wheel`、`clang-tidy-wheel`）将 LLVM 官方二进制重新打包为 `py2.py3-none-win_amd64` wheel（与 Python 版本无关）。两包发布节奏可能错位（核查时 `clang-tidy` 最新 `23.1.7`、`clang-format` 最新 `23.1.5`，二者均提供 Windows wheel 的共同精确版本为 **`23.1.4`**） | PyPI JSON API / `ssciwr` 仓库 | A（上游二进制）/ B（第三方打包） |
| Clang Tooling 会根据 `compile_commands.json` 首参数（如 `cl.exe`）自动推断 cl 驱动模式；显式 `--extra-arg-before=--driver-mode=cl` 可作为防御性冗余。真正的前提是：① 须在已初始化 `vcvars`（含 `INCLUDE`）的环境中运行；② MSVC STL 对 Clang 有最低版本检查（`STL1000`），升级 VS 时可能须同步升级 LLVM 版本 | LLVM Clang Tooling 文档与 MSVC STL 源码 | A |
| `clang-tidy` 在 cl 驱动模式下会将编译数据库里的 `/W4`、`/WX` 映射为 Clang 的 `-Wall -Wextra -Werror`，导致 Clang 独有警告（`clang-diagnostic-*`）无视 `.clang-tidy` 的 `WarningsAsErrors` 设置直接变成错误 | LLVM `clang-tidy` 实践与驱动映射行为 | B |
| `Ninja Multi-Config` 的 `compile_commands.json` 无 `configuration` 字段，构型仅体现在 `output`（或 `/Fo`）路径的 `/<Config>/` 段；且数据库含 `ThirdParty/` 的 TU，不含独立工程 `Tests/ConsumerTest/` | CMake Ninja Multi-Config 文档 | A |
| 实时 3D/游戏引擎普遍在运行时代码禁用抛出异常与标准 RTTI/`dynamic_cast`，改用错误码/`Result` 及轻量自定义类型标记 | C++ Core Guidelines 对比与主流引擎工程实践 | B |
| MSVC STL 中 `_HAS_EXCEPTIONS=0` 属于**未写入文档、官方不支持的配置**（与 `/MD` 或 `/MT` 无直接绑定关系）。`Catch2` 若仅在 `Tests/` 目标保持 `/EHsc`，仍可使用默认断言；仅当全工程禁用异常时才须配置 `CATCH_CONFIG_DISABLE_EXCEPTIONS` | MSVC STL 维护说明 / Catch2 文档 | B/C |
| `clang-tidy` 的 `bugprone-exception-escape` 仅检查异常是否从 `noexcept` 函数/析构函数/`main` 逃逸，**不会**拦截 `throw`/`try`/`catch`/`dynamic_cast`/`typeid` 的使用 | LLVM `clang-tidy` 官方文档 | A |
| `clang-tidy` 的 `readability-identifier-naming` 可将大部分命名规则机器化，但无法识别 POD/聚合语义，只能按访问级别区分，且须对 STL/语言约定名称配置豁免正则 | LLVM `clang-tidy` 官方文档 | A |

## 4. 候选方案

按三个核心决策维度拆分候选方案：

### 维度 A：C++ 异常与 RTTI 策略

- **方案 E1（推荐）：规范层禁用异常与 RTTI + 脚本词法拦截（保留编译选项兼容性）**
  - **做法**：在 `CodingStandards.md` 中明确规定 `Source/` 运行时代码禁止 `throw`/`try`/`catch`（除明确标注的第三方适配层外）及 `dynamic_cast`/`typeid`；**执行手段**：在 `Scripts/CheckCode.py` 中对 `Source/**` 做轻量词法扫描（剥离注释与字符串字面量后匹配 `\bthrow\b`、`\btry\b`、`\bcatch\s*\(`、`\bdynamic_cast\b`、`\btypeid\b`，命中即失败，支持受控白名单注释与适配层路径豁免），并配合 `clang-tidy` 的 `bugprone-exception-escape` 检查 `noexcept` 接口异常逃逸。阶段 1～2 不强加 `_HAS_EXCEPTIONS=0` 或移除 `/EHsc`，保留与 `ADR-0001` `/MD[d]`、`Catch2` 默认行为及第三方库的完整兼容。
  - **可选变体 E1′**：异常仍按 E1 规范层禁用 + 词法拦截；**RTTI 立即仅对 `Source/` 启用 `/GR-`**（遇 `dynamic_cast`/`typeid` 触发 C4541 并在 `/WX` 下硬报错；与 `/MD[d]`、单 DLL 及 `Tests/` 的 Catch2 均不冲突，主要限制是 `std::any` 与 `std::function::target_type` 不可用；因需改动 `MJQBuildOptions`，属于对 `ADR-0001` 编译选项的补充）。
  - **优点**：避免使用 MSVC STL 不支持的 `_HAS_EXCEPTIONS=0`；从架构和自动化两层落实“无异常、无重型 RTTI”。
  - **缺点**：E1 的词法扫描为脚本级拦截而非编译器级硬拦截；编译器仍保留少量异常表元数据（及若不选 E1′ 则保留 RTTI 元数据）。

- **方案 E2：对 `Source/` 全局禁用异常（移除 `/EHsc` + `_HAS_EXCEPTIONS=0`）和 RTTI（`/GR-`）**
  - **做法**：在 `CMake/CompilerOptions.cmake` 中为 `Source/` 关闭异常和 RTTI；`Tests/` 目标继续保持 `/EHsc` 以兼容默认 `Catch2`。
  - **优点**：编译器级硬拦截，二进制更小。
  - **缺点**：须维护 `Source/` 与 `Tests/` 两套异常编译选项；`_HAS_EXCEPTIONS=0` 不受 MSVC STL 官方支持，`Source/` 中调用可能抛异常的 STL 接口时行为不受支持。

- **方案 E3：完全允许使用 C++ 异常和 RTTI**
  - **做法**：遵循通用 C++ Core Guidelines，允许引擎公共 API 抛出异常和使用 `dynamic_cast`。
  - **优点**：编码门槛最低，与 STL 默认风格一致。
  - **缺点**：违背实时 3D 引擎确定性延迟要求，破坏 DLL 跨边界异常安全，不利于后续脚本绑定与多线程渲染演进。

### 维度 B：LLVM 工具（`clang-format` / `clang-tidy`）安装与版本固定

- **方案 T1（推荐）：PyPI `ssciwr` 打包 wheel 写入 `requirements.txt`，两包严格锁定完全相同的 `X.Y.Z`**
  - **做法**：在仓库根目录创建 `requirements.txt`，精确锁定 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`（二者在 PyPI 均提供 `py2.py3-none-win_amd64` wheel，与 Python 3.11+ / 3.14 无关；可选附 `--require-hashes` 降低供应链风险），推荐安装至 `.venv` 虚拟环境。
  - **优点**：完全对齐 `EnvironmentRequirements.md` E07/E08；一条 `pip install` 即可在多机与 CI 获得完全一致的同版二进制；避免工具版本错位引发配置文件解析差异。
  - **缺点**：属第三方社区重新打包（非 LLVM 官方直发），升级时须挑选两包同时发布的 `X.Y.Z` 版本；IDE 自带 `clang-format` 若未指向 `.venv` 会产生版本错位（需在脚本与文档中约束）。

- **方案 T2：PyPI `clang-tools` 管理器 + 指定版本号**
  - **做法**：`requirements.txt` 安装 `clang-tools`，再运行 `clang-tools install clang-format clang-tidy --version <N>`。
  - **优点**：按主版本拉取成对工具。
  - **缺点**：引入二次下载步骤，离线复用与 CI 缓存不如 `pip install -r requirements.txt` 直观。

- **方案 T3：LLVM 官方 Windows 安装包 / winget**
  - **做法**：每台机器与 CI 安装完整 LLVM 官方发行版。
  - **优点**：官方直发且含完整 `clang-cl` 工具链。
  - **缺点**：体积大，且与负责人“优先采用 Python 包”偏好不符。

### 维度 C：`clang-tidy` 规则集与执行严格度

- **方案 S1（推荐）：高信噪比基线（明确“启用 / 禁用”清单）+ 统一由 `WarningsAsErrors` 控错**
  - **做法**：启用明确的高信噪比检查集（见 §6.3），禁用已知噪音/冲突规则并记录豁免理由；`Scripts/CheckCode.py` 追加 `--extra-arg=/WX-` 解除编译数据库里 `/WX` 对 Clang 独有警告的强制升级，再由 `.clang-tidy` 的 `WarningsAsErrors` 统一判定失败。
  - **优点**：真实拦截缺陷、性能、隐式转换与命名违规，同时误报可控、依赖豁免表演进。
  - **缺点**：不覆盖全部 `clang-tidy` 检查；需维护明确的禁用/豁免清单。

- **方案 S2：几乎全量开启并设为报错**
  - **优点**：静态约束最严。
  - **缺点**：对 3D 底层引擎（指针运算、魔数、位操作）误报极多，迫使代码充满 `// NOLINT`，维护成本高。

- **方案 S3：仅启用 `clang-format`，暂不强制 `clang-tidy`**
  - **优点**：上手最快。
  - **缺点**：无法自动捕获内存/生命周期/隐式转换/命名违规，不满足 REQ-0002 目标。

## 5. 方案对比

| 维度 | 推荐组合（E1 + T1 + S1） | 激进组合（E2 + T3 + S2） | 保守组合（E3 + T2 + S3） |
|---|---|---|---|
| 性能与确定性 | 规范与词法拦截保证零异常/无重型 RTTI，检查耗时可控 | 编译期硬禁用，但全量 tidy 耗时高 | 允许异常/RTTI，不利于实时延迟 |
| 开发成本 | 低（`pip install` + 一键脚本，误报可控、依赖豁免表维护） | 高（双异常构型 + 大量 `NOLINT`） | 低（但缺乏有效静态防线） |
| 维护成本 | 低（同版锁死 + 清晰豁免表） | 高（升级 LLVM 或接新库易大面积报错） | 中（风格与缺陷靠人工审查） |
| 与 `ADR-0001` 兼容性 | 完全兼容 `/MD[d]`、`Catch2`、`Ninja Multi-Config`、`ThirdParty` 豁免 | `Source/` 依赖未受支持的 `_HAS_EXCEPTIONS=0` | 缺乏足够静态检查，无直接 ADR 冲突 |
| 对后续扩展的影响 | 支撑 Vulkan/DX12、多线程渲染与 AI 编码一致性 | 接入新第三方库与跨模块维护阻力大 | 后期规范收紧重构成本高 |

## 6. 推荐方案

- **推荐组合**：**E1（可选 E1′）+ T1 + S1**

### 6.1 编码规范基线（`Docs/Standards/CodingStandards.md`）
- **排版与格式**：
  - 大括号：`Allman`（独占一行）；缩进：4 空格，禁止 Tab；
  - 命名空间：原生 `namespace MJQ::Core { ... } // namespace MJQ::Core` + `.clang-format` `NamespaceIndentation: None`（零缩进，不使用起止宏）；
  - 列宽：推荐 `120` 字符；指针与引用左对齐（`const char* name`、`Type& value`）；
  - 类访问限定符：`AccessModifierOffset: -4`（`public:` 与 `class` 顶格对齐）；
  - 头文件保护：统一 `#pragma once`；
  - `#include` 分组（组间空行、组内字母序）：① 当前文件对应头文件（尖括号 `<MJQ/...>`，启用 `MainIncludeChar: AngleBracket`）→ ② 其他项目头（`<MJQ/...>`）→ ③ 第三方库头 → ④ C/C++ 标准库头；
  - 文件编码 UTF-8 无 BOM、LF 换行、末尾空行；公共头文件仅限纯 ASCII（`ADR-0001`）。
- **C++20 特性边界**：推荐 `concepts`、`std::span`、`std::string_view`、`std::array`、`constexpr`/`consteval`、`[[nodiscard]]`、指定初始化器、强类型 `enum class`；禁止在公共头文件 `using namespace ...;`；避免可变全局状态和隐式单例依赖（`Scope.md`）。
- **异常与 RTTI（E1 完整契约）**：
  1. `Source/` 运行时代码禁止 `throw`/`try`/`catch` 与 `dynamic_cast`/`typeid`（由 `Scripts/CheckCode.py` 词法扫描拦截，或若选 E1′ 则 RTTI 由 `/GR-` 硬拦截）；
  2. **第三方适配层例外**：仅明确标注的第三方适配层文件（如 `Src/ThirdPartyAdapters/` 或带受控白名单注释）允许 `try`/`catch` 并转换为错误码，异常**不得**离开适配层；
  3. **STL 异常与致命错误**：`std::bad_alloc`、`at()` 越界等 STL 异常视为致命错误，在 `noexcept` 接口中触发 `std::terminate`（由 `bugprone-exception-escape` 辅助检查非预期逃逸）；
  4. **DLL 边界与回调**：公共 API 一律标注 `noexcept`；用户传入回调须为 `noexcept`，异常穿越 `MJQEngine.dll` 边界属于未定义契约；
  5. **`Tests/` 与 `Examples/`**：`Tests/` 允许测试代码使用异常相关断言（如 Catch2 `REQUIRE_THROWS`），`Examples/` 建议遵守无异常风格。
- **动态模式 ABI 约束**：公共导出类避免直接暴露 STL 成员（不全局屏蔽 `C4251`）。
- **Doxygen 英文注释**：公共 API 使用 `/** ... */`，固定标签写法：`@brief`、`@param`、`@return`、`@pre`、`@note Thread safety: ...`、`@note Errors: ...`（启用 `-Wdocumentation` 校验参数名一致性）。

### 6.2 命名规范基线（`Docs/Standards/NamingConventions.md`）

| 对象 | 规则 | 示例 | `readability-identifier-naming` 映射与豁免 |
|---|---|---|---|
| 命名空间 | 大写/PascalCase，细化到模块 `MJQ::<Module>`（与 `MJQ::Core` 目标对齐） | `MJQ::Core`、`MJQ::RHI` | `NamespaceCase: CamelCase`（或按需 `IgnoredRegexp` 放行全大写缩写 `MJQ`/`RHI`） |
| 类 / 结构体 / 接口 / Concept / 类型别名 | `PascalCase` 无前缀 | `EngineBuildInfo`、`Arithmetic` | `ClassCase`/`StructCase`/`TypeAliasCase: CamelCase`；STL 兼容名（`value_type`/`iterator` 等）豁免 |
| 函数 / 方法 | `PascalCase` | `GetEngineBuildInfo()` | `FunctionCase`/`MethodCase: CamelCase`；豁免 `main`、`begin`/`end`/`size`/`data`/`swap`、协程约定名 |
| 局部变量 / 函数参数 / 局部 `const` | `camelCase` | `vertexCount`、`info` | `LocalVariableCase`/`ParameterCase: camelBack` |
| `public` 数据成员 | `camelCase`（无前缀；含 `private` 成员的类型不得同时含 `public` 数据成员） | `majorVersion` | `PublicMemberCase: camelBack` |
| `private` / `protected` 成员 | `m_` + `camelCase` | `m_device` | `PrivateMemberPrefix: m_`、`ProtectedMemberPrefix: m_`、`camelBack` |
| 静态成员变量（非 `constexpr`） | `s_` + `camelCase` | `s_instanceCount` | `StaticMemberPrefix: s_`、`camelBack` |
| `constexpr` 变量 / 全局与类作用域常量（含 `static constexpr`） | `k` + `PascalCase`（优先于 `s_`） | `kMaxFramesInFlight` | `ConstexprVariablePrefix: k`、`GlobalConstantPrefix: k`、`ClassConstantPrefix: k`、`CamelCase` |
| 枚举类型 / 枚举值 | 强制 `enum class`，`PascalCase`；避开系统/X11 宏高危词；跨 ABI/序列化显式底层类型（标志位运算辅助宏留待 Core 模块提供） | `enum class CullMode : std::uint8_t { Disabled, Back }` | `EnumCase`/`EnumConstantCase: CamelCase` |
| 宏 | `MJQ_` + `UPPER_SNAKE_CASE` | `MJQ_ENGINE_API` | `MacroDefinitionCase: UPPER_CASE`；豁免 `ADR-0001` 的 `MJQENGINE_STATIC_DEFINE` 与 `generate_export_header` 生成宏（如 `MJQ_ENGINE_NO_EXPORT`、`MJQ_ENGINE_DEPRECATED`） |
| 模板参数 | `PascalCase`（单字母 `T` 允许） | `T`、`VertexType` | `TemplateParameterCase: CamelCase` |
| 匿名命名空间可变静态变量 | `g_` + `camelCase`（原则上避免） | `g_debugCounter` | 人工与代码审查约束 |
| C++ 文件名 | 统一 `.h` / `.cpp`，`PascalCase`（行业惯例 `main.cpp` 可保留）；`ThirdParty/` 豁免 | `EngineInfo.h`、`EngineInfo.cpp` | 脚本校验（可选） |
| Python 脚本文件名 | `PascalCase.py`（如 `CheckCode.py`） | `Scripts/CheckCode.py` | 与仓库文件命名统一 |
| 专有名词 | 按习惯大小写，不强行拆写 | `RHI`、`OpenGL`、`DirectX12`、`API` | 命名正则中对 `MJQ`/`RHI`/`API` 等缩写显式放行 |

### 6.3 `.clang-format`、`.clang-tidy`、`requirements.txt` 与 `Scripts/CheckCode.py` 草案

- **`.clang-format` 关键项**（以 `LLVM` 为基底）：
  - `Standard: c++20`、`BreakBeforeBraces: Allman`、`IndentWidth: 4`、`UseTab: Never`、`AccessModifierOffset: -4`、`NamespaceIndentation: None`、`ColumnLimit: 120`、`PointerAlignment: Left`、`InsertBraces: true`、`LineEnding: LF`、`InsertNewlineAtEOF: true`、`MainIncludeChar: AngleBracket`、`IncludeBlocks: Regroup`、`SortIncludes: CaseSensitive`（实施时以 `23.1.4` 的 `--dump-config` 校验结构与 `BeforeLambdaBody` 实际取值），并配 `IncludeCategories` 区分 `<MJQ/...>`、第三方头（含 `/` 或 `.`）与标准库头。
- **`.clang-tidy` 关键项草案**：
  - `Checks` 启用：`bugprone-*`、`clang-analyzer-*`、`performance-*`、`modernize-use-nullptr`、`modernize-use-override`、`modernize-use-using`、`modernize-pass-by-value`、`modernize-use-emplace`、`modernize-redundant-void-arg`、`modernize-use-equals-default`、`google-explicit-constructor`、`cppcoreguidelines-special-member-functions`、`cppcoreguidelines-init-variables`、`misc-definitions-in-headers`、`misc-redundant-expression`、`misc-unconventional-assign-operator`、`misc-misplaced-const`、`readability-identifier-naming`、`readability-const-return-type`、`readability-redundant-control-flow`；
  - `Checks` 禁用（豁免理由）：`-bugprone-easily-swappable-parameters`（误报极多）、`-performance-enum-size`（仅跨 ABI/序列化指定底层类型）、`-modernize-use-trailing-return-type`（不符合项目函数风格）、`-cppcoreguidelines-avoid-magic-numbers` / `-readability-magic-numbers`（3D 参数误报多）、`-cppcoreguidelines-pro-type-reinterpret-cast`（UTF-8 字面量等底层场景合法需要）；
  - `WarningsAsErrors: '*'`（配合脚本 `--extra-arg=/WX-` 屏蔽 MSVC 编译数据库 `/WX` 传染 Clang 独有警告；`-Wdocumentation` 通过 `ExtraArgs` 启用）；
  - `HeaderFilterRegex: '.*[/\\](Source|Tests|Examples)[/\\].*'`（兼容 Windows 反斜杠），`ExcludeHeaderFilterRegex: '.*[/\\](ThirdParty|out)[/\\].*'`，`SystemHeaders: false`；
  - `CheckOptions`：按 §6.2 表格映射 `readability-identifier-naming.*`，并实测 `static constexpr` 优先级与 `MJQ`/`RHI` 缩写豁免。
- **`requirements.txt`**：锁定 `clang-format==23.1.4` 与 `clang-tidy==23.1.4`（建议附 `--require-hashes`）。
- **`Scripts/CheckCode.py`**：
  - 纯 Python 标准库；文件来源使用 `git ls-files`（自动排除 `out/` 与未跟踪文件；硬性排除 `ThirdParty/**`）；
  - 优先使用 `sys.executable` 同环境 `Scripts/` 下的 `clang-format` / `clang-tidy`，启动时校验 `--version` 与 `requirements.txt` 一致；
  - `--tidy` 前检查 `INCLUDE` 或 `VCToolsInstallDir`（缺失则明确报错提示初始化 `vcvars`）；
  - **构型过滤**：读取 `<build-dir>/compile_commands.json`，按 `output` 字段（缺省回退至 `/Fo`）匹配 `[/\\]<Config>[/\\]`，剔除 `ThirdParty/` 与构建目录生成文件，写出临时数据库 `out/tidy/<preset>-<config>/compile_commands.json` 后以 `-p` 传入；防御性附带 `--extra-arg-before=--driver-mode=cl` 与 `--extra-arg=/WX-`；对不在数据库中的文件（如独立工程 `Tests/ConsumerTest/Main.cpp`）显式输出“未做 tidy 检查”，不静默跳过；
  - 内置 `Source/**` 异常/RTTI 词法扫描（剥离注释与字符串字面量，支持受控白名单）；
  - 支持 `--format`、`--fix`、`--tidy`、`--all`（默认）、`--changed`、`--jobs N`（默认 CPU 核数并发）、`--self-test`（临时目录构造格式/命名/异常负例验证退出码为非零并自动清理）；
  - 退出码：`0` 通过、`1` 检查违规、`2` 环境或配置错误；显式 UTF-8 无 BOM 与 LF 读写（`AI/Lessons.md` L0003）。

### 6.4 风险及应对
1. **IDE 自带 `clang-format` 版本错位**：VS 2022 / VS Code 自带版本可能与 `23.1.4` 不一致 → 脚本强校验版本；`EnvironmentRequirements.md` E08 说明将 IDE 格式化器指向 `.venv\Scripts\clang-format.exe`。
2. **VS / MSVC STL 升级触发 Clang `STL1000` 检查**：未来升级 VS 可能导致 `clang-tidy 23.1.4` 拒绝解析新 STL → 记为 E08 重新评估触发条件，升级 VS 时同步评估升级 `requirements.txt`。
3. **Windows 路径反斜杠导致头文件漏检**：已通过 `[/\\]` 正则规避，并由 `--self-test` / 负例包含头文件违规用例兜底。

## 7. 实施概要

- **涉及的文件**：
  - 新建：`Docs/Standards/CodingStandards.md`、`Docs/Standards/NamingConventions.md`、`.clang-format`、`.clang-tidy`、`requirements.txt`、`Scripts/CheckCode.py`。
  - 修改（已批准规范文档，须在末尾“审批记录”表追加一行）：`Docs/Environment/EnvironmentRequirements.md`（E07/E08 补充 `.venv`、`clang-format==23.1.4` / `clang-tidy==23.1.4`、IDE 指向与重新评估条件）、`Docs/Standards/DocumentationRules.md`（去除“待编写”标注）、`AGENTS.md`（§6 补充一键检查命令）。
  - 最小骨架迁移清单（已核对实际文件与行号）：
    - `Source/Core/Include/MJQ/Core/EngineInfo.hpp` → 重命名为 `EngineInfo.h`（同步 `mjq::core` → `MJQ::Core`、`NamespaceIndentation: None`）；
    - `Source/Core/Src/EngineInfo.cpp`（更新 `#include` 与 `MJQ::Core`）；
    - `Source/CMakeLists.txt` L7（`_mjq_core_headers`）、L15（`_mjq_export_header` 改为 `EngineExport.h`）；
    - `CMake/PackageConfig.cmake` L32（`EngineExport.hpp` → `EngineExport.h`；L28 已含 `PATTERN "*.hpp" PATTERN "*.h"`，可保持或精简）；
    - `Tests/SmokeTests.cpp`、`Tests/ConsumerTest/Main.cpp`、`Examples/MinimalApp/Main.cpp`（更新 `#include` 与 `MJQ::Core`）。
    - *历史交付记录（`Work/Deliveries/`、`Work/Tasks/BuildAndDependencyManagement/`）保留原样，不修改。*
- **对公共 API 的影响**：**包含一次公共 API / ABI 变更**（命名空间 `mjq::core` → `MJQ::Core`，头文件后缀 `.hpp` → `.h`）。当前无任何外部消费者，影响仅限仓库内部；提请负责人在关卡 2 一并显式批准。
- **是否引入第三方库**：不引入引擎运行时或测试用 C++ 第三方库；仅通过 `requirements.txt` 引入开发期 Python CLI 工具包（`clang-format` / `clang-tidy`），不进入 `ThirdParty/` 与 SDK。
- **测试思路**：
  1. 在 `.venv` 安装 `requirements.txt`，记录 `clang-format --version` / `clang-tidy --version`（确认均为 `23.1.4`）；
  2. 删除 `out/` 后全新配置 `windows-msvc` 与 `windows-msvc-shared` 预设，避免旧 `EngineExport.hpp` 残留掩盖漏改；
  3. 运行 `python Scripts/CheckCode.py --all --build-dir out/b/windows-msvc --config Debug`（验证格式、命名、词法扫描与 `clang-tidy` 全通过，且无 `ThirdParty/` 误扫、`Tests/ConsumerTest/Main.cpp` 有显式提示）；
  4. 运行 `python Scripts/CheckCode.py --self-test` 验证格式/命名/头文件/异常负例均能返回非零退出码；
  5. 运行 `cmake --build --preset windows-msvc-debug`、`windows-msvc-shared-debug`、`ctest --preset test-debug`、`test-shared-debug` 以及 `cmake --install` + `Tests/ConsumerTest` 安装后使用方端到端测试，确保零警告、零回归。
- **预计工作量**：中小（1 次实施会话可完成）。

## 8. 交叉评审意见（L 级）

- **评审模型**：Claude Opus 5.5（Medium），独立只读审查（2026-12-15）。
- **总体结论**：**修改后通过**（推荐方向 E1 + T1 + S1 成立，提出 R01–R23 共 23 条：8 项必须修改、10 项建议修改、5 项仅供参考）。
- **意见处理摘要**（全部逐条核实并落实于 v4）：
  - **必须修改（R01–R08，全部采纳）**：修正 `_HAS_EXCEPTIONS=0` 与 Catch2 论据（R01）；为 E1 补齐脚本词法拦截手段并修正 `bugprone-exception-escape` 描述（R02）；补齐第三方适配层/STL 异常/DLL 边界/`Tests` 契约（R03）；显式声明公共 API/ABI 变更并修正现有代码“完全一致”表述（R04）；补齐 `CMake/PackageConfig.cmake` L32 与 `Source/CMakeLists.txt` L7/L15 及删 `out/` 重验（R05）；明确 `compile_commands.json` 构型过滤与 `ConsumerTest` 未纳入提示（R06）；增加 `--extra-arg=/WX-` 隔离策略（R07）；修正命名表与 `readability-identifier-naming` 映射及宏豁免（R08）。
  - **建议修改（R09–R18，全部采纳）**：注明 `ssciwr` 打包与锁定共同版本 `23.1.4`（R09）；脚本校验环境工具版本并补充 IDE 指向说明（R10）；修正 `--driver-mode=cl` 措辞并增加 `vcvars`/`STL1000` 检查与风险（R11）；补齐 `AccessModifierOffset: -4`、`MainIncludeChar: AngleBracket` 等 `.clang-format` 关键项（R12）；给出 `.clang-tidy` 明确启用/禁用清单（R13）；使用 `[/\\]` 跨平台头文件过滤正则（R14）；固定 Doxygen 标签并启用 `-Wdocumentation`（R15）；删除无效 `C1–C3` 引用（R16）；补充审批记录追加与 `AGENTS.md` §6 更新（R17）；补充 `--jobs`/`git ls-files`/退出码/`--changed`（R18）。
  - **仅供参考（R19–R23，全部采纳）**：修正 §5 表措辞（R19）；补充可选变体 `E1′`（对 `Source/` 立即启用 `/GR-`）供拍板（R20）；明确 Python 脚本 `PascalCase.py` 命名规则（R21）；预留标志位枚举运算辅助约定（R22）；纳入 `--self-test` 负例自检（R23）。

## 9. 审批结论（负责人）

- **结论**：批准
- **日期**：2026-12-15
- **意见**：批准方案 v4，采用 `E1 + T1 + S1`（异常与 RTTI 由规范层 + `Scripts/CheckCode.py` 词法拦截，暂不启用 `/GR-` 与 `_HAS_EXCEPTIONS=0`），同意本次最小骨架公共 API/ABI 变更（`mjq::core` → `MJQ::Core`、`EngineInfo.hpp`/`EngineExport.hpp` → `.h`）。
- **授权**：授予 **L2 开发权限**，按 §7 文件清单创建/修改文档、配置、脚本、最小骨架并执行构建与测试验证（不含 git 提交）。

## 变更记录

| 版本 | 日期 | 变更内容 | 变更原因 |
|---|---|---|---|
| 1 | 2026-12-15 | 初版 | 根据已确认的 REQ-0002（版本 2）完成调研并起草方案，提交初审与交叉评审请示 |
| 2 | 2026-12-15 | 命名空间改为 `MJQ::<Module>` 并增加 `NamespaceIndentation: None` 与宏别名权衡说明；采纳枚举 4 条宏冲突防护；自有头文件后缀统一为 `.h`；同步最小骨架迁移清单 | 响应负责人初审意见 |
| 3 | 2026-12-15 | 确认采用原生 `namespace MJQ::Core { ... }` + `NamespaceIndentation: None`（不使用起止宏），进入外部交叉评审 | 负责人确认并同意发起交叉评审 |
| 4 | 2026-12-15 | 全面采纳独立交叉评审 R01–R23，补齐词法拦截、例外契约、`Checks`/`CheckOptions` 草案、`compile_commands.json` 构型过滤、`/WX` 隔离、`PackageConfig.cmake` L32 迁移清单、精确版本 `23.1.4`、`--self-test` 及 `E1′` 备选变体 | 独立交叉评审（Claude Opus 5.5 Medium）修订闭环，提交关卡 2 审批 |
