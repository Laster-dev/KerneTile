#pragma once

#include "dropdown_button_data.hpp"
#include "dropdown_button_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {


// =============================================================================
// 1. WinUI 3 DropDownButton (复用真实 RenderButton + 右侧下拉箭头)
// =============================================================================
class RenderDropDownButton : public RenderBox {
public:
    RenderDropDownButton() noexcept {
        m_btn = make_render_node<RenderButton>();
        m_btn->set_variant(ButtonVariant::Standard);
        m_btn->set_custom_padding(EdgeInsets{5.0f, 28.0f, 5.0f, 12.0f});
        m_btn->set_click_handler([this]() { open_menu(); });
        append_child(m_btn.get());
    }

    ~RenderDropDownButton() override {
        if (m_btn && m_btn->parent() == this) {
            remove_child(m_btn.get());
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_props(std::string text, std::string svg_path, std::vector<MenuFlyoutItem> items, bool disabled);

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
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

    void set_items(std::vector<MenuFlyoutItem> items) {
        m_items = std::move(items);
    }

    void set_items_builder(Fn<std::vector<MenuFlyoutItem>()> builder) {
        m_items_builder = std::move(builder);
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_btn) {
            m_btn->set_child_box(std::move(child));
            update_content_padding();
            mark_needs_layout();
        }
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

    std::shared_ptr<RenderButton> m_btn;
    std::vector<MenuFlyoutItem> m_items;
    Fn<std::vector<MenuFlyoutItem>()> m_items_builder{nullptr};
    bool m_disabled{false};
    bool m_menu_open{false};
    std::chrono::steady_clock::time_point m_last_dismiss;
};

struct DropDownButton : BindableMixin<DropDownButton, RenderDropDownButton> {
    std::string text{FrameworkStrings::current().action};
    std::string svg_path{""};
    std::vector<MenuFlyoutItem> items;
    bool disabled{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};

    // 精修扩展（保持原有指定初始化器 100% 向后兼容）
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
    WidgetPtr child{nullptr};
    Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

class DropDownButtonWidget : public Widget {
public:
    explicit DropDownButtonWidget(const DropDownButton& desc) : m_desc(desc) {}
    explicit DropDownButtonWidget(DropDownButton&& desc) noexcept : m_desc(std::move(desc)) {}
    ~DropDownButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDropDownButton>();
        m_child_render_box = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && m_child_render_box) {
            m_desc.child->set_render_node(m_child_render_box);
        }
        node->set_child_box(m_child_render_box);
        apply(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto b = std::static_pointer_cast<RenderDropDownButton>(node)) {
            if (m_desc.child) {
                if (!m_child_render_box) {
                    m_child_render_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_child_render_box);
                    b->set_child_box(m_child_render_box);
                } else {
                    m_desc.child->update_render_node(m_child_render_box);
                }
            } else if (m_child_render_box) {
                m_child_render_box = nullptr;
                b->set_child_box(nullptr);
            }
            apply(b);
        }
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

    DropDownButton m_desc;
    std::shared_ptr<RenderBox> m_child_render_box{nullptr};
};

inline DropDownButton::operator WidgetPtr() const& {
    return make_widget<DropDownButtonWidget>(*this);
}
inline DropDownButton::operator WidgetPtr() && {
    return make_widget<DropDownButtonWidget>(std::move(*this));
}

// =============================================================================
// 2. WinUI 3 SplitButton (复用真实 RenderButton + 完整涟漪 + 一体化外框与中间竖分隔线)
// =============================================================================
class RenderSplitButton : public RenderBox {
public:
    RenderSplitButton() noexcept {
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

        // 兼容直接向 RenderSplitButton 派发指针事件的调用方，按点击区域转发给对应子 RenderButton
        on_pointer_down = [this](PointerEvent& e) {
            float drop_w = (e.device_kind == PointerDeviceKind::Touch) ? std::max(kDropW, touch::kMinTargetSize) : kDropW;
            float split_x = std::max(0.0f, size().x - drop_w);
            auto& target = (e.local_position.x >= split_x) ? m_drop_btn : m_main_btn;
            if (target && target->on_pointer_down) {
                PointerEvent child_e = e;
                child_e.local_position = e.local_position - target->offset();
                target->on_pointer_down(child_e);
            }
        };
        on_pointer_up = [this](PointerEvent& e) {
            float drop_w = (e.device_kind == PointerDeviceKind::Touch) ? std::max(kDropW, touch::kMinTargetSize) : kDropW;
            float split_x = std::max(0.0f, size().x - drop_w);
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
        if (m_main_btn && m_main_btn->parent() == this) remove_child(m_main_btn.get());
        if (m_drop_btn && m_drop_btn->parent() == this) remove_child(m_drop_btn.get());
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_props(std::string text, std::string svg_path, bool accent,
                   std::vector<MenuFlyoutItem> items, bool disabled, Fn<void()> on_click);

    void set_disabled(bool disabled) {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (m_main_btn) m_main_btn->set_disabled(disabled);
            if (m_drop_btn) m_drop_btn->set_disabled(disabled);
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool disabled() const noexcept { return m_disabled; }

    void set_accent(bool accent) {
        if (m_accent != accent) {
            m_accent = accent;
            ButtonVariant v = accent ? ButtonVariant::Accent : ButtonVariant::Standard;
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

    void set_items(std::vector<MenuFlyoutItem> items) {
        m_items = std::move(items);
    }

    void set_items_builder(Fn<std::vector<MenuFlyoutItem>()> builder) {
        m_items_builder = std::move(builder);
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_main_btn) {
            m_main_btn->set_child_box(std::move(child));
            mark_needs_layout();
        }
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
    static constexpr float kDropW = 30.0f;

    void open_menu();

    std::shared_ptr<RenderButton> m_main_btn;
    std::shared_ptr<RenderButton> m_drop_btn;
    bool m_accent{false};
    std::vector<MenuFlyoutItem> m_items;
    Fn<std::vector<MenuFlyoutItem>()> m_items_builder{nullptr};
    bool m_disabled{false};
    Fn<void()> m_on_click;
    bool m_menu_open{false};
    std::chrono::steady_clock::time_point m_last_dismiss;
};

struct SplitButton : BindableMixin<SplitButton, RenderSplitButton> {
    std::string text{FrameworkStrings::current().save};
    std::string svg_path{""};
    bool accent{false};
    std::vector<MenuFlyoutItem> items;
    bool disabled{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    bool tactile_press{false};
    Fn<void()> on_click{nullptr};

    // 精修扩展（保持原有指定初始化器 100% 向后兼容）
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
    WidgetPtr child{nullptr};
    Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

class SplitButtonWidget : public Widget {
public:
    explicit SplitButtonWidget(const SplitButton& desc) : m_desc(desc) {}
    explicit SplitButtonWidget(SplitButton&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SplitButtonWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSplitButton>();
        m_child_render_box = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && m_child_render_box) {
            m_desc.child->set_render_node(m_child_render_box);
        }
        node->set_child_box(m_child_render_box);
        apply(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto b = std::static_pointer_cast<RenderSplitButton>(node)) {
            if (m_desc.child) {
                if (!m_child_render_box) {
                    m_child_render_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_child_render_box);
                    b->set_child_box(m_child_render_box);
                } else {
                    m_desc.child->update_render_node(m_child_render_box);
                }
            } else if (m_child_render_box) {
                m_child_render_box = nullptr;
                b->set_child_box(nullptr);
            }
            apply(b);
        }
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

    SplitButton m_desc;
    std::shared_ptr<RenderBox> m_child_render_box{nullptr};
};

inline SplitButton::operator WidgetPtr() const& {
    return make_widget<SplitButtonWidget>(*this);
}
inline SplitButton::operator WidgetPtr() && {
    return make_widget<SplitButtonWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
