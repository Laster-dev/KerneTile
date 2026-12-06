#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ktui {

enum class DataGridSortDirection : uint8_t {
    None = 0, ///< 不排序
    Ascending = 1, ///< 升序排列
    Descending = 2 ///< 降序排列
};

enum class DataGridCellOverflow : uint8_t {
    Ellipsis = 0, // 列宽不足时自动以省略号 "..." 截断 (默认)
    Clip     = 1  // 列宽不足时直接硬裁剪
};

// 单元格富视觉元数据（任务管理器级热力图底色 + 单元格图标，如效率模式绿叶）
struct DataGridCellMeta {
    float heat{0.0f};                    ///< 热力图强度（0.0 = 无底色，0.01~1.0 按梯度绘制主题强调色热力底色）
    std::string icon_svg;                ///< 可选单元格内嵌 SVG 图标路径
    std::optional<Color> icon_tint;      ///< 可选图标自定义着色（未指定时默认跟随正文色）
};

// 树形多列行描述符（TreeDataGrid / 任务管理器进程树行模型）
class DataGridRow {
public:
    DataGridRow() = default;
    explicit DataGridRow(std::vector<std::string> cells) { m_props.cells = std::move(cells); }
    DataGridRow(std::initializer_list<std::string> cells) { m_props.cells.assign(cells.begin(), cells.end()); }

    KTUI_FLUENT_PROP(DataGridRow, m_props.id, id, std::string) ///< 行唯一字符串标识符
    KTUI_FLUENT_PROP(DataGridRow, m_props.cells, cells, std::vector<std::string>) ///< 各列文本内容
    KTUI_FLUENT_PROP(DataGridRow, m_props.icon_svg, icon_svg, std::string) ///< 第 0 列前置 SVG 图标路径
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridRow, m_props.is_group_header, is_group_header, bool) ///< 是否作为跨列分组标题行（如 "应用 (14)"）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridRow, m_props.is_expanded, is_expanded, bool) ///< 树形父行当前是否展开
    KTUI_FLUENT_PROP(DataGridRow, m_props.cell_meta, cell_meta, std::vector<DataGridCellMeta>) ///< 可选单元格热力图与图标元数据
    KTUI_FLUENT_PROP(DataGridRow, m_props.children, children, std::vector<DataGridRow>) ///< 可展开嵌套子行列表

    DataGridRow& children(std::initializer_list<DataGridRow> list) & { ///< 设置可展开嵌套子行列表
        m_props.children.assign(list.begin(), list.end());
        return *this;
    }
    DataGridRow&& children(std::initializer_list<DataGridRow> list) && {
        m_props.children.assign(list.begin(), list.end());
        return std::move(*this);
    }

    DataGridRow& cell_meta(std::initializer_list<DataGridCellMeta> list) & { ///< 设置各列热力图与图标元数据
        m_props.cell_meta.assign(list.begin(), list.end());
        return *this;
    }
    DataGridRow&& cell_meta(std::initializer_list<DataGridCellMeta> list) && {
        m_props.cell_meta.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::vector<std::string>& cells() const noexcept { return m_props.cells; }
    [[nodiscard]] std::vector<std::string>& cells_mut() noexcept { return m_props.cells; }
    [[nodiscard]] const std::string& icon_svg() const noexcept { return m_props.icon_svg; }
    [[nodiscard]] bool is_group_header() const noexcept { return m_props.is_group_header; }
    [[nodiscard]] bool is_expanded() const noexcept { return m_props.is_expanded; }
    void set_expanded(bool v) noexcept { m_props.is_expanded = v; }
    [[nodiscard]] const std::vector<DataGridCellMeta>& cell_meta() const noexcept { return m_props.cell_meta; }
    [[nodiscard]] const std::vector<DataGridRow>& children() const noexcept { return m_props.children; }
    [[nodiscard]] std::vector<DataGridRow>& children_mut() noexcept { return m_props.children; }

private:
    struct Props {
        std::string id;
        std::vector<std::string> cells;
        std::string icon_svg;
        bool is_group_header{false};
        bool is_expanded{false};
        std::vector<DataGridCellMeta> cell_meta;
        std::vector<DataGridRow> children;
    } m_props;
};

// DFS 拍平后的单行视觉元数据（只读传递给样式层，零多余拷贝）
struct DataGridRowVisual {
    uint16_t depth{0};
    bool has_children{false};
    bool is_expanded{false};
    bool is_group_header{false};
    std::string icon_svg;
    std::vector<DataGridCellMeta> cell_meta;
};

class DataGridColumn {
public:
    DataGridColumn() = default;
    DataGridColumn(std::string title, float width = 140.0f) {
        m_props.title = std::move(title);
        m_props.width = width;
    }

    KTUI_FLUENT_PROP(DataGridColumn, m_props.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(DataGridColumn, m_props.summary, summary, std::string) ///< 可选表头上行汇总 KPI 文案（如 "66%"，非空时自动启用双行汇总表头）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.sortable, sortable, bool) ///< 是否允许点击列头排序
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.numeric, numeric, bool) ///< 是否为数值列（启用右对齐与数值排序）

    [[nodiscard]] const std::string& title() const noexcept { return m_props.title; }
    [[nodiscard]] const std::string& summary() const noexcept { return m_props.summary; }
    void set_summary(std::string s) { m_props.summary = std::move(s); }
    [[nodiscard]] float width() const noexcept { return m_props.width; }
    [[nodiscard]] bool sortable() const noexcept { return m_props.sortable; }
    [[nodiscard]] bool numeric() const noexcept { return m_props.numeric; }

private:
    struct Props {
        std::string title;
        std::string summary;
        float width{140.0f};
        bool sortable{true};
        bool numeric{false};
    } m_props;
};

// 交互状态快照 (只读传递给样式层)
struct DataGridInteractiveState {
    int hovered_col{-1};
    int hover_divider{-1};
    int resizing_col{-1};
    int dragging_col{-1};
    int drop_vis_slot{-1};
    float drag_cur_x{0.0f};
    int hovered_vis_row{-1};
    bool marquee_active{false};
    float marquee_start_x{0.0f};
    float marquee_start_cy{0.0f};
    float marquee_cur_x{0.0f};
    float marquee_cur_cy{0.0f};
};

} // namespace ktui
