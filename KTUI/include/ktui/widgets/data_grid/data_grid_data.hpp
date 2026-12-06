#pragma once

#include "../widget.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/pal/platform_types.hpp>
#include <memory>
#include <string>
#include <vector>

namespace ktui {

enum class DataGridSortDirection : uint8_t {
    None = 0,
    Ascending = 1,
    Descending = 2
};

enum class DataGridCellOverflow : uint8_t {
    Ellipsis = 0, // 列宽不足时自动以省略号 "..." 截断 (默认)
    Clip     = 1  // 列宽不足时直接硬裁剪
};

class DataGridColumn {
public:
    DataGridColumn() = default;
    DataGridColumn(std::string title, float width = 140.0f) {
        m_props.title = std::move(title);
        m_props.width = width;
    }

    KTUI_FLUENT_PROP(DataGridColumn, m_props.title, title, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.sortable, sortable, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGridColumn, m_props.numeric, numeric, bool)

    [[nodiscard]] const std::string& title() const noexcept { return m_props.title; }
    [[nodiscard]] float width() const noexcept { return m_props.width; }
    [[nodiscard]] bool sortable() const noexcept { return m_props.sortable; }
    [[nodiscard]] bool numeric() const noexcept { return m_props.numeric; }

private:
    struct Props {
        std::string title;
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
