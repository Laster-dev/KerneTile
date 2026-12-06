#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 CommandBarDefaultLabelPosition
enum class CommandBarDefaultLabelPosition : uint8_t {
    Right = 0,     // 现代紧凑工具栏 (40px 高，图标在左、文字在右)
    Bottom = 1,    // 经典 WinUI 3 工具栏 (56px 高，图标在上、文字在下)
    Collapsed = 2  // 仅图标模式 (40px 高，隐藏文字标签)
};

// CommandBar 命令项描述 (支持普通按钮、ToggleButton 与垂直分隔线)
class CommandBarItem {
public:
    CommandBarItem() = default;
    explicit CommandBarItem(std::string label) { m_props.label = std::move(label); }

    KTUI_FLUENT_PROP(CommandBarItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(CommandBarItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(CommandBarItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP(CommandBarItem, m_props.shortcut, shortcut, std::string) ///< 右侧显示的快捷键提示文本
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBarItem, m_props.is_separator, is_separator, bool) ///< 是否渲染为水平分割线
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBarItem, m_props.is_toggle, is_toggle, bool) ///< 是否作为可切换选中状态的按钮
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBarItem, m_props.is_toggle, toggle, bool) ///< 是否作为可切换选中状态的按钮（is_toggle 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBarItem, m_props.checked, checked, bool) ///< 当前是否处于勾选/选中状态
    KTUI_FLUENT_PROP_NOEXCEPT(CommandBarItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP(CommandBarItem, m_props.on_click, on_click, Fn<void()>) ///< 点击或键盘激活（Space/Enter）时触发的回调
    KTUI_FLUENT_PROP(CommandBarItem, m_props.on_toggle, on_toggle, Fn<void(bool)>) ///< 切换开关/复选状态时触发的回调

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] const std::string& shortcut() const noexcept { return m_props.shortcut; }
    [[nodiscard]] bool is_separator() const noexcept { return m_props.is_separator; }
    [[nodiscard]] bool is_toggle() const noexcept { return m_props.is_toggle; }
    [[nodiscard]] bool checked() const noexcept { return m_props.checked; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }
    [[nodiscard]] const Fn<void()>& on_click() const noexcept { return m_props.on_click; }
    [[nodiscard]] const Fn<void(bool)>& on_toggle() const noexcept { return m_props.on_toggle; }

    static CommandBarItem separator();

private:
    struct Props {
        std::string label;
        std::string svg_path;
        std::string shortcut;
        bool is_separator{false};
        bool is_toggle{false};
        bool checked{false};
        bool disabled{false};
        Fn<void()> on_click{nullptr};
        Fn<void(bool)> on_toggle{nullptr};
    } m_props;
};

// CommandBar 可视化槽位
struct CommandBarSlot {
    int slot_idx{0};
    size_t primary_idx{0};
    bool is_more{false};
    Rect rect{};
};

// CommandBar 交互状态模型 (Data Layer)
struct CommandBarInteractiveState {
    int hovered_slot{-1};
    int pressed_slot{-1};
    bool overflow_open{false};
    bool pointer_active{false};
    PointF pointer_local_pos{0.0f, 0.0f};
};

} // namespace ktui
