#pragma once

#include "dropdown_button_data.hpp"
#include "dropdown_button_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>

namespace ktui {

// =============================================================================
// 1. RenderDropDownButton (Logic Layer)
// =============================================================================
class RenderDropDownButton : public RenderBox {
public:
    RenderDropDownButton()
        : m_style(StyleRegistry::create<IDropDownButtonStyle, FluentDropDownButtonStyle>()) {
        m_btn = make_render_node<RenderButton>();
        m_btn->set_variant(ButtonVariant::Standard);
        m_btn->set_custom_padding(m_style->content_padding(false));
        m_btn->set_click_handler([this]() { open_menu(); });
        append_child(m_btn.get());
    }

    ~RenderDropDownButton() override {
        invalidate_alive_token();
        m_popup.close();
        if (m_btn) {
            m_btn->set_click_handler(nullptr);
            if (m_btn->parent() == this) {
                remove_child(m_btn.get());
            }
        }
    }

    void set_style(std::unique_ptr<IDropDownButtonStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IDropDownButtonStyle, FluentDropDownButtonStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        update_content_padding();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IDropDownButtonStyle* style() const noexcept { return m_style.get(); }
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
        m_popup.close();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_props(std::string text, std::string svg_path, std::vector<MenuFlyoutItem> items, bool disabled);

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) m_popup.close();
            if (m_btn) m_btn->set_disabled(disabled);
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool disabled() const noexcept { return m_disabled; }

    void set_text(std::string text) {
        if (m_btn) {
            m_btn->set_text(std::move(text));
            update_content_padding();
            mark_needs_layout();
        }
    }

    void set_variant(ButtonVariant v) {
        if (m_btn) {
            m_btn->set_variant(v);
            mark_needs_paint();
        }
    }

    void set_items(std::vector<MenuFlyoutItem> items) { m_items = std::move(items); }
    void set_items_builder(Fn<std::vector<MenuFlyoutItem>()> builder) { m_items_builder = std::move(builder); }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_btn) {
            m_btn->set_child_box(std::move(child));
            update_content_padding();
            mark_needs_layout();
        }
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept {
        static const std::shared_ptr<RenderBox> kNull;
        return m_btn ? m_btn->child_box() : kNull;
    }

    [[nodiscard]] const std::shared_ptr<RenderButton>& button() const noexcept { return m_btn; }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_btn ? m_btn->text() : std::string{};
        if (m_disabled) out.state |= A11yState_Disabled;
        if (m_menu_open) out.state |= A11yState_Expanded;
    }

private:
    void update_content_padding();
    void open_menu();

    std::unique_ptr<IDropDownButtonStyle> m_style;
    uintptr_t m_style_tag{0};
    std::shared_ptr<RenderButton> m_btn;
    std::vector<MenuFlyoutItem> m_items;
    Fn<std::vector<MenuFlyoutItem>()> m_items_builder{nullptr};
    bool m_disabled{false};
    bool m_menu_open{false};
    PopupHandle m_popup;
    std::chrono::steady_clock::time_point m_last_dismiss{};
};

struct DropDownButtonProps {
    std::string text{FrameworkStrings::current().action};
    std::string svg_path{""};
    std::vector<MenuFlyoutItem> items;
    bool disabled{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};

    ButtonVariant variant{ButtonVariant::Standard};
    ButtonSize size{ButtonSize::Normal};
    std::string svg_xml{""};
    std::string svg_file{""};
    bool svg_preserve_color{false};
    std::shared_ptr<ImageBuffer> image{};
    std::string image_src{""};
    float image_size{0.0f};
    float image_corner_radius{0.0f};
    ButtonIconPlacement icon_placement{ButtonIconPlacement::Leading};
    float icon_gap{-1.0f};
    Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};
    WidgetPtr child{nullptr};

    StyleFactory<IDropDownButtonStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

class DropDownButton : public FluentMixin<DropDownButton, RenderDropDownButton> {
public:
    DropDownButton() = default;
    explicit DropDownButton(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(DropDownButton, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP(DropDownButton, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(DropDownButton, m_props.items, items, std::vector<MenuFlyoutItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.tactile_press, tactile_press, bool) ///< 是否启用触感按压弹簧缩放与倾斜微动效
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.variant, variant, ButtonVariant) ///< 控件视觉外观变体枚举
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.size, size, ButtonSize) ///< 预设尺寸规格或控件宽高
    KTUI_FLUENT_PROP(DropDownButton, m_props.svg_xml, svg_xml, std::string) ///< 完整 SVG XML 字符串
    KTUI_FLUENT_PROP(DropDownButton, m_props.svg_file, svg_file, std::string) ///< SVG 矢量图标文件路径
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.svg_preserve_color, svg_preserve_color, bool) ///< 是否保留 SVG 原始多色不被主题覆盖
    KTUI_FLUENT_PROP(DropDownButton, m_props.image, image, std::shared_ptr<ImageBuffer>) ///< 已解码的内存图像缓冲区（ImageBuffer）
    KTUI_FLUENT_PROP(DropDownButton, m_props.image_src, image_src, std::string) ///< 图片文件路径或资源标识
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.image_size, image_size, float) ///< 按钮内配图显示尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.image_corner_radius, image_corner_radius, float) ///< 内部配图圆角半径
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.icon_placement, icon_placement, ButtonIconPlacement) ///< 图标相对按钮文字的排布方位（左/右/上/下）
    KTUI_FLUENT_PROP_NOEXCEPT(DropDownButton, m_props.icon_gap, icon_gap, float) ///< 图标与文本之间的像素间距
    KTUI_FLUENT_PROP(DropDownButton, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(DropDownButton, m_props.items_builder, items_builder, Fn<std::vector<MenuFlyoutItem>()>) ///< 弹出时动态生成菜单项列表的回调

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IDropDownButtonStyle> && std::default_initializable<ConcreteStyle>
    DropDownButton& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IDropDownButtonStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderDropDownButton::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IDropDownButtonStyle> && std::default_initializable<ConcreteStyle>
    DropDownButton&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IDropDownButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    DropDownButton& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IDropDownButtonStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderDropDownButton::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IDropDownButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    DropDownButton&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    DropDownButton& items(std::initializer_list<MenuFlyoutItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    DropDownButton&& items(std::initializer_list<MenuFlyoutItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }
    DropDownButton& pointer_reveal(bool enabled) & noexcept { m_props.enable_pointer_reveal = enabled; return *this; } ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
    DropDownButton&& pointer_reveal(bool enabled) && noexcept { m_props.enable_pointer_reveal = enabled; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    DropDownButtonProps m_props;
};

class DropDownButtonWidget : public Widget {
public:
    explicit DropDownButtonWidget(const DropDownButtonProps& desc) : m_desc(desc) {}
    explicit DropDownButtonWidget(DropDownButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~DropDownButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDropDownButton>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) {
            m_desc.child->set_render_node(cb);
        }
        node->set_child_box(std::move(cb));
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto b = std::static_pointer_cast<RenderDropDownButton>(node)) {
            if (m_desc.style_factory && b->style_tag() != m_desc.style_tag) {
                b->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            reconcile_single_child(
                m_desc.child, *b,
                [](const RenderDropDownButton& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderDropDownButton& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
            apply(b);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderDropDownButton>& node) {
        node->set_props(m_desc.text, m_desc.svg_path, m_desc.items, m_desc.disabled);
        node->set_items_builder(m_desc.items_builder);
        if (auto& btn = node->button()) {
            btn->set_variant(m_desc.variant);
            btn->set_size_mode(m_desc.size);
            btn->set_svg_xml(m_desc.svg_xml);
            btn->set_svg_file(m_desc.svg_file);
            btn->set_svg_preserve_color(m_desc.svg_preserve_color);
            if (m_desc.image) {
                btn->set_image(m_desc.image);
            } else if (!m_desc.image_src.empty()) {
                btn->set_image_src(m_desc.image_src);
            } else {
                btn->set_image(nullptr);
            }
            btn->set_image_size(m_desc.image_size);
            btn->set_image_corner_radius(m_desc.image_corner_radius);
            btn->set_icon_placement(m_desc.icon_placement);
            btn->set_icon_gap(m_desc.icon_gap);
            btn->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
            btn->set_tactile_press(m_desc.tactile_press);
        }
    }

    DropDownButtonProps m_desc;
};

inline DropDownButton::operator WidgetPtr() const& {
    return finalize_widget(make_widget<DropDownButtonWidget>(m_props));
}
inline DropDownButton::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<DropDownButtonWidget>(std::move(m_props)));
}

// =============================================================================
// 2. RenderSplitButton (Logic Layer)
// =============================================================================
class RenderSplitButton : public RenderBox {
public:
    RenderSplitButton()
        : m_style(StyleRegistry::create<ISplitButtonStyle, FluentSplitButtonStyle>()) {
        m_main_btn = make_render_node<RenderButton>();
        m_main_btn->set_corner_radii(4.0f, 0.0f, 0.0f, 4.0f);
        m_main_btn->set_border_width(0.0f);
        m_main_btn->set_click_handler([this]() {
            if (!m_disabled && m_on_click) m_on_click();
        });

        m_drop_btn = make_render_node<RenderButton>();
        m_drop_btn->set_corner_radii(0.0f, 4.0f, 4.0f, 0.0f);
        m_drop_btn->set_border_width(0.0f);
        m_drop_btn->set_custom_padding(EdgeInsets{0.0f, 0.0f, 0.0f, 0.0f});
        m_drop_btn->set_click_handler([this]() { open_menu(); });

        append_child(m_main_btn.get());
        append_child(m_drop_btn.get());

        on_pointer_down = [this](PointerEvent& e) {
            const float dw = m_style ? m_style->drop_width() : 30.0f;
            const float drop_w = (e.device_kind == PointerDeviceKind::Touch) ? std::max(dw, touch::kMinTargetSize) : dw;
            const float split_x = std::max(0.0f, size().x - drop_w);
            auto& target = (e.local_position.x >= split_x) ? m_drop_btn : m_main_btn;
            if (target && target->on_pointer_down) {
                PointerEvent child_e = e;
                child_e.local_position = e.local_position - target->offset();
                target->on_pointer_down(child_e);
            }
        };
        on_pointer_up = [this](PointerEvent& e) {
            const float dw = m_style ? m_style->drop_width() : 30.0f;
            const float drop_w = (e.device_kind == PointerDeviceKind::Touch) ? std::max(dw, touch::kMinTargetSize) : dw;
            const float split_x = std::max(0.0f, size().x - drop_w);
            auto& target = (e.local_position.x >= split_x) ? m_drop_btn : m_main_btn;
            if (target && target->on_pointer_up) {
                PointerEvent child_e = e;
                child_e.local_position = e.local_position - target->offset();
                target->on_pointer_up(child_e);
            }
        };
        on_pointer_cancel = [this](PointerEvent& e) {
            if (m_main_btn && m_main_btn->on_pointer_cancel) m_main_btn->on_pointer_cancel(e);
            if (m_drop_btn && m_drop_btn->on_pointer_cancel) m_drop_btn->on_pointer_cancel(e);
        };
    }

    ~RenderSplitButton() override {
        invalidate_alive_token();
        m_popup.close();
        if (m_main_btn) {
            m_main_btn->set_click_handler(nullptr);
            if (m_main_btn->parent() == this) remove_child(m_main_btn.get());
        }
        if (m_drop_btn) {
            m_drop_btn->set_click_handler(nullptr);
            if (m_drop_btn->parent() == this) remove_child(m_drop_btn.get());
        }
    }

    void set_style(std::unique_ptr<ISplitButtonStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<ISplitButtonStyle, FluentSplitButtonStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ISplitButtonStyle* style() const noexcept { return m_style.get(); }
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
        m_popup.close();
        RenderBox::on_unmounted();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_props(std::string text, std::string svg_path, bool accent,
                   std::vector<MenuFlyoutItem> items, bool disabled, Fn<void()> on_click);

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) m_popup.close();
            if (m_main_btn) m_main_btn->set_disabled(disabled);
            if (m_drop_btn) m_drop_btn->set_disabled(disabled);
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool disabled() const noexcept { return m_disabled; }

    void set_accent(bool accent) {
        if (m_accent != accent) {
            m_accent = accent;
            const ButtonVariant v = accent ? ButtonVariant::Accent : ButtonVariant::Standard;
            if (m_main_btn) m_main_btn->set_variant(v);
            if (m_drop_btn) m_drop_btn->set_variant(v);
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool accent() const noexcept { return m_accent; }

    void set_text(std::string text) {
        if (m_main_btn) {
            m_main_btn->set_text(std::move(text));
            mark_needs_layout();
        }
    }

    void set_items(std::vector<MenuFlyoutItem> items) { m_items = std::move(items); }
    void set_items_builder(Fn<std::vector<MenuFlyoutItem>()> builder) { m_items_builder = std::move(builder); }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_main_btn) {
            m_main_btn->set_child_box(std::move(child));
            mark_needs_layout();
        }
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept {
        static const std::shared_ptr<RenderBox> kNull;
        return m_main_btn ? m_main_btn->child_box() : kNull;
    }

    [[nodiscard]] const std::shared_ptr<RenderButton>& main_button() const noexcept { return m_main_btn; }
    [[nodiscard]] const std::shared_ptr<RenderButton>& drop_button() const noexcept { return m_drop_btn; }

    void perform_layout() override;
    void paint(PaintContext& ctx) override;
    bool hit_test_touch(HitTestResult& result, PointF position) override;
    void set_visual_polish(std::optional<bool> pointer_reveal, bool tactile_press);

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Button;
        out.name = m_main_btn ? m_main_btn->text() : std::string{};
        if (m_disabled) out.state |= A11yState_Disabled;
        if (m_menu_open) out.state |= A11yState_Expanded;
    }

private:
    void open_menu();

    std::unique_ptr<ISplitButtonStyle> m_style;
    uintptr_t m_style_tag{0};
    std::shared_ptr<RenderButton> m_main_btn;
    std::shared_ptr<RenderButton> m_drop_btn;
    bool m_accent{false};
    std::vector<MenuFlyoutItem> m_items;
    Fn<std::vector<MenuFlyoutItem>()> m_items_builder{nullptr};
    bool m_disabled{false};
    Fn<void()> m_on_click;
    bool m_menu_open{false};
    PopupHandle m_popup;
    std::chrono::steady_clock::time_point m_last_dismiss{};
};

struct SplitButtonProps {
    std::string text{FrameworkStrings::current().save};
    std::string svg_path{""};
    bool accent{false};
    std::vector<MenuFlyoutItem> items;
    bool disabled{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};
    Fn<void()> on_click{nullptr};

    ButtonSize size{ButtonSize::Normal};
    std::string svg_xml{""};
    std::string svg_file{""};
    bool svg_preserve_color{false};
    std::shared_ptr<ImageBuffer> image{};
    std::string image_src{""};
    float image_size{0.0f};
    float image_corner_radius{0.0f};
    ButtonIconPlacement icon_placement{ButtonIconPlacement::Leading};
    float icon_gap{-1.0f};
    Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};
    WidgetPtr child{nullptr};

    StyleFactory<ISplitButtonStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

class SplitButton : public FluentMixin<SplitButton, RenderSplitButton> {
public:
    SplitButton() = default;
    explicit SplitButton(std::string text) { m_props.text = std::move(text); }

    KTUI_FLUENT_PROP(SplitButton, m_props.text, text, std::string) ///< 显示或编辑的文本内容
    KTUI_FLUENT_PROP(SplitButton, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.accent, accent, bool) ///< 是否以主题强调色（Accent）样式渲染
    KTUI_FLUENT_PROP(SplitButton, m_props.items, items, std::vector<MenuFlyoutItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.tactile_press, tactile_press, bool) ///< 是否启用触感按压弹簧缩放与倾斜微动效
    KTUI_FLUENT_PROP(SplitButton, m_props.on_click, on_click, Fn<void()>) ///< 点击或键盘激活（Space/Enter）时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.size, size, ButtonSize) ///< 预设尺寸规格或控件宽高
    KTUI_FLUENT_PROP(SplitButton, m_props.svg_xml, svg_xml, std::string) ///< 完整 SVG XML 字符串
    KTUI_FLUENT_PROP(SplitButton, m_props.svg_file, svg_file, std::string) ///< SVG 矢量图标文件路径
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.svg_preserve_color, svg_preserve_color, bool) ///< 是否保留 SVG 原始多色不被主题覆盖
    KTUI_FLUENT_PROP(SplitButton, m_props.image, image, std::shared_ptr<ImageBuffer>) ///< 已解码的内存图像缓冲区（ImageBuffer）
    KTUI_FLUENT_PROP(SplitButton, m_props.image_src, image_src, std::string) ///< 图片文件路径或资源标识
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.image_size, image_size, float) ///< 按钮内配图显示尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.image_corner_radius, image_corner_radius, float) ///< 内部配图圆角半径
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.icon_placement, icon_placement, ButtonIconPlacement) ///< 图标相对按钮文字的排布方位（左/右/上/下）
    KTUI_FLUENT_PROP_NOEXCEPT(SplitButton, m_props.icon_gap, icon_gap, float) ///< 图标与文本之间的像素间距
    KTUI_FLUENT_PROP(SplitButton, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP(SplitButton, m_props.items_builder, items_builder, Fn<std::vector<MenuFlyoutItem>()>) ///< 弹出时动态生成菜单项列表的回调

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ISplitButtonStyle> && std::default_initializable<ConcreteStyle>
    SplitButton& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISplitButtonStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderSplitButton::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ISplitButtonStyle> && std::default_initializable<ConcreteStyle>
    SplitButton&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ISplitButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    SplitButton& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<ISplitButtonStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderSplitButton::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ISplitButtonStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    SplitButton&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    SplitButton& items(std::initializer_list<MenuFlyoutItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    SplitButton&& items(std::initializer_list<MenuFlyoutItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }
    SplitButton& pointer_reveal(bool enabled) & noexcept { m_props.enable_pointer_reveal = enabled; return *this; } ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
    SplitButton&& pointer_reveal(bool enabled) && noexcept { m_props.enable_pointer_reveal = enabled; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SplitButtonProps m_props;
};

class SplitButtonWidget : public Widget {
public:
    explicit SplitButtonWidget(const SplitButtonProps& desc) : m_desc(desc) {}
    explicit SplitButtonWidget(SplitButtonProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SplitButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSplitButton>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) {
            m_desc.child->set_render_node(cb);
        }
        node->set_child_box(std::move(cb));
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto b = std::static_pointer_cast<RenderSplitButton>(node)) {
            if (m_desc.style_factory && b->style_tag() != m_desc.style_tag) {
                b->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            reconcile_single_child(
                m_desc.child, *b,
                [](const RenderSplitButton& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderSplitButton& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
            apply(b);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderSplitButton>& node) {
        node->set_props(m_desc.text, m_desc.svg_path, m_desc.accent,
                        m_desc.items, m_desc.disabled, m_desc.on_click);
        node->set_items_builder(m_desc.items_builder);
        if (auto& main_btn = node->main_button()) {
            main_btn->set_size_mode(m_desc.size);
            main_btn->set_svg_xml(m_desc.svg_xml);
            main_btn->set_svg_file(m_desc.svg_file);
            main_btn->set_svg_preserve_color(m_desc.svg_preserve_color);
            if (m_desc.image) {
                main_btn->set_image(m_desc.image);
            } else if (!m_desc.image_src.empty()) {
                main_btn->set_image_src(m_desc.image_src);
            } else {
                main_btn->set_image(nullptr);
            }
            main_btn->set_image_size(m_desc.image_size);
            main_btn->set_image_corner_radius(m_desc.image_corner_radius);
            main_btn->set_icon_placement(m_desc.icon_placement);
            main_btn->set_icon_gap(m_desc.icon_gap);
        }
        if (auto& drop_btn = node->drop_button()) {
            drop_btn->set_size_mode(m_desc.size);
        }
        node->set_visual_polish(m_desc.enable_pointer_reveal, m_desc.tactile_press);
    }

    SplitButtonProps m_desc;
};

inline SplitButton::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SplitButtonWidget>(m_props));
}
inline SplitButton::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SplitButtonWidget>(std::move(m_props)));
}

} // namespace ktui
