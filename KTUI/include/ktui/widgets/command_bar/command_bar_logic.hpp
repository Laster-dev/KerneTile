#pragma once

#include "command_bar_data.hpp"
#include "command_bar_style.hpp"
#include "../menu_flyout/menu_flyout_logic.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 CommandBar 渲染盒 (Logic Layer)
// 专注主/次命令触发、Toggle 状态切换与 "..." 溢出弹窗交互；布局与绘制完全委托给 ICommandBarStyle
class RenderCommandBar : public RenderBox {
public:
    RenderCommandBar() noexcept
        : m_style(StyleRegistry::create<ICommandBarStyle, FluentCommandBarStyle>()) {
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderCommandBar() override {
        invalidate_alive_token();
        m_popup.close();
    }

    void on_unmounted() override {
        m_popup.close();
        RenderBox::on_unmounted();
    }

    void set_style(std::unique_ptr<ICommandBarStyle> style, uintptr_t tag = 0) {
        m_style = style ? std::move(style) : StyleRegistry::create<ICommandBarStyle, FluentCommandBarStyle>();
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ICommandBarStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::string content_text,
                        std::vector<CommandBarItem> primary_commands,
                        std::vector<CommandBarItem> secondary_commands,
                        CommandBarDefaultLabelPosition label_position,
                        float width) {
        m_content_text = std::move(content_text);
        m_primary = std::move(primary_commands);
        m_secondary = std::move(secondary_commands);
        m_style_config.label_position = label_position;
        m_style_config.width = width;
        m_layout.slots.clear();
        m_hovered_slot = -1;
        m_pressed_slot = -1;
        mark_needs_layout();
    }

    void set_default_label_position(CommandBarDefaultLabelPosition pos) {
        if (m_style_config.label_position != pos) {
            m_style_config.label_position = pos;
            mark_needs_layout();
        }
    }

    void set_width(float width) {
        if (std::abs(m_style_config.width - width) > 0.001f) {
            m_style_config.width = width;
            mark_needs_layout();
        }
    }

    [[nodiscard]] size_t visible_primary_count() const noexcept { return m_layout.visible_primary_count; }
    [[nodiscard]] size_t overflowed_primary_count() const noexcept {
        return (m_primary.size() > m_layout.visible_primary_count)
            ? (m_primary.size() - m_layout.visible_primary_count) : 0;
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_style_config.enable_pointer_reveal != enabled) {
            m_style_config.enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_style_config.enable_pointer_reveal)) {
                m_pointer_active = false;
            }
            mark_needs_paint();
        }
    }

private:
    void open_overflow_menu(const Rect& more_rect);

    void trigger_primary_item(size_t idx);

    int hit_test_slot(PointF p) const noexcept {
        for (const auto& s : m_layout.slots) {
            if (!s.is_more && (s.primary_idx >= m_primary.size() ||
                               m_primary[s.primary_idx].is_separator() ||
                               m_primary[s.primary_idx].disabled())) continue;
            if (s.rect.contains(p)) return s.slot_idx;
        }
        return -1;
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void setup_behavior();

    std::unique_ptr<ICommandBarStyle> m_style;
    uintptr_t m_style_tag{0};
    CommandBarStyleConfig m_style_config{};
    CommandBarLayoutResult m_layout{};
    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::string m_content_text;
    std::vector<CommandBarItem> m_primary;
    std::vector<CommandBarItem> m_secondary;

    int m_hovered_slot{-1};
    int m_pressed_slot{-1};
    bool m_overflow_open{false};
    PopupHandle m_popup;
    bool m_pointer_active{false};
    PointF m_pointer_pos{0.0f, 0.0f};
};

struct CommandBarProps {
    std::string content{""};
    std::vector<CommandBarItem> primary_commands;
    std::vector<CommandBarItem> secondary_commands;
    CommandBarDefaultLabelPosition default_label_position{CommandBarDefaultLabelPosition::Right};
    float width{0.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    StyleFactory<ICommandBarStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 CommandBar
class CommandBar : public FluentMixin<CommandBar, RenderCommandBar> {
public:
    CommandBar() = default;
    CommandBar(std::initializer_list<CommandBarItem> primary) {
        m_props.primary_commands.assign(primary.begin(), primary.end());
    }
    explicit CommandBar(std::vector<CommandBarItem> primary) {
        m_props.primary_commands = std::move(primary);
    }

    KTUI_FLUENT_PROP(CommandBar, m_props.content, content, std::string) ///< 主体文本内容或自定义内容
    KTUI_FLUENT_PROP(CommandBar, m_props.primary_commands, primary_commands, std::vector<CommandBarItem>) ///< 工具栏主操作命令列表
    KTUI_FLUENT_PROP(CommandBar, m_props.secondary_commands, secondary_commands, std::vector<CommandBarItem>) ///< 收纳在溢出菜单（...）中的次要命令列表
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBar, m_props.default_label_position, default_label_position, CommandBarDefaultLabelPosition) ///< 命令栏按钮默认标签显示位置
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBar, m_props.width, width, float) ///< 显式宽度（逻辑像素）

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ICommandBarStyle, ConcreteStyle>
    CommandBar& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ICommandBarStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ICommandBarStyle, ConcreteStyle>
    CommandBar&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ICommandBarStyle, std::decay_t<ConcreteStyle>>
    CommandBar& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<ICommandBarStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ICommandBarStyle, std::decay_t<ConcreteStyle>>
    CommandBar&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    CommandBar& primary_commands(std::initializer_list<CommandBarItem> list) & { ///< 设置命令栏主操作按钮列表
        m_props.primary_commands.assign(list.begin(), list.end());
        return *this;
    }
    CommandBar&& primary_commands(std::initializer_list<CommandBarItem> list) && {
        m_props.primary_commands.assign(list.begin(), list.end());
        return std::move(*this);
    }

    CommandBar& secondary_commands(std::initializer_list<CommandBarItem> list) & { ///< 设置收纳在溢出菜单中的次要命令
        m_props.secondary_commands.assign(list.begin(), list.end());
        return *this;
    }
    CommandBar&& secondary_commands(std::initializer_list<CommandBarItem> list) && {
        m_props.secondary_commands.assign(list.begin(), list.end());
        return std::move(*this);
    }

    CommandBar& pointer_reveal(bool enabled) & noexcept { ///< 开启/关闭鼠标光晕跟随效果（Pointer Reveal）
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    CommandBar&& pointer_reveal(bool enabled) && noexcept {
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

    CommandBarProps m_props;
};

class CommandBarWidget : public Widget {
public:
    explicit CommandBarWidget(const CommandBarProps& desc) : m_desc(desc) {}
    explicit CommandBarWidget(CommandBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~CommandBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderCommandBar>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        node->set_properties(m_desc.content, m_desc.primary_commands, m_desc.secondary_commands,
                             m_desc.default_label_position, m_desc.width);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto cb = std::static_pointer_cast<RenderCommandBar>(node)) {
            if (m_desc.style_factory && cb->style_tag() != m_desc.style_tag) {
                cb->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            cb->set_properties(m_desc.content, m_desc.primary_commands, m_desc.secondary_commands,
                               m_desc.default_label_position, m_desc.width);
            cb->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        }
        apply_bindings(node);
    }

private:
    CommandBarProps m_desc;
};

inline CommandBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<CommandBarWidget>(m_props));
}
inline CommandBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<CommandBarWidget>(std::move(m_props)));
}

} // namespace ktui
