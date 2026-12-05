#pragma once

#include <ktui/core/strings.hpp>

#include "combobox_data.hpp"
#include "combobox_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// 下拉弹出面板渲染盒 (WinUI 3 Flyout Surface - 挂载于 OverlayManager 顶层)
class RenderComboBoxPopup : public RenderBox {
public:
    RenderComboBoxPopup(std::vector<ComboBoxItem> items,
                        int selected_index,
                        float item_height,
                        float font_size,
                        int max_visible_items,
                        bool open_upward,
                        Fn<void(int)> on_select)
        : m_items(std::move(items)),
          m_selected_index(selected_index),
          m_item_height(item_height > 0.0f ? item_height : 32.0f),
          m_font_size(font_size > 0.0f ? font_size : 13.0f),
          m_max_visible_items(std::max(1, max_visible_items)),
          m_open_upward(open_upward),
          m_on_select(std::move(on_select)) {
        cursor_shape = CursorShape::Arrow;
        m_open_start = std::chrono::steady_clock::now();
        m_scroll_ctrl.scrollbar().notify_activity();
        setup_behavior();
    }

    ~RenderComboBoxPopup() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] int hovered_index() const noexcept { return m_hovered_index; }
    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll_ctrl.offset(); }
    [[nodiscard]] bool is_closing() const noexcept { return m_closing; }

    void start_close(Fn<void()> on_finished) {
        if (m_closing) return;
        m_closing = true;
        m_close_start = std::chrono::steady_clock::now();
        m_close_from = m_open_progress;
        m_on_close_finished = std::move(on_finished);
        mark_needs_paint();
    }

    bool hit_test(HitTestResult& result, PointF position) override {
        if (m_closing) return false;
        return RenderBox::hit_test(result, position);
    }

    void perform_layout() override;

    [[nodiscard]] float compute_ideal_height() const noexcept {
        int count = static_cast<int>(m_items.size());
        int visible = std::min(std::max(1, count), m_max_visible_items);
        return static_cast<float>(visible) * m_item_height + 8.0f; // 上下各 4px 内边距
    }

    void paint(PaintContext& ctx) override;

private:
    void ensure_selected_visible(float view_h);

    [[nodiscard]] Rect scrollbar_viewport() const noexcept {
        constexpr float kPad = 4.0f;
        return Rect::from_xywh(0.0f, kPad, size().x, std::max(1.0f, size().y - kPad * 2.0f));
    }

    int hit_test_item_index(float local_y) const noexcept {
        constexpr float kPad = 4.0f;
        float y = local_y - kPad + m_scroll_ctrl.offset();
        if (y < 0.0f) return -1;
        int idx = static_cast<int>(std::floor(y / m_item_height));
        if (idx < 0 || idx >= static_cast<int>(m_items.size())) return -1;
        return idx;
    }

    void setup_behavior();

    void update_open_animation();

    std::vector<ComboBoxItem> m_items;
    int m_selected_index{-1};
    int m_hovered_index{-1};
    int m_pressed_index{-1};
    float m_item_height{32.0f};
    float m_font_size{13.0f};
    int m_max_visible_items{8};
    bool m_open_upward{false};
    bool m_popup_hovered{false};
    bool m_initialized_scroll{false};
    ScrollableController m_scroll_ctrl;
    TapGestureRecognizer m_item_tap{nullptr};
    bool m_arena_tap_active{false};
    float m_open_progress{0.0f};
    std::chrono::steady_clock::time_point m_open_start;
    bool m_closing{false};
    float m_close_from{1.0f};
    std::chrono::steady_clock::time_point m_close_start;
    Fn<void()> m_on_close_finished;
    Fn<void(int)> m_on_select;
};

// 下拉选择框逻辑与渲染盒 (RenderComboBox - Logic Layer)
class RenderComboBox : public RenderBox {
public:
    RenderComboBox() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderComboBox() override {
        invalidate_alive_token();
        close_popup(true);
    }

    void on_unmounted() override {
        close_popup(true);
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] int selected_index() const noexcept { return m_data.selected_index; }
    [[nodiscard]] const std::vector<ComboBoxItem>& items() const noexcept { return m_data.items; }
    [[nodiscard]] bool is_open() const noexcept { return m_state.is_open; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ComboBoxData& data() const noexcept { return m_data; }
    [[nodiscard]] const ComboBoxInteractiveState& state() const noexcept { return m_state; }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_state.is_disabled; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::ComboBox;
        out.name = m_data.placeholder;
        if (m_data.selected_index >= 0 && m_data.selected_index < static_cast<int>(m_data.items.size())) {
            out.value = m_data.items[static_cast<size_t>(m_data.selected_index)].label();
        }
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        out.state |= m_state.is_open ? A11yState_Expanded : A11yState_Collapsed;
    }

    [[nodiscard]] std::string selected_label() const {
        if (m_data.selected_index >= 0 && m_data.selected_index < static_cast<int>(m_data.items.size())) {
            return m_data.items[static_cast<size_t>(m_data.selected_index)].label();
        }
        return "";
    }

    void set_items(std::vector<ComboBoxItem> items) {
        m_data.items = std::move(items);
        if (m_data.selected_index >= static_cast<int>(m_data.items.size())) {
            m_data.selected_index = m_data.items.empty() ? -1 : 0;
        }
        mark_needs_paint();
    }

    void set_selected_index(int idx, bool notify = true);

    void set_placeholder(std::string text) {
        if (m_data.placeholder != text) {
            m_data.placeholder = std::move(text);
            mark_needs_paint();
        }
    }

    void set_dimensions(float w, float h, float item_h, float font_sz, int max_vis, float max_dd_h = 280.0f);

    void set_disabled(bool disabled);

    void set_on_change(Fn<void(int, const std::string&)> cb) {
        m_data.on_change = std::move(cb);
    }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) m_reveal_active = false;
            mark_needs_paint();
        }
    }

    void open_popup();

    void close_popup(bool immediate = false);

    void toggle_popup() {
        if (m_state.is_open) {
            close_popup();
        } else {
            open_popup();
        }
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void perform_layout() override {
        float w = m_constraints.constrain_width(m_data.width > 0.0f ? m_data.width : 180.0f);
        float h = m_constraints.constrain_height(m_data.height > 0.0f ? m_data.height : 32.0f);
        set_size(Vec2{w, h});
    }

    void paint(PaintContext& ctx) override;

    void set_popup_mode(PopupPresentationMode mode) noexcept { m_data.popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_data.popup_mode; }

private:
    void step_selection(int delta);

    void setup_behavior();

    void update_animations();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_suppress_next_open{false};
    ComboBoxData m_data;
    ComboBoxInteractiveState m_state;
    uint64_t m_overlay_id{0};
    Window* m_overlay_win{nullptr};
    bool m_closing_popup{false};
    std::weak_ptr<RenderComboBoxPopup> m_popup_weak;
    float m_open_anim{0.0f};
    float m_chevron_offset{0.0f};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time;
    std::chrono::steady_clock::time_point m_last_dismiss_time;
};

struct ComboBoxProps {
    std::vector<ComboBoxItem> items;
    int selected_index{-1};
    std::string placeholder{FrameworkStrings::current().select_placeholder};
    float width{180.0f};
    float height{32.0f};
    float item_height{32.0f};
    float font_size{13.0f};
    int max_visible_items{8};
    float max_dropdown_height{280.0f};
    bool disabled{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};

    Fn<void(int, const std::string&)> on_change{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
};

// SwiftUI / Flutter 风格流式链式下拉选择框控件 (ComboBox)
class ComboBox : public FluentMixin<ComboBox, RenderComboBox> {
public:
    ComboBox() = default;
    ComboBox(std::initializer_list<ComboBoxItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit ComboBox(std::vector<ComboBoxItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(ComboBox, m_props.items, items, std::vector<ComboBoxItem>)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.selected_index, selected_index, int)
    KTUI_FLUENT_PROP(ComboBox, m_props.placeholder, placeholder, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.item_height, item_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.max_visible_items, max_visible_items, int)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.max_dropdown_height, max_dropdown_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP(ComboBox, m_props.on_change, on_change, Fn<void(int, const std::string&)>)
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.popup_mode, popup_mode, PopupPresentationMode)

    ComboBox& items(std::initializer_list<ComboBoxItem> list) & {
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    ComboBox&& items(std::initializer_list<ComboBoxItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    ComboBox& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    ComboBox&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ComboBoxProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderComboBox>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_index(prop.get(), false);
    std::weak_ptr<RenderComboBox> weak = node;
    bg.subscribe(prop, [weak, guard](int idx) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_index(idx, false);
        }
    });
    auto prev = node->data().on_change;
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_change([prev = std::move(prev), p, guard, alive](int idx, const std::string& label) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(idx); }
        if (prev) prev(idx, label);
        *guard = false;
    });
}

class ComboBoxWidget : public Widget {
public:
    explicit ComboBoxWidget(const ComboBoxProps& desc) : m_desc(desc) {}
    explicit ComboBoxWidget(ComboBoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ComboBoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderComboBox>();
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto cb = std::static_pointer_cast<RenderComboBox>(node)) {
            apply_desc_to_node(cb);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderComboBox>& node) {
        node->set_items(m_desc.items);
        node->set_selected_index(m_desc.selected_index, false);
        node->set_placeholder(m_desc.placeholder);
        node->set_dimensions(m_desc.width, m_desc.height,
                             m_desc.item_height, m_desc.font_size,
                             m_desc.max_visible_items, m_desc.max_dropdown_height);
        node->set_disabled(m_desc.disabled);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_popup_mode(m_desc.popup_mode);
        node->set_on_change(m_desc.on_change);
    }

    ComboBoxProps m_desc;
};

inline ComboBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ComboBoxWidget>(m_props));
}
inline ComboBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ComboBoxWidget>(std::move(m_props)));
}

} // namespace ktui
