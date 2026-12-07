#pragma once

#include "combobox_data.hpp"
#include "combobox_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/binding/binding.hpp>
#include <ktui/core/fn.hpp>
#include <ktui/core/strings.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/scroll/scrollable_controller.hpp>
#include <ktui/widgets/textbox/textbox_logic.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// ==============================================================================
// RenderComboBoxPopup — 下拉弹出面板逻辑节点（绘制委托给宿主 IComboBoxStyle）
// ==============================================================================
class RenderComboBoxPopup : public RenderBox {
public:
    RenderComboBoxPopup(std::vector<ComboBoxItem> items,
                        int selected_index,
                        ComboBoxStyleConfig style_cfg,
                        std::shared_ptr<IComboBoxStyle> style,
                        bool open_upward,
                        Fn<void(int)> on_select)
        : m_items(std::move(items)),
          m_selected_index(selected_index),
          m_style_cfg(style_cfg),
          m_style(std::move(style)),
          m_item_height(style_cfg.item_height > 0.0f ? style_cfg.item_height : 32.0f),
          m_font_size(style_cfg.font_size > 0.0f ? style_cfg.font_size : 13.0f),
          m_max_visible_items(std::max(1, style_cfg.max_visible_items)),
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
        const int count = static_cast<int>(m_items.size());
        const int visible = std::min(std::max(1, count), m_max_visible_items);
        return static_cast<float>(visible) * m_item_height + 8.0f;
    }

    void paint(PaintContext& ctx) override;

private:
    void ensure_selected_visible(float view_h);

    [[nodiscard]] Rect scrollbar_viewport() const noexcept {
        constexpr float kPad = 4.0f;
        return Rect::from_xywh(0.0f, kPad, size().x, std::max(1.0f, size().y - kPad * 2.0f));
    }

    [[nodiscard]] int hit_test_item_index(float local_y) const noexcept {
        constexpr float kPad = 4.0f;
        const float y = local_y - kPad + m_scroll_ctrl.offset();
        if (y < 0.0f) return -1;
        const int idx = static_cast<int>(std::floor(y / m_item_height));
        if (idx < 0 || idx >= static_cast<int>(m_items.size())) return -1;
        return idx;
    }

    void setup_behavior();
    void update_open_animation();

    std::vector<ComboBoxItem> m_items;
    int m_selected_index{-1};
    int m_hovered_index{-1};
    int m_pressed_index{-1};
    ComboBoxStyleConfig m_style_cfg;
    std::shared_ptr<IComboBoxStyle> m_style;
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

// ==============================================================================
// RenderComboBox (Logic Layer)
// 职责：只负责选中项管理、下拉弹窗生命周期、键盘/鼠标/触控事件与无障碍语义
// 触发框与弹出面板的全部视觉呈现、箭头翻转动画、光效 100% 委托给 IComboBoxStyle！
// ==============================================================================
class RenderComboBox : public RenderBox, public StyleHost {
public:
    RenderComboBox()
        : m_style(StyleRegistry::create<IComboBoxStyle, FluentComboBoxStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderComboBox() override {
        invalidate_alive_token();
        close_popup(true);
        detach_editable_input();
    }

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IComboBoxStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IComboBoxStyle, FluentComboBoxStyle>();
            tag = 0;
        }
        m_style = std::shared_ptr<IComboBoxStyle>(std::move(style));
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IComboBoxStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    template <typename T>
    [[nodiscard]] static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    [[nodiscard]] static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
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
    [[nodiscard]] const ComboBoxStyleConfig& style_config() const noexcept { return m_style_config; }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_state.is_disabled; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::ComboBox;
        out.name = m_data.placeholder;
        if (m_data.is_editable) {
            out.value = m_data.text;
        } else if (m_data.selected_index >= 0 && m_data.selected_index < static_cast<int>(m_data.items.size())) {
            out.value = m_data.items[static_cast<size_t>(m_data.selected_index)].label();
        }
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
        out.state |= m_state.is_open ? A11yState_Expanded : A11yState_Collapsed;
    }

    [[nodiscard]] bool is_editable() const noexcept { return m_data.is_editable; }
    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }

    void set_editable(bool editable);
    void set_text(const std::string& text, bool notify = false);
    void set_on_text_changed(Fn<void(const std::string&)> cb) { m_on_text_changed = std::move(cb); }
    [[nodiscard]] const Fn<void(const std::string&)>& on_text_changed_handler() const noexcept { return m_on_text_changed; }
    void set_on_submit(Fn<void(const std::string&)> cb) { m_on_submit = std::move(cb); }
    [[nodiscard]] const Fn<void(const std::string&)>& on_submit_handler() const noexcept { return m_on_submit; }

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
            if (m_data.is_editable && m_input) {
                sync_editable_input();
            }
            mark_needs_paint();
        }
    }

    void set_dimensions(float w, float h, float item_h, float font_sz, int max_vis, float max_dd_h = 280.0f);
    void set_disabled(bool disabled);

    void set_on_change(Fn<void(int, const std::string&)> cb) { m_on_change = std::move(cb); }
    [[nodiscard]] const Fn<void(int, const std::string&)>& on_change_handler() const noexcept { return m_on_change; }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            dispatch_style_event(ComboBoxStyleEvent{ComboBoxStyleEvent::Kind::StateReset});
            mark_needs_paint();
        }
    }

    void open_popup();
    void close_popup(bool immediate = false);

    void toggle_popup() {
        if (m_state.is_open) close_popup();
        else open_popup();
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    void set_popup_mode(PopupPresentationMode mode) noexcept { m_data.popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_data.popup_mode; }

private:
    void step_selection(int delta);
    void dispatch_style_event(const ComboBoxStyleEvent& ev);
    void setup_behavior();
    void attach_editable_input();
    void detach_editable_input();
    void setup_editable_input_bridge();
    void sync_editable_input();
    [[nodiscard]] Rect chevron_btn_rect() const noexcept {
        const float w = std::min(32.0f, size().x);
        return Rect::from_xywh(std::max(0.0f, size().x - w), 0.0f, w, size().y);
    }

    TapGestureRecognizer m_tap{nullptr};
    TapGestureRecognizer m_chevron_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_arena_chevron_active{false};
    bool m_suppress_next_open{false};

    std::shared_ptr<RenderTextBox> m_input;
    ComboBoxData m_data;
    ComboBoxInteractiveState m_state;
    ComboBoxStyleConfig m_style_config;
    std::shared_ptr<IComboBoxStyle> m_style;
    uintptr_t m_style_tag{0};
    Fn<void(int, const std::string&)> m_on_change{nullptr};
    Fn<void(const std::string&)> m_on_text_changed{nullptr};
    Fn<void(const std::string&)> m_on_submit{nullptr};

    uint64_t m_overlay_id{0};
    Window* m_overlay_win{nullptr};
    bool m_closing_popup{false};
    std::weak_ptr<RenderComboBoxPopup> m_popup_weak;
    std::chrono::steady_clock::time_point m_last_dismiss_time{};
};

struct ComboBoxProps {
    std::vector<ComboBoxItem> items;
    int selected_index{-1};
    std::string placeholder{FrameworkStrings::current().select_placeholder};
    bool disabled{false};
    bool is_editable{false};
    std::string text;
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};

    Fn<void(int, const std::string&)> on_change{nullptr};
    Fn<void(const std::string&)> on_text_changed{nullptr};
    Fn<void(const std::string&)> on_submit{nullptr};

    StyleFactory<IComboBoxStyle> style_factory{nullptr};
    uintptr_t style_tag{0};

    float width{180.0f};
    float height{32.0f};
    float item_height{32.0f};
    float font_size{13.0f};
    int max_visible_items{8};
    float max_dropdown_height{280.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
};

class ComboBox : public FluentMixin<ComboBox, RenderComboBox> {
public:
    ComboBox() = default;
    ComboBox(std::initializer_list<ComboBoxItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit ComboBox(std::vector<ComboBoxItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(ComboBox, m_props.items, items, std::vector<ComboBoxItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.selected_index, selected_index, int) ///< 当前选中项的索引（从 0 开始）
    KTUI_FLUENT_PROP(ComboBox, m_props.placeholder, placeholder, std::string) ///< 输入为空时显示的占位提示文本
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.item_height, item_height, float) ///< 单行或单个下拉选项的固定高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.max_visible_items, max_visible_items, int) ///< 下拉列表一次最多可见的选项行数
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.max_dropdown_height, max_dropdown_height, float) ///< 下拉弹出列表最大高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.is_editable, is_editable, bool) ///< 是否允许用户直接在下拉框内输入自由文本（WinUI 3 ComboBox.IsEditable）
    KTUI_FLUENT_PROP(ComboBox, m_props.text, text, std::string) ///< 可编辑下拉框当前的文本内容
    KTUI_FLUENT_PROP(ComboBox, m_props.on_change, on_change, Fn<void(int, const std::string&)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(ComboBox, m_props.on_text_changed, on_text_changed, Fn<void(const std::string&)>) ///< 可编辑模式下输入文本发生变化时触发的回调
    KTUI_FLUENT_PROP(ComboBox, m_props.on_submit, on_submit, Fn<void(const std::string&)>) ///< 可编辑模式下按回车提交文本时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(ComboBox, m_props.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IComboBoxStyle> && std::default_initializable<ConcreteStyle>
    ComboBox& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IComboBoxStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderComboBox::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IComboBoxStyle> && std::default_initializable<ConcreteStyle>
    ComboBox&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IComboBoxStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    ComboBox& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IComboBoxStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderComboBox::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IComboBoxStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    ComboBox&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    ComboBox& items(std::initializer_list<ComboBoxItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    ComboBox&& items(std::initializer_list<ComboBoxItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    ComboBox& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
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
    auto prev = node->on_change_handler();
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_change([prev = std::move(prev), p, guard, alive](int idx, const std::string& label) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(idx); }
        if (prev) prev(idx, label);
        *guard = false;
    });
}

inline void ktui_bind_two_way(const std::shared_ptr<RenderComboBox>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_text(prop.get(), false);
    std::weak_ptr<RenderComboBox> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_text(v, false);
        }
    });
    auto prev = node->on_text_changed_handler();
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_text_changed([prev = std::move(prev), p, guard, alive](const std::string& v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        if (prev) prev(v);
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
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto cb = std::static_pointer_cast<RenderComboBox>(node)) {
            if (m_desc.style_factory && cb->style_tag() != m_desc.style_tag) {
                cb->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            apply_desc_to_node(cb);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderComboBox>& node) {
        node->set_items(m_desc.items);
        node->set_placeholder(m_desc.placeholder);
        node->set_dimensions(m_desc.width, m_desc.height,
                             m_desc.item_height, m_desc.font_size,
                             m_desc.max_visible_items, m_desc.max_dropdown_height);
        node->set_disabled(m_desc.disabled);
        node->set_editable(m_desc.is_editable);
        if (!has_bindings()) {
            node->set_selected_index(m_desc.selected_index, false);
            if (m_desc.is_editable && !m_desc.text.empty()) {
                node->set_text(m_desc.text, false);
            }
        }
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_popup_mode(m_desc.popup_mode);
        node->set_on_change(m_desc.on_change);
        node->set_on_text_changed(m_desc.on_text_changed);
        node->set_on_submit(m_desc.on_submit);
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
