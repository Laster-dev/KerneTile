#pragma once

#include "expander_data.hpp"
#include "expander_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>

namespace ktui {

// WinUI 3 Expander / SettingsExpander 渲染盒 (Logic Layer)
// 专注展开/收起状态机、键盘/无障碍/指针交互与子内容布局，所有视觉与动效委托给可插拔的 IExpanderStyle
class RenderExpander : public RenderBox, public StyleHost {
public:
    RenderExpander() noexcept
        : m_style(StyleRegistry::create<IExpanderStyle, FluentExpanderStyle>()) {
        is_focusable = true;
        setup_behavior();
        on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
            if (!m_data.disabled && ev.is_down() &&
                (ev.logical_key == LogicalKey::enter ||
                 ev.logical_key == LogicalKey::numpad_enter ||
                 ev.logical_key == LogicalKey::space)) {
                set_expanded_value(!m_data.is_expanded);
                if (m_on_expanded_changed) m_on_expanded_changed(m_data.is_expanded);
                return KeyEventResult::Handled;
            }
            return KeyEventResult::Ignored;
        };
    }

    ~RenderExpander() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IExpanderStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IExpanderStyle, FluentExpanderStyle>();
        if (m_initialized && m_style) {
            m_style->sync_expanded(m_data.is_expanded, true, *this);
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IExpanderStyle* style() const noexcept { return m_style.get(); }

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_data.disabled; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_data.header;
        out.description = m_data.subtitle;
        if (m_data.disabled) out.state |= A11yState_Disabled;
        out.state |= m_data.is_expanded ? A11yState_Expanded : A11yState_Collapsed;
    }

    bool perform_a11y_action(const A11yAction& action) override;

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
        if (m_data.is_expanded != v) {
            m_data.is_expanded = v;
            if (m_style) m_style->sync_expanded(v, false, *this);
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
    [[nodiscard]] bool is_expanded() const noexcept { return m_data.is_expanded; }

    void toggle() {
        if (m_data.disabled) return;
        m_data.is_expanded = !m_data.is_expanded;
        if (m_style) m_style->sync_expanded(m_data.is_expanded, false, *this);
        mark_needs_layout();
        if (m_on_expanded_changed) m_on_expanded_changed(m_data.is_expanded);
    }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

    void set_corner_radii(std::optional<std::array<float, 4>> radii) noexcept {
        if (m_style_config.corner_radii != radii) {
            m_style_config.corner_radii = radii;
            mark_needs_paint();
        }
    }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
                m_pointer_in_header = false;
            }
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

private:
    void setup_behavior();

    std::unique_ptr<IExpanderStyle> m_style;
    ExpanderData m_data{};
    ExpanderStyleConfig m_style_config{};
    TapGestureRecognizer m_header_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_initialized{false};
    Fn<void(bool)> m_on_expanded_changed;
    std::shared_ptr<RenderBox> m_content_box;
    float m_header_h{48.0f};
    float m_full_content_h{0.0f};
    bool m_header_hovered{false};
    bool m_pressed{false};
    bool m_pointer_in_header{false};
    PointF m_pointer_local_pos{0.0f, 0.0f};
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
    Fn<void(bool)> on_expanded_changed{nullptr};
    std::optional<std::array<float, 4>> corner_radii{std::nullopt};
    WidgetPtr child{nullptr};
    StyleFactory<IExpanderStyle> style_factory{};
    uintptr_t style_tag{0};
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

    KTUI_FLUENT_PROP(Expander, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(Expander, m_props.subtitle, subtitle, std::string) ///< 主标题下方的副标题文本
    KTUI_FLUENT_PROP(Expander, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.is_expanded, is_expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.is_expanded, expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.compact, compact, bool) ///< 是否启用紧凑尺寸模式
    KTUI_FLUENT_PROP(Expander, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(Expander, m_props.child, content, WidgetPtr) ///< 主体文本内容或自定义内容
    KTUI_FLUENT_PROP(Expander, m_props.on_expanded_changed, on_expanded_changed, Fn<void(bool)>) ///< 展开/折叠状态变化时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(Expander, m_props.corner_radii, corner_radii, std::optional<std::array<float, 4>>) ///< 四角独立圆角半径（左上、右上、右下、左下）

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IExpanderStyle, ConcreteStyle>
    Expander& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IExpanderStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IExpanderStyle, ConcreteStyle>
    Expander&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IExpanderStyle, std::decay_t<ConcreteStyle>>
    Expander& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IExpanderStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IExpanderStyle, std::decay_t<ConcreteStyle>>
    Expander&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    Expander& content_padding(EdgeInsets pad) & noexcept { m_props.content_padding = pad; return *this; } ///< 设置展开后内容区域的内边距
    Expander&& content_padding(EdgeInsets pad) && noexcept { m_props.content_padding = pad; return std::move(*this); }
    Expander& content_padding(float all) & noexcept { m_props.content_padding = EdgeInsets(all); return *this; } ///< 设置展开后内容区域的内边距
    Expander&& content_padding(float all) && noexcept { m_props.content_padding = EdgeInsets(all); return std::move(*this); }
    Expander& content_padding(float v, float h) & noexcept { m_props.content_padding = EdgeInsets(v, h); return *this; } ///< 设置展开后内容区域的内边距
    Expander&& content_padding(float v, float h) && noexcept { m_props.content_padding = EdgeInsets(v, h); return std::move(*this); }

    Expander& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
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
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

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
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        if (m_desc.child) {
            auto cb = m_desc.child->create_render_node();
            if (cb) m_desc.child->set_render_node(cb);
            node->set_content_box(std::move(cb));
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ex = std::static_pointer_cast<RenderExpander>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                ex->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            reconcile_single_child(
                m_desc.child, *ex,
                [](const RenderExpander& n) -> const std::shared_ptr<RenderBox>& { return n.content_box(); },
                [](RenderExpander& n, std::shared_ptr<RenderBox> c) { n.set_content_box(std::move(c)); });
            apply(ex);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderExpander>& ex) const {
        bool exp = has_bindings() ? ex->is_expanded() : m_desc.is_expanded;
        ex->set_properties(
            m_desc.header, m_desc.subtitle, m_desc.svg_path,
            exp, m_desc.disabled, m_desc.content_padding,
            m_desc.on_expanded_changed, m_desc.compact);
        ex->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        ex->set_corner_radii(m_desc.corner_radii);
    }

    ExpanderProps m_desc;
    uintptr_t m_applied_style_tag{0};
    std::shared_ptr<RenderBox> m_content_box;
};

inline Expander::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ExpanderWidget>(m_props));
}
inline Expander::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ExpanderWidget>(std::move(m_props)));
}

} // namespace ktui
