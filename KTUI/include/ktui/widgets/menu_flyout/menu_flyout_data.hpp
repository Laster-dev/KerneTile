#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/widgets/widget.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 MenuFlyout / ContextMenu 菜单项
class MenuFlyoutItem {
public:
    MenuFlyoutItem() = default;
    MenuFlyoutItem(std::string label) { m_props.label = std::move(label); }
    MenuFlyoutItem(const char* label) { m_props.label = label ? label : ""; }

    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.label, label, std::string)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.shortcut, shortcut, std::string)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.svg_path, svg_path, std::string)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.svg_path, svg, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_separator, is_separator, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_checkable, is_checkable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_checkable, checkable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.checked, checked, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.on_click, on_click, Fn<void()>)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_radio, is_radio, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_radio, radio, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.keep_open_on_click, keep_open_on_click, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.keep_open_on_click, keep_open, bool)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.on_toggle, on_toggle, Fn<void(bool)>)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.sub_items, sub_items, std::vector<MenuFlyoutItem>)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.trailing_widget, trailing_widget, WidgetPtr)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.trailing_widget, trailing, WidgetPtr)
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.custom_widget, custom_widget, WidgetPtr)
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.custom_height, custom_height, float)

    MenuFlyoutItem& sub_items(std::initializer_list<MenuFlyoutItem> list) & {
        m_props.sub_items.assign(list.begin(), list.end());
        return *this;
    }
    MenuFlyoutItem&& sub_items(std::initializer_list<MenuFlyoutItem> list) && {
        m_props.sub_items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& shortcut() const noexcept { return m_props.shortcut; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] bool is_separator() const noexcept { return m_props.is_separator; }
    [[nodiscard]] bool is_checkable() const noexcept { return m_props.is_checkable; }
    [[nodiscard]] bool checked() const noexcept { return m_props.checked; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }
    [[nodiscard]] const Fn<void()>& on_click() const noexcept { return m_props.on_click; }
    [[nodiscard]] bool is_radio() const noexcept { return m_props.is_radio; }
    [[nodiscard]] bool keep_open_on_click() const noexcept { return m_props.keep_open_on_click; }
    [[nodiscard]] const Fn<void(bool)>& on_toggle() const noexcept { return m_props.on_toggle; }
    [[nodiscard]] std::vector<MenuFlyoutItem>& sub_items() noexcept { return m_props.sub_items; }
    [[nodiscard]] const std::vector<MenuFlyoutItem>& sub_items() const noexcept { return m_props.sub_items; }
    [[nodiscard]] const WidgetPtr& trailing_widget() const noexcept { return m_props.trailing_widget; }
    [[nodiscard]] const WidgetPtr& custom_widget() const noexcept { return m_props.custom_widget; }
    [[nodiscard]] float custom_height() const noexcept { return m_props.custom_height; }

    static MenuFlyoutItem separator();
    static MenuFlyoutItem widget(WidgetPtr w, float height = 0.0f);

private:
    struct Props {
        std::string label;
        std::string shortcut;
        std::string svg_path;
        bool is_separator{false};
        bool is_checkable{false};
        bool checked{false};
        bool disabled{false};
        Fn<void()> on_click{nullptr};
        bool is_radio{false};
        bool keep_open_on_click{false};
        Fn<void(bool)> on_toggle{nullptr};
        std::vector<MenuFlyoutItem> sub_items{};
        WidgetPtr trailing_widget{nullptr};
        WidgetPtr custom_widget{nullptr};
        float custom_height{0.0f};
    } m_props;
};

// MenuFlyout 交互状态模型 (Data Layer)
struct MenuFlyoutInteractiveState {
    int hovered_index{-1};
    int pressed_index{-1};
    int open_sub_index{-1};
};

} // namespace ktui
