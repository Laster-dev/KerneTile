#pragma once

#include "expander_data.hpp"
#include "expander_style.hpp"
#include "../common/fluent_icons.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <optional>

namespace ktui {


// WinUI 3 Expander / SettingsExpander 渲染盒
// 支持标题栏、副标题、前置 NanoSVG 图标、平滑旋转箭头与流畅高度展开/收起动效
class RenderExpander : public RenderBox {
public:
    RenderExpander() noexcept {
        is_focusable = true;
        setup_behavior();
        on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
            if (!m_disabled && ev.is_down() &&
                (ev.logical_key == LogicalKey::enter ||
                 ev.logical_key == LogicalKey::numpad_enter ||
                 ev.logical_key == LogicalKey::space)) {
                set_expanded_value(!m_expanded);
                if (m_on_expanded_changed) m_on_expanded_changed(m_expanded);
                return KeyEventResult::Handled;
            }
            return KeyEventResult::Ignored;
        };
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_disabled; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_header;
        out.description = m_subtitle;
        if (m_disabled) out.state |= A11yState_Disabled;
        out.state |= m_expanded ? A11yState_Expanded : A11yState_Collapsed;
    }

    bool perform_a11y_action(const A11yAction& action) override;

    ~RenderExpander() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(const std::string& header,
                        const std::string& subtitle,
                        const std::string& svg_path,
                        bool expanded,
                        bool disabled,
                        EdgeInsets content_padding,
                        Fn<void(bool)> on_expanded_changed,
                        bool compact = false);

    void set_expanded(bool v) { set_expanded_value(v); }
    void set_expanded_value(bool v) {
        if (m_expanded != v) {
            m_expanded = v;
            m_anim_time = std::chrono::steady_clock::now();
            mark_needs_layout();
        }
    }

    void set_content_box(std::shared_ptr<RenderBox> content) {
        if (m_content_box == content) return;
        if (m_content_box) remove_child(m_content_box.get());
        m_content_box = std::move(content);
        if (m_content_box) append_child(m_content_box.get());
        mark_needs_layout();
    }

    [[nodiscard]] const std::shared_ptr<RenderBox>& content_box() const noexcept { return m_content_box; }
    [[nodiscard]] bool is_expanded() const noexcept { return m_expanded; }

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

private:
    void update_animation();

    void setup_behavior();

    TapGestureRecognizer m_header_tap{nullptr};
    bool m_arena_tap_active{false};

    bool m_initialized{false};
    std::string m_header;
    std::string m_subtitle;
    std::string m_svg_path;
    bool m_expanded{false};
    bool m_disabled{false};
    bool m_compact{false};
    std::optional<std::array<float, 4>> m_corner_radii{std::nullopt};
    EdgeInsets m_content_padding{14.0f, 16.0f};
    Fn<void(bool)> m_on_expanded_changed;

    std::shared_ptr<RenderBox> m_content_box;
    float m_header_h{48.0f};
    float m_full_content_h{0.0f};
    float m_expand_anim{0.0f};
    bool m_header_hovered{false};
    bool m_pressed{false};
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_anim_time{};

public:
    void set_corner_radii(std::optional<std::array<float, 4>> radii) noexcept {
        if (m_corner_radii != radii) {
            m_corner_radii = radii;
            mark_needs_paint();
        }
    }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) m_reveal_active = false;
            mark_needs_paint();
        }
    }
    void wrap_on_expanded_changed(Fn<void(bool)> extra) {
        auto prev = std::move(m_on_expanded_changed);
        m_on_expanded_changed = [prev = std::move(prev), extra = std::move(extra)](bool v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
};

struct ExpanderProps {
    std::string header{""};
    std::string subtitle{""};
    std::string svg_path{""};
    bool is_expanded{false};
    bool disabled{false};
    bool compact{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    EdgeInsets content_padding{14.0f, 16.0f};
    WidgetPtr child{nullptr};
    Fn<void(bool)> on_expanded_changed{nullptr};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 Expander
class Expander : public FluentMixin<Expander, RenderExpander> {
public:
    Expander() = default;
    explicit Expander(std::string header) { m_props.header = std::move(header); }
    Expander(std::string header, WidgetPtr child) {
        m_props.header = std::move(header);
        m_props.child = std::move(child);
    }

    KTUI_FLUENT_PROP(Expander, m_props.header, header, std::string)
    KTUI_FLUENT_PROP(Expander, m_props.subtitle, subtitle, std::string)
    KTUI_FLUENT_PROP(Expander, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.is_expanded, is_expanded, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.is_expanded, expanded, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.compact, compact, bool)
    KTUI_FLUENT_PROP(Expander, m_props.child, child, WidgetPtr)
    KTUI_FLUENT_PROP(Expander, m_props.child, content, WidgetPtr)
    KTUI_FLUENT_PROP(Expander, m_props.on_expanded_changed, on_expanded_changed, Fn<void(bool)>)
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.corner_radii, corner_radii, std::optional<std::array<float, 4>>)

    Expander& content_padding(EdgeInsets pad) & noexcept { m_props.content_padding = pad; return *this; }
    Expander&& content_padding(EdgeInsets pad) && noexcept { m_props.content_padding = pad; return std::move(*this); }
    Expander& content_padding(float all) & noexcept { m_props.content_padding = EdgeInsets(all); return *this; }
    Expander&& content_padding(float all) && noexcept { m_props.content_padding = EdgeInsets(all); return std::move(*this); }
    Expander& content_padding(float v, float h) & noexcept { m_props.content_padding = EdgeInsets(v, h); return *this; }
    Expander&& content_padding(float v, float h) && noexcept { m_props.content_padding = EdgeInsets(v, h); return std::move(*this); }

    Expander& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    Expander&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ExpanderProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderExpander>& node, Property<bool>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_expanded_value(prop.get());
    std::weak_ptr<RenderExpander> weak = node;
    bg.subscribe(prop, [weak, guard](bool v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_expanded_value(v);
        }
    });
    Property<bool>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_expanded_changed([p, guard, alive](bool v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class ExpanderWidget : public Widget {
public:
    explicit ExpanderWidget(const ExpanderProps& desc) : m_desc(desc) {}
    explicit ExpanderWidget(ExpanderProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ExpanderWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderExpander>();
        if (m_desc.child) {
            m_content_box = m_desc.child->create_render_node();
            m_desc.child->set_render_node(m_content_box);
            node->set_content_box(m_content_box);
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ex = std::static_pointer_cast<RenderExpander>(node)) {
            if (m_desc.child) {
                if (m_content_box) m_desc.child->update_render_node(m_content_box);
                else {
                    m_content_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_content_box);
                    ex->set_content_box(m_content_box);
                }
            }
            apply(ex);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderExpander>& ex) const {
        ex->set_properties(
            m_desc.header, m_desc.subtitle, m_desc.svg_path,
            m_desc.is_expanded, m_desc.disabled, m_desc.content_padding,
            m_desc.on_expanded_changed, m_desc.compact);
        ex->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        ex->set_corner_radii(m_desc.corner_radii);
    }

    ExpanderProps m_desc;
    std::shared_ptr<RenderBox> m_content_box;
};

inline Expander::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ExpanderWidget>(m_props));
}
inline Expander::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ExpanderWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
