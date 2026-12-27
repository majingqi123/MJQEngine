---
Title: Runtime 模块人工验收指南
Summary: 指导负责人运行 SkyboxApp 并核验阶段 2 天空盒可运行示例、窗口调整与 ESC 退出
ReadWhen: 人工验收 REQ-0013 Runtime 模块时
Status: Final
Owner: MJQ
Created: 2026-12-27
Updated: 2026-12-27
Related: REQ-0013, PROP-0013, ADR-0012, DevelopmentReport.md
---

# Runtime 模块人工验收指南

## 1. 运行准备

已构建生成的可执行文件（任选静态版或共享版）：
- **静态 Debug**：`out\b\windows-msvc\bin\Debug\MJQSkyboxApp.exe`
- **共享 Debug**：`out\b\windows-msvc-shared\bin\Debug\MJQSkyboxApp.exe`

在仓库根目录 PowerShell 中直接运行即可（程序内置仓库根 `Shaders/` 定位与当前工作目录回退）：

```powershell
.\out\b\windows-msvc\bin\Debug\MJQSkyboxApp.exe
```

## 2. 验收步骤与预期结果

1. **启动与窗口显示**：
   - **预期**：弹出标题为 `MJQEngine SkyboxApp (ESC to exit)` 的 `1280×720` 窗口，无报错弹窗或崩溃。
2. **天空盒与调试辅助线渲染**：
   - **预期**：背景为深蓝色纯色天空盒，地面显示白色/默认调试网格与原点 RGB 三轴（`+X` 红、`+Y` 绿、`+Z` 蓝）。
3. **窗口 Resize 与最小化恢复**：
   - **操作**：拖动调整窗口大小 → 最小化窗口保持 1 秒 → 恢复窗口。
   - **预期**：过程平稳无崩溃、无黑屏卡死，恢复后画面按新尺寸正常显示。
4. **按键退出与摘要输出**：
   - **操作**：按下 `ESC` 键（或点击窗口右上角关闭按钮）。
   - **预期**：窗口正常关闭，进程退出码为 `0`，控制台输出 `Runtime` 模块 Debug 统计摘要。
