# App & Window API

头文件：`<ktui/app/application.hpp>`、`<ktui/app/window.hpp>`、`<ktui/app/window_titlebar.hpp>`、`<ktui/app/dispatcher.hpp>`

## `WindowDesc`

| 字段 | 类型 | 说明 |
| :--- | :--- | :--- |
| `title` | `std::string` | 窗口标题 |
| `size` / `min_size` / `max_size` | `Vec2` | 初始逻辑尺寸与最小/最大缩放边界 |
| `position` | `std::optional<Vec2>` | 初始窗口位置 |
| `resizable` / `decorated` / `custom_titlebar` | `bool` | 是否可缩放、系统装饰边框、是否启用 WinUI 3 自定义标题栏 |
| `transparent` / `always_on_top` | `bool` | 透明背景与置顶 |
| `type` | `WindowType` | `Normal` / `ToolWindow` / `ModalDialog` / `Popup` |
| `parent_handle` | `void*` | 可选父窗口原生句柄 |
| `dithering_enabled` / `pixel_snapping_enabled` / `font_gamma_enabled` / `acrylic_grain_enabled` | `bool` | 高工艺渲染管线开关（前三项默认 `true`，颗粒默认 `false`） |

## `Application`

| 方法 | 说明 |
| :--- | :--- |
| `Application(std::unique_ptr<IPlatformBackend> = nullptr)` | 构造全局应用宿主（为空时自动匹配原生后端） |
| `Application::current()` / `Application::instance()` | 获取全局单例指针 / 引用 |
| `create_window(const WindowDesc&)` | 创建并返回 `std::shared_ptr<Window>` |
| `close_window(uint32_t id)` | 关闭指定 ID 的窗口 |
| `main_window()` / `windows()` | 访问主窗口或所有存活窗口列表 |
| `theme` (`Property<Theme>`) / `current_theme()` | 可订阅的全局响应式主题 |
| `set_theme(Theme)` / `set_theme_with_ripple(Theme, Vec2)` | 全局切换主题（带平滑波纹） |
| `dispatcher()` | 获取 `Dispatcher&`，通过 `.post(fn)` 向 UI 主线程派发回调 |
| `run()` / `quit(int exit_code = 0)` | 启动或退出主事件循环 |
| `pump_events(bool wait, uint32_t timeout_ms)` / `step(float dt)` | 单步事件轮询与无头测试虚拟时钟步进 |
| `is_running()` / `exit_code()` | 运行状态与退出码 |

### CPU 渲染线程

在 UI 线程调用以下静态方法。设置对所有现有和新建的 KTUI 窗口生效，涵盖 CPU 全帧、局部重绘和背景合成，不改变 GPU 加速开关。

```cpp
ktui::Application::set_cpu_render_thread_count(1); // 仅由调用线程渲染，回收已有后台线程
ktui::Application::set_cpu_render_thread_count(4); // 含调用线程在内，最多 4 个线程
auto limit = ktui::Application::cpu_render_thread_count(); // 读回配置值
auto released = ktui::Application::release_cpu_render_threads(); // 返回本次回收的后台线程数
ktui::Application::set_cpu_render_thread_count(0); // 恢复默认自适应调度
```

线程数是并发上限。实际并发取决于硬件与任务量，当前最多使用 8 个线程，小范围重绘可能只用调用线程。手动释放会等待当前并行任务完成，保留线程数设置。后续并行渲染会按需重建共享线程池。需要持续保持单线程时，设置为 `1` 即可。

## `Window` 事件回调（完整）

| 回调注册方法 | 签名类型 | 说明 |
| :--- | :--- | :--- |
| `on_resize(...)` | `Fn<void(Vec2)>` | 窗口逻辑尺寸变化（DPI 缩放后） |
| `on_close(...)` | `Fn<bool()>` | 窗口关闭前拦截（返回 `false` 取消关闭） |
| `on_dpi_changed(...)` | `Fn<void(float)>` | 显示器 DPI 缩放变化 |
| `on_focus_changed(...)` | `Fn<void(bool)>` | 窗口获得或失去系统焦点 |
| `on_files_dropped(...)` | `Fn<void(const std::vector<std::string>&, PointF)>` | 从操作系统拖入外部文件 |
| `set_on_system_back(...)` | `Fn<bool(SystemBackPhase, float)>` | Android 预测性系统返回手势监听 |
| `set_custom_hit_test(...)` | `Fn<TitlebarHitTest(PointF)>` | 自定义无边框浮窗非客户区命中测试（如对接 Win11 Snap Layouts） |

## `Window` 核心方法

| 类别 | 方法 |
| :--- | :--- |
| **内容与树** | `set_content(WidgetPtr)`、`root_render_box()`、`focus_manager()`、`event_dispatcher()`、`drag_drop_manager()` |
| **呈现与状态** | `show()`、`hide()`、`close()`、`is_visible()`、`is_closed()`、`minimize()`、`maximize()`、`restore()`、`is_minimized()`、`is_maximized()`、`set_fullscreen(bool)`、`is_fullscreen()`、`activate()`、`focus()`、`has_focus()`、`set_always_on_top(bool)`、`set_opacity(float)` |
| **几何与缩放** | `size()`、`set_size(Vec2)`、`position()`、`set_position(Vec2)`、`center_on_screen()`、`screen_bounds()`、`dpi_scale()`、`ui_scale()`、`set_ui_scale(float)`、`Window::set_global_ui_scale(float)`、`refresh_rate()` |
| **外观与材质** | `titlebar()`、`title()`、`set_title(str)`、`set_decorated(bool)`、`set_show_titlebar(bool)`、`set_resizable(bool)`、`set_backdrop(WindowBackdrop)`、`set_transparent_background(bool)`、`start_theme_ripple(...)`、`start_theme_crossfade(...)` |
| **浮层与弹窗** | `show_overlay(OverlayEntry)`、`hide_overlay(uint64_t)`、`set_overlay_position/size/opacity(...)`、`dismiss_all_overlays()`、`set_popup_presentation_mode(PopupPresentationMode)`、`open_os_popup(...)` |
| **渲染与调试** | `set_dithering_enabled(bool)`、`set_pixel_snapping_enabled(bool)`、`set_font_gamma_enabled(bool)`、`set_acrylic_grain_enabled(bool)`、`set_inspector_enabled(bool)`、`set_inspector_dirty_tiles(bool)`、`telemetry()`、`trigger_haptic(HapticFeedbackKind)` |
