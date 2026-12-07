#pragma once

#include "../checkbox/checkbox_data.hpp"
#include "../widget.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

enum class TreeViewSelectionMode : uint8_t {
    Single = 0, ///< 单选节点
    Multiple = 1, ///< 多选复选框
    None = 2 ///< 禁止选中
};

class TreeListColumn {
public:
    TreeListColumn() = default;
    TreeListColumn(std::string title, float width = 0.0f) {
        m_props.title = std::move(title);
        m_props.width = width;
    }

    KTUI_FLUENT_PROP(TreeListColumn, m_props.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(TreeListColumn, m_props.icon_svg, icon_svg, std::string) ///< 可选表头左侧 SVG 图标（XML/Path/文件）
    KTUI_FLUENT_PROP(TreeListColumn, m_props.icon_svg, icon, std::string) ///< 表头左侧 SVG 图标简写
    KTUI_FLUENT_PROP(TreeListColumn, m_props.icon_tint, icon_tint, std::optional<Color>) ///< 可选表头图标着色
    KTUI_FLUENT_PROP_NOEXCEPT(TreeListColumn, m_props.width, width, float) ///< 显式宽度（逻辑像素）

    TreeListColumn& icon_tint(Color c) & noexcept { m_props.icon_tint = c; return *this; }
    TreeListColumn&& icon_tint(Color c) && noexcept { m_props.icon_tint = c; return std::move(*this); }

    [[nodiscard]] const std::string& title() const noexcept { return m_props.title; }
    void set_title(std::string t) { m_props.title = std::move(t); }
    [[nodiscard]] const std::string& icon_svg() const noexcept { return m_props.icon_svg; }
    void set_icon_svg(std::string icon) { m_props.icon_svg = std::move(icon); }
    [[nodiscard]] const std::optional<Color>& icon_tint() const noexcept { return m_props.icon_tint; }
    void set_icon_tint(std::optional<Color> tint) noexcept { m_props.icon_tint = tint; }
    [[nodiscard]] float width() const noexcept { return m_props.width; }
    void set_width(float w) noexcept { m_props.width = w; }

private:
    struct Props {
        std::string title;
        std::string icon_svg;
        std::optional<Color> icon_tint;
        float width{0.0f};
    } m_props;
};

class TreeViewNode {
public:
    TreeViewNode() = default;
    explicit TreeViewNode(std::string label) {
        m_props.id = label;
        m_props.label = std::move(label);
    }
    TreeViewNode(std::string id, std::string label) {
        m_props.id = std::move(id);
        m_props.label = std::move(label);
    }

    KTUI_FLUENT_PROP(TreeViewNode, m_props.id, id, std::string) ///< 唯一字符串标识符
    KTUI_FLUENT_PROP(TreeViewNode, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP(TreeViewNode, m_props.svg_path, svg_path, std::string) ///< SVG 路径 data 字符串或内置图标标识
    KTUI_FLUENT_PROP(TreeViewNode, m_props.svg_path, svg, std::string) ///< SVG 矢量图标路径或数据（svg_path 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(TreeViewNode, m_props.is_expanded, is_expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP_NOEXCEPT(TreeViewNode, m_props.is_expanded, expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP_NOEXCEPT(TreeViewNode, m_props.is_checked, is_checked, bool) ///< 节点或项当前是否处于勾选状态
    KTUI_FLUENT_PROP_NOEXCEPT(TreeViewNode, m_props.is_checked, checked, bool) ///< 当前是否处于勾选/选中状态
    KTUI_FLUENT_PROP(TreeViewNode, m_props.children, children, std::vector<TreeViewNode>) ///< 子控件或子节点集合
    KTUI_FLUENT_PROP(TreeViewNode, m_props.sub_columns, sub_columns, std::vector<std::string>) ///< 树节点附加子列文本列表

    TreeViewNode& children(std::initializer_list<TreeViewNode> list) & { ///< 子控件或子节点集合
        m_props.children.assign(list.begin(), list.end());
        return *this;
    }
    TreeViewNode&& children(std::initializer_list<TreeViewNode> list) && {
        m_props.children.assign(list.begin(), list.end());
        return std::move(*this);
    }

    TreeViewNode& sub_columns(std::initializer_list<std::string> list) & { ///< 树节点附加子列文本列表
        m_props.sub_columns.assign(list.begin(), list.end());
        return *this;
    }
    TreeViewNode&& sub_columns(std::initializer_list<std::string> list) && {
        m_props.sub_columns.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] const std::string& svg_path() const noexcept { return m_props.svg_path; }
    [[nodiscard]] bool is_expanded() const noexcept { return m_props.is_expanded; }
    [[nodiscard]] bool is_checked() const noexcept { return m_props.is_checked; }
    [[nodiscard]] std::vector<TreeViewNode>& children() noexcept { return m_props.children; }
    [[nodiscard]] const std::vector<TreeViewNode>& children() const noexcept { return m_props.children; }
    [[nodiscard]] const std::vector<std::string>& sub_columns() const noexcept { return m_props.sub_columns; }

    bool operator==(const TreeViewNode&) const = default;

private:
    struct Props {
        std::string id;
        std::string label;
        std::string svg_path;
        bool is_expanded{false};
        bool is_checked{false};
        std::vector<TreeViewNode> children;
        std::vector<std::string> sub_columns;

        bool operator==(const Props&) const = default;
    } m_props;
};

// 展平后的树节点行视图快照 (供 Logic 命中测试与 Style 绘制共享)
struct TreeViewFlatRow {
    TreeViewNode* node{nullptr};
    int depth{0};
    CheckState check_state{CheckState::Unchecked};
    float height_scale{1.0f};
    float expand_anim{0.0f};
    bool collapsing{false};
};

// TreeView 交互状态快照 (由 Logic 层维护，只读提供给 Style 层)
struct TreeViewInteractiveState {
    int hovered_row{-1};
    int hover_divider{-1};
    int resizing_col{-1};
};

} // namespace ktui
