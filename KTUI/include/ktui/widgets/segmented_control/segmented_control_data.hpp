#pragma once

#include "../widget.hpp"
#include <string>
#include <vector>

namespace ktui {

class SegmentedItem {
public:
    SegmentedItem() = default;
    SegmentedItem(std::string text, std::string icon = "", bool is_disabled = false) {
        m_props.label = std::move(text);
        m_props.svg_path = std::move(icon);
        m_props.disabled = is_disabled;
    }
    SegmentedItem(const char* text, std::string icon = "", bool is_disabled = false) {
        m_props.label = text ? text : "";
        m_props.svg_path = std::move(icon);
        m_props.disabled = is_disabled;
    }

    KTUI_FLUENT_PROP(SegmentedItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP(SegmentedItem, m_props.svg_path, icon, std::string) ///< 图标字符或图标标识
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string label;
        std::string svg_path;
        bool disabled{false};
    } m_props;
};

// 分段选择器交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
struct SegmentedControlInteractiveState {
    int hovered_index{-1};
    int pressed_index{-1};
    bool is_disabled{false};
};

// ==============================================================================
// 分段选择器数据层 (Data Layer)
// 职责：只保存分段项列表、当前选中索引、禁用态
// ==============================================================================
struct SegmentedControlData {
    std::vector<SegmentedItem> items;
    int selected_index{0};
    bool disabled{false};
};

} // namespace ktui
