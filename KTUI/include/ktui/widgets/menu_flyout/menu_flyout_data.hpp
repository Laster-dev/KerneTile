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

    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.shortcut, shortcut, std::string) ///< 右侧显示的快捷键提示文本
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_separator, is_separator, bool) ///< 是否渲染为水平分割线
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_checkable, is_checkable, bool) ///< 是否允许勾选状态切换
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_checkable, checkable, bool) ///< 是否允许勾选（is_checkable 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.checked, checked, bool) ///< 当前是否处于勾选/选中状态
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.on_click, on_click, Fn<void()>) ///< 点击或键盘激活（Space/Enter）时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_radio, is_radio, bool) ///< 是否作为互斥单选菜单项
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.is_radio, radio, bool) ///< 是否作为互斥单选菜单项（is_radio 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.keep_open_on_click, keep_open_on_click, bool) ///< 点击菜单项后是否保持弹出菜单不关闭
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.keep_open_on_click, keep_open, bool) ///< 点击后是否保持弹出菜单不关闭（keep_open_on_click 的简写）
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.on_toggle, on_toggle, Fn<void(bool)>) ///< 切换开关/复选状态时触发的回调
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.sub_items, sub_items, std::vector<MenuFlyoutItem>) ///< 级联子菜单项列表
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.trailing_widget, trailing_widget, WidgetPtr) ///< 菜单项右侧附加自定义控件
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.trailing_widget, trailing, WidgetPtr) ///< 右侧附加自定义控件（trailing_widget 的简写）
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.custom_widget, custom_widget, WidgetPtr) ///< 整行替换菜单项的自定义控件
    KTUI_FLUENT_PROP_NOEXCEPT(MenuFlyoutItem, m_props.custom_height, custom_height, float) ///< 自定义菜单项行的固定高度（逻辑像素）
    KTUI_FLUENT_PROP(MenuFlyoutItem, m_props.menu_sync, menu_sync, Fn<void(std::vector<MenuFlyoutItem>&)>) ///< 菜单级同步钩子：弹出菜单持有本项时，每次 keep-open 勾选回调完成后以当前全部条目调用一次，可在菜单不关闭的情况下动态改写条目状态（如实时置灰）

    MenuFlyoutItem& sub_items(std::initializer_list<MenuFlyoutItem> list) & { ///< 级联子菜单项列表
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
    [[nodiscard]] const Fn<void(std::vector<MenuFlyoutItem>&)>& menu_sync() const noexcept { return m_props.menu_sync; }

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
        Fn<void(std::vector<MenuFlyoutItem>&)> menu_sync{nullptr};
    } m_props;
};

// MenuFlyout 交互状态模型 (Data Layer)
struct MenuFlyoutInteractiveState {
    int hovered_index{-1};
    int pressed_index{-1};
    int open_sub_index{-1};
};

} // namespace ktui
