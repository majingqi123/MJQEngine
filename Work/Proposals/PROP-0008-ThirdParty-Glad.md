---
Title: Glad 第三方库评估
Summary: 基于官方一手实核数据评估引入 glad2 v2.0.8 离线预生成纯 C99 MX 多上下文 OpenGL 加载器源码的可行性、许可证、替代品对比与零导出符号隔离策略
ReadWhen: 审批 PROP-0008 引入 Glad 时；后续升级 OpenGL 扩展清单或替换加载器时
Status: Final
Owner: MJQ
Created: 2026-12-22
Updated: 2026-12-22
Related: REQ-0008, PROP-0008, ADR-0001, ADR-0004, ../../Docs/Standards/ThirdPartyPolicy.md
---

# Glad 第三方库评估

> 本评估作为 [PROP-0008](PROP-0008-RHIAndOpenGLBackend.md) 的附件，随方案一起审批；存放于 `Work/Proposals/PROP-0008-ThirdParty-Glad.md`，接入要求详见 `Docs/Standards/ThirdPartyPolicy.md`。

## 1. 用途

为 MJQEngine Layer 1 `RHI` 模块的 OpenGL 4.3 / 4.5+ Core 后端提供函数指针与扩展位加载能力，覆盖 OpenGL 4.3 Core 默认路径、OpenGL 4.5+ Core DSA / `glClipControl` 路径（生成 `gl:core=4.6` 以涵盖 4.3～4.6 入口点）及核心扩展（`GL_ARB_clip_control`、`GL_ARB_direct_state_access`、`GL_ARB_buffer_storage`、`GL_ARB_texture_storage`、`GL_ARB_vertex_attrib_binding`、`GL_KHR_debug`、`GL_EXT_texture_filter_anisotropic`）。

> **WGL 扩展加载去全局化决策（响应交叉评审 R08）**：`glad v2.0.8` 的 `wgl=1.0` 生成产物使用进程级静态函数指针。为彻底消除 `ThirdParty/Glad` 与 `RHI` 中的进程级全局可变函数指针表，本方案**不生成也不引入 `wgl.h`/`wgl.c`**，而是在 `RHI` 的 Win32 `Device::Impl` 内部于 Bootstrap 上下文上通过 `wglGetProcAddress` 直接加载所需的 5 个 WGL 扩展函数指针（`wglGetExtensionsStringARB`、`wglChoosePixelFormatARB`、`wglCreateContextAttribsARB`、`wglSwapIntervalEXT`、`wglGetPixelFormatAttribivARB`）并作为 `Device::Impl` 实例成员持有。

**为什么不自研 OpenGL 核心加载器**：OpenGL 4.3/4.5+ Core 涉及数百个精确的函数签名 typedef、枚举常量及扩展检测逻辑。手写全量 OpenGL 入口加载器既重复造轮子，又容易出现参数/调用约定错配；同时 `REQ-0008` 关卡 1 已明确偏好采用现有成熟加载器（如 `glad`）。

## 2. 基本信息

以下版本、Tag、Commit SHA、归档大小与 SHA-256 及预生成文件字节数均为 2026-12-22 通过 `git ls-remote`、下载官方归档与在临时隔离环境运行生成器实核的**事实（Fact）**：

| 项目 | 内容 |
|---|---|
| 名称与仓库地址 | `glad` / `glad2`（`https://github.com/Dav1dde/glad`） |
| 建议版本（官方实核 Tag / Commit SHA / 归档 SHA-256） | Tag **`v2.0.8`**，Commit SHA **`73db193f853e2ee079bf3ca8a64aa2eaf6459043`**。<br>- 官方 GitHub Tag 源码归档 `v2.0.8.zip`：**`775,648` 字节（约 `0.74 MB`）**，SHA-256：**`471886D363EA2B7E2F92081266C4775DE91EE971A10359BD33559F1C5A1CBB92`** |
| 许可证 | 生成器源码：**`MIT` License**；生成代码头声明（实查 `glad/generator/c/templates/base_template.h`）：**`SPDX-License-Identifier: (WTFPL OR CC0-1.0) AND Apache-2.0`**（Khronos XML 规范为 `Apache-2.0`、`KHR/khrplatform.h` 为 `MIT`） |
| 语言与标准 | 预生成产物为纯 C99（MSVC/Clang/GCC 均原生兼容），纯 C ABI，零 C++ 异常与 RTTI |
| 体积 | **预生成 3 个加载器文件合计仅 `275,896` 字节（约 `0.26 MB`）**：<br>- `include/glad/gl.h`：`172,260` B<br>- `include/KHR/khrplatform.h`：`11,131` B<br>- `src/gl.c`：`92,505` B<br>连同上游 `LICENSE`、最小 `CMakeLists.txt` 与 `Upstream.md`，入库总体积约 `0.27 MB`（不足 `ADR-0001` 单库 `15 MB` 门槛的 `2%`） |
| 依赖 | 预生成纯 C99 源码**零第三方运行期与构建期依赖**（仅包含标准 C 头）；上游 Python 生成器本体依赖 `jinja2`（未包含在本仓库 `requirements.txt` 中） |
| 维护状况 | 成熟稳定，`glad2` 系列在 C/C++ 图形社区广泛采用（`v2.0.0`～`v2.0.8` 持续维护） |
| 平台支持 | Windows（与 Win32 `Device::Impl` 内置 WGL 扩展加载配合）；未来 Linux 可按相同版本追加生成 `glx` / `egl` |

## 3. 许可证检查

- **是否允许以 SDK 形式分发**：**是**。`MIT`、`WTFPL`、`CC0-1.0` 与 `Apache-2.0` 均允许商业闭源、静态链接、动态链接及引擎 SDK 再分发。
- **分发时的义务**：
  - 保留 `ThirdParty/Glad/LICENSE` 及生成文件顶部的 SPDX 版权声明（`SPDX-License-Identifier: (WTFPL OR CC0-1.0) AND Apache-2.0`）；
  - 同时收录 `KHR/khrplatform.h` 的 `MIT` 许可证声明；
  - 阶段 3 打包时统一汇总收录至 SDK `ThirdPartyNotices`。
- **是否为 GPL 类许可证**：**否**（完全无传染性）。

## 4. 替代品对比

| 库 | 许可证 | 优点 | 缺点 |
|---|---|---|---|
| **`glad2 v2.0.8`（预生成 C99 `--mx`）**（推荐） | `(WTFPL OR CC0-1.0) AND Apache-2.0`（生成器 `MIT`、`khrplatform.h` `MIT`） | 极度轻量（`0.26 MB`），按需裁剪无遗留冗余；`--mx` 原生支持按上下文实例 `GladGLContext` 持有函数指针表，**彻底零全局可变函数指针表**；纯 C99 零异常/RTTI | 升级扩展清单时需临时用带 `jinja2` 的 Python 环境离线重跑一次生成命令 |
| **GLEW `2.3.1`**（Commit `285c35d395979771f9409710b2d401db8026e15a`） | `Modified BSD / MIT` | 经典老牌加载器，全量覆盖几乎所有历史 GL 扩展 | 包含大量遗留兼容扩展导致源码与二进制庞大；2.0+ 已移除 `GLEW_MX` 多上下文支持，强依赖全局可变状态 |
| **glbinding `v3.5.0`**（Commit `c8a66c92e8a81d82e384a4c80207913519c1f17e`） | `MIT` | 强类型 C++ 枚举封装，调试友好 | 重度 C++ 模板与 STL 依赖，编译开销大，需额外适配 `ADR-0002` E1 无异常/RTTI 契约 |
| **自研全量 OpenGL 加载器** | 项目自有 | 零第三方依赖 | 需手工维护数百个 GL 4.3/4.5 签名与扩展位，易错且重复造轮子，不符合 `REQ-0008` 关卡 1 偏好 |

## 5. 集成方式

### 5.1 离线预生成 `--reproducible` 源码归档 vs 构建期运行生成器

| 维度 | 形态 I1：离线预生成纯 C99 `--mx` 源码归档入 `ThirdParty/Glad/`（推荐） | 形态 I2：CMake 构建期调用 Python `glad` 生成 |
|---|---|---|
| **离线构建与 CI 依赖** | **完全离线、零 Python/`jinja2` 依赖**（实测当前 `.venv` 无 `jinja2`，直接跑 `python -m glad` 报错 `ModuleNotFoundError`） | 须新增 `jinja2` 到 `requirements.txt` 并离线打包 Khronos OpenGL-Registry XML |
| **联网风险** | 零（不加 `--reproducible` 时实测 `glad` 会访问 `raw.githubusercontent.com`） | 若配置失误可能触发 CI 联网失败 |
| **编译耗时** | 仅 1 个 `.c` 文件（`gl.c`），冷编译 `< 0.5s` | 每次 clean 构建额外增加 Python 生成耗时 |
| **可追溯性** | 完整 `include/` + `src/` 直接入库可审可调，`Upstream.md` 固化精确命令、生成/入库（LF 规范化）字节与哈希 | 生成代码隐藏在构建目录，不利于跨工具 F5 排障 |

### 5.2 精确生成命令与 `ThirdPartyPolicy` 合规清单

```powershell
# OpenGL Core 4.6（涵盖 4.3 默认与 4.5+ 可配全部核心入口）+ 多上下文 MX 模式
python -m glad --reproducible --out-path ThirdParty/Glad `
  --api "gl:core=4.6" `
  --extensions "GL_ARB_clip_control,GL_ARB_direct_state_access,GL_ARB_buffer_storage,GL_ARB_texture_storage,GL_ARB_vertex_attrib_binding,GL_KHR_debug,GL_EXT_texture_filter_anisotropic" `
  c --mx
```

- **`.gitattributes` 与换行符可复验性**：仓库 `.gitattributes` 已配置 `ThirdParty/** linguist-vendored` 与 `* text=auto eol=lf`。阶段 3 入库时将 `ThirdParty/Glad/` 下生成源码规范化为 LF（若 CRLF→LF 改变字节数与 SHA-256），并在 `ThirdParty/Glad/Upstream.md` 中**同时记录**：① 上游归档信息与生成命令完整参数（含 Python / `jinja2` 版本）；② 生成原始字节数与入库（LF 规范化后）字节数及 SHA-256，确保完全可复验。
- **自动检查豁免**：按 `ADR-0001` §5.1.3 与 `ADR-0002`，`Scripts/CheckCode.py`（`clang-format`/`clang-tidy`/E1 词法扫描）与 `Scripts/CheckDocs.py` 已豁免 `ThirdParty/**`（无需额外修改豁免正则，实施阶段验证确认）。

### 5.3 封装模块、CMake 隔离与零符号导出

- **CMake 构建**：在 `ThirdParty/Glad/CMakeLists.txt` 定义 `OBJECT` 库 `glad`（`C_STANDARD 99`、`C_EXTENSIONS OFF`、`POSITION_INDEPENDENT_CODE ON`，`PUBLIC` include `include/`）。`CMake/Dependencies.cmake` 在 `if(NOT TARGET glad)` + `block(SCOPE_FOR VARIABLES)` 内设置 `CMAKE_COMPILE_WARNING_AS_ERROR=OFF` 后调用 `add_subdirectory(... SYSTEM)`。
- **封装与公共头文件纯洁性**：仅 `Source/RHI/Src/OpenGL/` 私有 `#include <glad/gl.h>`；`Source/RHI/Include/MJQ/RHI/**` **严禁**包含 `<glad/...>`、`<KHR/...>`、`<GL/...>` 或 `<windows.h>`。
- **零导出与零安装泄漏**：不定义 `GLAD_API_CALL_EXPORT`（实查 `gl.h` 确认默认退化为 `extern`）；动态模式下 `$<TARGET_OBJECTS:glad>` 直接合入单一 `MJQEngine.dll`，阶段 3 在安装后通过自动化脚本/测试调用 `dumpbin /EXPORTS` 验证**零 `glad*` 导出符号**，且验证安装树中**零 `glad/` 或 `KHR/` 头文件**。

## 6. 风险

1. **MSVC `/W4 /WX` 警告隔离**：第三方生成 C 代码可能触发 MSVC 高级别警告；通过 `block(SCOPE_FOR VARIABLES)` 关闭 `CMAKE_COMPILE_WARNING_AS_ERROR` 并以 `SYSTEM` 目录引入隔离，严禁放松 `Source/RHI/` 自身 `/W4 /WX`。
2. **未来扩展 Linux（GLX/EGL）或 OpenGL 扩展**：升级时只需按 `ThirdParty/Glad/Upstream.md` 记录的精确命令在临时 venv 补装 `jinja2` 重新生成对应文件并单独提交留痕。

## 7. 结论

**推荐引入 `glad2 v2.0.8`（Commit `73db193f853e2ee079bf3ca8a64aa2eaf6459043`）**，采用 **形态 I1（离线 `--reproducible` 预生成纯 C99 `gl --mx` 源码归档至 `ThirdParty/Glad/`，约 `0.26 MB`）**，并在 `Device::Impl` 内直接用 `wglGetProcAddress` 加载 5 个 WGL 扩展函数。该方案完全离线、零构建期 `jinja2` 依赖、**彻底零全局可变函数指针表**、许可证宽松无传染、零 `MJQEngine.dll` 符号导出泄漏，且体积远低于单库门槛。
