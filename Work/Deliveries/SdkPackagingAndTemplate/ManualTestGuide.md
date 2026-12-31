---
Title: 1.0 SDK 打包、天空盒项目模板与配套文档 人工验收指南
Summary: 指导负责人在仓库外独立目录解压静态与共享 SDK、编译运行 SkyboxTemplate 并核验窗口天空盒显示、Resize 与 ESC 退出
ReadWhen: 人工验收 REQ-0014 SDK 归档与天空盒项目模板时
Status: Final
Owner: MJQ
Created: 2026-12-31
Updated: 2026-12-31
Related: REQ-0014, PROP-0014, ADR-0013, DevelopmentReport.md
---

# 1.0 SDK 打包、天空盒项目模板与配套文档 人工验收指南

## 1. 验收产物

- 静态 SDK：`out\sdk\MJQEngine-SDK-0.1.0-windows-x64-static.zip`
- 共享 SDK：`out\sdk\MJQEngine-SDK-0.1.0-windows-x64-shared.zip`

## 2. 验收步骤与预期结果

### 步骤 1：解压并核查归档结构

将两个 `.zip` 分别解压到仓库外的独立目录（例如 `C:\Temp\MJQSdkTest\static` 与 `C:\Temp\MJQSdkTest\shared`），不要混用或覆盖在同一前缀下。

- **预期**：
  - 各自包含同名顶层目录，内含 `include/`、`lib/`（共享版另有 `bin/`）、`share/MJQEngine/Shaders/`、`templates/SkyboxTemplate/`、`docs/README.md` 与 `ThirdPartyNotices.txt`；
  - 无任何 `.pdb` 文件，静态版无 `.dll`；
  - 浏览器或编辑器打开 `docs/README.md` 及 `docs/SDK/QuickStart.md`、`ApiOverview.md`、`KnownLimitations.md`，阅读清晰且链接可正常跳转。

### 步骤 2：配置并编译 `SkyboxTemplate`

- **方式 A（VS 免配置直开）**：直接用 Visual Studio 2022 打开解压目录中的 `templates/SkyboxTemplate/`，无需修改 `CMakeSettings.json` 或手动指定 `CMAKE_PREFIX_PATH`，模板会自动回退到上两级的 SDK 根目录，直接按 **F5** 编译运行。
- **方式 B（脱离 SDK 独立构建）**：将解压后的 `templates/SkyboxTemplate/` 复制到另一个独立目录（例如 `C:\Temp\MySkyboxStatic` 和 `C:\Temp\MySkyboxShared`），在 **Developer PowerShell for VS 2022** 中执行：

```powershell
# 静态 SDK 示例
cmake -S C:\Temp\MySkyboxStatic -B C:\Temp\MySkyboxStatic\build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Temp/MJQSdkTest/static/MJQEngine-SDK-0.1.0-windows-x64-static"
cmake --build C:\Temp\MySkyboxStatic\build

# 共享 SDK 示例（同样验证无需手动修改 PATH）
cmake -S C:\Temp\MySkyboxShared -B C:\Temp\MySkyboxShared\build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="C:/Temp/MJQSdkTest/shared/MJQEngine-SDK-0.1.0-windows-x64-shared"
cmake --build C:\Temp\MySkyboxShared\build
```

- **预期**：
  - 两次配置与编译均零错误完成；
  - `build\Shaders\` 目录已自动拷贝到 `SkyboxTemplate.exe` 同级目录；
  - 共享版 `build\` 下已自动拷贝 `MJQEngine.dll`。

### 步骤 3：跨工作目录启动与交互验收

从任意非构建目录（例如 `C:\`）运行或直接双击两个版本的 `SkyboxTemplate.exe`：

```powershell
Set-Location C:\
C:\Temp\MySkyboxStatic\build\SkyboxTemplate.exe
C:\Temp\MySkyboxShared\build\SkyboxTemplate.exe
```

- **预期**：
  1. 弹出标题为 `MJQEngine SkyboxTemplate (ESC to exit)` 的 `1280×720` 窗口，无报错弹窗；
  2. 显示深蓝色纯色天空盒、地面调试网格与原点 RGB 三轴（`+X` 红、`+Y` 绿、`+Z` 蓝）；
  3. 拖动调整窗口大小 → 最小化 1 秒 → 恢复，过程平稳无黑屏或崩溃；
  4. 按 `ESC` 键后窗口正常关闭，进程退出码为 `0`（`$LASTEXITCODE -eq 0`）。
