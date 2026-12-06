#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

class BreadcrumbItem {
public:
    BreadcrumbItem() = default;
    BreadcrumbItem(std::string label) { m_props.label = std::move(label); }
    BreadcrumbItem(const char* label) { m_props.label = label ? label : ""; }

    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.id, id, std::string) ///< 唯一字符串标识符
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP(BreadcrumbItem, m_props.siblings, siblings, std::vector<std::string>) ///< 同级兄弟路径节点列表（用于面包屑下拉切换）

    BreadcrumbItem& siblings(std::initializer_list<std::string> list) & { ///< 同级兄弟路径节点列表（用于面包屑下拉切换）
        m_props.siblings.assign(list.begin(), list.end());
        return *this;
    }
    BreadcrumbItem&& siblings(std::initializer_list<std::string> list) && {
        m_props.siblings.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] const std::vector<std::string>& siblings() const noexcept { return m_props.siblings; }

    bool operator==(const BreadcrumbItem&) const = default;

private:
    struct Props {
        std::string id;
        std::string label;
        std::string svg_path;
        std::vector<std::string> siblings{};

        bool operator==(const Props&) const = default;
    } m_props;
};

// 面包屑单个可视化槽位（由样式层排版计算，供逻辑层命中测试与绘制共用）
struct BreadcrumbSlot {
    bool is_ellipsis{false};
    size_t item_idx{0};
    Rect rect{};
    Rect chev_rect{};
};

// BreadcrumbBar 交互状态模型 (Data Layer)
struct BreadcrumbBarInteractiveState {
    int hovered_slot{-1};
    bool hovered_chev{false};
    int pressed_slot{-1};
    bool pressed_chev{false};
};

} // namespace ktui
