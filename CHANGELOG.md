# Changelog

All notable changes to **KerneTile (KTUI)** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Changed
- 收敛 `KTUI/src` 为 `PRIVATE` include 目录，新增公共 Android 桥接头文件 `KTUI/include/ktui/pal/android_bridge.hpp`。
- 将 45 个核心控件的非模板方法实现分三批拆出至 `KTUI/src/widgets/*.cpp`（共 18,053 行），控件头文件从 36,382 行缩减至 19,376 行（单文件公共头 `kernetile.hpp` 体积缩减 ~35%），同步接入 `KTUI/CMakeLists.txt` 与 `scripts/amalgamate.py`。
- 抽离 `ImageBuffer` / `ImageFrame` 至 `KTUI/include/ktui/presentation/image_buffer.hpp`，消除 `presentation` 层对 `widgets` 层的反向依赖。
- 将 `linux_backend` 与 `web_backend` 的实现从 `.hpp` 迁移至 `.cpp`，与其余 PAL 后端保持一致。
- Windows 外部 DirectX 叠层宿主（`dx_overlay_host` / `d3d12_overlay_host`）改为通过 `KTUI_ENABLE_DX_OVERLAY_HOST`（默认 `OFF`）按需编译。
- 统一 Android 工程包名为 `com.kernetile.gallery`、默认版本号同步至 `1.4.0`，并重新启用 Release Lint 检查。
- 补齐 `CMakePresets.json` 跨平台预设（Windows Debug、Linux、macOS、WebAssembly）与可选 `KERNETILE_INSTALL` 安装规则。
- 规范 `KTUI/README.md` 命名与文档内容，修复 CI Metal 着色器路径与拆仓后文档路径。
- 新增 `.editorconfig`、`.clang-format`、`.clang-tidy`、`CONTRIBUTING.md` 与 `CHANGELOG.md`。

## [1.4.0]

### Changed
- 完成四仓解耦架构：核心渲染内核拆分至 `KerneTile-Core`（通过 CMake `FetchContent` 引入），重型扩展控件拆分至 `KTUI-Extras`，外部 DirectX 叠层拆分至 `KerneTile-OverlayExt`。
- 完成 P0–P3 全量代码审计重构（`State<T>` 生命周期安全绑定、容器 `.child`/`.children` 统一、`.on_change` 回调统一、零堆分配事件派发、按需模块化 CMake 开关等）。
