#pragma once

#include "auto_suggest_box_data.hpp"
#include "auto_suggest_box_style.hpp"
#include "../common/fluent_chrome.hpp"
#include "../common/fluent_icons.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// WinUI 3 AutoSuggestBox 悬浮候选下拉列表
class RenderAutoSuggestPopup : public RenderBox {
public:
    RenderAutoSuggestPopup(std::vector<std::string> suggestions,
                           float width,
                           Fn<void(const std::string&)> on_pick)
        : m_suggestions(std::move(suggestions)),
          m_width(width),
          m_on_pick(std::move(on_pick)) {
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderAutoSuggestPopup() override = default;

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
        const size_t count = std::max<size_t>(1, m_suggestions.size());
        float content_h = static_cast<float>(count) * kItemH + 8.0f;
        return Vec2{std::max(160.0f, m_width), std::min(content_h, kMaxPopupH)};
    }

    void perform_layout() override {
        set_size(compute_ideal_size());
    }

    void paint(PaintContext& ctx) override;

private:
    static constexpr float kItemH = 34.0f;
    static constexpr float kMaxPopupH = 212.0f;

    void ensure_highlighted_visible() {
        if (m_highlighted < 0) return;
        float item_top = static_cast<float>(m_highlighted) * kItemH;
        float item_bot = item_top + kItemH;
        float view_h = std::max(kItemH, size().y - 8.0f);
        float cur = m_scroll.offset();
        if (item_top < cur) m_scroll.jump_to(item_top);
        else if (item_bot > cur + view_h) m_scroll.jump_to(item_bot - view_h);
    }

    int hit_row(Vec2 local) const noexcept {
        if (local.x < 0.0f || local.x > size().x || local.y < 4.0f || local.y > size().y - 4.0f) return -1;
        int idx = static_cast<int>(std::floor((local.y - 4.0f + m_scroll.offset()) / kItemH));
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
    FluentPopupSurface m_surface;
};

// WinUI 3 AutoSuggestBox 自动补全搜索框渲染盒
// 直接组合复用真实 RenderTextBox 子节点，完整继承选区、撤销/重做、IME、水平滚动与 WinUI 3 右键菜单
class RenderAutoSuggestBox : public RenderBox {
public:
    RenderAutoSuggestBox() noexcept {
        m_input = make_render_node<RenderTextBox>();
        append_child(m_input.get());
        setup_input_bridge();
        sync_input_properties();
    }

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

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    Rect box_rect() const noexcept {
        float top = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, top, size().x, std::max(32.0f, size().y - top));
    }

    Rect search_btn_rect() const noexcept {
        Rect b = box_rect();
        return Rect::from_xywh(b.max_x - 30.0f, b.min_y + 3.0f, 26.0f, b.height() - 6.0f);
    }

    Rect clear_btn_rect() const noexcept {
        Rect s = search_btn_rect();
        return Rect::from_xywh(s.min_x - 26.0f, s.min_y, 24.0f, s.height());
    }

    Rect input_local_search_rect() const noexcept {
        Vec2 s = m_input ? m_input->size() : Vec2{size().x, 32.0f};
        return Rect::from_xywh(s.x - 30.0f, 3.0f, 26.0f, std::max(0.0f, s.y - 6.0f));
    }

    Rect input_local_clear_rect() const noexcept {
        Rect sr = input_local_search_rect();
        return Rect::from_xywh(sr.min_x - 26.0f, sr.min_y, 24.0f, sr.height());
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
    bool smooth_caret{true};
    Fn<void(const std::string&)> on_change{nullptr};
    Fn<void(const std::string&)> on_suggestion_chosen{nullptr};
    Fn<void(const std::string&)> on_query_submitted{nullptr};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 AutoSuggestBox
class AutoSuggestBox : public FluentMixin<AutoSuggestBox, RenderAutoSuggestBox> {
public:
    AutoSuggestBox() = default;
    explicit AutoSuggestBox(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.text, text, std::string)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.placeholder, placeholder, std::string)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.header, header, std::string)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.items, items, std::vector<std::string>)
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.smooth_caret, smooth_caret, bool)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_change, on_change, Fn<void(const std::string&)>)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_suggestion_chosen, on_suggestion_chosen, Fn<void(const std::string&)>)
    KTUI_FLUENT_PROP(AutoSuggestBox, m_props.on_query_submitted, on_query_submitted, Fn<void(const std::string&)>)
    KTUI_FLUENT_PROP_NOEXCEPT(AutoSuggestBox, m_props.popup_mode, popup_mode, PopupPresentationMode)

    AutoSuggestBox& items(std::initializer_list<std::string> list) & {
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    AutoSuggestBox&& items(std::initializer_list<std::string> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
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
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderAutoSuggestBox>(node)) {
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderAutoSuggestBox>& node) {
        node->set_properties(
            m_desc.text, m_desc.placeholder, m_desc.header, m_desc.items,
            m_desc.width, m_desc.disabled,
            m_desc.on_change, m_desc.on_suggestion_chosen, m_desc.on_query_submitted);
        node->set_popup_mode(m_desc.popup_mode);
        if (node->input_box()) node->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    AutoSuggestBoxProps m_desc;
};

inline AutoSuggestBox::operator WidgetPtr() const& {
    return finalize_widget(make_widget<AutoSuggestBoxWidget>(m_props));
}
inline AutoSuggestBox::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<AutoSuggestBoxWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
