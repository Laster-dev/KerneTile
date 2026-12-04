#pragma once

#include "data_grid_data.hpp"
#include "data_grid_style.hpp"
#include "../common/fluent_icons.hpp"
#include "../menu_flyout/menu_flyout_logic.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <numeric>

namespace ktui {

// WinUI 3 高性能虚拟化数据表格 (RenderDataGrid)
// 固定表头 + 点击表头升/降序排序 + O(1) 视口虚拟化渲染 (万行 120 FPS) + SmoothScrollPhysics & WinUIScrollBar
class RenderDataGrid : public RenderBox {
public:
    RenderDataGrid() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderDataGrid() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<DataGridColumn> columns,
                        std::vector<std::vector<std::string>> rows,
                        float row_height,
                        float width,
                        float height,
                        Fn<void(size_t)> on_row_selected,
                        DataGridCellOverflow cell_overflow = DataGridCellOverflow::Ellipsis);

    void set_cell_overflow(DataGridCellOverflow mode) noexcept {
        if (m_cell_overflow != mode) {
            m_cell_overflow = mode;
            mark_needs_paint();
        }
    }

    [[nodiscard]] DataGridCellOverflow cell_overflow() const noexcept { return m_cell_overflow; }

    [[nodiscard]] size_t row_count() const noexcept { return m_rows.size(); }
    [[nodiscard]] int sorted_column() const noexcept { return m_sort_col; }
    [[nodiscard]] DataGridSortDirection sort_direction() const noexcept { return m_sort_dir; }
    [[nodiscard]] int selected_row() const noexcept { return m_selected_orig_row; }
    [[nodiscard]] size_t selected_count() const noexcept {
        size_t c = 0;
        for (bool b : m_selected_mask) if (b) ++c;
        return c;
    }
    [[nodiscard]] size_t visible_row_count() const noexcept { return m_last_visible_count; }
    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_scroll.max_scroll(); }

    void set_rubber_band_enabled(bool enabled) noexcept {
        m_scroll.set_rubber_band_enabled(enabled);
    }
    [[nodiscard]] bool is_rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }
    [[nodiscard]] bool rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }

    void scroll_to(float offset) { m_scroll.scroll_to(offset); }
    void scroll_by(float delta_px) { m_scroll.scroll_by(delta_px); }

    void sort_by_column(size_t col_idx);

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

    void set_edge_feather(bool enabled, float feather_px = 20.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_edge_feather != enabled || std::abs(m_feather_size - f) > 0.01f) {
            m_edge_feather = enabled;
            m_feather_size = f;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_edge_feather; }

    void set_scroll_hairline(bool enabled, float fade_range = 18.0f) noexcept {
        const float fr = std::max(1.0f, fade_range);
        if (m_scroll_hairline != enabled || std::abs(m_hairline_fade_range - fr) > 0.01f) {
            m_scroll_hairline = enabled;
            m_hairline_fade_range = fr;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool scroll_hairline_enabled() const noexcept { return m_scroll_hairline; }

    void set_tabular_nums(bool enabled) noexcept {
        if (m_tabular_nums != enabled) {
            m_tabular_nums = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool tabular_nums_enabled() const noexcept { return m_tabular_nums; }

private:
    static constexpr float kHeaderH = 36.0f;
    inline static const std::string kEmpty{};

    // UTF-8 安全省略号截断 (列宽不足时将超出部分替换为 "...")
    static std::string truncate_with_ellipsis(const std::string& text, float max_w, float font_size);

    int find_visible_index(int orig_row) const noexcept {
        if (orig_row < 0) return -1;
        for (size_t i = 0; i < m_order.size(); ++i) {
            if (static_cast<int>(m_order[i]) == orig_row) return static_cast<int>(i);
        }
        return -1;
    }

    [[nodiscard]] std::vector<size_t> visible_col_indices() const;

    int hit_header_divider(Vec2 local) const noexcept;

    void update_marquee_selection();

    void compute_column_widths();

    int hit_header_col(Vec2 local) const noexcept;

    int compute_drop_vis_slot(float local_x) const noexcept;

    void reorder_column(size_t orig_col, int target_vis_slot);

    void show_header_column_menu(PointF global_pos);

    int hit_body_row(Vec2 local) const noexcept {
        if (local.y <= kHeaderH || local.y >= size().y - 1.0f) return -1;
        int idx = static_cast<int>(std::floor((local.y - kHeaderH - 1.0f + m_scroll.offset()) / m_row_height));
        return (idx >= 0 && idx < static_cast<int>(m_order.size())) ? idx : -1;
    }

    Rect body_rect() const noexcept {
        return Rect::from_xywh(1.0f, kHeaderH + 1.0f, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - kHeaderH - 2.0f));
    }

    void setup_behavior();

    std::vector<DataGridColumn> m_columns;
    std::vector<std::vector<std::string>> m_rows;
    std::vector<size_t> m_order;
    std::vector<size_t> m_col_order;
    std::vector<bool> m_col_visible;
    std::vector<float> m_col_widths;
    bool m_drag_col_tracking{false};
    int m_drag_col_candidate{-1};
    int m_dragging_col{-1};
    int m_drop_vis_slot{-1};
    float m_drag_start_x{0.0f};
    float m_drag_cur_x{0.0f};
    std::vector<bool> m_selected_mask;
    float m_row_height{34.0f};
    float m_width{0.0f};
    float m_height{320.0f};
    int m_sort_col{-1};
    DataGridSortDirection m_sort_dir{DataGridSortDirection::None};
    int m_hovered_col{-1};
    int m_hover_divider{-1};
    int m_resizing_col{-1};
    float m_resize_start_x{0.0f};
    float m_resize_start_w{0.0f};
    bool m_user_resized{false};
    int m_hovered_vis_row{-1};
    int m_selected_orig_row{-1};
    int m_anchor_vis_row{-1};
    float m_sel_anim_y{0.0f};
    bool m_sel_anim_init{false};
    bool m_has_sel_time{false};
    std::chrono::steady_clock::time_point m_last_sel_time{};
    bool m_marquee_tracking{false};
    bool m_marquee_active{false};
    float m_marquee_start_x{0.0f};
    float m_marquee_start_cy{0.0f};
    float m_marquee_cur_x{0.0f};
    float m_marquee_cur_cy{0.0f};
    size_t m_last_visible_count{0};
    ScrollableController m_scroll;
    TapGestureRecognizer m_tap{nullptr};
    HorizontalDragGestureRecognizer m_col_resize_drag{nullptr};
    bool m_arena_tap_active{false};
    bool m_arena_resize_active{false};
    DataGridCellOverflow m_cell_overflow{DataGridCellOverflow::Ellipsis};
    Fn<void(size_t)> m_on_row_selected;
    bool m_edge_feather{true};
    float m_feather_size{20.0f};
    bool m_scroll_hairline{false};
    float m_hairline_fade_range{18.0f};
    bool m_tabular_nums{false};
};

struct DataGridProps {
    std::vector<DataGridColumn> columns;
    std::vector<std::vector<std::string>> rows;
    float row_height{34.0f};
    float width{0.0f};
    float height{320.0f};
    Fn<void(size_t)> on_row_selected{nullptr};
    DataGridCellOverflow cell_overflow{DataGridCellOverflow::Ellipsis};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    bool scroll_hairline{false};
    float hairline_fade_range{18.0f};
    bool tabular_nums{false};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 DataGrid
class DataGrid : public FluentMixin<DataGrid, RenderDataGrid> {
public:
    DataGrid() = default;
    DataGrid(std::vector<DataGridColumn> cols, std::vector<std::vector<std::string>> rows = {}) {
        m_props.columns = std::move(cols);
        m_props.rows = std::move(rows);
    }

    KTUI_FLUENT_PROP(DataGrid, m_props.columns, columns, std::vector<DataGridColumn>)
    KTUI_FLUENT_PROP(DataGrid, m_props.rows, rows, std::vector<std::vector<std::string>>)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.row_height, row_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.height, height, float)
    KTUI_FLUENT_PROP(DataGrid, m_props.on_row_selected, on_row_selected, Fn<void(size_t)>)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.cell_overflow, cell_overflow, DataGridCellOverflow)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.rubber_band_overscroll, rubber_band_overscroll, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.edge_feather, edge_feather, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.feather_size, feather_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.scroll_hairline, scroll_hairline, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.hairline_fade_range, hairline_fade_range, float)
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.tabular_nums, tabular_nums, bool)

    DataGrid& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    DataGrid&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    DataGrid& columns(std::initializer_list<DataGridColumn> cols) & {
        m_props.columns.assign(cols.begin(), cols.end());
        return *this;
    }
    DataGrid&& columns(std::initializer_list<DataGridColumn> cols) && {
        m_props.columns.assign(cols.begin(), cols.end());
        return std::move(*this);
    }

    DataGrid& rows(std::initializer_list<std::vector<std::string>> list) & {
        m_props.rows.assign(list.begin(), list.end());
        return *this;
    }
    DataGrid&& rows(std::initializer_list<std::vector<std::string>> list) && {
        m_props.rows.assign(list.begin(), list.end());
        return std::move(*this);
    }

    DataGrid& rubber_band(bool enabled) & noexcept {
        m_props.rubber_band_overscroll = enabled;
        return *this;
    }
    DataGrid&& rubber_band(bool enabled) && noexcept {
        m_props.rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    DataGrid& feather(bool enabled, float size = 20.0f) & noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    DataGrid&& feather(bool enabled, float size = 20.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    DataGridProps m_props;
};

class DataGridWidget : public Widget {
public:
    explicit DataGridWidget(const DataGridProps& desc) : m_desc(desc) {}
    explicit DataGridWidget(DataGridProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~DataGridWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDataGrid>();
        node->set_properties(m_desc.columns, m_desc.rows, m_desc.row_height, m_desc.width, m_desc.height, m_desc.on_row_selected, m_desc.cell_overflow);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
        node->set_tabular_nums(m_desc.tabular_nums);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderDataGrid>(node)) {
            n->set_properties(m_desc.columns, m_desc.rows, m_desc.row_height, m_desc.width, m_desc.height, m_desc.on_row_selected, m_desc.cell_overflow);
            n->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
            n->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
            n->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
            n->set_tabular_nums(m_desc.tabular_nums);
        }
        apply_bindings(node);
    }

private:
    DataGridProps m_desc;
};

inline DataGrid::operator WidgetPtr() const& {
    return finalize_widget(make_widget<DataGridWidget>(m_props));
}
inline DataGrid::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<DataGridWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
