---
Title: Renderer 模块人工测试说明
Summary: 负责人进行 REQ-0012 关卡 4 人工验收的步骤、预期结果与重点确认项
ReadWhen: 人工验收 Renderer 模块时
Status: Final
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0012, PROP-0012, ADR-0011
---

# Renderer 模块人工测试说明

## 1. 准备

- **运行程序**：`MJQRendererTests.exe`（位于 `out/b/windows-msvc/bin/Debug/`）及安装后的 `Tests/ConsumerTest`。
- **环境要求**：Windows 11、Visual Studio 2022（MSVC 14.44）、支持 OpenGL 4.3/4.5+ 的显卡驱动。

## 2. 测试步骤

| 步骤 | 操作 | 预期结果 | 实际结果（负责人填写） |
|---|---|---|---|
| 1 | 运行 `out\b\windows-msvc\bin\Debug\MJQRendererTests.exe --reporter compact` | 输出 `All tests passed (166459 assertions in 13 test cases)`，退出码 `0` | |
| 2 | 执行静态 Debug 安装后配置、编译并运行 `Tests/ConsumerTest` | 输出 `ConsumerTest OK \| Shared=OFF`，安装树 `share/MJQEngine/Shaders` 含全部 6 个着色器 | |
| 3 | 审阅 `Docs/Architecture/Modules/Renderer.md` 与 `DevelopmentReport.md` | 公共 API、依赖边界、着色器/色彩空间/回退契约与 4 轮审查记录准确完整 | |

## 3. 重点确认项

1. **验证范围确认**：是否接受当前最终版仅复跑静态 `windows-msvc` Debug 一个构型，或要求交付前补跑其余 5 个构型与动态 `ConsumerTest`。
2. **既有 RHI 失败项处置**：是否同意将 `RHI.RenderPassAndReadback`（R19，非本任务引入）单独登记跟踪，不阻断 `REQ-0012` 验收。
3. **关卡 4 验收与后续动作**：是否批准 `REQ-0012` 验收通过、将 `Docs/Architecture/Modules/Renderer.md` 转为 `Approved`、更新 `FeatureCapabilities.md`/`Glossary.md`/`TechDebt.md`（`TD-0002`），以及是否授予 L3 提交推送权限。

## 4. 已知的不影响验收的问题

- `ManualSrgb` 目标（`RGBA8Unorm`/`BGRA8Unorm`）下 `AlphaMode::Blend` 及半透明调试线在编码后 sRGB 空间混合，与 `RGBA8Srgb` 线性混合存在预期物理差异。
- `RHI.RenderPassAndReadback` 在本机 8×8 目标中心采样水平绿线失败（既有问题，本任务未改动 `Source/RHI/` 与 `Tests/RHI/`）。
