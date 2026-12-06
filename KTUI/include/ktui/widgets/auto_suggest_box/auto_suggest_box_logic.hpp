#pragma once

#include "auto_suggest_box_data.hpp"
#include "auto_suggest_box_style.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 AutoSuggestBox 悬浮候选下拉列表 (Pure Logic Layer)
class RenderAutoSuggestPopup : public RenderBox, public StyleHost {
public:
    RenderAutoSuggestPopup(std::vector<std::string> suggestions,
                           float width,
                           Fn<void(const std::string&)> on_pick,
                           std::unique_ptr<IAutoSuggestBoxStyle> style = nullptr)
        : m_suggestions(std::move(suggestions)),
          m_width(width),
          m_on_pick(std::move(on_pick)),
          m_style(style ? std::move(style) : StyleRegistry::create<IAutoSuggestBoxStyle, FluentAutoSuggestBoxStyle>()) {
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderAutoSuggestPopup() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IAutoSuggestBoxStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IAutoSuggestBoxStyle, FluentAutoSuggestBoxStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IAutoSuggestBoxStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_suggestions(std::vector<std::string> suggestions);

    void set_highlighted(int idx) {
        if (m_highlighted != idx) {
            m_highlighted = idx;
            ensure_highlighted_visible();
            mark_needs_paint();
        }
    }

    [[nodiscard]] int highlighted() const noexcept { return m_highlighted; }

    [[nodiscard]] Vec2 compute_ideal_size() const {
        if (m_style) {
            return m_style->measure_popup(m_suggestions, m_width, ThemeContext::current());
        }
        const size_t count = std::max<size_t>(1, m_suggestions.size());
        float content_h = static_cast<float>(count) * item_height() + 8.0f;
        return Vec2{std::max(160.0f, m_width), std::min(content_h, 212.0f)};
    }

    void perform_layout() override {
        set_size(compute_ideal_size());
    }

    void paint(PaintContext& ctx) override;

private:
    [[nodiscard]] float item_height() const noexcept {
        return m_style ? m_style->popup_item_height() : 34.0f;
    }

    void ensure_highlighted_visible() {
        if (m_highlighted < 0) return;
        float ih = item_height();
        float item_top = static_cast<float>(m_highlighted) * ih;
        float item_bot = item_top + ih;
        float view_h = std::max(ih, size().y - 8.0f);
        float cur = m_scroll.offset();
        if (item_top < cur) m_scroll.jump_to(item_top);
        else if (item_bot > cur + view_h) m_scroll.jump_to(item_bot - view_h);
    }

    int hit_row(Vec2 local) const noexcept {
        if (local.x < 0.0f || local.x > size().x || local.y < 4.0f || local.y > size().y - 4.0f) return -1;
        int idx = static_cast<int>(std::floor((local.y - 4.0f + m_scroll.offset()) / item_height()));
        return (idx >= 0 && idx < static_cast<int>(m_suggestions.size())) ? idx : -1;
    }

    void setup_behavior();

    std::vector<std::string> m_suggestions;
    float m_width{260.0f};
    Fn<void(const std::string&)> m_on_pick;
    int m_hovered{-1};
    int m_highlighted{-1};
    ScrollableController m_scroll;
    TapGestureRecognizer m_row_tap{nullptr};
    bool m_arena_tap_active{false};
    int m_touch_down_row{-1};
    std::unique_ptr<IAutoSuggestBoxStyle> m_style;
};

// WinUI 3 AutoSuggestBox 自动补全搜索框渲染盒 (Pure Logic Layer)
class RenderAutoSuggestBox : public RenderBox, public StyleHost {
public:
    RenderAutoSuggestBox() noexcept
        : m_style(StyleRegistry::create<IAutoSuggestBoxStyle, FluentAutoSuggestBoxStyle>()) {
        m_input = make_render_node<RenderTextBox>();
        append_child(m_input.get());
        setup_input_bridge();
        sync_input_properties();
    }

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IAutoSuggestBoxStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IAutoSuggestBoxStyle, FluentAutoSuggestBoxStyle>();
        if (m_popup && m_style) {
            m_popup->set_style(m_style->clone());
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IAutoSuggestBoxStyle* style() const noexcept { return m_style.get(); }

    ~RenderAutoSuggestBox() override {
        invalidate_alive_token();
        close_popup();
        if (m_input) {
            m_input->remove_recognizer(&m_btn_tap);
            m_input->set_touch_tap_exclude_predicate(nullptr);
            m_input->set_on_change(nullptr);
            m_input->on_pointer_hover = nullptr;
            m_input->on_pointer_exit = nullptr;
            m_input->on_pointer_down = nullptr;
            m_input->on_pointer_cancel = nullptr;
            m_input->on_focus = nullptr;
            m_input->on_key_event = nullptr;
            if (m_input->parent() == this) {
                remove_child(m_input.get());
            }
        }
    }

    void on_unmounted() override {
        close_popup();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(const std::string& text,
                        const std::string& placeholder,
                        const std::string& header,
                        std::vector<std::string> items,
                        float width,
                        bool disabled,
                        Fn<void(const std::string&)> on_text_changed,
                        Fn<void(const std::string&)> on_suggestion_chosen,
                        Fn<void(const std::string&)> on_query_submitted);

    void set_text(const std::string& v) { set_text_value(v); }
    void set_text_value(const std::string& v);

    void set_items(const std::vector<std::string>& items) { set_items_value(items); }
    void set_items_value(const std::vector<std::string>& items) {
        if (m_items != items) {
            m_items = items;
            rebuild_filtered();
            if (m_popup) m_popup->set_suggestions(m_filtered);
        }
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] const std::vector<std::string>& filtered_items() const noexcept { return m_filtered; }
    [[nodiscard]] bool is_popup_open() const noexcept { return m_popup_handle.is_open(); }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }
    void close_popup() {
        m_popup_handle.close();
        m_popup.reset();
    }

    void select_suggestion(size_t idx) {
        if (idx < m_filtered.size()) apply_chosen_suggestion(m_filtered[idx]);
    }

    void set_auto_filter(bool enabled) {
        if (m_auto_filter != enabled) {
            m_auto_filter = enabled;
            rebuild_filtered();
            if (m_popup) open_or_update_popup();
        }
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    bool m_auto_filter{true};
    Rect box_rect() const noexcept {
        if (m_metrics.box_rect.width() > 0.0f) return m_metrics.box_rect;
        float top = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, top, size().x, std::max(32.0f, size().y - top));
    }

    Rect search_btn_rect() const noexcept {
        if (m_metrics.search_btn_rect.width() > 0.0f) return m_metrics.search_btn_rect;
        Rect b = box_rect();
        return Rect::from_xywh(b.max_x - 30.0f, b.min_y + 3.0f, 26.0f, b.height() - 6.0f);
    }

    Rect clear_btn_rect() const noexcept {
        if (m_metrics.clear_btn_rect.width() > 0.0f) return m_metrics.clear_btn_rect;
        Rect s = search_btn_rect();
        return Rect::from_xywh(s.min_x - 26.0f, s.min_y, 24.0f, s.height());
    }

    Rect input_local_search_rect() const noexcept {
        Rect r = search_btn_rect();
        float oy = m_input ? m_input->offset().y : (m_header.empty() ? 0.0f : 22.0f);
        return Rect::from_xywh(r.min_x, r.min_y - oy, r.width(), r.height());
    }

    Rect input_local_clear_rect() const noexcept {
        Rect r = clear_btn_rect();
        float oy = m_input ? m_input->offset().y : (m_header.empty() ? 0.0f : 22.0f);
        return Rect::from_xywh(r.min_x, r.min_y - oy, r.width(), r.height());
    }

    void update_input_padding() {
        if (!m_input) return;
        float right_pad = (!m_text.empty() && !m_disabled) ? 58.0f : 32.0f;
        m_input->apply_custom_overrides(
            std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
            32.0f, 4.0f, EdgeInsets{6.0f, right_pad, 6.0f, 10.0f}, 13.5f);
    }

    void sync_input_properties();

    static std::string to_lower_ascii(const std::string& s) {
        std::string out = s;
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    }

    void rebuild_filtered() {
        m_filtered.clear();
        if (!m_auto_filter) {
            m_filtered = m_items;
            return;
        }
        std::string q = to_lower_ascii(m_text);
        for (const auto& item : m_items) {
            if (q.empty() || to_lower_ascii(item).find(q) != std::string::npos) {
                m_filtered.push_back(item);
            }
        }
    }

    void open_or_update_popup();

    void apply_chosen_suggestion(const std::string& chosen);

    void notify_text_edited() {
        rebuild_filtered();
        if (m_input && m_input->state().is_focused) open_or_update_popup();
        mark_needs_paint();
        if (m_on_text_changed) m_on_text_changed(m_text);
    }

    void setup_input_bridge();

    std::shared_ptr<RenderTextBox> m_input;
    TapGestureRecognizer m_btn_tap{nullptr};
    bool m_arena_btn_active{false};
    std::string m_text;
    std::string m_placeholder{FrameworkStrings::current().search_placeholder};
    std::string m_header;
    std::vector<std::string> m_items;
    std::vector<std::string> m_filtered;
    float m_width{280.0f};
    bool m_disabled{false};
    bool m_hover_clear{false};
    bool m_hover_search{false};

    PopupHandle m_popup_handle;
    std::shared_ptr<RenderAutoSuggestPopup> m_popup;
    PopupPresentationMode m_popup_mode{PopupPresentationMode::Auto};

    Fn<void(const std::string&)> m_on_text_changed;
    Fn<void(const std::string&)> m_on_suggestion_chosen;
    Fn<void(const std::string&)> m_on_query_submitted;
    AutoSuggestBoxLayoutMetrics m_metrics{};
    std::unique_ptr<IAutoSuggestBoxStyle> m_style;

public:
    void set_popup_mode(PopupPresentationMode mode) noexcept { m_popup_mode = mode; }
    [[nodiscard]] PopupPresentationMode popup_mode() const noexcept { return m_popup_mode; }

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) {
                close_popup();
            }
            sync_input_properties();
            update_input_padding();
            mark_needs_paint();
        }
    }

    void wrap_on_text_changed(Fn<void(const std::string&)> extra) {
        auto prev = std::move(m_on_text_changed);
        m_on_text_changed = [prev = std::move(prev), extra = std::move(extra)](const std::string& v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
};

struct AutoSuggestBoxProps {
    std::string text{std::string{}};
    std::string placeholder{FrameworkStrings::current().search_placeholder};
    std::string header;
    std::vector<std::string> items{std::vector<std::string>{}};
    float width{280.0f};
    bool disabled{false};
    bool auto_filter{true};
    bool smooth_caret{true};
    Fn<void(const std::string&)> on_change{nullptr};
    Fn<void(const std::string&)> on_suggestion_chosen{nullptr};
    Fn<void(const std::string&)> on_query_submitted{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
    std::function<std::unique_ptr<IAutoSuggestBoxStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 AutoSuggestBox
class AutoSuggestBox : public FluentMixin<AutoSuggestBox, RenderAutoSuggestBox> {
public:
    AutoSuggestBox() = default;
    explicit AutoSuggestBox(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.placeholder, placeholder, std::string) ///< 输入为空时显示的占位提示文本
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.items, items, std::vector<std::string>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.auto_filter, auto_filter, bool) ///< 是否启用内置子串过滤（异步/拼音/模糊搜索可设为 false）
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.smooth_caret, smooth_caret, bool) ///< 是否启用二阶弹簧平滑移动输入光标
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_change, on_change, Fn<void(const std::string&)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_suggestion_chosen, on_suggestion_chosen, Fn<void(const std::string&)>) ///< 从下拉候选列表中选中某一项时触发的回调
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_query_submitted, on_query_submitted, Fn<void(const std::string&)>) ///< 用户按回车提交搜索查询时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.popup_mode, popup_mode, PopupPresentationMode) ///< 弹出层呈现模式（InWindow 窗内模糊浮层 / OsWindow 独立窗口）

    AutoSuggestBox& items(std::initializer_list<std::string> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    AutoSuggestBox&& items(std::initializer_list<std::string> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    // 方式 1: 按样式类型直接替换 (例如 AutoSuggestBox().style<CustomAutoSuggestBoxStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IAutoSuggestBoxStyle>
    AutoSuggestBox& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IAutoSuggestBoxStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IAutoSuggestBoxStyle>
    AutoSuggestBox&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IAutoSuggestBoxStyle>
    AutoSuggestBox& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IAutoSuggestBoxStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IAutoSuggestBoxStyle>
    AutoSuggestBox&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    AutoSuggestBoxProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderAutoSuggestBox>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_text_value(prop.get());
    std::weak_ptr<RenderAutoSuggestBox> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_text_value(v);
        }
    });
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_text_changed([p, guard, alive](const std::string& v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class AutoSuggestBoxWidget : public Widget {
public:
    explicit AutoSuggestBoxWidget(const AutoSuggestBoxProps& desc) : m_desc(desc) {}
    explicit AutoSuggestBoxWidget(AutoSuggestBoxProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~AutoSuggestBoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderAutoSuggestBox>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderAutoSuggestBox>(node)) {
            apply_style_to_node(n);
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderAutoSuggestBox>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    void apply(const std::shared_ptr<RenderAutoSuggestBox>& node) {
        node->set_properties(
            m_desc.text, m_desc.placeholder, m_desc.header, m_desc.items,
            m_desc.width, m_desc.disabled,
            m_desc.on_change, m_desc.on_suggestion_chosen, m_desc.on_query_submitted);
        node->set_auto_filter(m_desc.auto_filter);
        node->set_popup_mode(m_desc.popup_mode);
        if (node->input_box()) node->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    AutoSuggestBoxProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline AutoSuggestBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<AutoSuggestBoxWidget>(m_props));
}
inline AutoSuggestBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<AutoSuggestBoxWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
