#pragma once

#include "settings_card_data.hpp"
#include "settings_card_style.hpp"
#include "../common/fluent_icons.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

namespace detail {

inline std::vector<std::string> wrap_settings_text(const std::string& text,
                                                   float font_size,
                                                   FontWeight weight,
                                                   float max_width) {
    std::vector<std::string> lines;
    if (text.empty()) return lines;
    if (max_width <= 24.0f) {
        lines.push_back(text);
        return lines;
    }
    if (TextMeasure::measure_width(text, font_size, weight) <= max_width) {
        lines.push_back(text);
        return lines;
    }

    auto next_utf8 = [&](size_t pos) -> size_t {
        if (pos >= text.size()) return text.size();
        size_t i = pos + 1;
        while (i < text.size() && (static_cast<unsigned char>(text[i]) & 0xC0u) == 0x80u) {
            ++i;
        }
        return i;
    };

    size_t line_start = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t next = next_utf8(pos);
        if (text[pos] == '\n' || text[pos] == '\r') {
            lines.emplace_back(text.substr(line_start, pos - line_start));
            line_start = next;
            pos = next;
            continue;
        }
        float w = TextMeasure::measure_width(
            std::string_view(text).substr(line_start, next - line_start),
            font_size, weight);
        if (w > max_width && pos > line_start) {
            lines.emplace_back(text.substr(line_start, pos - line_start));
            line_start = pos;
        } else {
            pos = next;
        }
    }
    if (line_start < text.size()) {
        lines.emplace_back(text.substr(line_start));
    }
    if (lines.empty()) lines.push_back(text);
    return lines;
}

} // namespace detail


// ==============================================================================
// WinUI 3 / Windows 11 设置卡片 (RenderSettingsCard & SettingsCard)
// 完全对标 CommunityToolkit.WinUI.Controls.SettingsCard:
//   - 左侧可选 20x20 NanoSVG 图标（或任意自定义前置 Widget）
//   - 中部主标题 (14px) + 副标题描述 (12px)
//   - 右侧任意真实 KTUI 控件 (ToggleSwitch / ComboBox / Button / Slider / NumberBox / SegmentedControl 等)
//   - 支持可点击导航卡片模式 (is_click_enabled = true)：悬停高亮、按下反馈、右侧跳转箭头与 on_click 回调
//   - 支持作为 SettingsExpander 子条目无边框内嵌 (is_nested = true)
// ==============================================================================
class RenderSettingsCard : public RenderBox {
public:
    static constexpr float kPadX = 16.0f;
    static constexpr float kPadY = 12.0f;
    static constexpr float kIconSize = 20.0f;
    static constexpr float kIconGap = 16.0f;

    RenderSettingsCard() noexcept {
        setup_behavior();
    }

    ~RenderSettingsCard() override {
        if (m_content_box && m_content_box->parent() == this) {
            remove_child(m_content_box.get());
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::string header,
                        std::string description,
                        std::string header_icon_svg,
                        std::string action_icon_svg,
                        bool is_click_enabled,
                        bool disabled,
                        bool is_nested,
                        Fn<void()> on_click);

    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                m_reveal_active = false;
            }
            mark_needs_paint();
        }
    }

    void set_content_box(std::shared_ptr<RenderBox> content);
    [[nodiscard]] const std::shared_ptr<RenderBox>& content_box() const noexcept { return m_content_box; }

    [[nodiscard]] const std::string& header() const noexcept { return m_header; }
    [[nodiscard]] const std::string& description() const noexcept { return m_description; }
    [[nodiscard]] bool is_click_enabled() const noexcept { return m_is_click_enabled; }
    [[nodiscard]] bool is_nested() const noexcept { return m_is_nested; }

    void set_nested(bool nested) {
        if (m_is_nested != nested) {
            m_is_nested = nested;
            mark_needs_layout();
        }
    }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

private:
    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::string m_header;
    std::string m_description;
    std::string m_header_icon_svg;
    std::string m_action_icon_svg;
    bool m_is_click_enabled{false};
    bool m_disabled{false};
    bool m_is_nested{false};
    bool m_hovered{false};
    bool m_pressed{false};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_directional_rim{false};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    Fn<void()> m_on_click;
    std::shared_ptr<RenderBox> m_content_box;
    bool m_stacked{false};
    float m_row1_h{56.0f};
    float m_text_block_h{18.0f};
    float m_header_line_h{18.0f};
    float m_desc_line_h{16.0f};
    std::vector<std::string> m_header_lines;
    std::vector<std::string> m_desc_lines;

public:
    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return m_is_nested ? 0.0f : 4.0f;
    }
    void set_directional_rim(bool enabled) noexcept {
        if (m_directional_rim != enabled) { m_directional_rim = enabled; mark_needs_paint(); }
    }
    [[nodiscard]] bool directional_rim_enabled() const noexcept { return m_directional_rim; }
};

struct SettingsCardProps {
    std::string header;
    std::string description;
    std::string header_icon_svg;
    std::string action_icon_svg;
    bool is_click_enabled{false};
    bool disabled{false};
    bool is_nested{false};
    Fn<void()> on_click{nullptr};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool directional_rim{false};
    WidgetPtr child{nullptr};
};

class SettingsCard : public FluentMixin<SettingsCard, RenderSettingsCard> {
public:
    SettingsCard() = default;
    explicit SettingsCard(std::string header) { m_props.header = std::move(header); }

    KTUI_FLUENT_PROP(SettingsCard, m_props.header, header, std::string)
    KTUI_FLUENT_PROP(SettingsCard, m_props.description, description, std::string)
    KTUI_FLUENT_PROP(SettingsCard, m_props.header_icon_svg, header_icon_svg, std::string)
    KTUI_FLUENT_PROP(SettingsCard, m_props.header_icon_svg, header_icon, std::string)
    KTUI_FLUENT_PROP(SettingsCard, m_props.action_icon_svg, action_icon_svg, std::string)
    KTUI_FLUENT_PROP(SettingsCard, m_props.action_icon_svg, action_icon, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_click_enabled, is_click_enabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_click_enabled, click_enabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_nested, is_nested, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_nested, nested, bool)
    KTUI_FLUENT_PROP(SettingsCard, m_props.child, child, WidgetPtr)
    KTUI_FLUENT_PROP(SettingsCard, m_props.child, content, WidgetPtr)
    KTUI_FLUENT_PROP(SettingsCard, m_props.on_click, on_click, Fn<void()>)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.directional_rim, directional_rim, bool)

    SettingsCard& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    SettingsCard&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SettingsCardProps m_props;
};

class SettingsCardWidget : public Widget {
public:
    explicit SettingsCardWidget(const SettingsCardProps& desc) : m_desc(desc) {}
    explicit SettingsCardWidget(SettingsCardProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSettingsCard>();
        node->set_properties(m_desc.header, m_desc.description, m_desc.header_icon_svg,
                             m_desc.action_icon_svg, m_desc.is_click_enabled, m_desc.disabled,
                             m_desc.is_nested, m_desc.on_click);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_directional_rim(m_desc.directional_rim);
        if (m_desc.child) {
            auto cb = m_desc.child->create_render_node();
            m_desc.child->set_render_node(cb);
            node->set_content_box(std::move(cb));
        }
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto c = std::static_pointer_cast<RenderSettingsCard>(node)) {
            c->set_properties(m_desc.header, m_desc.description, m_desc.header_icon_svg,
                              m_desc.action_icon_svg, m_desc.is_click_enabled, m_desc.disabled,
                              m_desc.is_nested, m_desc.on_click);
            c->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
            c->set_directional_rim(m_desc.directional_rim);
            reconcile_single_child(
                m_desc.child, *c,
                [](const RenderSettingsCard& n) -> const std::shared_ptr<RenderBox>& { return n.content_box(); },
                [](RenderSettingsCard& n, std::shared_ptr<RenderBox> cb) { n.set_content_box(std::move(cb)); });
        }
        apply_bindings(node);
    }

private:
    SettingsCardProps m_desc;
};

inline SettingsCard::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SettingsCardWidget>(m_props));
}
inline SettingsCard::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SettingsCardWidget>(std::move(m_props)));
}

// ==============================================================================
// WinUI 3 / Windows 11 可展开设置卡片组 (RenderSettingsExpander & SettingsExpander)
// 完全对标 CommunityToolkit.WinUI.Controls.SettingsExpander:
//   - 头部样式与 SettingsCard 像素级一致（图标 + 标题 + 副标题 + 右侧可选真实控件 + 展开旋转箭头）
//   - 平滑展开/收起动效，内部依次排列子 SettingsCard / 任意子控件，并以 1px 细分割线连接
// ==============================================================================
class RenderSettingsExpander : public RenderBox {
public:
    static constexpr float kPadX = 16.0f;
    static constexpr float kPadY = 12.0f;
    static constexpr float kIconSize = 20.0f;
    static constexpr float kIconGap = 16.0f;

    RenderSettingsExpander() noexcept {
        is_focusable = true;
        setup_behavior();
    }

    ~RenderSettingsExpander() override {
        if (m_header_content_box && m_header_content_box->parent() == this) {
            remove_child(m_header_content_box.get());
        }
        for (auto& it : m_item_boxes) {
            if (it && it->parent() == this) remove_child(it.get());
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::string header,
                        std::string description,
                        std::string header_icon_svg,
                        bool expanded,
                        bool disabled,
                        Fn<void(bool)> on_expanded_changed);

    void set_header_content_box(std::shared_ptr<RenderBox> box) {
        if (m_header_content_box && m_header_content_box->parent() == this) {
            remove_child(m_header_content_box.get());
        }
        m_header_content_box = std::move(box);
        if (m_header_content_box) append_child(m_header_content_box.get());
        mark_needs_layout();
    }

    void set_item_boxes(std::vector<std::shared_ptr<RenderBox>> boxes);
    [[nodiscard]] const std::shared_ptr<RenderBox>& header_content_box() const noexcept { return m_header_content_box; }
    [[nodiscard]] const std::vector<std::shared_ptr<RenderBox>>& item_boxes() const noexcept { return m_item_boxes; }

    [[nodiscard]] bool is_expanded() const noexcept { return m_expanded; }

    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                m_reveal_active = false;
            }
            mark_needs_paint();
        }
    }

    void toggle() {
        if (m_disabled) return;
        m_expanded = !m_expanded;
        m_anim_time = std::chrono::steady_clock::now();
        mark_needs_layout();
        if (m_on_expanded_changed) m_on_expanded_changed(m_expanded);
    }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_disabled; }

    [[nodiscard]] Rect focus_ring_local_rect() const noexcept override {
        return Rect::from_xywh(0.0f, 0.0f, size().x, m_header_h);
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_header;
        out.description = m_description;
        if (m_disabled) out.state |= A11yState_Disabled;
        out.state |= m_expanded ? A11yState_Expanded : A11yState_Collapsed;
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_disabled) return false;
        if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle) {
            toggle();
            return true;
        }
        if (action.kind == A11yActionKind::Expand && !m_expanded) {
            toggle();
            return true;
        }
        if (action.kind == A11yActionKind::Collapse && m_expanded) {
            toggle();
            return true;
        }
        return false;
    }

private:
    void update_animation();

    void setup_behavior();

    TapGestureRecognizer m_header_tap{nullptr};
    bool m_arena_tap_active{false};

    std::string m_header;
    std::string m_description;
    std::string m_header_icon_svg;
    bool m_initialized{false};
    bool m_expanded{false};
    bool m_disabled{false};
    bool m_header_hovered{false};
    bool m_pressed{false};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    float m_header_h{66.0f};
    float m_full_body_h{0.0f};
    float m_expand_anim{0.0f};
    std::chrono::steady_clock::time_point m_anim_time{std::chrono::steady_clock::now()};
    Fn<void(bool)> m_on_expanded_changed;
    std::shared_ptr<RenderBox> m_header_content_box;
    std::vector<std::shared_ptr<RenderBox>> m_item_boxes;
    bool m_header_stacked{false};
    float m_header_row1_h{66.0f};
    float m_text_block_h{18.0f};
    float m_header_line_h{18.0f};
    float m_desc_line_h{16.0f};
    std::vector<std::string> m_header_lines;
    std::vector<std::string> m_desc_lines;
};

struct SettingsExpanderProps {
    std::string header;
    std::string description;
    std::string header_icon_svg;
    bool expanded{false};
    bool disabled{false};
    Fn<void(bool)> on_expanded_changed{nullptr};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    WidgetPtr header_content{nullptr};
    std::vector<WidgetPtr> items;
};

class SettingsExpander : public FluentMixin<SettingsExpander, RenderSettingsExpander> {
public:
    SettingsExpander() = default;
    explicit SettingsExpander(std::string header) { m_props.header = std::move(header); }
    SettingsExpander(std::string header, std::initializer_list<WidgetPtr> list) {
        m_props.header = std::move(header);
        m_props.items.assign(list.begin(), list.end());
    }

    KTUI_FLUENT_PROP(SettingsExpander, m_props.header, header, std::string)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.description, description, std::string)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_icon_svg, header_icon_svg, std::string)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_icon_svg, header_icon, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsExpander, m_props.expanded, expanded, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsExpander, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_content, header_content, WidgetPtr)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.items, items, std::vector<WidgetPtr>)
    KTUI_FLUENT_PROP(SettingsExpander, m_props.on_expanded_changed, on_expanded_changed, Fn<void(bool)>)

    SettingsExpander& items(std::initializer_list<WidgetPtr> list) & {
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    SettingsExpander&& items(std::initializer_list<WidgetPtr> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    SettingsExpander& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    SettingsExpander&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SettingsExpanderProps m_props;
};

class SettingsExpanderWidget : public Widget {
public:
    explicit SettingsExpanderWidget(const SettingsExpanderProps& desc) : m_desc(desc) {}
    explicit SettingsExpanderWidget(SettingsExpanderProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSettingsExpander>();
        node->set_properties(m_desc.header, m_desc.description, m_desc.header_icon_svg,
                             m_desc.expanded, m_desc.disabled, m_desc.on_expanded_changed);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        if (m_desc.header_content) {
            auto hcb = m_desc.header_content->create_render_node();
            m_desc.header_content->set_render_node(hcb);
            node->set_header_content_box(std::move(hcb));
        }
        std::vector<std::shared_ptr<RenderBox>> boxes;
        boxes.reserve(m_desc.items.size());
        for (const auto& w : m_desc.items) {
            if (w) {
                auto cb = w->create_render_node();
                w->set_render_node(cb);
                boxes.push_back(std::move(cb));
            }
        }
        node->set_item_boxes(std::move(boxes));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ex = std::static_pointer_cast<RenderSettingsExpander>(node)) {
            ex->set_properties(m_desc.header, m_desc.description, m_desc.header_icon_svg,
                               m_desc.expanded, m_desc.disabled, m_desc.on_expanded_changed);
            ex->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
            reconcile_single_child(
                m_desc.header_content, *ex,
                [](const RenderSettingsExpander& n) -> const std::shared_ptr<RenderBox>& { return n.header_content_box(); },
                [](RenderSettingsExpander& n, std::shared_ptr<RenderBox> cb) { n.set_header_content_box(std::move(cb)); });
            std::vector<std::shared_ptr<RenderBox>> boxes;
            boxes.reserve(m_desc.items.size());
            const auto& old_boxes = ex->item_boxes();
            for (size_t i = 0; i < m_desc.items.size(); ++i) {
                const auto& w = m_desc.items[i];
                if (!w) continue;
                auto existing = w->render_node();
                if (!existing && i < old_boxes.size()) existing = old_boxes[i];
                if (existing) {
                    w->set_render_node(existing);
                    w->update_render_node(existing);
                    boxes.push_back(std::move(existing));
                } else {
                    auto cb = w->create_render_node();
                    if (cb) w->set_render_node(cb);
                    boxes.push_back(std::move(cb));
                }
            }
            ex->set_item_boxes(std::move(boxes));
        }
        apply_bindings(node);
    }

private:
    SettingsExpanderProps m_desc;
};

inline SettingsExpander::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SettingsExpanderWidget>(m_props));
}
inline SettingsExpander::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SettingsExpanderWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
