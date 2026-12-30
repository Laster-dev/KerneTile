# Changelog

All notable changes to **KerneTile (KTUI)** are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [2.10.2] - 2026-12-31

### Fixed
- 修复所有裸观察者指针生命周期缺口：引入 `WeakBoxRef` / `MountedBoxRef` / `WindowRef` 并在窗口框架替换、焦点/捕获/悬停/拖拽/路由/弹出层/异步壁纸回调等路径中统一做存活校验与 `DeferredUnmountQueue` 保护，消除卸载重入与异步 UAF 风险。
- 修复彩色 SVG 像素生命周期悬空 UAF：`rasterize_base_rgba8()` 解析失败时返回空指针，`draw_svg_xml_color()` 改走颜色图集缓存上传；同时拦截 `draw_svg_path()` 中的 XML 属性注入字符。
- 修复密码框在视觉揭示（明文预览）时明文进入无障碍树的问题：密码字段不再向 `SemanticInfo::value` 输出明文，并在 Win32 UIA 与 Web ARIA 后端增加纵深脱敏。
- 修复 Web 后端无障碍树使用 `innerHTML` 拼接导致的 DOM-Based XSS 漏洞，改为安全 DOM API（`createElement` / `textContent` / `.value`）构建节点。
- 修复 `Win32UiaHost` `UiaNodeProvider::resolve_node()` 解锁后返回裸指针的线程安全缺陷，统一在持锁期间完成节点读取。
- 修复 `DynamicAtlas::allocate_and_upload()` 的 32 位无符号 `+2` 回绕越界溢出与空指针解引用，以及 `decode_ico_dib` / `Clipboard::get_image` 的 `INT32_MIN` 取负有符号溢出 UB、位域通道乘法溢出。
- 加固 `RenderHyperlinkButton::is_safe_system_uri()`（拒绝 ASCII 控制字符）与 Linux `kdialog` 默认目录前导 `-` 参数注入防护。

## [2.10.1] - 2026-12-30

### Fixed
- 为 GPU 计算后端增加 `Backend::supports_scroll_blit()` 能力门控，仅在支持且就绪执行滚动位图搬移的后端（非外部 D3D11）上跳过滚动区内部脏瓦片，修复 WebGPU、Metal、Vulkan、D3D12 及外部 D3D11 叠加模式在滚动时画面花屏、卡片残影叠加的问题。

## [2.10.0] - 2026-12-30

### Added
- `RenderNavigationView::hit_test_sidebar_row()` 新增侧栏行查询，可区分主菜单和底部菜单。保留原有的 `is_sidebar_blank_point()` 空白区查询接口（#15）。

### Fixed
- 修复自定义标题栏下多级子菜单向下偏移的问题，缩放菜单后子菜单首行也会与父菜单项对齐（#17）。
- Windows 上调用 `Window::close()` 会立即销毁原生窗口，避免紧接着退出应用时残留无响应的窗口（#16）。
- Windows 最小化时保留上一次有效的窗口尺寸并暂停绘制，恢复后再重绘首帧。
- 补齐 Windows C++20 单文件 SDK 中缺失的 DWM 声明。
- 修复手动为指定版本构建 Android APK 时未使用目标标签生成版本号的问题。

## [2.9.0] - 2026-12-29

### Added
- `Application` 新增 CPU 渲染线程数设置、查询和主动回收接口，适用于已有和新建的窗口。默认仍按任务量自动调度。
- `ContentDialog` 新增 `dismiss_on_outside_click(true)`，可选择点击遮罩关闭对话框，默认关闭此功能。

### Changed
- 优化瓦片分箱、脏区域追踪和多帧合并提交，减少重复扫描与临时分配。D3D11 优化了纯色图层合成和大面积纵向滚动时的纹理复制。
- 渲染器和控件的部分数据结构已变更。使用 SDK 时请用同版本的头文件和库重新编译。

### Fixed
- 修复 Windows 下持续绘制但鼠标静止时，系统可能将窗口误判为无响应的问题。该问题会导致 Gallery 实时图表页闪烁、任务栏图标闪动或窗口突然回到前台。
- 修复模态对话框关闭时鼠标事件穿透、Windows 7 自绘窗口边框与客户区尺寸异常的问题。
- 修复零尺寸视口下的瓦片越界及 D3D11 异步 GPU 计时样本丢失问题。

## [2.8.0] - 2026-12-29

### Added
- Windows Gallery 的「设置 → 外观与个性化」新增硬件加速开关。偏好按用户保存，重启 Gallery 后生效。纯 GDI 版本仅支持 CPU 渲染。
- DataGrid 支持按稳定行 ID 恢复选择、双向绑定选中 ID 和显式跨页保留。菜单支持在打开期间刷新状态，导航栏支持查询空白区域。
- 新增原生波形绘制、单元格文字颜色和系统强调色支持。Windows 支持原生背景材质与 ClearType 文本渲染。

### Changed
- 优化 D3D11 瓦片绘制、局部刷新、滚动和表格排序。仅修改非排序列时跳过整表重排。
- Gallery 的「关于」版本号跟随 CMake 项目版本。SDK 使用方请用同版本头文件和库重新编译，避免混用旧版渲染节点布局。

### Fixed
- 修复虚拟列表插删错位、父容器更新后订阅失效，以及表单换绑和同步校正时的显示错误。
- 修复输入派发期间移除子节点、切换页面或关闭浮层时过早释放节点的问题，并补齐单选控件的无障碍语义。
- 修复 D3D12 波形资源绑定与管线初始化问题，以及 CMake 安装导出和跨目录使用安装包的问题。

## [2.4.0] - 2026-12-07

### Added
- **官方 VitePress 开发手册站（`docs/`）**：新增覆盖快速上手、DSL 与布局、响应式绑定、`v2.3.0` 三层解耦与可插拔样式实战、全控件参考、跨平台构建与 Windows 极致体积优化的详尽开发手册，并通过 `deploy-pages.yml` 与 WebAssembly 展厅并行部署至 `/docs/`。
- **`Router` 声明式路由、`ObservableList<T>` 增量 Diff 绑定与 `TreeDataGrid` 任务管理器级多列树表**：新增双行 KPI 汇总表头、热力图单元格着色、嵌套子行与树形保序排序。
- **`TreeDataGrid` 分组折叠与平滑展开/折叠动画**：支持 `DataGridRow::is_group_header(true)` 分组标题行点击折叠/展开，并加入箭头旋转动画、子行高度缩放裁剪及渐隐过渡。
- **`DataGrid / TreeDataGrid` 与 `TreeView / TreeListView` 行高、表头样式与动态列更新能力**：
  - 支持 DSL 与运行时定制 `row_height`、`header_height`、`header_background`、`header_text_color`、`header_font_size`、`header_font_weight`、`header_font_family` 及列头 SVG 图标（`icon_svg` / `icon_tint`）；
  - 新增运行时动态表头/列修改接口：`set_columns`、`update_column`、`set_column_title`、`set_column_icon`、`set_column_width`、`set_column_visible`（DataGrid）、`insert_column`、`erase_column`。
- **`DataGrid / TreeDataGrid` 原生表体右键上下文菜单**：新增 `.context_menu_builder(...)` 与 `.context_menu(...)`（支持命中行/列上下文感知与右键自动选中行），并在 `ktui_gallery` 中加入交互示例。

### Fixed
- 升级默认锁定 `KerneTile-Core` 至 `v2.1.3`，修复 headless/WASM 环境下的壁纸异步加载与 `EM_JS` 编译告警。

## [2.3.0] - 2026-12-06

### Added
- **全量 45 个视觉控件 Data / Style / Logic 三层解耦与可插拔样式系统**：
  - 新增 `StyleRegistry`、`StyleHost`、`StyleScopeGuard` 及顶层 `ktui::use_style<IStyle, ConcreteStyle>()` / `ktui::reset_style<IStyle>()`，支持四级优先级解析（单控件 `.style<T>()` > 局部 `StyleScopeGuard` > 全局 `StyleRegistry` > 内置 `Fluent*Style`），全程零 RTTI、O(1) 查找。
  - 完成基础输入、集合与对话框、视觉布局、导航、菜单与工具栏、状态与反馈、文本与数值输入、媒体与图表等全量 45 个 `I*Style` 接口拆分与单测覆盖。
- **新增 CMake 构建开关 `KERNETILE_ENABLE_LTO`**（默认 `ON`）：CI 测试关闭 LTO 与 Gallery 构建，Windows Release 拆分为 `x64` / `x86` / `arm64` 三路并行矩阵并启用按架构隔离的 `ccache`，大幅缩短 CI 耗时。

### Fixed
- **修复 WebAssembly 窗口放大后仅初始区域可点击的 Bug**：在 `WebWindow::handle_viewport_resized()` 中重置画布 CSS 尺寸为 `100% × 100%`，引入 `ResizeObserver` 监听 `#ktui-stage`，并联动 `KerneTile-Core v2.1.2` 在 WebGPU 渲染接管后恢复事件接收画布 CSS 尺寸。

## [2.2.3] - 2026-12-06

### Fixed
- **Web 端 IME 与滚轮体验修复**：在画布 `pointerdown` 时保留隐藏 IME `<input>` 焦点，补充可打印字符兜底输入，并将跨浏览器滚轮增量归一化为 `36px / notch`。

## [2.2.2] - 2026-12-05

### Fixed
- 修复 Linux Wayland `TouchPoint` 字段与 E2E `TextBox` 溢出触控拖拽测试。

## [2.2.1] - 2026-12-05

### Changed
- Windows Release 默认启用 GUI 子系统（无控制台黑框窗口），锁定 `KerneTile-Core v2.1.1`。

## [2.2.0] - 2026-12-05

### Changed & Fixed
- 优化 Android 端渲染帧率（~89 FPS）与触控人体工学体验。
- 精修 `TreeView` / `DataGrid` / `CodeView` 交互细节，移除 `scroll_hairline`，锁定 `KerneTile-Core v2.1.0`。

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
