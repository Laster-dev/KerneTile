#pragma once

#include "command_bar_data.hpp"
#include "command_bar_style.hpp"
#include "../common/fluent_icons.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 CommandBar 渲染盒 (支持主命令栏、Toggle 高亮、宽度自适应溢出与 "..." 二级 MenuFlyout)
class RenderCommandBar : public RenderBox {
public:
    RenderCommandBar() noexcept {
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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::string content_text,
                        std::vector<CommandBarItem> primary_commands,
                        std::vector<CommandBarItem> secondary_commands,
                        CommandBarDefaultLabelPosition label_position,
                        float width) {
        m_content_text = std::move(content_text);
        m_primary = std::move(primary_commands);
        m_secondary = std::move(secondary_commands);
        m_label_position = label_position;
        m_width = width;
        m_slots.clear();
        m_hovered_slot = -1;
        m_pressed_slot = -1;
        mark_needs_layout();
    }

    void set_default_label_position(CommandBarDefaultLabelPosition pos) {
        if (m_label_position != pos) {
            m_label_position = pos;
            mark_needs_layout();
        }
    }

    void set_width(float width) {
        if (std::abs(m_width - width) > 0.001f) {
            m_width = width;
            mark_needs_layout();
        }
    }

    [[nodiscard]] size_t visible_primary_count() const noexcept { return m_visible_primary_count; }
    [[nodiscard]] size_t overflowed_primary_count() const noexcept {
        return (m_primary.size() > m_visible_primary_count) ? (m_primary.size() - m_visible_primary_count) : 0;
    }

    void perform_layout() override {
        float bar_h = (m_label_position == CommandBarDefaultLabelPosition::Bottom) ? 56.0f : 40.0f;
        float desired_w = (m_width > 0.0f)
            ? m_width
            : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 480.0f);
        set_size(m_constraints.constrain(Vec2{desired_w, bar_h}));
        rebuild_layout();
    }

    void paint(PaintContext& ctx) override;

private:
    struct LayoutSlot {
        int slot_idx{0};
        size_t primary_idx{0};
        bool is_more{false};
        Rect rect;
    };

    [[nodiscard]] float measure_primary_item(const CommandBarItem& item) const;

    void rebuild_layout();

    void open_overflow_menu(const Rect& more_rect);

    void trigger_primary_item(size_t idx);

    int hit_test_slot(PointF p) const noexcept {
        for (const auto& s : m_slots) {
            if (!s.is_more && (s.primary_idx >= m_primary.size() || m_primary[s.primary_idx].is_separator())) continue;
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

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::string m_content_text;
    std::vector<CommandBarItem> m_primary;
    std::vector<CommandBarItem> m_secondary;
    CommandBarDefaultLabelPosition m_label_position{CommandBarDefaultLabelPosition::Right};
    float m_width{0.0f};

    std::vector<LayoutSlot> m_slots;
    size_t m_visible_primary_count{0};
    float m_content_max_x{0.0f};
    int m_hovered_slot{-1};
    int m_pressed_slot{-1};
    bool m_overflow_open{false};
    PopupHandle m_popup;
    std::optional<bool> m_enable_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};

public:
    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_enable_pointer_reveal != enabled) {
            m_enable_pointer_reveal = enabled;
            if (!ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) m_reveal_active = false;
            mark_needs_paint();
        }
    }
};

struct CommandBarProps {
    std::string content{""};
    std::vector<CommandBarItem> primary_commands;
    std::vector<CommandBarItem> secondary_commands;
    CommandBarDefaultLabelPosition default_label_position{CommandBarDefaultLabelPosition::Right};
    float width{0.0f};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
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

    KTUI_FLUENT_PROP(CommandBar, m_props.content, content, std::string)
    KTUI_FLUENT_PROP(CommandBar, m_props.primary_commands, primary_commands, std::vector<CommandBarItem>)
    KTUI_FLUENT_PROP(CommandBar, m_props.secondary_commands, secondary_commands, std::vector<CommandBarItem>)
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBar, m_props.default_label_position, default_label_position, CommandBarDefaultLabelPosition)
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBar, m_props.width, width, float)

    CommandBar& primary_commands(std::initializer_list<CommandBarItem> list) & {
        m_props.primary_commands.assign(list.begin(), list.end());
        return *this;
    }
    CommandBar&& primary_commands(std::initializer_list<CommandBarItem> list) && {
        m_props.primary_commands.assign(list.begin(), list.end());
        return std::move(*this);
    }

    CommandBar& secondary_commands(std::initializer_list<CommandBarItem> list) & {
        m_props.secondary_commands.assign(list.begin(), list.end());
        return *this;
    }
    CommandBar&& secondary_commands(std::initializer_list<CommandBarItem> list) && {
        m_props.secondary_commands.assign(list.begin(), list.end());
        return std::move(*this);
    }

    CommandBar& pointer_reveal(bool enabled) & noexcept {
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
    CommandBarProps m_props;
};

class CommandBarWidget : public Widget {
public:
    explicit CommandBarWidget(const CommandBarProps& desc) : m_desc(desc) {}
    explicit CommandBarWidget(CommandBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~CommandBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderCommandBar>();
        node->set_properties(m_desc.content, m_desc.primary_commands, m_desc.secondary_commands,
                             m_desc.default_label_position, m_desc.width);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto cb = std::static_pointer_cast<RenderCommandBar>(node)) {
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
 // namespace ktui
