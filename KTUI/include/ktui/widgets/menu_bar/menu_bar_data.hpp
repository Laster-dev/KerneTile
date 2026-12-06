#pragma once

#include "../menu_flyout/menu_flyout_logic.hpp"
#include "../widget.hpp"
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 MenuBarItem 顶层菜单栏项 (支持静态 items 或动态 items_builder)
class MenuBarItem {
public:
    MenuBarItem() = default;
    explicit MenuBarItem(std::string title) { m_props.title = std::move(title); }
    MenuBarItem(std::string title, std::initializer_list<MenuFlyoutItem> items_list) {
        m_props.title = std::move(title);
        m_props.items.assign(items_list.begin(), items_list.end());
    }
    MenuBarItem(std::string title, std::vector<MenuFlyoutItem> items_vec) {
        m_props.title = std::move(title);
        m_props.items = std::move(items_vec);
    }

    KTUI_FLUENT_PROP(MenuBarItem, m_props.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(MenuBarItem, m_props.items, items, std::vector<MenuFlyoutItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP(MenuBarItem, m_props.items_builder, items_builder, Fn<std::vector<MenuFlyoutItem>()>) ///< 弹出时动态生成菜单项列表的回调
    KTUI_FLUENT_PROP_NOEXCEPT(MenuBarItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    MenuBarItem& items(std::initializer_list<MenuFlyoutItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    MenuBarItem&& items(std::initializer_list<MenuFlyoutItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& title() const noexcept { return m_props.title; }
    [[nodiscard]] const std::vector<MenuFlyoutItem>& items() const noexcept { return m_props.items; }
    [[nodiscard]] const Fn<std::vector<MenuFlyoutItem>()>& items_builder() const noexcept { return m_props.items_builder; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string title;
        std::vector<MenuFlyoutItem> items{};
        Fn<std::vector<MenuFlyoutItem>()> items_builder{nullptr};
        bool disabled{false};
    } m_props;
};

// MenuBar 交互状态模型 (Data Layer)
struct MenuBarInteractiveState {
    int hovered_index{-1};
    int open_index{-1};
};

} // namespace ktui
