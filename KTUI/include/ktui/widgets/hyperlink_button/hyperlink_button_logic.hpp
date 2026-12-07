#pragma once

#include "hyperlink_button_data.hpp"
#include "hyperlink_button_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace ktui {

// ==============================================================================
// RenderHyperlinkButton (Logic Layer)
// 职责：管理 WinUI 3 HyperlinkButton 的交互状态机、指针与键盘激活、URI 导航与无障碍 Link 语义
// ==============================================================================
class RenderHyperlinkButton : public RenderBox, public StyleHost {
public:
    RenderHyperlinkButton()
        : m_style(StyleRegistry::create<IHyperlinkButtonStyle, FluentHyperlinkButtonStyle>()) {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;
        setup_behavior();
    }

    ~RenderHyperlinkButton() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IHyperlinkButtonStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IHyperlinkButtonStyle, FluentHyperlinkButtonStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IHyperlinkButtonStyle> && std::default_initializable<ConcreteStyle>
    void set_style() {
        set_style(std::make_unique<ConcreteStyle>(), style_type_tag<ConcreteStyle>());
    }

    [[nodiscard]] IHyperlinkButtonStyle* style() const noexcept { return m_style.get(); }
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

    [[nodiscard]] const HyperlinkButtonData& data() const noexcept { return m_data; }
    [[nodiscard]] const HyperlinkButtonInteractiveState& state() const noexcept { return m_state; }
    [[nodiscard]] const HyperlinkButtonStyleConfig& style_config() const noexcept { return m_style_config; }

    [[nodiscard]] const std::string& text() const noexcept { return m_data.text; }
    void set_text(std::string text) {
        if (m_data.text != text) {
            m_data.text = std::move(text);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& navigate_uri() const noexcept { return m_data.navigate_uri; }
    void set_navigate_uri(std::string uri) {
        if (m_data.navigate_uri != uri) {
            m_data.navigate_uri = std::move(uri);
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& icon() const noexcept { return m_data.icon; }
    void set_icon(std::string icon) {
        if (m_data.icon != icon) {
            m_data.icon = std::move(icon);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_path() const noexcept { return m_data.svg_path; }
    void set_svg_path(std::string path) {
        if (m_data.svg_path != path) {
            m_data.svg_path = std::move(path);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_xml() const noexcept { return m_data.svg_xml; }
    void set_svg_xml(std::string xml) {
        if (m_data.svg_xml != xml) {
            m_data.svg_xml = std::move(xml);
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::string& svg_file() const noexcept { return m_data.svg_file; }
    void set_svg_file(std::string file) {
        if (m_data.svg_file != file) {
            m_data.svg_file = std::move(file);
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child);
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child_box; }

    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    void set_disabled(bool disabled);

    void set_focusable(bool f) { m_data.focusable = f; is_focusable = f; }

    [[nodiscard]] bool visited() const noexcept { return m_state.is_visited; }
    void set_visited(bool v) {
        if (m_data.visited != v || m_state.is_visited != v) {
            m_data.visited = v;
            m_state.is_visited = v;
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool track_visited() const noexcept { return m_data.track_visited; }
    void set_track_visited(bool track) noexcept { m_data.track_visited = track; }

    [[nodiscard]] ButtonSize size_mode() const noexcept { return m_style_config.size; }
    void set_size_mode(ButtonSize s) {
        if (m_style_config.size != s) {
            m_style_config.size = s;
            mark_needs_layout();
        }
    }

    [[nodiscard]] HyperlinkUnderline underline_mode() const noexcept { return m_style_config.underline; }
    void set_underline_mode(HyperlinkUnderline u) {
        if (m_style_config.underline != u) {
            m_style_config.underline = u;
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool svg_preserve_color() const noexcept { return m_style_config.svg_preserve_color; }
    void set_svg_preserve_color(bool preserve) {
        if (m_style_config.svg_preserve_color != preserve) {
            m_style_config.svg_preserve_color = preserve;
            mark_needs_paint();
        }
    }

    [[nodiscard]] float image_size() const noexcept { return m_style_config.image_size; }
    void set_image_size(float sz) {
        const float clamped = (sz > 0.0f) ? sz : 0.0f;
        if (std::abs(m_style_config.image_size - clamped) > 0.001f) {
            m_style_config.image_size = clamped;
            mark_needs_layout();
        }
    }

    [[nodiscard]] ButtonIconPlacement icon_placement() const noexcept { return m_style_config.icon_placement; }
    void set_icon_placement(ButtonIconPlacement placement) {
        if (m_style_config.icon_placement != placement) {
            m_style_config.icon_placement = placement;
            mark_needs_layout();
        }
    }

    [[nodiscard]] float custom_icon_gap() const noexcept { return m_style_config.icon_gap; }
    void set_icon_gap(float gap) {
        if (std::abs(m_style_config.icon_gap - gap) > 0.001f) {
            m_style_config.icon_gap = gap;
            mark_needs_layout();
        }
    }

    [[nodiscard]] bool text_wrap() const noexcept { return m_style_config.text_wrap; }
    void set_text_wrap(bool wrap) {
        if (m_style_config.text_wrap != wrap) {
            m_style_config.text_wrap = wrap;
            mark_needs_layout();
        }
    }

    [[nodiscard]] float max_width() const noexcept { return m_style_config.max_width; }
    void set_max_width(float max_w) {
        if (std::abs(m_style_config.max_width - max_w) > 0.001f) {
            m_style_config.max_width = max_w;
            mark_needs_layout();
        }
    }

    void set_pointer_reveal_enabled(std::optional<bool> enabled) {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(enabled)) {
                dispatch_style_event(HyperlinkButtonStyleEvent{HyperlinkButtonStyleEvent::Kind::StateReset});
            }
            mark_needs_paint();
        }
    }

    void set_tactile_press(bool enabled, float press_scale = 0.97f, float tilt_shift = 2.0f) {
        m_style_config.tactile_press = enabled;
        m_style_config.tactile_press_scale = press_scale;
        m_style_config.tactile_tilt_shift = tilt_shift;
        mark_needs_paint();
    }

    void apply_custom_overrides(std::optional<Color> bg,
                                std::optional<Color> hover,
                                std::optional<Color> active,
                                std::optional<Color> txt,
                                std::optional<Color> hover_txt,
                                std::optional<Color> pressed_txt,
                                std::optional<Color> visited_txt,
                                std::optional<Color> border,
                                std::optional<float> h,
                                std::optional<float> radius,
                                std::optional<EdgeInsets> pad,
                                std::optional<float> font_sz,
                                float border_w,
                                bool border_w_explicit);

    [[nodiscard]] ResolvedHyperlinkButtonStyle resolve_current_style() const;

    [[nodiscard]] float surface_corner_radius() const noexcept override {
        return m_style ? m_style->surface_corner_radius(m_style_config, m_state, ThemeContext::current()) : 4.0f;
    }

    void perform_layout() override;
    void paint(PaintContext& context) override;

    bool hit_test(HitTestResult& result, PointF position) override {
        if (bounds().contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void set_click_handler(Fn<void()> cb) { m_on_click = std::move(cb); }
    void set_navigate_handler(Fn<void(const std::string&)> cb) { m_on_navigate = std::move(cb); }
    void set_suppress_os_navigation(bool suppress) noexcept { m_suppress_os_navigation = suppress; }

    void trigger_activate();

    // 校验 URI 是否为安全的外部/系统激活协议 (http/https/mailto/ms-settings/ms-windows-store)
    [[nodiscard]] static bool is_safe_system_uri(const std::string& uri) noexcept;
    static bool launch_system_uri(const std::string& uri);

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_state.is_disabled;
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Link;
        out.name = !m_data.text.empty() ? m_data.text
                 : (!m_data.navigate_uri.empty() ? m_data.navigate_uri : m_data.icon);
        out.value = m_data.navigate_uri;
        if (m_state.is_disabled) out.state |= A11yState_Disabled;
    }

private:
    void setup_behavior();
    void dispatch_style_event(const HyperlinkButtonStyleEvent& ev);

    HyperlinkButtonData m_data;
    HyperlinkButtonInteractiveState m_state;
    HyperlinkButtonStyleConfig m_style_config;
    std::unique_ptr<IHyperlinkButtonStyle> m_style;
    uintptr_t m_style_tag{0};
    std::shared_ptr<RenderBox> m_child_box;

    TapGestureRecognizer m_tap_recognizer;
    bool m_arena_tap_active{false};
    bool m_suppress_os_navigation{false};

    Fn<void()> m_on_click;
    Fn<void(const std::string&)> m_on_navigate;
};

// HyperlinkButton 声明式描述结构体
struct HyperlinkButtonProps {
    std::string text{""};
    std::string navigate_uri{""};
    std::string icon{""};
    std::string svg_path{""};
    std::string svg_xml{""};
    std::string svg_file{""};
    ButtonSize size{ButtonSize::Normal};
    HyperlinkUnderline underline{HyperlinkUnderline::OnHover};
    float height{-1.0f};
    float corner_radius{-1.0f};
    EdgeInsets padding{-1.0f, -1.0f, -1.0f, -1.0f};
    Color background_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color hover_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color active_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color text_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color hover_text_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color pressed_text_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color visited_text_color{-1.0f, -1.0f, -1.0f, -1.0f};
    Color border_color{-1.0f, -1.0f, -1.0f, -1.0f};
    float border_width{0.0f};
    bool border_width_explicit{false};
    float font_size{-1.0f};
    Fn<void()> on_click{nullptr};
    Fn<void(const std::string&)> on_navigate{nullptr};
    bool disabled{false};
    bool focusable{true};
    bool visited{false};
    bool track_visited{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};
    float tactile_press_scale{0.97f};
    float tactile_tilt_shift{2.0f};
    bool svg_preserve_color{false};
    float image_size{0.0f};
    ButtonIconPlacement icon_placement{ButtonIconPlacement::Leading};
    float icon_gap{-1.0f};
    bool text_wrap{false};
    float max_width{-1.0f};
    WidgetPtr child{nullptr};
    StyleFactory<IHyperlinkButtonStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

// WinUI 3 风格声明式流式超链接按钮 (HyperlinkButton)
class HyperlinkButton : public FluentMixin<HyperlinkButton, RenderHyperlinkButton> {
public:
    HyperlinkButton() = default;
    explicit HyperlinkButton(std::string text) { m_props.text = std::move(text); }
    HyperlinkButton(std::string text, std::string navigate_uri) {
        m_props.text = std::move(text);
        m_props.navigate_uri = std::move(navigate_uri);
    }

    KTUI_FLUENT_PROP(HyperlinkButton, m_props.text, text, std::string) ///< 显示的超链接文本内容
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.navigate_uri, navigate_uri, std::string) ///< 点击后导航的目标 URI（等价于 WinUI 3 NavigateUri）
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.navigate_uri, uri, std::string) ///< navigate_uri 简写别名
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.icon, icon, std::string) ///< 可选字符图标
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.svg_path, svg_path, std::string) ///< 可选 SVG Path 矢量图标
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.svg_xml, svg_xml, std::string) ///< 可选完整 SVG XML 图标
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.svg_file, svg_file, std::string) ///< 可选 SVG 文件图标路径
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.svg_preserve_color, svg_preserve_color, bool) ///< 是否保留 SVG 原始多色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.image_size, image_size, float) ///< 内置图标尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.icon_placement, icon_placement, ButtonIconPlacement) ///< 图标相对文字方位
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.icon_gap, icon_gap, float) ///< 图标与文本间距
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.size, size, ButtonSize) ///< 预设尺寸规格
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.underline, underline, HyperlinkUnderline) ///< 下划线显示策略（默认悬停时显示）
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.corner_radius, corner_radius, float) ///< 圆角半径（默认 4px）
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.background_color, background_color, Color) ///< 静息态背景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.hover_color, hover_color, Color) ///< 悬停态 Subtle 背景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.active_color, active_color, Color) ///< 按压态 Subtle 背景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.text_color, text_color, Color) ///< 默认链接文字前景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.hover_text_color, hover_text_color, Color) ///< 悬停态文字前景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.pressed_text_color, pressed_text_color, Color) ///< 按压态文字前景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.visited_text_color, visited_text_color, Color) ///< 已访问态文字前景色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.border_color, border_color, Color) ///< 边框颜色
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.on_click, on_click, Fn<void()>) ///< 点击或键盘激活时触发的回调
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.on_navigate, on_navigate, Fn<void(const std::string&)>) ///< 自定义 URI 跳转拦截回调（设置后替代系统默认打开）
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.disabled, disabled, bool) ///< 是否禁用控件
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.focusable, focusable, bool) ///< 是否允许获取焦点
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.visited, visited, bool) ///< 是否标记为已访问态
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.track_visited, track_visited, bool) ///< 点击激活后是否自动标记为已访问
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.tactile_press, tactile_press, bool) ///< 是否启用触感按压弹簧微动效
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.tactile_press_scale, tactile_press_scale, float)
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.tactile_tilt_shift, tactile_tilt_shift, float)
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.text_wrap, text_wrap, bool) ///< 长文本自动换行
    KTUI_FLUENT_PROP_NOEXCEPT(HyperlinkButton, m_props.max_width, max_width, float) ///< 最大宽度约束
    KTUI_FLUENT_PROP(HyperlinkButton, m_props.child, child, WidgetPtr) ///< 嵌套自定义子控件

    HyperlinkButton& border_width(float w) & noexcept {
        m_props.border_width = w;
        m_props.border_width_explicit = true;
        return *this;
    }
    HyperlinkButton&& border_width(float w) && noexcept {
        m_props.border_width = w;
        m_props.border_width_explicit = true;
        return std::move(*this);
    }

    HyperlinkButton& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; }
    HyperlinkButton&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    HyperlinkButton& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; }
    HyperlinkButton&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    HyperlinkButton& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; }
    HyperlinkButton&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }
    HyperlinkButton& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; }
    HyperlinkButton&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    HyperlinkButton& pointer_reveal(bool enabled) & noexcept { m_props.enable_pointer_reveal = enabled; return *this; }
    HyperlinkButton&& pointer_reveal(bool enabled) && noexcept { m_props.enable_pointer_reveal = enabled; return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IHyperlinkButtonStyle> && std::default_initializable<ConcreteStyle>
    HyperlinkButton& style() & {
        m_props.style_factory = []() -> std::unique_ptr<IHyperlinkButtonStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderHyperlinkButton::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IHyperlinkButtonStyle> && std::default_initializable<ConcreteStyle>
    HyperlinkButton&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IHyperlinkButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    HyperlinkButton& style(ConcreteStyle&& prototype) & {
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IHyperlinkButtonStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderHyperlinkButton::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IHyperlinkButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    HyperlinkButton&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    HyperlinkButton& style_factory(StyleFactory<IHyperlinkButtonStyle> factory) & {
        m_props.style_factory = std::move(factory);
        m_props.style_tag = RenderHyperlinkButton::next_instance_style_tag();
        return *this;
    }
    HyperlinkButton&& style_factory(StyleFactory<IHyperlinkButtonStyle> factory) && {
        style_factory(std::move(factory));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    HyperlinkButtonProps m_props;
};

// HyperlinkButtonWidget 声明式包装组件
class HyperlinkButtonWidget : public Widget {
public:
    explicit HyperlinkButtonWidget(const HyperlinkButtonProps& desc) : m_desc(desc) {}
    explicit HyperlinkButtonWidget(HyperlinkButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~HyperlinkButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderHyperlinkButton>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) {
            m_desc.child->set_render_node(cb);
        }
        node->set_child_box(std::move(cb));
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto btn = std::static_pointer_cast<RenderHyperlinkButton>(node)) {
            if (m_desc.style_factory && btn->style_tag() != m_desc.style_tag) {
                btn->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            reconcile_single_child(
                m_desc.child, *btn,
                [](const RenderHyperlinkButton& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderHyperlinkButton& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
            apply_desc_to_node(btn);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const HyperlinkButtonProps& desc() const noexcept { return m_desc; }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderHyperlinkButton>& node) {
        node->set_text(m_desc.text);
        node->set_navigate_uri(m_desc.navigate_uri);
        node->set_icon(m_desc.icon);
        node->set_svg_path(m_desc.svg_path);
        node->set_svg_xml(m_desc.svg_xml);
        node->set_svg_file(m_desc.svg_file);
        node->set_svg_preserve_color(m_desc.svg_preserve_color);
        node->set_image_size(m_desc.image_size);
        node->set_icon_placement(m_desc.icon_placement);
        node->set_icon_gap(m_desc.icon_gap);
        node->set_text_wrap(m_desc.text_wrap);
        node->set_max_width(m_desc.max_width);
        node->set_size_mode(m_desc.size);
        node->set_underline_mode(m_desc.underline);
        node->set_disabled(m_desc.disabled);
        node->set_focusable(m_desc.focusable);
        node->set_visited(m_desc.visited);
        node->set_track_visited(m_desc.track_visited);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_tactile_press(m_desc.tactile_press, m_desc.tactile_press_scale, m_desc.tactile_tilt_shift);

        auto opt_color = [](Color c) -> std::optional<Color> {
            return (c.r >= 0.0f) ? std::optional<Color>(c) : std::nullopt;
        };
        auto opt_float = [](float v, float min_v) -> std::optional<float> {
            return (v >= min_v) ? std::optional<float>(v) : std::nullopt;
        };
        std::optional<EdgeInsets> opt_pad;
        if (m_desc.padding.left >= 0.0f) opt_pad = m_desc.padding;

        node->apply_custom_overrides(
            opt_color(m_desc.background_color),
            opt_color(m_desc.hover_color),
            opt_color(m_desc.active_color),
            opt_color(m_desc.text_color),
            opt_color(m_desc.hover_text_color),
            opt_color(m_desc.pressed_text_color),
            opt_color(m_desc.visited_text_color),
            opt_color(m_desc.border_color),
            opt_float(m_desc.height, 0.01f),
            opt_float(m_desc.corner_radius, 0.0f),
            opt_pad,
            opt_float(m_desc.font_size, 0.01f),
            m_desc.border_width,
            m_desc.border_width_explicit);

        node->set_click_handler(m_desc.on_click);
        node->set_navigate_handler(m_desc.on_navigate);
    }

    HyperlinkButtonProps m_desc;
};

inline HyperlinkButton::operator WidgetPtr() const& {
    return finalize_widget(make_widget<HyperlinkButtonWidget>(m_props));
}
inline HyperlinkButton::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<HyperlinkButtonWidget>(std::move(m_props)));
}

} // namespace ktui
