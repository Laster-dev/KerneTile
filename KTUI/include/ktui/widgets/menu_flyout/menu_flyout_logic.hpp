#pragma once

#include "menu_flyout_data.hpp"
#include "menu_flyout_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace ktui {

// WinUI 3 MenuFlyout 弹出菜单渲染盒 (Logic Layer)
// 专注多级级联子菜单、预测锥与点击/勾选逻辑；尺寸排布、弹出动效与菜单项绘制完全委托给 IMenuFlyoutStyle
class RenderMenuFlyout : public RenderBox, public StyleHost {
public:
    RenderMenuFlyout(std::vector<MenuFlyoutItem> items,
                     Fn<void()> on_close,
                     Fn<void()> on_close_all = nullptr,
                     Fn<void()> on_pointer_activity = nullptr,
                     std::unique_ptr<IMenuFlyoutStyle> custom_style = nullptr)
        : m_style(custom_style ? std::move(custom_style)
                               : StyleRegistry::create<IMenuFlyoutStyle, FluentMenuFlyoutStyle>()),
          m_items(std::move(items)),
          m_on_close(std::move(on_close)),
          m_on_close_all(std::move(on_close_all)),
          m_on_pointer_activity(std::move(on_pointer_activity)) {
        cursor_shape = CursorShape::Arrow;
        m_custom_boxes.resize(m_items.size());
        m_trailing_boxes.resize(m_items.size());
        for (size_t i = 0; i < m_items.size(); ++i) {
            const auto& it = m_items[i];
            if (!it.svg_path().empty() || it.is_checkable() || it.is_radio()) {
                m_has_leading_col = true;
            }
            if (it.custom_widget()) {
                auto box = it.custom_widget()->create_render_node();
                if (box) {
                    append_child(box.get());
                    m_custom_boxes[i] = std::move(box);
                }
            }
            if (it.trailing_widget()) {
                auto tbox = it.trailing_widget()->create_render_node();
                if (tbox) {
                    append_child(tbox.get());
                    m_trailing_boxes[i] = std::move(tbox);
                }
            }
            if (!m_items_sync && it.menu_sync()) {
                m_items_sync = it.menu_sync();
            }
        }
        setup_behavior();
    }

    void set_host(WindowRef host) noexcept { m_host = host; }

    ~RenderMenuFlyout() override {
        invalidate_alive_token();
        close_submenu();
        for (auto& b : m_custom_boxes) {
            if (b && b->parent() == this) remove_child(b.get());
        }
        for (auto& b : m_trailing_boxes) {
            if (b && b->parent() == this) remove_child(b.get());
        }
    }

    void on_unmounted() override {
        close_submenu();
        RenderBox::on_unmounted();
    }

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IMenuFlyoutStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IMenuFlyoutStyle, FluentMenuFlyoutStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IMenuFlyoutStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_ideal_size();

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

    [[nodiscard]] static bool point_in_triangle(PointF p, PointF a, PointF b, PointF c) noexcept;

    void set_popup_mode(PopupPresentationMode mode) noexcept { m_popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_popup_mode; }
    void set_on_size_changed(Fn<void(Vec2)> cb) { m_on_size_changed = std::move(cb); }

private:
    static constexpr int64_t kAimDwellMs = 300;

    [[nodiscard]] bool is_in_submenu_aim_cone(PointF cur_pos) const noexcept;

    void clear_aim_cone() noexcept {
        m_aim_active = false;
        m_pending_hover_idx = -1;
    }

    void apply_hover_target(int idx) {
        m_hovered_index = idx;
        if (idx >= 0 && !m_items[static_cast<size_t>(idx)].sub_items().empty()) {
            open_submenu_for(idx);
        } else if (idx >= 0) {
            close_submenu();
        }
        mark_needs_paint();
    }

    int hit_index(float ly) const noexcept;

    void close_submenu();

    void open_submenu_for(int idx);

    void setup_behavior();

    std::unique_ptr<IMenuFlyoutStyle> m_style;
    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::vector<MenuFlyoutItem> m_items;
    Fn<void(std::vector<MenuFlyoutItem>&)> m_items_sync{nullptr};
    std::vector<std::shared_ptr<RenderBox>> m_custom_boxes;
    std::vector<std::shared_ptr<RenderBox>> m_trailing_boxes;
    std::vector<Rect> m_row_rects;
    Fn<void()> m_on_close;
    Fn<void()> m_on_close_all;
    Fn<void()> m_on_pointer_activity;
    Fn<void(Vec2)> m_on_size_changed;
    Vec2 m_last_reported_size{0.0f, 0.0f};
    WindowRef m_host{Window::active_window()};
    bool m_has_leading_col{false};
    int m_hovered_index{-1};
    int m_pressed_index{-1};
    int m_open_sub_index{-1};
    uint64_t m_sub_overlay_id{0};

    Rect m_sub_client_rect{};
    PointF m_prev_mouse_pos{0.0f, 0.0f};
    bool m_has_prev_mouse{false};
    PointF m_aim_apex{0.0f, 0.0f};
    bool m_aim_active{false};
    int m_pending_hover_idx{-1};
    std::chrono::steady_clock::time_point m_aim_last_move{};
    PopupPresentationMode m_popup_mode{PopupPresentationMode::Auto};
};

// 静态便捷菜单弹出器 (MenuFlyout::show_at)
struct MenuFlyout {
    /// 全局缩放所有右键菜单的行高、字号与图标尺寸 (1.0 = Fluent 标准)
    static void set_scale(float scale) noexcept { MenuFlyoutMetrics::set_scale(scale); }

    static uint64_t show_at(std::vector<MenuFlyoutItem> items,
                            Vec2 window_pos,
                            Fn<void()> on_dismiss = nullptr,
                            Fn<void()> on_pointer_activity = nullptr,
                            Rect* out_client_rect = nullptr,
                            PopupPresentationMode popup_mode = PopupPresentationMode::Auto,
                            Window* host_window = nullptr) {
        Window* win = host_window ? host_window : Window::active_window();
        const auto host = WindowRef(win);
        if (!host || items.empty()) return 0;

        auto overlay_id = std::make_shared<uint64_t>(0);
        auto close_fn = [host, overlay_id]() {
            const auto id = std::exchange(*overlay_id, 0);
            if (auto* owner = host.get(); id && owner) owner->hide_overlay(id);
        };
        auto menu = make_render_node<RenderMenuFlyout>(
            std::move(items), close_fn, close_fn, std::move(on_pointer_activity));
        menu->set_host(host);
        menu->set_popup_mode(popup_mode);

        Vec2 sz = menu->compute_ideal_size();
        const bool use_os = win->should_use_os_popup(popup_mode);
        float gx = window_pos.x;
        float gy = window_pos.y;
        if (use_os) {
            const Rect sb = win->monitor_work_area_in_window_coords_at(window_pos);
            gx = (window_pos.x + sz.x > sb.max_x - 4.0f) ? (window_pos.x - sz.x) : window_pos.x;
            gy = (window_pos.y + sz.y > sb.max_y - 4.0f) ? (window_pos.y - sz.y) : window_pos.y;
            gx = std::clamp(gx, sb.min_x + 4.0f, std::max(sb.min_x + 4.0f, sb.max_x - sz.x - 4.0f));
            gy = std::clamp(gy, sb.min_y + 4.0f, std::max(sb.min_y + 4.0f, sb.max_y - sz.y - 4.0f));
        } else {
            Vec2 win_sz = win->size();
            gx = (window_pos.x + sz.x > win_sz.x - 6.0f) ? std::max(6.0f, window_pos.x - sz.x) : std::max(6.0f, window_pos.x);
            gy = (window_pos.y + sz.y > win_sz.y - 6.0f) ? std::max(win->titlebar_height() + 6.0f, window_pos.y - sz.y) : std::max(win->titlebar_height() + 6.0f, window_pos.y);
        }

        if (out_client_rect) {
            *out_client_rect = Rect::from_xywh(std::round(gx), std::round(gy) - win->titlebar_height(), sz.x, sz.y);
        }

        OverlayEntry entry;
        entry.content = menu;
        entry.global_pos = Vec2{std::round(gx), std::round(gy)};
        entry.size = sz;
        entry.dismiss_on_outside_click = true;
        entry.is_modal = false;
        entry.allow_os_popup = true;
        entry.presentation_mode = popup_mode;
        entry.on_dismiss = [overlay_id, cb = std::move(on_dismiss)]() {
            *overlay_id = 0;
            if (cb) cb();
        };

        *overlay_id = win->show_overlay(std::move(entry));
        menu->set_on_size_changed([host, overlay_id](Vec2 new_sz) {
            if (auto* owner = host.get(); *overlay_id && owner) {
                owner->set_overlay_size(*overlay_id, new_sz);
            }
        });
        return *overlay_id;
    }
};

// 右键上下文菜单容器 (ContextMenuArea)
class RenderContextMenuArea : public RenderBox {
public:
    RenderContextMenuArea() noexcept {
        on_pointer_down = [this](PointerEvent& e) {
            if (e.button == PointerButton::Secondary) {
                std::vector<MenuFlyoutItem> resolved = m_items_builder ? m_items_builder() : m_items;
                if (!resolved.empty()) {
                    Window* win = Window::for_node(this);
                    if (!win) return;
                    Vec2 win_pos = e.position;
                    win_pos.y += win->titlebar_height();
                    m_popup.close();
                    const MountedBoxRef<RenderContextMenuArea> self(this);
                    uint64_t id = MenuFlyout::show_at(
                        std::move(resolved), win_pos,
                        [self]() {
                            if (auto* area = self.get()) area->m_popup.reset_tracking();
                        },
                        nullptr, nullptr, m_popup_mode, win);
                    if (id != 0) {
                        m_popup.attach_external(win, id);
                    }
                    e.stop_propagation();
                }
            }
        };
    }

    ~RenderContextMenuArea() override {
        invalidate_alive_token();
        m_popup.close();
    }

    void on_unmounted() override {
        m_popup.close();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_items(std::vector<MenuFlyoutItem> items, Fn<std::vector<MenuFlyoutItem>()> builder = nullptr) {
        m_items = std::move(items);
        m_items_builder = std::move(builder);
    }

    void set_popup_mode(PopupPresentationMode mode) noexcept { m_popup_mode = mode; }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child_box, std::move(child));
    }

    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child_box; }

    void perform_layout() override {
        if (m_child_box) {
            m_child_box->layout(m_constraints, true);
            m_child_box->set_offset(Vec2{0.0f, 0.0f});
            set_size(m_child_box->size());
        } else {
            set_size(m_constraints.constrain(Vec2{0.0f, 0.0f}));
        }
    }

    void paint(PaintContext& ctx) override {
        if (m_child_box) m_child_box->paint(ctx);
    }

private:
    std::vector<MenuFlyoutItem> m_items;
    Fn<std::vector<MenuFlyoutItem>()> m_items_builder;
    std::shared_ptr<RenderBox> m_child_box;
    PopupHandle m_popup;
    PopupPresentationMode m_popup_mode{PopupPresentationMode::Auto};
};

struct ContextMenuAreaProps {
    std::vector<MenuFlyoutItem> items;
    Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
    WidgetPtr child{nullptr};
};

class ContextMenuArea : public FluentMixin<ContextMenuArea, RenderContextMenuArea> {
public:
    ContextMenuArea() = default;
    explicit ContextMenuArea(WidgetPtr child) { m_props.child = std::move(child); }
    ContextMenuArea(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP(ContextMenuArea, m_props.items, items, std::vector<MenuFlyoutItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP(ContextMenuArea, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(ContextMenuArea, m_props.items_builder, items_builder, Fn<std::vector<MenuFlyoutItem>()>) ///< 弹出时动态生成菜单项列表的回调
    KTUI_FLUENT_PROP_NOEXCEPT(ContextMenuArea, m_props.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    ContextMenuArea& items(std::initializer_list<MenuFlyoutItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    ContextMenuArea&& items(std::initializer_list<MenuFlyoutItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ContextMenuAreaProps m_props;
};

class ContextMenuAreaWidget : public Widget {
public:
    explicit ContextMenuAreaWidget(const ContextMenuAreaProps& desc) : m_desc(desc) {}
    explicit ContextMenuAreaWidget(ContextMenuAreaProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ContextMenuAreaWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderContextMenuArea>();
        node->set_items(m_desc.items, m_desc.items_builder);
        node->set_popup_mode(m_desc.popup_mode);
        if (m_desc.child) {
            auto cb = m_desc.child->create_render_node();
            m_desc.child->set_render_node(cb);
            node->set_child_box(std::move(cb));
        }
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto area = std::static_pointer_cast<RenderContextMenuArea>(node)) {
            area->set_items(m_desc.items, m_desc.items_builder);
            area->set_popup_mode(m_desc.popup_mode);
            if (m_desc.child) {
                if (area->child_box()) m_desc.child->update_render_node(area->child_box());
                else {
                    auto cb = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(cb);
                    area->set_child_box(std::move(cb));
                }
            } else if (area->child_box()) {
                area->set_child_box(nullptr);
            }
        }
        apply_bindings(node);
    }

private:
    ContextMenuAreaProps m_desc;
};

inline ContextMenuArea::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ContextMenuAreaWidget>(m_props));
}
inline ContextMenuArea::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ContextMenuAreaWidget>(std::move(m_props)));
}

} // namespace ktui
