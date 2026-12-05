# Changelog

All notable changes to **KerneTile (KTUI)** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [2.1.0] - 2026-12-05

### Added
- **新增轻量化文本显示控件 `TextBlock`**（`KTUI/include/ktui/widgets/text_block/`、`KTUI/src/widgets/text_block/`）：支持字号、字重、斜体、下划线、删除线、语义配色、`TextOverflow::Wrap` / `Ellipsis` / `Clip`、`max_lines`、对齐方式，以及鼠标拖拽/双击/三击选区、Ctrl+C 与右键复制菜单。
- **补充控件单项属性 setter**：为 `Label`、`PasswordBox`、`NumberBox`、`TextArea`、`AutoSuggestBox`、`Svg`、`PersonPicture`、`Chart`、`CommandBar`、`TabView`、`BreadcrumbBar`、`InfoBadge`、`InfoBar`、`ProgressBar`、`Tooltip` 等补齐原生 `.bind(&RenderCls::set_xxx, ...)` 单项属性响应式更新接口。
- **编译期绑定生命周期防护（`binding.hpp`）**：全面 `= delete` `const Property<T>&&` 右值重载，防止临时右值绑定编译通过；为裸指针绑定补充 Debug 期失效告警（`detail::warn_expired_binding()`），并将 `ktui::State<T>` 绑定最佳实践与常见坑沉淀至 `skills/ktui/SKILL.md`。

### Changed
- **KTUI Gallery 全面精修至 WinUI 3 `ControlExample` 规范**：重修基础输入、集合、布局、媒体（`Canvas` / `Chart` / `Image` / `PersonPicture` / `Svg`）、菜单与工具栏、导航、状态与信息、系统（`FileDialog` / `Drag & Drop`）及文本分类全部演示页；所有页面采用可选中复制的 `TextBlock` 输出栏、1:1 无省略 `R"ktui(...)ktui"` 源码展示与 `ktui::State<T>` 安全绑定。

### Fixed
- **消除 `Chart` 扇形图 / 环形图切换与形变频闪**：将 `RenderChart::paint_pie_or_donut()` 重构为解析欧氏扇环有向距离场（SDF）离屏 RGBA8 合成并通过单次 `draw_image(..., frame_revision)` 原地更新图集槽位，彻底解决切换 `Pie` / `Donut`、拖动内径比或切换预设时海量 `draw_path_fill` 触发 R8 `DynamicAtlas::reset()` 的频闪问题，并防止悬停弹出弹簧每帧重绑定。
- **消除 `ProgressRing` 严重锯齿与底轨径向错位**：将 `RenderProgressRing` 重构为精确解析圆形 `sdArc` SDF 离屏同心合成（同时修复 `draw_rect` 内缩描边引起的底槽错位），并将 `Checkbox`、`ToggleSwitch`、`ComboBox` 与 `NavigationView` 静止斜线图标升级为 `Path` + `draw_path_stroke` 解析胶囊 SDF 绘制。
- **修复 `NavigationView` 首次滚动后点击跳错页面**：为 `FocusEvent` 增加 `keyboard_initiated` 标记，`RenderNavigationView::on_focus` 仅在键盘导航触发聚焦时滚动选中项至可视区，避免鼠标/触控点击首次获焦时把已滚动的左侧导航栏跳回顶部。
- **修复多项布局与状态同步细节**：修正 `RenderZStack` 在 `StackFit::Loose` 下误扩展到有界最大宽高的问题、`ProgressRing(value)` 默认显示底槽以及 `ProgressBar` 禁用时立即停止不确定脉冲动画、修复长文本 `Tooltip` 溢出裁切及 `Drag & Drop` 窄屏溢出。

## [2.0.0] - 2026-12-04

### Breaking Changes
- **全面迁移至 SwiftUI / Flutter 风格流式链式 DSL**：
  - 移除所有控件与数据项结构体原有的 C++20 指定初始化器聚合构建用法（如 `Button { .text = ... }`、`VStack { .children = { ... } }`）。
  - 统一规范为：最核心 1 个参数进构造函数，容器直接使用 `{ child1, child2 }` 写入子控件，其余全部属性与 `.bind(...)` / `.bind_two_way(...)` 均采用完全无序的 `.属性(值)` 链式写法。
  - 全量重写 `KTUI/include` 全部控件及数据项、`KTUI/src` 内部实现、`tests/` 全部单测与 E2E 用例、`examples/ktui_gallery` 全部 52 个演示页（含实时代码与 `.source_code` 源码展示文本）、`scripts/amalgamate.py` 示例、文档及 `ktui` Skill。

### Added
- 新增零包装按需链式绑定基础设施：`FluentMixin<Derived, RenderT>` + 基类 `Widget` 惰性 `std::unique_ptr<BindingStorageBase> m_binding_storage`，未调用 `.bind()` 时零额外堆分配，调用 `.bind()` 时消除旧版双层 `BoundWidget` 包装开销。
- 升级 `KTUI_FLUENT_PROP` / `KTUI_FLUENT_PROP_NOEXCEPT` 为可变参数宏，原生支持含逗号的模板参数类型（如 `std::optional<std::array<float, 4>>`、`std::vector<...>` 等）。
- 大幅扩充 [CMakePresets.json](CMakePresets.json)：提供 Windows MSVC / Clang-CL / Ninja、Pure-GDI、ARM64/x86 交叉编译、`win-dev-pch`、`win-full-features`、`win-minimal-sdk`、Linux Clang/GCC/Zig、macOS Universal 及 WebAssembly 等完整构建/测试预设，并将 `CMakeUserPresets.json` 加入 `.gitignore`。

### Changed
- 精修 `ToggleSwitch` 凹槽内阴影视觉表现，并完善 `ToggleButton`、`RadioButton`、`RadioCard`、`ComboBox`、`Slider` 等基础输入控件页面的双向绑定与样式展示。
- 同步更新 `README.md`、`KTUI/README.md`、`CONTRIBUTING.md`、`dist/amalgamation/README.md` 与 `skills/ktui/SKILL.md`，版本号统一同步至 `v2.0.0`。

### Removed
- 彻底移除底层与控件样式中所有液态（Liquid / Metaball）样式及流体过渡动画分支（同步升级 `KerneTile-Core` 至 `v2.0.0` 并合入 `draw_pointer_reveal_rounded` 支持）。

### Fixed
- 修复 GitHub Actions `Release (Gallery & SDK)` 流水线中 MSVC `/O2` 编译单文件模块 `kernetile.ixx` 触发 COFF 节数上限（`fatal error C1128`）的问题，为其补充 `/bigobj` 编译参数。

## [1.6.0] - 2026-12-04

### Added
- 新增 2D `Canvas` 自由绘图控件与 `Chart`（折线 / 柱状 / 饼图 / 环形 / 实时波形）图表控件。
- 新增应用级 DPI 缩放（App Scaling）、统一触控长按识别与实时窗口调整重绘。

## [1.5.1] - 2026-12-03

### Added & Fixed
- 新增 `PopupPresentationMode`（默认 `InWindow`，可选 `OsWindow` 独立浮窗），修复 OS 浮窗在外部点击、失焦、Esc 与宿主窗口移动时的生命周期关闭逻辑。
- 修复单文件模块 `kernetile.ixx` 全局模块片段缺失 `<fstream>` 头文件问题。

## [1.5.0] - 2026-12-02

### Changed
- 同步 `KerneTile-Core v1.5.0`：接入 UAX #14 英文按词折行与中文避头尾标点，完善单文件合并中 `dwrite_3.h` 引入支持。

## [1.4.0]

### Changed
- 完成四仓解耦架构：核心渲染内核拆分至 `KerneTile-Core`（通过 CMake `FetchContent` 引入），重型扩展控件拆分至 `KTUI-Extras`，外部 DirectX 叠层拆分至 `KerneTile-OverlayExt`。
- 完成 P0–P3 全量代码审计重构（`State<T>` 生命周期安全绑定、容器 `.child`/`.children` 统一、`.on_change` 回调统一、零堆分配事件派发、按需模块化 CMake 开关等）。
