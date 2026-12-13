#pragma once

#include "settings_card_data.hpp"
#include "settings_card_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// ==============================================================================
// WinUI 3 / Windows 11 设置卡片 (RenderSettingsCard - Logic Layer)
// 所有视觉测量、文本折行、卡片底色/边框/方向光/Pointer Reveal 绘制委托给 ISettingsCardStyle
// ==============================================================================
class RenderSettingsCard : public RenderBox {
public:
    static constexpr float kPadX = FluentSettingsCardStyle::kPadX;
    static constexpr float kPadY = FluentSettingsCardStyle::kPadY;
    static constexpr float kIconSize = FluentSettingsCardStyle::kIconSize;
    static constexpr float kIconGap = FluentSettingsCardStyle::kIconGap;

    RenderSettingsCard() noexcept
        : m_style(StyleRegistry::create<ISettingsCardStyle, FluentSettingsCardStyle>()) {
        setup_behavior();
    }

    ~RenderSettingsCard() override {
        if (m_content_box && m_content_box->parent() == this) {
            remove_child(m_content_box.get());
        }
    }

    void set_style(std::unique_ptr<ISettingsCardStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ISettingsCardStyle, FluentSettingsCardStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ISettingsCardStyle* style() const noexcept { return m_style.get(); }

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
        return ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                m_pointer_active = false;
            }
            mark_needs_paint();
        }
    }

    void set_content_box(std::shared_ptr<RenderBox> content);
    [[nodiscard]] const std::shared_ptr<RenderBox>& content_box() const noexcept { return m_content_box; }

    [[nodiscard]] const std::string& header() const noexcept { return m_data.header; }
    [[nodiscard]] const std::string& description() const noexcept { return m_data.description; }
    [[nodiscard]] bool is_click_enabled() const noexcept { return m_data.is_click_enabled; }
    [[nodiscard]] bool is_nested() const noexcept { return m_data.is_nested; }

    void set_nested(bool nested) {
        if (m_data.is_nested != nested) {
            m_data.is_nested = nested;
            mark_needs_layout();
        }
    }

    void set_nested_in_expander(bool nested) noexcept override {
        set_nested(nested);
    }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;
    bool take_local_dirty_rect_logical(Rect& out_local_rect) noexcept override;

    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return m_style ? m_style->corner_radius(m_data) : (m_data.is_nested ? 0.0f : 4.0f);
    }
    void set_directional_rim(bool enabled) noexcept {
        if (m_style_config.directional_rim != enabled) {
            m_style_config.directional_rim = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool directional_rim_enabled() const noexcept { return m_style_config.directional_rim; }

private:
    void setup_behavior();

    std::unique_ptr<ISettingsCardStyle> m_style;
    SettingsCardData m_data{};
    SettingsCardStyleConfig m_style_config{};
    SettingsCardLayoutMetrics m_metrics{};
    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_hovered{false};
    bool m_pressed{false};
    bool m_pointer_active{false};
    PointF m_pointer_pos{0.0f, 0.0f};
    PointF m_prev_paint_pointer_pos{0.0f, 0.0f};
    bool m_had_prev_paint_pointer{false};
    bool m_reveal_only_dirty{false};
    Fn<void()> m_on_click;
    std::shared_ptr<RenderBox> m_content_box;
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
    StyleFactory<ISettingsCardStyle> style_factory{};
    uintptr_t style_tag{0};
};

class SettingsCard : public FluentMixin<SettingsCard, RenderSettingsCard> {
public:
    SettingsCard() = default;
    explicit SettingsCard(std::string header) { m_props.header = std::move(header); }

    KTUI_FLUENT_PROP(SettingsCard, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(SettingsCard, m_props.description, description, std::string) ///< 标题下方的辅助说明描述文本
    KTUI_FLUENT_PROP(SettingsCard, m_props.header_icon_svg, header_icon_svg, std::string) ///< 头部左侧 SVG 矢量图标路径
    KTUI_FLUENT_PROP(SettingsCard, m_props.header_icon_svg, header_icon, std::string) ///< 头部左侧图标
    KTUI_FLUENT_PROP(SettingsCard, m_props.action_icon_svg, action_icon_svg, std::string) ///< 右侧动作指示 SVG 图标路径或名称
    KTUI_FLUENT_PROP(SettingsCard, m_props.action_icon_svg, action_icon, std::string) ///< 右侧动作指示图标
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_click_enabled, is_click_enabled, bool) ///< 是否启用整卡点击交互
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_click_enabled, click_enabled, bool) ///< 是否允许整卡响应点击交互
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_nested, is_nested, bool) ///< 是否作为 SettingsExpander 内部嵌套子卡片渲染
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.is_nested, nested, bool) ///< 是否为嵌套子卡片样式
    KTUI_FLUENT_PROP(SettingsCard, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(SettingsCard, m_props.child, content, WidgetPtr) ///< 主体文本内容或自定义内容
    SettingsCard& on_click(Fn<void()> cb) & { ///< 点击或键盘激活（Space/Enter）时触发的回调（传入非空回调时自动启用整卡点击）
        if (cb) m_props.is_click_enabled = true;
        m_props.on_click = std::move(cb);
        return *this;
    }
    SettingsCard&& on_click(Fn<void()> cb) && {
        if (cb) m_props.is_click_enabled = true;
        m_props.on_click = std::move(cb);
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsCard, m_props.directional_rim, directional_rim, bool) ///< 是否开启光源方向性高光边框

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsCardStyle, ConcreteStyle>
    SettingsCard& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISettingsCardStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsCardStyle, ConcreteStyle>
    SettingsCard&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsCardStyle, std::decay_t<ConcreteStyle>>
    SettingsCard& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<ISettingsCardStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsCardStyle, std::decay_t<ConcreteStyle>>
    SettingsCard&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    SettingsCard& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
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
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    SettingsCardProps m_props;
};

class SettingsCardWidget : public Widget {
public:
    explicit SettingsCardWidget(const SettingsCardProps& desc) : m_desc(desc) {}
    explicit SettingsCardWidget(SettingsCardProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSettingsCard>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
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
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                c->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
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
    uintptr_t m_applied_style_tag{0};
};

inline SettingsCard::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SettingsCardWidget>(m_props));
}
inline SettingsCard::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SettingsCardWidget>(std::move(m_props)));
}

// ==============================================================================
// WinUI 3 / Windows 11 可展开设置卡片组 (RenderSettingsExpander - Logic Layer)
// 所有视觉测量、文本折行、展开收起动画与绘制委托给可插拔的 ISettingsExpanderStyle
// ==============================================================================
class RenderSettingsExpander : public RenderBox, public StyleHost {
public:
    static constexpr float kPadX = FluentSettingsExpanderStyle::kPadX;
    static constexpr float kPadY = FluentSettingsExpanderStyle::kPadY;
    static constexpr float kIconSize = FluentSettingsExpanderStyle::kIconSize;
    static constexpr float kIconGap = FluentSettingsExpanderStyle::kIconGap;

    RenderSettingsExpander() noexcept
        : m_style(StyleRegistry::create<ISettingsExpanderStyle, FluentSettingsExpanderStyle>()) {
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

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ISettingsExpanderStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ISettingsExpanderStyle, FluentSettingsExpanderStyle>();
        if (m_initialized && m_style) {
            m_style->sync_expanded(m_data.is_expanded, true, *this);
        }
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ISettingsExpanderStyle* style() const noexcept { return m_style.get(); }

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

    [[nodiscard]] bool is_expanded() const noexcept { return m_data.is_expanded; }

    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) {
                m_pointer_in_header = false;
            }
            mark_needs_paint();
        }
    }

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

    [[nodiscard]] bool is_focus_disabled() const noexcept override { return m_data.disabled; }

    [[nodiscard]] Rect focus_ring_local_rect() const noexcept override {
        return Rect::from_xywh(0.0f, 0.0f, size().x, m_metrics.header_h);
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_data.header;
        out.description = m_data.description;
        if (m_data.disabled) out.state |= A11yState_Disabled;
        out.state |= m_data.is_expanded ? A11yState_Expanded : A11yState_Collapsed;
    }

    bool perform_a11y_action(const A11yAction& action) override {
        if (m_data.disabled) return false;
        if (action.kind == A11yActionKind::Invoke || action.kind == A11yActionKind::Toggle) {
            toggle();
            return true;
        }
        if (action.kind == A11yActionKind::Expand && !m_data.is_expanded) {
            toggle();
            return true;
        }
        if (action.kind == A11yActionKind::Collapse && m_data.is_expanded) {
            toggle();
            return true;
        }
        return false;
    }

private:
    void setup_behavior();

    std::unique_ptr<ISettingsExpanderStyle> m_style;
    SettingsExpanderData m_data{};
    SettingsExpanderStyleConfig m_style_config{};
    SettingsExpanderLayoutMetrics m_metrics{};
    TapGestureRecognizer m_header_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_initialized{false};
    bool m_header_hovered{false};
    bool m_pressed{false};
    bool m_pointer_in_header{false};
    PointF m_pointer_pos{0.0f, 0.0f};
    Fn<void(bool)> m_on_expanded_changed;
    std::shared_ptr<RenderBox> m_header_content_box;
    std::vector<std::shared_ptr<RenderBox>> m_item_boxes;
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
    StyleFactory<ISettingsExpanderStyle> style_factory{};
    uintptr_t style_tag{0};
};

class SettingsExpander : public FluentMixin<SettingsExpander, RenderSettingsExpander> {
public:
    SettingsExpander() = default;
    explicit SettingsExpander(std::string header) { m_props.header = std::move(header); }
    SettingsExpander(std::string header, std::initializer_list<WidgetPtr> list) {
        m_props.header = std::move(header);
        m_props.items.assign(list.begin(), list.end());
    }

    KTUI_FLUENT_PROP(SettingsExpander, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(SettingsExpander, m_props.description, description, std::string) ///< 标题下方的辅助说明描述文本
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_icon_svg, header_icon_svg, std::string) ///< 头部左侧 SVG 矢量图标路径
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_icon_svg, header_icon, std::string) ///< 头部左侧图标
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsExpander, m_props.expanded, expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP_NOEXCEPT(SettingsExpander, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP(SettingsExpander, m_props.header_content, header_content, WidgetPtr) ///< 折叠面板头部右侧附加控件
    KTUI_FLUENT_PROP(SettingsExpander, m_props.items, items, std::vector<WidgetPtr>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP(SettingsExpander, m_props.on_expanded_changed, on_expanded_changed, Fn<void(bool)>) ///< 展开/折叠状态变化时触发的回调

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsExpanderStyle, ConcreteStyle>
    SettingsExpander& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISettingsExpanderStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsExpanderStyle, ConcreteStyle>
    SettingsExpander&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsExpanderStyle, std::decay_t<ConcreteStyle>>
    SettingsExpander& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<ISettingsExpanderStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISettingsExpanderStyle, std::decay_t<ConcreteStyle>>
    SettingsExpander&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    SettingsExpander& items(std::initializer_list<WidgetPtr> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    SettingsExpander&& items(std::initializer_list<WidgetPtr> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    SettingsExpander& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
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
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    SettingsExpanderProps m_props;
};

class SettingsExpanderWidget : public Widget {
public:
    explicit SettingsExpanderWidget(const SettingsExpanderProps& desc) : m_desc(desc) {}
    explicit SettingsExpanderWidget(SettingsExpanderProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSettingsExpander>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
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
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                ex->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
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
    uintptr_t m_applied_style_tag{0};
};

inline SettingsExpander::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SettingsExpanderWidget>(m_props));
}
inline SettingsExpander::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SettingsExpanderWidget>(std::move(m_props)));
}

} // namespace ktui
