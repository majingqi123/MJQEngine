---
Title: Core 模块 测试计划
Summary: REQ-0006 Core 模块单元测试、静态/动态构建、ConsumerTest 与自动检查的验证矩阵
ReadWhen: 编写或执行 Core 模块测试时
Status: Completed
Owner: MJQ
Created: 2026-12-18
Updated: 2026-12-18
Related: REQ-0006, PROP-0006, ADR-0005, TaskList.md
---

# Core 模块 测试计划

## 1. 测试范围

覆盖 `REQ-0006` v2 第 4 节全部验收标准（AC3–AC6）：`Core` 全部子系统功能正确性、静态与动态（`MJQ_BUILD_SHARED=ON`）双模式零警告编译、安装 SDK `ConsumerTest` 端到端链接运行，以及 `CheckCode.py` / `CheckDocs.py` / `GenerateDocIndex.py --check` 自动化检查。

## 2. 自动化测试（AI 独立完成）

| 用例组 | 类型 | 验证内容 | 对应验收标准 |
|---|---|---|---|
| `BuildInfoTests` / `SmokeTests` | 单元 / API | `GetBuildInfo()` 5 个字段、`GetEngineName() == "MJQEngine"`、`GetEngineVersionString()`、动态/静态标志位 | AC3, AC4, AC6 |
| `TypesAndHandleTests` | 单元 | `AlignUp`/`AlignDown`/`IsPowerOfTwo`/`HashCombine`、枚举位运算掩码操作符、`Handle` 默认 64 位打包/拆包/`kInvalid`/世代 `0` 跳过、`NativeWindowHandle` POD 布局 | AC3, AC6 |
| `ErrorAndResultTests` | 单元 | `ErrorCodeToString`、模块码段常量、`Result<T>` 成功/失败/移动后 `InvalidState`、非平凡 `noexcept` 类型生命周期析构次数验证、`Result<void>`、`MakeError` `consteval` 字面量 | AC3, AC6 |
| `MathTests` | 单元 | `Vec2/3/4`、`Mat3/4`、`Quat`、`Aabb`/`Ray`；旋转向量锚点（`+Z` 旋 `+X→+Y` 等）；`FromEulerYxz` 与 `Quat` 一致性；`LookAt` 视图矩阵及平行 `up`/`target==eye` 退化；`TryInverse` 正交与奇异返回 `false`；`Perspective`/`Orthographic` 在 `ZeroToOne`/`ReversedZeroToOne`/`MinusOneToOne` 下的数字验收点 | AC3, AC6 |
| `MemoryTests` | 单元 | `SystemAllocator` 对齐分配/非 2 的幂返回 `nullptr`/成对释放/`nullptr` 释放；`LinearAllocator` 外部与父分配器模式、`Deallocate` 空操作、`Reset` 回绕；`PoolAllocator` 固定块分配回收、不匹配 `size` 返回 `nullptr`、耗尽与复位 | AC3, AC6 |
| `AssertAndFormatTests` | 单元 | `MJQ_ASSERT`/`MJQ_VERIFY` 编译期测试宏观察失败、常量求值路径 `constexpr` 兼容性；`FormatBuffer` `{}` 顺序替换、`{{`/`}}` 转义、占位符与参数数量不等降级、`string_view` 长度拷贝、超长 `"..."` 截断与 `\0` 结尾、ADL `FormatAppend` | AC3, AC6 |
| `LoggerTests` | 单元 / 并发 | 显式 `Logger` 注入、级别过滤短路、`AddSink`/`RemoveSink`、多线程并发写入同一 `Logger`（使用 `CHECK` 断言）竞态安全、`ConsoleLogSink` 基本输出 | AC3, AC6 |
| `ConsumerTest`（静态 + 动态） | 集成 / SDK | 安装 SDK 后外部 CMake 项目 `find_package(MJQEngine)` 链接 `MJQ::Engine` 编译运行并验证导出符号 | AC4, AC6 |
| `CheckCode.py` & `CheckDocs.py` | 静态门禁 | 格式、E1 无异常/RTTI 词法、公共头文件纯 ASCII、`clang-tidy`（含 `-Wdocumentation`、`bugprone-exception-escape`）、文档元数据与索引一致性 | AC4, AC5, AC6 |

## 3. 自动化辅助测试（AI 执行并分析）

无（`Core` 不含图形渲染输出或交互窗口）。

## 4. 人工测试（负责人）

关卡 4 交付时，由负责人审阅自动化测试报告、独立代码审查结论及必要时在本地 IDE 运行 `ctest` / `MinimalApp` 确认。

## 5. 性能测试

无独立性能基准测试门禁；通过单元测试与代码审查确认数学库 `constexpr` 内联与日志级别短路无额外堆分配。

## 6. 测试环境

- Windows + Visual Studio 2022（MSVC 14.44+）+ Ninja Multi-Config + CMake 预设 `windows-msvc`（静态）与 `windows-msvc-shared`（动态），Debug 与 Release 双构型；
- `.venv\Scripts\python.exe`（`clang-format==23.1.4`、`clang-tidy==23.1.4`）。
- `.venv\Scripts\python.exe`（`clang-format==23.1.4`、`clang-tidy==23.1.4`）。
