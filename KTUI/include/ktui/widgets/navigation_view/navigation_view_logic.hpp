#pragma once

#include <ktui/core/strings.hpp>

#include "navigation_view_data.hpp"
#include "navigation_view_style.hpp"
#include <ktui/widgets/auto_suggest_box/auto_suggest_box_logic.hpp>
#include <ktui/widgets/common/fluent_icons.hpp>
#include <ktui/app/window.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

#include "navigation_view_submenu.hpp"

namespace ktui {

class RenderNavigationView : public RenderBox, public StyleHost {
public:
    RenderNavigationView() noexcept
        : m_style(StyleRegistry::create<INavigationViewStyle, FluentNavigationViewStyle>()) {
        is_focusable = true;
        set_repaint_boundary(true);
        setup_behavior();
    }

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }
    bool take_local_dirty_rect_logical(Rect& out_local_rect) noexcept override;

    void set_style(std::unique_ptr<INavigationViewStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<INavigationViewStyle, FluentNavigationViewStyle>();
        mark_needs_paint();
    }

    [[nodiscard]] INavigationViewStyle* style() const noexcept { return m_style.get(); }

    ~RenderNavigationView() override {
        invalidate_alive_token();
        close_submenu_flyout();
        if (m_search_box) {
            m_search_box->set_properties("", "", "", {}, 80.0f, false, nullptr, nullptr, nullptr);
            if (m_search_box->parent() == this) {
                remove_child(m_search_box.get());
            }
        }
    }

    void on_unmounted() override {
        close_submenu_flyout();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] const NavigationViewData& data() const noexcept { return m_data; }

    void set_search_options(bool visible, std::string placeholder);

    [[nodiscard]] const std::string& selected_id() const noexcept { return m_data.selected_id; }
    [[nodiscard]] bool is_pane_open() const noexcept { return m_data.is_pane_open; }
    [[nodiscard]] NavigationPaneDisplayMode pane_display_mode() const noexcept { return m_data.pane_display_mode; }
    [[nodiscard]] NavigationPaneDisplayMode effective_display_mode() const noexcept { return compute_effective_mode(size().x); }
    [[nodiscard]] bool can_go_back() const noexcept { return m_data.is_back_enabled || m_history.size() > 1; }
    [[nodiscard]] const std::shared_ptr<RenderBox>& content_box() const noexcept { return m_content_box; }
    [[nodiscard]] bool is_submenu_open() const noexcept { return m_submenu_popup.is_open(); }
    [[nodiscard]] bool pointer_reveal_enabled() const noexcept { return ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal); }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_data.enable_pointer_reveal != enabled) {
            m_data.enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal)) {
                m_has_reveal_cursor = false;
            }
            mark_needs_paint();
        }
    }

    void set_menu_items(std::vector<NavigationViewItem> items);

    void set_footer_items(std::vector<NavigationViewItem> items) {
        m_data.footer_items = std::move(items);
        rebuild_flat_items();
        rebuild_search_items();
        mark_needs_layout();
    }

    /// Index in the flattened main or footer rows, or -1 outside a selectable sidebar row.
    [[nodiscard]] int hit_test_sidebar_row(PointF local_pos, bool* out_is_footer = nullptr) const noexcept {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        int row_idx = -1;
        bool is_footer = false;
        if (eff != NavigationPaneDisplayMode::Top && bounds().contains(local_pos)) {
            hit_test_left_row(local_pos, eff, row_idx, is_footer);
        }
        if (out_is_footer) *out_is_footer = (row_idx >= 0) && is_footer;
        return row_idx;
    }

    // A miss can also be outside the pane, on the search field or on a chrome button.
    [[nodiscard]] bool is_sidebar_blank_point(PointF local_pos) const noexcept {
        const NavigationPaneDisplayMode eff = compute_effective_mode(size().x);
        if (eff == NavigationPaneDisplayMode::Top) return false;
        const float pane_w = current_pane_width(eff);
        if (local_pos.x < 0.0f || local_pos.x > pane_w || local_pos.y < 0.0f || local_pos.y > size().y) return false;
        if (hit_test_chrome(local_pos, eff) != ChromeButton::None) return false;
        if (m_search_box && m_data.is_search_box_visible && m_data.is_pane_open && m_pane_open_anim > 0.5f) {
            const Vec2 soff = m_search_box->offset();
            if (Rect::from_xywh(soff.x, soff.y, m_search_box->size().x, m_search_box->size().y).contains(local_pos)) {
                return false;
            }
        }
        return hit_test_sidebar_row(local_pos) < 0;
    }

    void set_selected_id(const std::string& id, bool notify = true, bool record_history = true);

    bool go_back();

    void set_pane_display_mode(NavigationPaneDisplayMode mode);

    void set_pane_open(bool open, bool notify = false);

    void toggle_pane() {
        set_pane_open(!m_data.is_pane_open, true);
    }

    void set_chrome_options(bool back_visible, bool back_enabled, bool toggle_visible,
                            bool settings_visible, std::string settings_label,
                            std::string pane_title, std::string header,
                            float open_len, float compact_len,
                            float compact_thresh, float expanded_thresh);

    void set_callbacks(Fn<void(const std::string&)> on_sel,
                       Fn<void()> on_back,
                       Fn<void(bool)> on_toggle) {
        m_data.on_selection_changed = std::move(on_sel);
        m_data.on_back_requested = std::move(on_back);
        m_data.on_pane_toggled = std::move(on_toggle);
    }

    void set_settings_icon_painter(Fn<void(PaintContext&, Rect, Color)> painter) {
        m_data.settings_icon_painter = std::move(painter);
        m_settings_item.icon_painter(m_data.settings_icon_painter);
    }

    void set_page_builder(Fn<WidgetPtr(const std::string&)> builder) {
        m_page_builder = std::move(builder);
        if (m_page_builder && !m_data.selected_id.empty()) {
            auto w = m_page_builder(m_data.selected_id);
            if (w) set_content_widget(std::move(w));
        }
    }

    void set_content_widget(WidgetPtr widget) {
        m_content_widget = std::move(widget);
        if (m_content_widget) {
            set_content_box(m_content_widget->create_render_node());
        } else {
            set_content_box(nullptr);
        }
    }

    void set_content_box(std::shared_ptr<RenderBox> box);

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

private:
    using FlatRow = NavigationFlatRow;

    [[nodiscard]] float get_expand_anim(const std::string& id, bool fallback_expanded) const noexcept {
        for (const auto& kv : m_expand_anims) {
            if (kv.first == id) return kv.second;
        }
        return fallback_expanded ? 1.0f : 0.0f;
    }

    void sync_expand_anims();

    using ChromeButton = NavigationChromeButton;

public:
    void set_popup_mode(PopupPresentationMode mode) noexcept { m_data.popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_data.popup_mode; }

private:
    [[nodiscard]] NavigationPaneDisplayMode compute_effective_mode(float total_w) const noexcept;

    [[nodiscard]] bool is_overlay_pane(NavigationPaneDisplayMode eff) const noexcept {
        return eff == NavigationPaneDisplayMode::LeftCompact ||
               eff == NavigationPaneDisplayMode::LeftMinimal;
    }

    [[nodiscard]] float current_pane_width(NavigationPaneDisplayMode eff) const noexcept {
        if (eff == NavigationPaneDisplayMode::Top) return 0.0f;
        float closed_w = (eff == NavigationPaneDisplayMode::LeftMinimal) ? 0.0f : m_data.compact_pane_length;
        float open_w = m_data.open_pane_length;
        if (is_overlay_pane(eff) && size().x > 1.0f) {
            open_w = std::min(open_w, std::max(220.0f, std::round(size().x * 0.78f)));
        }
        float raw = closed_w + (open_w - closed_w) * m_pane_open_anim;
        if (eff == NavigationPaneDisplayMode::Left && m_last_render_scale > 0.01f) {
            raw = std::round(raw * m_last_render_scale) / m_last_render_scale;
        }
        return raw;
    }

    [[nodiscard]] float inline_reserved_left(NavigationPaneDisplayMode eff) const noexcept {
        if (eff == NavigationPaneDisplayMode::Top || eff == NavigationPaneDisplayMode::LeftMinimal) return 0.0f;
        if (eff == NavigationPaneDisplayMode::LeftCompact) return m_data.compact_pane_length;
        return current_pane_width(eff);
    }

    [[nodiscard]] Rect compute_content_surface_rect(float w, float h, NavigationPaneDisplayMode eff) const noexcept {
        if (eff == NavigationPaneDisplayMode::Top) {
            return Rect::from_xywh(0.0f, 44.0f, w, std::max(0.0f, h - 44.0f));
        }
        float left = inline_reserved_left(eff);
        float top = (eff == NavigationPaneDisplayMode::LeftMinimal) ? 44.0f : 0.0f;
        return Rect::from_xywh(left, top, std::max(0.0f, w - left), std::max(0.0f, h - top));
    }

    [[nodiscard]] Rect compute_content_body_rect(float w, float h, NavigationPaneDisplayMode eff) const noexcept {
        Rect surf = compute_content_surface_rect(w, h, eff);
        float header_h = m_data.header.empty() ? 0.0f : 48.0f;
        return Rect::from_xywh(surf.min_x, surf.min_y + header_h,
                               surf.width(), std::max(0.0f, surf.height() - header_h));
    }

    // 检查某导航项或其任意子项是否处于选中态 (折叠态父项继承选中高亮与 3px 强调条)
    [[nodiscard]] bool is_item_or_child_selected(const NavigationViewItem& item, bool children_visible) const noexcept;

    void rebuild_flat_items();

    [[nodiscard]] bool has_left_top_row() const noexcept {
        return m_data.is_back_button_visible || m_data.is_pane_toggle_button_visible || !m_data.pane_title.empty();
    }

    [[nodiscard]] float compute_left_search_top() const noexcept {
        return has_left_top_row() ? 46.0f : 10.0f;
    }

    // 紧凑单行顶部操作栏: Back + Hamburger + PaneTitle 合并为同一行 (44px)；
    // 侧边折叠后搜索行平滑收起至 0px，不占用空间
    [[nodiscard]] float compute_left_chrome_height() const noexcept {
        float base = has_left_top_row() ? 44.0f : 8.0f;
        if (m_data.is_search_box_visible) {
            base += 44.0f * m_pane_open_anim;
        }
        return base;
    }

    void collect_searchable(const std::vector<NavigationViewItem>& items,
                            std::vector<std::string>& labels,
                            std::vector<std::pair<std::string, std::string>>& pairs) const;

    void rebuild_search_items();

    [[nodiscard]] float compute_left_footer_height() const noexcept {
        if (m_footer_rows.empty()) return 8.0f;
        float h = 13.0f;
        for (const auto& r : m_footer_rows) h += r.height + 2.0f;
        return h + 6.0f;
    }

    [[nodiscard]] Rect compute_left_menu_viewport(float total_h, float pane_w) const noexcept {
        float top = compute_left_chrome_height();
        float bottom = std::max(top + 20.0f, total_h - compute_left_footer_height());
        return Rect::from_xywh(0.0f, top, std::max(0.0f, pane_w), std::max(0.0f, bottom - top));
    }

    [[nodiscard]] float compute_left_menu_total_height() const noexcept;

    void close_submenu_flyout();

    void open_submenu_flyout(const NavigationViewItem& parent, PointF anchor_local, bool below_anchor);

    using TopItemLayout = NavigationTopItemLayout;

    std::vector<TopItemLayout> compute_top_layouts() const;

    ChromeButton hit_test_chrome(PointF p, NavigationPaneDisplayMode eff) const noexcept;

    void hit_test_left_row(PointF p, NavigationPaneDisplayMode eff, int& out_idx, bool& out_footer, float* out_y = nullptr) const noexcept;

    void activate_item(const NavigationViewItem& item, NavigationPaneDisplayMode eff,
                       bool is_settings, PointF flyout_anchor, bool flyout_below);

    void setup_behavior();

    void update_animations();

    // ==================== 左侧菜单完整键盘子项焦点导航 ====================
    enum class NavKbdTargetKind : uint8_t { ChromeBack, ChromeToggle, MainRow, FooterRow };
    struct NavKbdTarget {
        NavKbdTargetKind kind{NavKbdTargetKind::MainRow};
        int row_index{-1};
        Rect rect{};          // 当前视觉局部坐标矩形（含 m_menu_scroll.offset()）
        float content_y{0.0f}; // 主菜单区未滚动的相对 Y（用于自动滚动跟随）
        float height{36.0f};
    };

    std::vector<NavKbdTarget> collect_kbd_targets(NavigationPaneDisplayMode eff) const;

    void scroll_kbd_target_into_view(const NavKbdTarget& target, NavigationPaneDisplayMode eff);

public:
    [[nodiscard]] Rect focus_ring_local_rect() const noexcept override;

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Toolbar;
        out.name = m_data.pane_title.empty() ? "Navigation" : m_data.pane_title;
    }

private:
    std::unique_ptr<INavigationViewStyle> m_style;
    bool m_kbd_focused{false};
    int m_kbd_focus_idx{-1};

    NavigationViewData m_data;
    NavigationViewItem m_settings_item;
    std::vector<FlatRow> m_main_rows;
    std::vector<FlatRow> m_footer_rows;
    std::vector<std::pair<std::string, float>> m_expand_anims;
    std::vector<std::string> m_history;

    WidgetPtr m_content_widget;
    std::shared_ptr<RenderBox> m_content_box;
    Fn<WidgetPtr(const std::string&)> m_page_builder;

    NavigationPaneDisplayMode m_last_auto_mode{NavigationPaneDisplayMode::Auto};
    bool m_pane_local_dirty{false};
    bool m_painting_pane_only{false};
    bool m_pane_reveal_only_dirty{false};
    float m_prev_reveal_y{0.0f};
    bool m_had_prev_reveal_y{false};
    ChromeButton m_hovered_chrome{ChromeButton::None};
    ChromeButton m_pressed_chrome{ChromeButton::None};
    int m_hovered_row{-1};
    bool m_hovered_in_footer{false};
    int m_pressed_row{-1};
    bool m_pressed_in_footer{false};
    int m_hovered_top{-1};
    int m_pressed_top{-1};
    bool m_settings_hovered{false};
    bool m_has_reveal_cursor{false};
    PointF m_reveal_cursor{0.0f, 0.0f};

    PopupHandle m_submenu_popup;
    std::string m_submenu_parent_id;
    std::chrono::steady_clock::time_point m_last_submenu_dismiss;

    float m_pane_open_anim{1.0f};
    float m_pill_last_scroll_y{0.0f};
    float m_saved_expanded_scroll_y{0.0f};
    bool m_restore_expanded_scroll{false};

    HorizontalDragGestureRecognizer m_edge_swipe_drag;
    TapGestureRecognizer m_nav_tap{nullptr};
    bool m_arena_tap_active{false};
    ScrollableController m_menu_scroll_ctrl;
    std::shared_ptr<RenderAutoSuggestBox> m_search_box;
    std::vector<std::pair<std::string, std::string>> m_search_map;
    std::chrono::steady_clock::time_point m_last_anim_time;
    float m_last_render_scale{1.0f};
    bool m_has_painted_once{false};
    bool m_pane_slide_active{false};
    bool m_pane_slide_can_blit{false};
    float m_pane_slide_locked_w{0.0f};
    int32_t m_prev_content_left_px{-1};
    uint64_t m_last_content_dirty_gen{0};
    bool m_has_last_content_dirty_gen{false};
};

} // namespace ktui

namespace ktui {

struct NavigationViewProps {
    std::vector<NavigationViewItem> menu_items;
    std::vector<NavigationViewItem> footer_items;

    std::string selected_id{""};
    std::string pane_title{""};
    std::string header{""};
    NavigationPaneDisplayMode pane_display_mode{NavigationPaneDisplayMode::Auto};
    bool is_pane_open{true};

    bool is_pane_toggle_button_visible{true};
    bool is_pane_open_explicit{false};
    bool is_back_button_visible{true};
    bool is_back_enabled{false};
    bool is_settings_visible{true};
    bool is_search_box_visible{false};
    std::string search_placeholder{FrameworkStrings::current().nav_search_placeholder};
    std::string settings_label{FrameworkStrings::current().nav_settings_label};

    float open_pane_length{240.0f};
    float compact_pane_length{48.0f};
    float compact_mode_threshold_width{641.0f};
    float expanded_mode_threshold_width{900.0f};

    Fn<WidgetPtr(const std::string&)> page_builder{nullptr};
    Fn<void(const std::string&)> on_change{nullptr};
    Fn<void()> on_back_requested{nullptr};
    Fn<void(bool)> on_pane_toggled{nullptr};
    Fn<void(PaintContext&, Rect, Color)> settings_icon_painter{nullptr};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
    WidgetPtr child{nullptr};
    StyleFactory<INavigationViewStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 NavigationView 控件
class NavigationView : public FluentMixin<NavigationView, RenderNavigationView> {
public:
    NavigationView() = default;
    NavigationView(std::initializer_list<NavigationViewItem> items) {
        m_props.menu_items.assign(items.begin(), items.end());
    }
    explicit NavigationView(std::vector<NavigationViewItem> items) {
        m_props.menu_items = std::move(items);
    }

    KTUI_FLUENT_PROP(NavigationView, m_props.menu_items, menu_items, std::vector<NavigationViewItem>) ///< 主导航菜单项列表
    KTUI_FLUENT_PROP(NavigationView, m_props.footer_items, footer_items, std::vector<NavigationViewItem>) ///< 固定在导航栏底部的菜单项列表
    KTUI_FLUENT_PROP(NavigationView, m_props.selected_id, selected_id, std::string) ///< 当前选中项的唯一字符串 ID
    KTUI_FLUENT_PROP(NavigationView, m_props.pane_title, pane_title, std::string) ///< 导航侧栏顶部标题
    KTUI_FLUENT_PROP(NavigationView, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.pane_display_mode, pane_display_mode, NavigationPaneDisplayMode) ///< 导航侧栏自适应/固定显示模式
    NavigationView& is_pane_open(bool open) & noexcept { ///< 导航侧栏当前是否展开
        m_props.is_pane_open = open;
        m_props.is_pane_open_explicit = true;
        return *this;
    }
    NavigationView&& is_pane_open(bool open) && noexcept {
        m_props.is_pane_open = open;
        m_props.is_pane_open_explicit = true;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.is_pane_toggle_button_visible, is_pane_toggle_button_visible, bool) ///< 是否显示汉堡菜单展开/折叠按钮
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.is_back_button_visible, is_back_button_visible, bool) ///< 是否显示左上角导航返回按钮
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.is_back_enabled, is_back_enabled, bool) ///< 返回按钮当前是否可点击
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.is_settings_visible, is_settings_visible, bool) ///< 是否在导航栏底部显示内置「设置」入口（ID: __settings__）
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.is_search_box_visible, is_search_box_visible, bool) ///< 是否在导航栏顶部显示内置菜单搜索框
    KTUI_FLUENT_PROP(NavigationView, m_props.search_placeholder, search_placeholder, std::string) ///< 侧栏内置搜索框占位提示文本
    KTUI_FLUENT_PROP(NavigationView, m_props.settings_label, settings_label, std::string) ///< 内置「设置」导航项显示文案
    KTUI_FLUENT_PROP(NavigationView, m_props.settings_icon_painter, settings_icon_painter, Fn<void(PaintContext&, Rect, Color)>) ///< 内置「设置」导航项自定义矢量图标绘制回调
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.open_pane_length, open_pane_length, float) ///< 导航侧栏完全展开时的宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.compact_pane_length, compact_pane_length, float) ///< 紧凑折叠态下导航栏宽度
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.compact_mode_threshold_width, compact_mode_threshold_width, float) ///< 自动切换为紧凑图标导航栏的窗口宽度阈值
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.expanded_mode_threshold_width, expanded_mode_threshold_width, float) ///< 自动展开完整侧边导航栏的窗口宽度阈值
    KTUI_FLUENT_PROP(NavigationView, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(NavigationView, m_props.page_builder, page_builder, Fn<WidgetPtr(const std::string&)>) ///< 根据当前导航菜单 ID 构建对应页面的回调
    KTUI_FLUENT_PROP(NavigationView, m_props.on_change, on_change, Fn<void(const std::string&)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(NavigationView, m_props.on_back_requested, on_back_requested, Fn<void()>) ///< 点击导航栏返回按钮时触发的回调
    KTUI_FLUENT_PROP(NavigationView, m_props.on_pane_toggled, on_pane_toggled, Fn<void(bool)>) ///< 导航侧栏展开/收起时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationView, m_props.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    NavigationView& menu_items(std::initializer_list<NavigationViewItem> list) & { ///< 设置主导航菜单项列表
        m_props.menu_items.assign(list.begin(), list.end());
        return *this;
    }
    NavigationView&& menu_items(std::initializer_list<NavigationViewItem> list) && {
        m_props.menu_items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    NavigationView& footer_items(std::initializer_list<NavigationViewItem> list) & { ///< 设置导航栏底部固定菜单项列表
        m_props.footer_items.assign(list.begin(), list.end());
        return *this;
    }
    NavigationView&& footer_items(std::initializer_list<NavigationViewItem> list) && {
        m_props.footer_items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    NavigationView& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    NavigationView&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<INavigationViewStyle, ConcreteStyle>
    NavigationView& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<INavigationViewStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<INavigationViewStyle, ConcreteStyle>
    NavigationView&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<INavigationViewStyle, std::decay_t<ConcreteStyle>>
    NavigationView& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<INavigationViewStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<INavigationViewStyle, std::decay_t<ConcreteStyle>>
    NavigationView&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    NavigationViewProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderNavigationView>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    if (!prop.get().empty()) {
        node->set_selected_id(prop.get(), false, true);
    }
    std::weak_ptr<RenderNavigationView> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& id) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_id(id, false, true);
        }
    });
    auto prev = node->data().on_selection_changed;
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->set_callbacks(
        [prev = std::move(prev), p, guard, alive](const std::string& id) {
            *guard = true;
            if (auto ag = alive.lock(); ag && *ag) { p->set(id); }
            if (prev) prev(id);
            *guard = false;
        },
        node->data().on_back_requested,
        node->data().on_pane_toggled);
}

inline void ktui_bind_two_way(const std::shared_ptr<RenderNavigationView>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_pane_open(prop.get(), false);
    std::weak_ptr<RenderNavigationView> weak = node;
    bg.subscribe(prop, [weak, guard](bool open) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_pane_open(open, false);
        }
    });
    auto prev = node->data().on_pane_toggled;
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->set_callbacks(
        node->data().on_selection_changed,
        node->data().on_back_requested,
        [prev = std::move(prev), p, guard, alive](bool open) {
            *guard = true;
            if (auto ag = alive.lock(); ag && *ag) { p->set(open); }
            if (prev) prev(open);
            *guard = false;
        });
}

class NavigationViewWidget : public Widget {
public:
    explicit NavigationViewWidget(const NavigationViewProps& desc) : m_desc(desc) {}
    explicit NavigationViewWidget(NavigationViewProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~NavigationViewWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderNavigationView>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto nav = std::static_pointer_cast<RenderNavigationView>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                nav->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            apply_desc_to_node(nav);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderNavigationView>& node) {
        node->set_chrome_options(
            m_desc.is_back_button_visible, m_desc.is_back_enabled,
            m_desc.is_pane_toggle_button_visible, m_desc.is_settings_visible,
            m_desc.settings_label, m_desc.pane_title, m_desc.header,
            m_desc.open_pane_length, m_desc.compact_pane_length,
            m_desc.compact_mode_threshold_width, m_desc.expanded_mode_threshold_width);
        node->set_pane_display_mode(m_desc.pane_display_mode);
        if (m_desc.is_pane_open_explicit ||
            (m_desc.pane_display_mode != NavigationPaneDisplayMode::LeftCompact &&
             m_desc.pane_display_mode != NavigationPaneDisplayMode::LeftMinimal)) {
            node->set_pane_open(m_desc.is_pane_open, false);
        }
        node->set_menu_items(m_desc.menu_items);
        node->set_footer_items(m_desc.footer_items);
        node->set_search_options(m_desc.is_search_box_visible, m_desc.search_placeholder);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_popup_mode(m_desc.popup_mode);

        node->set_callbacks(m_desc.on_change, m_desc.on_back_requested, m_desc.on_pane_toggled);
        node->set_settings_icon_painter(m_desc.settings_icon_painter);

        if (!m_desc.selected_id.empty()) {
            node->set_selected_id(m_desc.selected_id, false, true);
        }
        if (m_desc.page_builder) {
            node->set_page_builder(m_desc.page_builder);
        } else if (m_desc.child) {
            node->set_content_widget(m_desc.child);
        }
    }

    NavigationViewProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline NavigationView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<NavigationViewWidget>(m_props));
}
inline NavigationView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<NavigationViewWidget>(std::move(m_props)));
}

} // namespace ktui
