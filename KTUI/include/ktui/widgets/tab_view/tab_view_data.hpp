#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

class TabViewItem {
public:
    TabViewItem() = default;
    TabViewItem(std::string header) {
        m_props.id = header;
        m_props.header = std::move(header);
    }
    TabViewItem(const char* header) {
        m_props.header = header ? header : "";
        m_props.id = m_props.header;
    }

    KTUI_FLUENT_PROP(TabViewItem, m_props.id, id, std::string) ///< 唯一字符串标识符
    KTUI_FLUENT_PROP(TabViewItem, m_props.header, header, std::string) ///< 控件上方的标题文案或头部自定义控件
    KTUI_FLUENT_PROP(TabViewItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(TabViewItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(TabViewItem, m_props.is_closable, is_closable, bool) ///< 是否显示右侧关闭（×）按钮
    KTUI_FLUENT_PROP_NOEXCEPT(TabViewItem, m_props.is_closable, closable, bool) ///< 是否允许关闭

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::string& header() const noexcept { return m_props.header; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] bool is_closable() const noexcept { return m_props.is_closable; }

    bool operator==(const TabViewItem&) const = default;

private:
    struct Props {
        std::string id;
        std::string header;
        std::string svg_path;
        bool is_closable{true};

        bool operator==(const Props&) const = default;
    } m_props;
};

// TabView 交互状态模型 (Data Layer)
struct TabViewInteractiveState {
    int hovered_tab{-1};
    int hovered_close{-1};
    bool add_hovered{false};
    bool pointer_active{false};
    PointF pointer_local_pos{0.0f, 0.0f};
};

} // namespace ktui
