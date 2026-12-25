#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 Pivot 页签条目
class PivotItem {
public:
    PivotItem() = default;
    PivotItem(std::string header) { m_props.header = std::move(header); }
    PivotItem(const char* header) { m_props.header = header ? header : ""; }

    KTUI_FLUENT_PROP(PivotItem, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(PivotItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(PivotItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP(PivotItem, m_props.id, id, std::string) ///< 唯一字符串标识符
    KTUI_FLUENT_PROP_NOEXCEPT(PivotItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）

    [[nodiscard]] const std::string& header() const noexcept { return m_props.header; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }

private:
    struct Props {
        std::string header;
        std::string svg_path;
        std::string id;
        bool disabled{false};
    } m_props;
};

// Pivot 标题栏宽度不足时的溢出策略
enum class PivotOverflowMode : uint8_t {
    Scroll = 0, // 单行横向滚动（支持滚轮/左右翻页箭头，自动滚入选中项）
    Wrap   = 1  // 宽度不足时自动折行显示
};

// Pivot 指示条锚点跨度
struct PivotIndSpan {
    float x{0.0f};
    float y{0.0f};
    float w{0.0f};
};

// Pivot 数据层契约
struct PivotData {
    std::vector<PivotItem> items;
    float width{0.0f};
    float height{0.0f};
    float font_size{18.0f};
    float item_spacing{4.0f};
    bool equal_width{false};
    bool show_divider{false};
    bool has_content{false};
    PivotOverflowMode overflow_mode{PivotOverflowMode::Wrap};
    float header_height{0.0f};
};

// Pivot 交互状态快照
struct PivotInteractiveState {
    int selected_index{0};
    int hovered_index{-1};
    int pressed_index{-1};
    float scroll_x{0.0f};
};

} // namespace ktui
