#pragma once

#include <ktui/pal/platform_backend.hpp>
#include <ktui/a11y/a11y_tree.hpp>
#include <ktui/app/window_titlebar.hpp>
#include <ktui/app/frame_telemetry.hpp>
#include <ktui/app/ui_inspector.hpp>
#include <ktui/widgets/widget.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/event/event_dispatcher.hpp>
#include <ktui/event/focus_tree.hpp>
#include <ktui/event/drag_drop.hpp>
#include <ktui/event/text_input_client.hpp>
#include <ktui/animation/scene_transition.hpp>
#include <ktui/presentation/mica_backdrop.hpp>
#include <ktui/theme/theme.hpp>
#include <kernetile/renderer.hpp>
#include <ktui/core/fn.hpp>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

class Application;
class PaintContext;
class Window;

// UI-thread reference to this particular open window, including stack-owned
// windows. Neither a reused address nor a reused public id revives a callback.
class WindowRef {
public:
    WindowRef() noexcept = default;
    explicit WindowRef(Window* window) noexcept;
    [[nodiscard]] Window* get() const noexcept {
        auto token = m_token.lock();
        return token ? *token : nullptr;
    }
    [[nodiscard]] explicit operator bool() const noexcept { return get() != nullptr; }
    [[nodiscard]] bool operator==(const Window* window) const noexcept { return get() == window; }
    [[nodiscard]] Window* operator->() const noexcept {
        auto* win = get();
        assert(win && "Access to a closed window");
        return win;
    }

private:
    std::weak_ptr<Window*> m_token;
};

// 逻辑应用窗口抽象 (Logical Application Window)
// 声明与实现分离至 KTUI/src/app/window.cpp，按子模块划分输入路由、标题栏、浮层与帧渲染职责
class Window : public IA11yBridge {
public:
    Window(uint32_t id, std::unique_ptr<IPlatformWindow> platform_window, bool show_titlebar = true, bool is_popup = false);
    ~Window() override;

    [[nodiscard]] bool is_hardware_accelerated() const noexcept {
        return m_renderer && m_renderer->is_hardware_accelerated();
    }
    static void set_hardware_acceleration_enabled(bool enabled) noexcept {
        s_hardware_acceleration_enabled = enabled;
    }
    [[nodiscard]] static bool hardware_acceleration_enabled() noexcept {
        return s_hardware_acceleration_enabled;
    }
    static void set_cpu_render_thread_count(uint32_t count) noexcept;
    [[nodiscard]] static uint32_t cpu_render_thread_count() noexcept { return s_cpu_render_thread_count; }

    // 公开扩展 API：供外部多窗口控件（如 KTUI-Extras DockPanel）在子树迁移前安全清理输入/焦点/无障碍引用
    void forget_subtree(RenderNode* root) noexcept;

    [[nodiscard]] WindowRef ref() noexcept { return WindowRef(this); }
    [[nodiscard]] static Window* for_node(const RenderNode* node) noexcept;

    [[nodiscard]] static bool is_live_window(const Window* w) noexcept {
        return w && std::find(s_live_windows.begin(), s_live_windows.end(), w) != s_live_windows.end();
    }

    // ==================== IA11yBridge 无障碍桥接接口 ====================
    [[nodiscard]] const A11yTree& a11y_tree() const noexcept { return m_a11y_tree; }
    void ensure_a11y_tree_synced() override;
    [[nodiscard]] uint32_t root_node_id() const noexcept override { return A11yTree::kRootId; }
    [[nodiscard]] uint32_t focused_node_id() const noexcept override { return m_a11y_tree.focused_id(); }
    [[nodiscard]] const SemanticNode* find_semantic_node(uint32_t node_id) const noexcept override {
        return m_a11y_tree.find_node(node_id);
    }
    [[nodiscard]] uint32_t hit_test_semantic_node(PointF window_logical_pos) const noexcept override {
        return m_a11y_tree.hit_test(window_logical_pos);
    }
    bool perform_semantic_action(uint32_t node_id, const A11yAction& action) override;
    [[nodiscard]] std::string window_title_for_a11y() const override { return title(); }
    [[nodiscard]] Vec2 window_size_for_a11y() const noexcept override { return size(); }

    [[nodiscard]] uint32_t id() const noexcept { return m_id; }
    [[nodiscard]] IPlatformWindow* platform_window() const noexcept { return m_platform_window.get(); }

    // ==================== 几何与尺寸 ====================
    [[nodiscard]] Vec2 size() const {
        if (!m_platform_window) return Vec2{0.0f, 0.0f};
        const Vec2 raw = m_platform_window->size();
        return (m_ui_scale != 1.0f) ? Vec2{raw.x / m_ui_scale, raw.y / m_ui_scale} : raw;
    }
    void set_size(Vec2 sz) {
        if (m_platform_window) {
            m_platform_window->set_size((m_ui_scale != 1.0f) ? Vec2{sz.x * m_ui_scale, sz.y * m_ui_scale} : sz);
        }
    }
    [[nodiscard]] Vec2 position() const { return m_platform_window ? m_platform_window->position() : Vec2{0.0f, 0.0f}; }
    void set_position(Vec2 pos) { if (m_platform_window) m_platform_window->set_position(pos); }
    void center_on_screen() { if (m_platform_window) m_platform_window->center_on_screen(); }
    [[nodiscard]] Rect screen_bounds() const { return m_platform_window ? m_platform_window->screen_bounds() : Rect{}; }

    // ==================== 呈现状态 ====================
    void show() { if (m_platform_window) m_platform_window->show(); }
    void hide() { if (m_platform_window) m_platform_window->hide(); }
    [[nodiscard]] bool is_visible() const { return m_platform_window ? m_platform_window->is_visible() : false; }
    void minimize() { if (m_platform_window) m_platform_window->minimize(); }
    void maximize() { if (m_platform_window) m_platform_window->maximize(); }
    void restore() { if (m_platform_window) m_platform_window->restore(); }
    [[nodiscard]] bool is_minimized() const { return m_platform_window ? m_platform_window->is_minimized() : false; }
    [[nodiscard]] bool is_maximized() const { return m_platform_window ? m_platform_window->is_maximized() : false; }
    void set_fullscreen(bool fullscreen) { if (m_platform_window) m_platform_window->set_fullscreen(fullscreen); }
    [[nodiscard]] bool is_fullscreen() const { return m_platform_window ? m_platform_window->is_fullscreen() : false; }
    void activate() { if (m_platform_window) m_platform_window->activate(); }
    void focus() { if (m_platform_window) m_platform_window->focus(); }
    [[nodiscard]] bool has_focus() const { return m_platform_window ? m_platform_window->has_focus() : false; }
    void set_always_on_top(bool on_top) {
        if (m_platform_window) m_platform_window->set_always_on_top(on_top);
        request_redraw();
    }
    [[nodiscard]] bool is_always_on_top() const { return m_platform_window ? m_platform_window->is_always_on_top() : false; }

    // ==================== 外观与标题栏 ====================
    [[nodiscard]] WindowTitlebar& titlebar() noexcept { return m_titlebar; }
    [[nodiscard]] const WindowTitlebar& titlebar() const noexcept { return m_titlebar; }
    [[nodiscard]] std::string title() const { return m_platform_window ? m_platform_window->title() : ""; }
    void set_title(const std::string& t) {
        if (m_platform_window) m_platform_window->set_title(t);
        request_redraw();
    }
    void set_decorated(bool decorated) {
        if (m_platform_window) m_platform_window->set_decorated(decorated);
        request_redraw();
    }
    [[nodiscard]] bool is_decorated() const { return m_platform_window ? m_platform_window->is_decorated() : false; }
    void set_show_titlebar(bool show) {
        if (m_show_titlebar != show) {
            m_show_titlebar = show;
            request_redraw();
        }
    }
    [[nodiscard]] bool show_titlebar() const noexcept { return m_show_titlebar; }
    [[nodiscard]] bool has_custom_titlebar() const { return m_show_titlebar && !is_decorated(); }
    [[nodiscard]] bool extends_content_into_titlebar() const noexcept { return m_extends_content_into_titlebar; }
    void set_extends_content_into_titlebar(bool extend) {
        if (m_extends_content_into_titlebar == extend) return;
        m_extends_content_into_titlebar = extend;
        m_titlebar.set_chrome_only(extend);
        request_redraw();
    }
    [[nodiscard]] float titlebar_height() const {
        return (has_custom_titlebar() && !m_extends_content_into_titlebar) ? m_titlebar.height() : 0.0f;
    }
    [[nodiscard]] float window_origin_y_for_node(const RenderNode* node) const {
        if (!node) return titlebar_height();
        const RenderNode* root = node;
        while (root->parent()) root = root->parent();
        return (root == m_root_render_box.get()) ? titlebar_height() : 0.0f;
    }
    void set_titlebar_center_widget(WidgetPtr widget);
    [[nodiscard]] const std::shared_ptr<RenderBox>& titlebar_center_box() const noexcept { return m_titlebar_center_box; }
    // 允许自定义无边框浮窗（如 DockPanel 浮动工具窗）注册自定义非客户区命中测试（例如返回 MaximizeBtn 以对接 Win11 分屏布局 Snap Layouts）
    void set_custom_hit_test(Fn<TitlebarHitTest(PointF)> cb) { m_custom_hit_test = std::move(cb); }
    void set_resizable(bool resizable) {
        if (m_platform_window) m_platform_window->set_resizable(resizable);
        request_redraw();
    }
    [[nodiscard]] bool is_resizable() const { return m_platform_window ? m_platform_window->is_resizable() : true; }
    void set_opacity(float opacity) { if (m_platform_window) m_platform_window->set_opacity(opacity); }
    [[nodiscard]] float opacity() const { return m_platform_window ? m_platform_window->opacity() : 1.0f; }

    // ==================== 手势定时驱动 (含框架统一触控长按 -> 右键菜单) ====================
    [[nodiscard]] bool has_pending_gesture_timers() const noexcept {
        return m_event_dispatcher.has_active_gestures() || (m_touch_lp_active && !m_touch_lp_fired);
    }
    bool tick_gestures() {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const auto before = m_needs_redraw;
        const auto now = std::chrono::steady_clock::now();
        m_event_dispatcher.tick_gestures(now);
        tick_touch_long_press(now);
        return m_needs_redraw != before;
    }
    bool trigger_active_gesture_timers_for_test() {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const bool had = has_pending_gesture_timers();
        const auto future = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        m_event_dispatcher.tick_gestures(future);
        tick_touch_long_press(future);
        return had;
    }

    // ==================== 窗口背景材质与主题切换动画 ====================
    void set_backdrop(WindowBackdrop backdrop) {
        if (m_backdrop != backdrop) {
            m_backdrop = backdrop;
            if (m_platform_window && !m_owner_window && !m_transparent_background &&
                s_hardware_acceleration_enabled && m_platform_window->supports_native_backdrop()) {
                const bool is_dark = ThemeContext::current().is_dark;
                m_native_backdrop_active = m_platform_window->set_native_backdrop(
                    static_cast<uint8_t>(m_backdrop), is_dark);
                m_native_backdrop_synced_type = m_backdrop;
                m_native_backdrop_synced_dark = is_dark;
            } else {
                m_native_backdrop_synced_dark = !m_native_backdrop_synced_dark; // 触发下帧重同步原生 DWM 材质
            }
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
        }
    }
    [[nodiscard]] WindowBackdrop backdrop() const noexcept { return m_backdrop; }
    [[nodiscard]] const FrameTelemetry& telemetry() const noexcept { return m_telemetry; }
    void set_transparent_background(bool transparent) {
        if (m_transparent_background != transparent) {
            m_transparent_background = transparent;
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
        }
    }
    [[nodiscard]] bool transparent_background() const noexcept { return m_transparent_background; }
    void start_theme_ripple(const Theme& old_theme, const Theme& new_theme, Vec2 origin);
    void start_theme_crossfade(const Theme& old_theme, const Theme& new_theme, float duration_sec = 0.32f);

    [[nodiscard]] Vec2 last_pointer_pos() const noexcept {
        if (m_has_last_pointer) return m_last_pointer_pos;
        Vec2 sz = size();
        return Vec2{sz.x * 0.5f, sz.y * 0.5f};
    }

    // ==================== DPI 与显示参数 ====================
    [[nodiscard]] float dpi_scale() const { return m_platform_window ? m_platform_window->dpi_scale() : 1.0f; }
    [[nodiscard]] float ui_scale() const noexcept { return m_ui_scale; }
    void set_ui_scale(float scale);
    static void set_global_ui_scale(float scale);
    [[nodiscard]] static float global_ui_scale() noexcept { return s_default_ui_scale; }
    [[nodiscard]] float effective_render_scale() const {
        return (m_platform_window ? m_platform_window->render_scale() : 1.0f) * m_ui_scale;
    }
    [[nodiscard]] uint32_t refresh_rate() const { return m_platform_window ? m_platform_window->refresh_rate() : 60; }

    // ==================== 渲染与画质选项 (默认开启，支持手动关闭) ====================
    void set_dithering_enabled(bool enabled);
    [[nodiscard]] bool dithering_enabled() const noexcept { return m_dithering_enabled; }

    void set_pixel_snapping_enabled(bool enabled);
    [[nodiscard]] bool pixel_snapping_enabled() const noexcept { return m_pixel_snapping_enabled; }

    void set_font_gamma_enabled(bool enabled);
    [[nodiscard]] bool font_gamma_enabled() const noexcept { return m_font_gamma_enabled; }

    void set_acrylic_grain_enabled(bool enabled);
    [[nodiscard]] bool acrylic_grain_enabled() const noexcept { return m_acrylic_grain_enabled; }

    // ==================== 视图内容与管理器访问 ====================
    void set_content(WidgetPtr content);
    [[nodiscard]] RenderBox* root_render_box() const noexcept { return m_root_render_box.get(); }
    [[nodiscard]] FocusManager& focus_manager() noexcept { return m_focus_manager; }
    [[nodiscard]] EventDispatcher& event_dispatcher() noexcept { return m_event_dispatcher; }
    [[nodiscard]] OverlayManager& overlay_manager() noexcept { return m_overlay_manager; }
    [[nodiscard]] const OverlayManager& overlay_manager() const noexcept { return m_overlay_manager; }

    uint64_t show_overlay(OverlayEntry entry);
    void hide_overlay(uint64_t id);
    void set_overlay_position(uint64_t id, Vec2 global_pos);
    void set_overlay_size(uint64_t id, Vec2 new_size);
    void set_overlay_opacity(uint64_t id, float opacity);
    void dismiss_all_overlays();
    [[nodiscard]] bool has_active_overlay() const noexcept {
        return m_overlay_manager.has_active_overlay() || !m_os_popups.empty();
    }

    // 弹出层呈现模式控制：默认 InWindow (窗口内部绘制)；显式设为 OsWindow 时启用系统级独立浮窗
    void set_popup_presentation_mode(PopupPresentationMode mode) noexcept { m_popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_presentation_mode() const noexcept { return m_popup_mode; }
    [[nodiscard]] bool supports_os_popup() const noexcept;
    [[nodiscard]] bool should_use_os_popup(PopupPresentationMode entry_mode = PopupPresentationMode::Auto) const noexcept;
    [[nodiscard]] Rect monitor_work_area_in_window_coords() const;
    [[nodiscard]] Rect monitor_work_area_in_window_coords_at(Vec2 window_pos) const;
    [[nodiscard]] bool find_os_popup_host_offset(const RenderBox* content, Vec2& out_host_pos) const noexcept;
    [[nodiscard]] bool has_dirty_os_popups() const noexcept;
    void render_dirty_os_popups();
    void tick_os_popups();
    void flush_closing_os_popups();
    [[nodiscard]] Window* find_os_popup_by_native_handle(void* native_handle) noexcept;
    void request_redraw_os_popups();
    [[nodiscard]] Window* owner_window() const noexcept { return m_owner_window; }
    [[nodiscard]] bool is_os_popup() const noexcept { return m_is_popup; }

    // 显式在屏幕绝对坐标弹出独立 OS 无边框顶层浮窗 (不抢占主窗口焦点，突破主窗口裁切边界)
    std::unique_ptr<Window> open_os_popup(Rect local_rect, std::shared_ptr<RenderBox> content, bool transparent = false);

    [[nodiscard]] bool has_blinking_cursor() const noexcept {
        if (auto* client = (m_focus_manager.focused_node() ? m_focus_manager.focused_node()->as_text_input_client() : nullptr)) {
            return client->accepts_text_input();
        }
        return false;
    }
    bool tick_blinking_cursor() {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        if (auto* client = (m_focus_manager.focused_node() ? m_focus_manager.focused_node()->as_text_input_client() : nullptr)) {
            if (client->accepts_text_input()) return client->tick_cursor_blink();
        }
        return false;
    }
    [[nodiscard]] uint32_t time_until_next_blink_ms() const noexcept {
        if (auto* client = (m_focus_manager.focused_node() ? m_focus_manager.focused_node()->as_text_input_client() : nullptr)) {
            if (client->accepts_text_input()) return client->time_until_next_blink_ms();
        }
        return 0;
    }

    [[nodiscard]] static Window* active_window() noexcept { return s_active_window; }

    // ==================== 帧渲染与平台事件路由 ====================
    void render_frame(bool force_full_present = false);
    void set_external_d3d12_target(const kernetile::ExternalD3D12Target& target);
    void set_external_d3d11_target(const kernetile::ExternalD3D11Target& target);
    void set_external_d3d9_target(const kernetile::ExternalD3D9Target& target);
    [[nodiscard]] bool is_cpu_software_rendering() const noexcept {
        return !m_compute_was_ready && !m_external_d3d12_mode;
    }
    [[nodiscard]] bool external_d3d12_ready() const noexcept {
        return m_renderer && m_renderer->external_d3d12_ready();
    }
    [[nodiscard]] bool external_d3d11_ready() const noexcept {
        return m_renderer && m_renderer->external_d3d11_ready();
    }
    [[nodiscard]] bool external_d3d9_ready() const noexcept {
        return m_renderer && m_renderer->external_d3d9_ready();
    }
    [[nodiscard]] bool external_overlay_ready() const noexcept {
        return external_d3d12_ready() || external_d3d11_ready() || external_d3d9_ready();
    }
    bool render_external_d3d12_frame(const kernetile::ExternalD3D12DrawParams& params);
    bool render_external_d3d11_frame(const kernetile::ExternalD3D11DrawParams& params);
    bool render_external_d3d9_frame(const kernetile::ExternalD3D9DrawParams& params);
    void invalidate_external_device_objects() {
        if (m_renderer) m_renderer->invalidate_external_device_objects();
    }
    [[nodiscard]] bool hit_test_ui(Vec2 logical_pos) const;
    void handle_platform_event(const PlatformEvent& pe);
    void sync_ime_state(bool force_show = false);
    void request_show_ime() { sync_ime_state(true); }
    [[nodiscard]] EdgeInsets view_insets() const noexcept { return m_view_insets; }
    [[nodiscard]] DragDropManager& drag_drop_manager() noexcept { return m_drag_drop; }
    void trigger_haptic(HapticFeedbackKind kind) noexcept;
    static void trigger_haptic_global(HapticFeedbackKind kind) noexcept;
    void set_on_system_back(Fn<bool(SystemBackPhase, float)> cb) { m_on_system_back = std::move(cb); }

    // ==================== 内置轻量 F12 UI Inspector (仅 Debug 模式生效，Release 零体积) ====================
    void set_inspector_enabled(bool enabled) {
#if KTUI_INSPECTOR_ACTIVE
        if (m_inspector.enabled != enabled) {
            m_inspector.enabled = enabled;
            if (!enabled) m_inspector.tile_heats.clear();
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
        }
#else
        (void)enabled;
#endif
    }
    [[nodiscard]] bool inspector_enabled() const noexcept {
#if KTUI_INSPECTOR_ACTIVE
        return m_inspector.enabled;
#else
        return false;
#endif
    }
    void set_inspector_dirty_tiles(bool show) {
#if KTUI_INSPECTOR_ACTIVE
        if (m_inspector.show_dirty_tiles != show) {
            m_inspector.show_dirty_tiles = show;
            if (!show) m_inspector.tile_heats.clear();
            request_redraw();
            if (m_platform_window) m_platform_window->invalidate();
        }
#else
        (void)show;
#endif
    }
#if KTUI_INSPECTOR_ACTIVE
    [[nodiscard]] UiInspectorState& inspector_state() noexcept { return m_inspector; }
    [[nodiscard]] const UiInspectorState& inspector_state() const noexcept { return m_inspector; }
#endif

    // ==================== 重绘调度与生命周期 ====================
    void request_redraw() noexcept {
        m_needs_redraw = true;
        m_direct_repaint_box = nullptr;
    }
    [[nodiscard]] bool needs_redraw() const noexcept {
        return m_needs_redraw || m_overlay_manager.needs_redraw() ||
               m_transition_ctrl.is_ripple_active() || m_transition_ctrl.is_crossfade_active() ||
               (m_root_render_box && m_root_render_box->child_needs_paint()) ||
               (m_titlebar_center_box && (m_titlebar_center_box->needs_paint() ||
                                          m_titlebar_center_box->needs_layout() ||
                                          m_titlebar_center_box->child_needs_layout())) ||
#if KTUI_INSPECTOR_ACTIVE
               UiInspector::has_active_animations(m_inspector) ||
#endif
               (m_renderer && (m_renderer->compute_ready() != m_compute_was_ready ||
                (m_platform_window && effective_render_scale() != m_render_scale)));
    }
    void clear_redraw_flag() noexcept { m_needs_redraw = false; }
    void close();
    [[nodiscard]] bool is_closed() const noexcept { return m_is_closed; }

    // ==================== 回调监听挂接 ====================
    void on_resize(Fn<void(Vec2)> handler) { m_resize_callbacks.push_back(std::move(handler)); }
    void on_close(Fn<bool()> handler) { m_close_callbacks.push_back(std::move(handler)); }
    void on_dpi_changed(Fn<void(float)> handler) { m_dpi_callbacks.push_back(std::move(handler)); }
    void on_focus_changed(Fn<void(bool)> handler) { m_focus_callbacks.push_back(std::move(handler)); }
    void on_files_dropped(Fn<void(const std::vector<std::string>&, PointF)> handler) {
        m_file_drop_callbacks.push_back(std::move(handler));
    }

private:
    SceneTransitionController m_transition_ctrl;

    void ensure_renderer();
    enum class CloseRequest { None, Native, Event };
    bool request_close(CloseRequest source);
    void finish_close();
    void clear_titlebar_center();
    void unbind_ime();
    void forget_box(RenderBox* box) noexcept;
    static void on_subtree_detached(RenderNode* parent, RenderNode* child) noexcept;
    [[nodiscard]] Rect offset_ime_rect(Rect r) const;
    void init_internal_hooks();
    bool prepare_external_frame();
    void record_scene_primitives(Vec2 sz, float scale);
    void paint_scene(PaintContext& ctx, Vec2 sz, Vec2 client_sz, float tb_h, bool mica_flag);
    bool route_titlebar_event(const PlatformEvent& pe, float tb_h);

    static void on_render_box_destroyed(RenderBox* box) noexcept;

    friend class WindowRef;
    std::shared_ptr<Window*> m_window_token{std::make_shared<Window*>(this)};
    uint32_t m_id{0};
    uint64_t m_content_revision{};
    void tick_touch_long_press(std::chrono::steady_clock::time_point now);

    // 框架级触控长按 -> 统一右键菜单派发状态
    bool m_touch_lp_active{false};
    bool m_touch_lp_fired{false};
    uint32_t m_touch_lp_pointer_id{0};
    PointF m_touch_lp_start_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_touch_lp_start_time{};
    size_t m_touch_lp_overlay_count_at_down{0};
    size_t m_touch_lp_os_popup_count_at_down{0};

    std::unique_ptr<IPlatformWindow> m_platform_window;
    bool m_is_closed{false};
    CloseRequest m_close_request{CloseRequest::None};
    bool m_close_after_render{false};
    bool m_is_popup{false};
    bool m_pending_close{false};
    bool m_needs_redraw{true};
    bool m_in_render_frame{false};
    bool m_compute_was_ready{false};
    std::vector<uint8_t> m_ripple_old_fb;
    std::vector<uint8_t> m_ripple_new_fb;
    uint32_t m_ripple_snap_w{0};
    uint32_t m_ripple_snap_h{0};
    float m_ripple_prev_radius_px{0.0f};
    bool m_ripple_need_clean_old_fb{false};
    PaintContext::ScrollBlitHint m_last_scroll_blit{};
    PaintContext::ChartScrollBlitHint m_last_chart_blit{};
    bool m_prev_chart_blit_blocked{false};
    bool m_last_scroll_blit_safe_bg{false};
    RenderBox* m_direct_repaint_box{nullptr};
    Rect m_direct_repaint_rect_px{};
    Rect m_direct_repaint_clip_px{};
    Vec2 m_direct_repaint_origin_log{};
    bool m_direct_repaint_is_scroll{false};
    bool m_direct_repaint_is_generic{false};
    std::vector<kernetile::core::UiPrimitive> m_direct_backdrop_prims{};
    bool m_external_d3d12_mode{false};
    bool m_external_frame_recorded{false};
    bool m_transparent_background{false};
    bool m_show_titlebar{true};
    bool m_extends_content_into_titlebar{false};
    bool m_window_focused{true};
    bool m_dithering_enabled{true};
    bool m_pixel_snapping_enabled{true};
    bool m_font_gamma_enabled{true};
    bool m_acrylic_grain_enabled{false};
    WindowBackdrop m_backdrop{WindowBackdrop::Mica};
    bool m_native_backdrop_active{false};
    WindowBackdrop m_native_backdrop_synced_type{WindowBackdrop::None};
    bool m_native_backdrop_synced_dark{true};

    Vec2 m_last_pointer_pos{0.0f, 0.0f};
    bool m_has_last_pointer{false};
    bool m_nonclient_cursor_active{false};
    float m_render_scale{1.0f};
    float m_ui_scale{s_default_ui_scale};
    void* m_last_native_handle{nullptr};
    WindowTitlebar m_titlebar;
    WidgetPtr m_titlebar_center_widget;
    std::shared_ptr<RenderBox> m_titlebar_center_box;
    bool m_titlebar_center_captured{false};
    bool m_titlebar_center_hovered{false};
    [[nodiscard]] bool is_on_titlebar_center(PointF pos) const noexcept {
        if (!m_titlebar_center_box) return false;
        const Vec2 off = m_titlebar_center_box->offset();
        const Vec2 csz = m_titlebar_center_box->size();
        return csz.x > 0.0f && csz.y > 0.0f &&
               Rect::from_xywh(off.x, off.y, csz.x, csz.y).contains(pos);
    }

    WidgetPtr m_content_widget;
    std::shared_ptr<RenderBox> m_root_render_box;
    std::unique_ptr<kernetile::KerneTileRenderer> m_renderer;
    uint32_t m_renderer_w{0};
    uint32_t m_renderer_h{0};
    std::vector<uint8_t> m_framebuffer;
    EventDispatcher m_event_dispatcher;
    FocusManager m_focus_manager;
    DragDropManager m_drag_drop;
    inline static bool s_hardware_acceleration_enabled{true};
    inline static uint32_t s_cpu_render_thread_count{0};
    OverlayManager m_overlay_manager;
    struct ManagedOsPopup {
        uint64_t id{0};
        std::unique_ptr<Window> popup_window;
        Fn<void()> on_dismiss;
        Fn<bool()> on_request_dismiss;
        Vec2 host_local_pos{0.0f, 0.0f};
        bool dismiss_on_outside_click{true};
    };
    bool dismiss_auto_os_popups();
    void enqueue_closing_os_popup(std::unique_ptr<Window> popup);
    std::vector<ManagedOsPopup> m_os_popups;
    std::vector<std::unique_ptr<Window>> m_closing_os_popups;
    uint64_t m_next_os_popup_id{1000000ULL};
    PopupPresentationMode m_popup_mode{PopupPresentationMode::InWindow};
    Window* m_owner_window{nullptr};
    float m_popup_content_pad{0.0f};
    A11yTree m_a11y_tree;
    EdgeInsets m_view_insets{};
    bool m_ime_active{false};
    RenderBox* m_ime_active_client{nullptr};
    std::string m_last_ime_text;
    size_t m_last_ime_sel_base{0};
    size_t m_last_ime_sel_extent{0};
    Fn<bool(SystemBackPhase, float)> m_on_system_back;
    bool m_a11y_dirty{true};
    FrameTelemetry m_telemetry;
#if KTUI_INSPECTOR_ACTIVE
    UiInspectorState m_inspector;
#endif

    static Window* s_active_window;
    static std::vector<Window*> s_live_windows;
    static float s_default_ui_scale;

    std::vector<Fn<void(Vec2)>> m_resize_callbacks;
    std::vector<Fn<bool()>> m_close_callbacks;
    std::vector<Fn<void(float)>> m_dpi_callbacks;
    std::vector<Fn<void(bool)>> m_focus_callbacks;
    std::vector<Fn<void(const std::vector<std::string>&, PointF)>> m_file_drop_callbacks;
    Fn<TitlebarHitTest(PointF)> m_custom_hit_test;
};

inline WindowRef::WindowRef(Window* window) noexcept {
    if (Window::is_live_window(window)) m_token = window->m_window_token;
}

} // namespace ktui
