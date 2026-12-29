#pragma once

#include "radio_data.hpp"
#include "radio_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/hstack/hstack_logic.hpp>
#include <ktui/widgets/vstack/vstack_logic.hpp>
#include <ktui/widgets/widget.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// =============================================================================
// 1. 经典单选按钮 (RenderRadioButton / RadioButton / RadioGroup)
// =============================================================================
class RenderRadioButton : public RenderBox, public StyleHost {
public:
    RenderRadioButton()
        : m_style(StyleRegistry::create<IRadioButtonStyle, FluentRadioButtonStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderRadioButton() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IRadioButtonStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IRadioButtonStyle, FluentRadioButtonStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::CheckedChanged, m_data.checked, false, false, {}});
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IRadioButtonStyle* style() const noexcept { return m_style.get(); }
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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] int value() const noexcept { return m_data.value; }
    [[nodiscard]] const std::string& label() const noexcept { return m_data.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const RadioButtonData& data() const noexcept { return m_data; }
    [[nodiscard]] bool is_focus_disabled() const noexcept override { return disabled(); }
    void describe_semantics(SemanticInfo& out) const override;
    bool perform_a11y_action(const A11yAction& action) override;

    void set_checked(bool checked, bool animate = true);
    void set_value(int val) noexcept { m_data.value = val; }

    void set_label(std::string label) {
        if (m_data.label != label) {
            m_data.label = std::move(label);
            mark_needs_layout();
        }
    }

    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            is_focusable = !disabled;
            cursor_shape = disabled ? CursorShape::Forbidden : CursorShape::PointingHand;
            if (disabled) {
                m_state.is_hovered = false;
                m_state.is_pressed = false;
                is_hovered = false;
            }
            dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::DisabledChanged, m_data.checked, false, false, {}});
            mark_needs_paint();
        }
    }

    void set_font_size(float fs) {
        if (fs > 0.0f && m_style_config.font_size != fs) {
            m_style_config.font_size = fs;
            mark_needs_layout();
        }
    }

    void set_on_select(Fn<void(int)> cb) { m_on_select = std::move(cb); }
    [[nodiscard]] const Fn<void(int)>& on_select_handler() const noexcept { return m_on_select; }

    void select() {
        if (m_state.is_disabled) return;
        if (!m_data.checked) {
            set_checked(true, true);
        }
        if (m_on_select) {
            m_on_select(m_data.value);
        }
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

private:
    void dispatch_style_event(const RadioStyleEvent& ev);
    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_checked_initialized{false};

    friend class RadioButtonWidget;
    detail::DeclaredValue<std::pair<int, int>> m_declared_selection;
    RadioButtonData m_data;
    RadioButtonInteractiveState m_state;
    RadioButtonStyleConfig m_style_config;
    std::unique_ptr<IRadioButtonStyle> m_style;
    uintptr_t m_style_tag{0};
    Fn<void(int)> m_on_select{nullptr};
};

struct RadioButtonProps {
    int selected_value{0};
    int value{0};
    std::string label{""};
    bool disabled{false};
    float font_size{13.0f};
    Fn<void(int)> on_change{nullptr};
    StyleFactory<IRadioButtonStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

class RadioButton : public FluentMixin<RadioButton, RenderRadioButton> {
public:
    RadioButton() = default;
    explicit RadioButton(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.selected_value, selected_value, int) ///< 当前选中的整数选项值
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.value, value, int) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP(RadioButton, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(RadioButton, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(RadioButton, m_props.on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IRadioButtonStyle> && std::default_initializable<ConcreteStyle>
    RadioButton& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IRadioButtonStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderRadioButton::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IRadioButtonStyle> && std::default_initializable<ConcreteStyle>
    RadioButton&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IRadioButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    RadioButton& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IRadioButtonStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderRadioButton::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IRadioButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    RadioButton&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    RadioButtonProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderRadioButton>& node, Property<int>& prop, BindingGroup& bg) {
    node->set_checked(prop.get() == node->value(), false);
    std::weak_ptr<RenderRadioButton> weak = node;
    bg.subscribe(prop, [weak](int cur) {
        if (auto n = weak.lock()) n->set_checked(cur == n->value(), true);
    });
    auto prev = node->on_select_handler();
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_select([prev = std::move(prev), p, alive](int val) {
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
    });
}

class RadioButtonWidget : public Widget {
public:
    explicit RadioButtonWidget(const RadioButtonProps& desc) : m_desc(desc) {}
    explicit RadioButtonWidget(RadioButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~RadioButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderRadioButton>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        apply_desc_to_node(node, false);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rb = std::static_pointer_cast<RenderRadioButton>(node)) {
            if (m_desc.style_factory && rb->style_tag() != m_desc.style_tag) {
                rb->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            apply_desc_to_node(rb, true);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderRadioButton>& node, bool animate) {
        node->set_value(m_desc.value);
        if (node->m_declared_selection.update({m_desc.value, m_desc.selected_value})) {
            node->set_checked(m_desc.selected_value == m_desc.value, animate);
        }
        node->set_label(m_desc.label);
        node->set_disabled(m_desc.disabled);
        node->set_font_size(m_desc.font_size);
        node->set_on_select(m_desc.on_change);
    }

    RadioButtonProps m_desc;
};

inline RadioButton::operator WidgetPtr() const& {
    return finalize_widget(make_widget<RadioButtonWidget>(m_props));
}
inline RadioButton::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<RadioButtonWidget>(std::move(m_props)));
}

class RadioGroup {
public:
    RadioGroup() = default;
    RadioGroup(std::initializer_list<RadioOption> opts) : m_options(opts) {}
    explicit RadioGroup(std::vector<RadioOption> opts) : m_options(std::move(opts)) {}

    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_selected_value, selected_value, int) ///< 当前选中的整数选项值
    KTUI_FLUENT_PROP(RadioGroup, m_options, options, std::vector<RadioOption>) ///< 单选选项列表
    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_horizontal, horizontal, bool) ///< 是否采用水平方向排布
    RadioGroup& spacing(float sp) & noexcept { ///< 相邻子控件间距（逻辑像素）
        m_spacing = sp;
        m_spacing_set = true;
        return *this;
    }
    RadioGroup&& spacing(float sp) && noexcept {
        m_spacing = sp;
        m_spacing_set = true;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(RadioGroup, m_font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(RadioGroup, m_on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调

    RadioGroup& options(std::initializer_list<RadioOption> opts) & { ///< 设置单选选项集合
        m_options.assign(opts.begin(), opts.end());
        return *this;
    }
    RadioGroup&& options(std::initializer_list<RadioOption> opts) && {
        m_options.assign(opts.begin(), opts.end());
        return std::move(*this);
    }

    RadioGroup& bind_two_way(Property<int>& prop) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return *this;
    }
    RadioGroup&& bind_two_way(Property<int>& prop) && noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return std::move(*this);
    }

    RadioGroup& bind_two_way(std::shared_ptr<Property<int>> prop) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return *this;
    }
    RadioGroup&& bind_two_way(std::shared_ptr<Property<int>> prop) && noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return std::move(*this);
    }

    RadioGroup& bind_two_way(const State<int>& state) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        return bind_two_way(state.shared());
    }
    RadioGroup&& bind_two_way(const State<int>& state) && noexcept {
        return std::move(*this).bind_two_way(state.shared());
    }

    operator WidgetPtr() const {
        std::vector<WidgetPtr> items;
        items.reserve(m_options.size());
        // 未绑定外部 Property<int> 时自动创建组内共享 Property，保证单选互斥开箱即用
        auto group_prop = m_shared_prop;
        if (!group_prop && !m_raw_prop) {
            group_prop = std::make_shared<Property<int>>(m_selected_value);
        }
        const int cur_val = group_prop ? group_prop->get() : m_raw_prop->get();
        for (const auto& opt : m_options) {
            auto rb = RadioButton(opt.label())
                .selected_value(cur_val)
                .value(opt.value())
                .disabled(opt.disabled())
                .font_size(m_font_size)
                .on_change(m_on_change);
            if (group_prop) {
                rb.bind_two_way(group_prop);
            } else if (m_raw_prop) {
                rb.bind_two_way(*m_raw_prop);
            }
            items.push_back(std::move(rb));
        }
        if (m_horizontal) {
            return HStack(std::move(items))
                .align(AlignItems::Center)
                .spacing(m_spacing_set ? m_spacing : 16.0f);
        }
        return VStack(std::move(items))
            .align(AlignItems::FlexStart)
            .spacing(m_spacing);
    }

private:
    int m_selected_value{0};
    std::vector<RadioOption> m_options{};
    bool m_horizontal{false};
    bool m_spacing_set{false};
    float m_spacing{6.0f};
    float m_font_size{13.0f};
    Fn<void(int)> m_on_change{nullptr};
    Property<int>* m_raw_prop{nullptr};
    std::shared_ptr<Property<int>> m_shared_prop{};
};

// =============================================================================
// 2. 单选卡片 (RenderRadioCard / RadioCard / RadioCardGroup)
// =============================================================================
class RenderRadioCard : public RenderBox, public StyleHost {
public:
    RenderRadioCard()
        : m_style(StyleRegistry::create<IRadioCardStyle, FluentRadioCardStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
    }

    ~RenderRadioCard() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IRadioCardStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IRadioCardStyle, FluentRadioCardStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        dispatch_style_event(RadioStyleEvent{RadioStyleEvent::Kind::CheckedChanged, m_data.checked, false, false, {}});
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IRadioCardStyle* style() const noexcept { return m_style.get(); }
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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] bool checked() const noexcept { return m_data.checked; }
    [[nodiscard]] int value() const noexcept { return m_data.value; }
    [[nodiscard]] const std::string& label() const noexcept { return m_data.label; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const RadioCardData& data() const noexcept { return m_data; }
    [[nodiscard]] bool is_focus_disabled() const noexcept override { return disabled(); }
    void describe_semantics(SemanticInfo& out) const override;
    bool perform_a11y_action(const A11yAction& action) override;

    void set_checked(bool checked, bool animate = true);
    void set_value(int val) noexcept { m_data.value = val; }

    void set_label(std::string label) {
        if (m_data.label != label) {
            m_data.label = std::move(label);
            mark_needs_layout();
        }
    }

    void set_icon_text(std::string icon) {
        if (m_data.icon_text != icon) {
            m_data.icon_text = std::move(icon);
            mark_needs_paint();
        }
    }

    void set_icon_painter(Fn<void(PaintContext&, Rect, Color)> painter) {
        m_data.icon_painter = std::move(painter);
        mark_needs_paint();
    }

    void set_disabled(bool disabled);

    void set_tile_size(float w, float h) {
        bool changed = false;
        if (w > 0.0f && m_style_config.tile_width != w) { m_style_config.tile_width = w; changed = true; }
        if (h > 0.0f && m_style_config.tile_height != h) { m_style_config.tile_height = h; changed = true; }
        if (changed) mark_needs_layout();
    }

    void set_corner_radius(float r) {
        if (r >= 0.0f && m_style_config.corner_radius != r) {
            m_style_config.corner_radius = r;
            mark_needs_paint();
        }
    }

    void set_font_size(float fs) {
        if (fs > 0.0f && m_style_config.font_size != fs) {
            m_style_config.font_size = fs;
            mark_needs_layout();
        }
    }

    void set_on_select(Fn<void(int)> cb) { m_on_select = std::move(cb); }
    [[nodiscard]] const Fn<void(int)>& on_select_handler() const noexcept { return m_on_select; }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            mark_needs_paint();
        }
    }

    void select() {
        if (m_state.is_disabled) return;
        if (!m_data.checked) set_checked(true, true);
        if (m_on_select) m_on_select(m_data.value);
    }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

private:
    void dispatch_style_event(const RadioStyleEvent& ev);
    void setup_behavior();

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};
    bool m_checked_initialized{false};

    friend class RadioCardWidget;
    detail::DeclaredValue<std::pair<int, int>> m_declared_selection;
    RadioCardData m_data;
    RadioButtonInteractiveState m_state;
    RadioCardStyleConfig m_style_config;
    std::unique_ptr<IRadioCardStyle> m_style;
    uintptr_t m_style_tag{0};
    Fn<void(int)> m_on_select{nullptr};
};

struct RadioCardProps {
    int selected_value{0};
    int value{0};
    std::string label{""};
    std::string icon_text{""};
    Fn<void(PaintContext&, Rect, Color)> icon_painter{nullptr};
    bool disabled{false};
    float tile_width{84.0f};
    float tile_height{68.0f};
    float corner_radius{8.0f};
    float font_size{13.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    Fn<void(int)> on_change{nullptr};
    StyleFactory<IRadioCardStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

class RadioCard : public FluentMixin<RadioCard, RenderRadioCard> {
public:
    RadioCard() = default;
    explicit RadioCard(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.selected_value, selected_value, int) ///< 当前选中的整数选项值
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.value, value, int) ///< 当前数值或单选项对应的整数值
    KTUI_FLUENT_PROP(RadioCard, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(RadioCard, m_props.icon_text, icon_text, std::string) ///< 显示在控件或图卡内的文字图标
    KTUI_FLUENT_PROP(RadioCard, m_props.icon_painter, icon_painter, Fn<void(PaintContext&, Rect, Color)>) ///< 自定义矢量图标绘制回调
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.tile_width, tile_width, float) ///< 视觉单选图卡宽度
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.tile_height, tile_height, float) ///< 视觉单选图卡高度
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCard, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(RadioCard, m_props.on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IRadioCardStyle> && std::default_initializable<ConcreteStyle>
    RadioCard& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IRadioCardStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderRadioCard::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IRadioCardStyle> && std::default_initializable<ConcreteStyle>
    RadioCard&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IRadioCardStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    RadioCard& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IRadioCardStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderRadioCard::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IRadioCardStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    RadioCard&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    RadioCard& tile_size(float w, float h) & noexcept { ///< 同时设置视觉单选图卡的宽度与高度
        m_props.tile_width = w;
        m_props.tile_height = h;
        return *this;
    }
    RadioCard&& tile_size(float w, float h) && noexcept {
        m_props.tile_width = w;
        m_props.tile_height = h;
        return std::move(*this);
    }

    RadioCard& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    RadioCard&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    RadioCardProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderRadioCard>& node, Property<int>& prop, BindingGroup& bg) {
    node->set_checked(prop.get() == node->value(), false);
    std::weak_ptr<RenderRadioCard> weak = node;
    bg.subscribe(prop, [weak](int cur) {
        if (auto n = weak.lock()) n->set_checked(cur == n->value(), true);
    });
    auto prev = node->on_select_handler();
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->set_on_select([prev = std::move(prev), p, alive](int val) {
        if (auto ag = alive.lock(); ag && *ag) { p->set(val); }
        if (prev) prev(val);
    });
}

class RadioCardWidget : public Widget {
public:
    explicit RadioCardWidget(const RadioCardProps& desc) : m_desc(desc) {}
    explicit RadioCardWidget(RadioCardProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~RadioCardWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderRadioCard>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        apply_desc_to_node(node, false);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rc = std::static_pointer_cast<RenderRadioCard>(node)) {
            if (m_desc.style_factory && rc->style_tag() != m_desc.style_tag) {
                rc->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            apply_desc_to_node(rc, true);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderRadioCard>& node, bool animate) {
        node->set_value(m_desc.value);
        if (node->m_declared_selection.update({m_desc.value, m_desc.selected_value})) {
            node->set_checked(m_desc.selected_value == m_desc.value, animate);
        }
        node->set_label(m_desc.label);
        node->set_icon_text(m_desc.icon_text);
        node->set_icon_painter(m_desc.icon_painter);
        node->set_disabled(m_desc.disabled);
        node->set_tile_size(m_desc.tile_width, m_desc.tile_height);
        node->set_corner_radius(m_desc.corner_radius);
        node->set_font_size(m_desc.font_size);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_on_select(m_desc.on_change);
    }

    RadioCardProps m_desc;
};

inline RadioCard::operator WidgetPtr() const& {
    return finalize_widget(make_widget<RadioCardWidget>(m_props));
}
inline RadioCard::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<RadioCardWidget>(std::move(m_props)));
}

class RadioCardGroup {
public:
    RadioCardGroup() = default;
    RadioCardGroup(std::initializer_list<RadioCardOption> opts) : m_options(opts) {}
    explicit RadioCardGroup(std::vector<RadioCardOption> opts) : m_options(std::move(opts)) {}

    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_selected_value, selected_value, int) ///< 当前选中的整数选项值
    KTUI_FLUENT_PROP(RadioCardGroup, m_options, options, std::vector<RadioCardOption>) ///< 单选选项列表
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_spacing, spacing, float) ///< 相邻子控件间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_tile_width, tile_width, float) ///< 视觉单选图卡宽度
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_tile_height, tile_height, float) ///< 视觉单选图卡高度
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_corner_radius, corner_radius, float) ///< 统一圆角半径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(RadioCardGroup, m_font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(RadioCardGroup, m_on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调

    RadioCardGroup& tile_size(float w, float h) & noexcept { ///< 同时设置视觉单选图卡的宽度与高度
        m_tile_width = w;
        m_tile_height = h;
        return *this;
    }
    RadioCardGroup&& tile_size(float w, float h) && noexcept {
        m_tile_width = w;
        m_tile_height = h;
        return std::move(*this);
    }

    RadioCardGroup& options(std::initializer_list<RadioCardOption> opts) & { ///< 设置单选选项集合
        m_options.assign(opts.begin(), opts.end());
        return *this;
    }
    RadioCardGroup&& options(std::initializer_list<RadioCardOption> opts) && {
        m_options.assign(opts.begin(), opts.end());
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(Property<int>& prop) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return *this;
    }
    RadioCardGroup&& bind_two_way(Property<int>& prop) && noexcept {
        m_raw_prop = &prop;
        m_shared_prop.reset();
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(std::shared_ptr<Property<int>> prop) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return *this;
    }
    RadioCardGroup&& bind_two_way(std::shared_ptr<Property<int>> prop) && noexcept {
        m_shared_prop = std::move(prop);
        m_raw_prop = nullptr;
        return std::move(*this);
    }

    RadioCardGroup& bind_two_way(const State<int>& state) & noexcept { ///< 与 State<T> / Property<T> 建立双向数据绑定
        return bind_two_way(state.shared());
    }
    RadioCardGroup&& bind_two_way(const State<int>& state) && noexcept {
        return std::move(*this).bind_two_way(state.shared());
    }

    operator WidgetPtr() const {
        std::vector<WidgetPtr> items;
        items.reserve(m_options.size());
        const int cur_val = m_shared_prop ? m_shared_prop->get() : (m_raw_prop ? m_raw_prop->get() : m_selected_value);
        for (const auto& opt : m_options) {
            auto rc = RadioCard(opt.label())
                .selected_value(cur_val)
                .value(opt.value())
                .icon_text(opt.icon_text())
                .icon_painter(opt.icon_painter())
                .disabled(opt.disabled())
                .tile_size(m_tile_width, m_tile_height)
                .corner_radius(m_corner_radius)
                .font_size(m_font_size)
                .on_change(m_on_change);
            if (m_shared_prop) {
                rc.bind_two_way(m_shared_prop);
            } else if (m_raw_prop) {
                rc.bind_two_way(*m_raw_prop);
            }
            items.push_back(std::move(rc));
        }
        return HStack(std::move(items))
            .align(AlignItems::Center)
            .spacing(m_spacing);
    }

private:
    int m_selected_value{0};
    std::vector<RadioCardOption> m_options{};
    float m_spacing{12.0f};
    float m_tile_width{84.0f};
    float m_tile_height{68.0f};
    float m_corner_radius{8.0f};
    float m_font_size{13.0f};
    Fn<void(int)> m_on_change{nullptr};
    Property<int>* m_raw_prop{nullptr};
    std::shared_ptr<Property<int>> m_shared_prop{};
};

} // namespace ktui
