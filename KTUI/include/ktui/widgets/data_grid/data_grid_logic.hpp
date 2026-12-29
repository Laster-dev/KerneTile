#pragma once

#include "data_grid_data.hpp"
#include "data_grid_style.hpp"
#include "../menu_flyout/menu_flyout_logic.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/binding/observable_list.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <numeric>
#include <type_traits>
#include <unordered_map>

namespace ktui {

// DataGrid 表头右键上下文菜单命中与定制信息
struct DataGridHeaderContextMenuEvent {
    class RenderDataGrid* grid{nullptr};         ///< 触发表头菜单的表格节点指针（异步回调请配合 alive_token() 判活）
    int vis_col{-1};                             ///< 命中的可见列索引（未命中为 -1）
    int orig_col{-1};                            ///< 命中的原始数据列索引（未命中为 -1）
    Vec2 local_pos{};                            ///< 相对 DataGrid 左上角的局部坐标
    PointF global_pos{};                         ///< 相对窗口客户区的全局坐标
    std::vector<MenuFlyoutItem> default_items;   ///< 内置默认表头列显隐与重置菜单项（可追加/修改或直接返回全新列表）
};

// WinUI 3 高性能虚拟化数据表格 (RenderDataGrid - Logic Layer)
// 固定表头 + 点击表头升/降序排序 + 列宽拖拽/列重排/右键显隐 + 拉框多选 + O(1) 视口虚拟化
// 所有绘制与选中条动画完全委托给可插拔的 IDataGridStyle
class RenderDataGrid : public RenderBox, public StyleHost {
public:
    RenderDataGrid() noexcept
        : m_style(StyleRegistry::create<IDataGridStyle, FluentDataGridStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderDataGrid() override {
        m_selection_binding.reset();
        m_subscription.suspend();
        invalidate_alive_token();
        m_popup.close();
    }

    void on_mounted() override {
        RenderBox::on_mounted();
        // Resume the model first so the fresh row snapshot reconciles it exactly once.
        if (m_subscription.suspended()) connect_selection();
        m_subscription.resume();
    }

    void on_unmounted() override {
        m_selection_binding.reset();
        m_subscription.suspend();
        m_popup.close();
        RenderBox::on_unmounted();
    }

    // 增量行更新接口（保留用户拖拽列宽、列顺序、显隐与滚动状态，排序态自动维持）
    void insert_row(size_t index, std::vector<std::string> row);
    void erase_row(size_t index);
    void update_row(size_t index, std::vector<std::string> row);
    void reset_rows(std::vector<std::vector<std::string>> rows);

    // 任务管理器级树形多列行（TreeDataGrid）与双行汇总表头接口
    void set_tree_rows(std::vector<DataGridRow> tree_rows);
    bool select_row_by_id(const std::string& row_id, bool scroll_into_view = true);
    bool toggle_row_expanded(size_t flat_row_idx);
    void update_column_summary(size_t col_idx, std::string summary);
    void set_on_row_expanded(Fn<void(const std::string&, bool)> cb) { m_on_row_expanded = std::move(cb); }
    void set_context_menu_builder(Fn<std::vector<MenuFlyoutItem>(const DataGridContextMenuEvent&)> builder) {
        m_context_menu_builder = std::move(builder);
    }
    void set_context_menu_items(std::vector<MenuFlyoutItem> items) {
        m_context_menu_items = std::move(items);
    }
    void set_header_context_menu_builder(
        Fn<std::vector<MenuFlyoutItem>(const DataGridHeaderContextMenuEvent&)> builder) {
        m_header_context_menu_builder = std::move(builder);
    }
    void set_header_context_menu_items(std::vector<MenuFlyoutItem> items) {
        m_header_context_menu_items = std::move(items);
    }
    [[nodiscard]] bool has_tree_rows() const noexcept { return !m_tree_rows.empty(); }
    [[nodiscard]] bool has_summary_header() const noexcept {
        for (const auto& c : m_columns) {
            if (!c.summary().empty()) return true;
        }
        return false;
    }

    // 表头与列定义动态修改及外观定制接口
    void set_columns(std::vector<DataGridColumn> columns);
    bool update_column(size_t col_idx, const DataGridColumn& col);
    bool set_column_title(size_t col_idx, std::string title);
    bool set_column_icon(size_t col_idx, std::string icon_svg, std::optional<Color> tint = std::nullopt);
    bool set_column_width(size_t col_idx, float width);
    bool set_column_visible(size_t col_idx, bool visible);
    void insert_column(size_t index, DataGridColumn col);
    bool erase_column(size_t index);
    [[nodiscard]] const std::vector<DataGridColumn>& columns() const noexcept { return m_columns; }
    [[nodiscard]] const std::vector<float>& column_widths() const noexcept { return m_col_widths; }
    [[nodiscard]] const std::vector<std::vector<std::string>>& rows() const noexcept { return m_rows; }
    [[nodiscard]] const std::vector<DataGridRowVisual>& row_visuals() const noexcept { return m_row_visuals; }
    [[nodiscard]] const std::vector<size_t>& row_order() const noexcept { return m_order; }
    [[nodiscard]] int hit_body_col(Vec2 local) const noexcept;
    [[nodiscard]] int hit_sticky_group_header_orig(Vec2 local) const noexcept;
    [[nodiscard]] int hit_body_row(Vec2 local) const noexcept {
        const float hh = header_height();
        if (local.y <= hh || local.y >= size().y - 1.0f) return -1;
        const float target_y = local.y - hh - 1.0f + m_scroll.offset();
        if (target_y < 0.0f) return -1;
        if (!m_row_tops.empty() && m_row_tops.size() == m_order.size() + 1) {
            if (target_y >= m_row_tops.back()) return -1;
            auto it = std::upper_bound(m_row_tops.begin(), m_row_tops.end(), target_y);
            if (it == m_row_tops.begin()) return -1;
            const size_t idx = static_cast<size_t>(std::distance(m_row_tops.begin(), it) - 1);
            return (idx < m_order.size()) ? static_cast<int>(idx) : -1;
        }
        int idx = static_cast<int>(std::floor(target_y / m_style_config.row_height));
        return (idx >= 0 && idx < static_cast<int>(m_order.size())) ? idx : -1;
    }

    void set_row_height(float row_height) noexcept {
        const float rh = std::max(26.0f, row_height);
        if (std::abs(m_style_config.row_height - rh) > 0.01f) {
            m_style_config.row_height = rh;
            if (!m_tree_rows.empty()) {
                flatten_tree_rows(true);
            }
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] float row_height() const noexcept { return m_style_config.row_height; }

    void set_header_height(float hh) noexcept {
        const float v = (hh > 0.0f) ? std::max(20.0f, hh) : 0.0f;
        if (std::abs(m_style_config.header_height - v) > 0.01f) {
            m_style_config.header_height = v;
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] float header_height() const noexcept {
        const bool sum = has_summary_header();
        return m_style ? m_style->effective_header_height(m_style_config, sum)
                       : (m_style_config.header_height > 0.0f ? std::max(20.0f, m_style_config.header_height)
                                                              : (sum ? 54.0f : 36.0f));
    }

    void set_header_background(std::optional<Color> bg) noexcept {
        if (m_style_config.header_background != bg) {
            m_style_config.header_background = bg;
            mark_needs_paint();
        }
    }
    void set_header_text_color(std::optional<Color> color) noexcept {
        if (m_style_config.header_text_color != color) {
            m_style_config.header_text_color = color;
            mark_needs_paint();
        }
    }
    void set_header_font_size(float font_size) noexcept {
        const float fs = (font_size > 0.0f) ? font_size : 0.0f;
        if (std::abs(m_style_config.header_font_size - fs) > 0.01f) {
            m_style_config.header_font_size = fs;
            mark_needs_paint();
        }
    }
    void set_header_font_weight(std::optional<FontWeight> weight) noexcept {
        if (m_style_config.header_font_weight != weight) {
            m_style_config.header_font_weight = weight;
            mark_needs_paint();
        }
    }
    void set_header_font_family(std::string family) {
        if (m_style_config.header_font_family != family) {
            m_style_config.header_font_family = std::move(family);
            mark_needs_paint();
        }
    }

    void set_list_unsub(Fn<void()> unsub) {
        m_subscription.set_unsub(std::move(unsub));
    }

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IDataGridStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IDataGridStyle, FluentDataGridStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IDataGridStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<DataGridColumn> columns,
                        std::vector<std::vector<std::string>> rows,
                        float row_height,
                        float width,
                        float height,
                        Fn<void(size_t)> on_row_selected,
                        DataGridCellOverflow cell_overflow = DataGridCellOverflow::Ellipsis);

    void set_cell_overflow(DataGridCellOverflow mode) noexcept {
        if (m_style_config.cell_overflow != mode) {
            m_style_config.cell_overflow = mode;
            mark_needs_paint();
        }
    }

    [[nodiscard]] DataGridCellOverflow cell_overflow() const noexcept { return m_style_config.cell_overflow; }

    [[nodiscard]] size_t row_count() const noexcept {
        if (m_row_visuals.empty()) return m_rows.size();
        size_t cnt = 0;
        for (const auto& rv : m_row_visuals) {
            if (!rv.collapsing) ++cnt;
        }
        return cnt;
    }
    // Number of full sorts on flat rows, excluding order resets.
    [[nodiscard]] size_t row_sort_count() const noexcept { return m_row_sort_count; }
    [[nodiscard]] int sorted_column() const noexcept { return m_sort_col; }
    [[nodiscard]] DataGridSortDirection sort_direction() const noexcept { return m_sort_dir; }
    void set_sort_state(int col, DataGridSortDirection dir) {
        if (col < 0 || static_cast<size_t>(col) >= m_columns.size() || dir == DataGridSortDirection::None) {
            m_sort_col = -1;
            m_sort_dir = DataGridSortDirection::None;
        } else {
            m_sort_col = col;
            m_sort_dir = dir;
        }
        rebuild_row_order_preserve_sort();
        mark_needs_paint();
    }
    [[nodiscard]] int selected_row() const noexcept { return m_selected_orig_row; }
    [[nodiscard]] size_t selected_count() const noexcept { return m_selected_count; }
    // Unique IDs on the current page, with the primary selection last.
    [[nodiscard]] std::vector<std::string> selected_ids() const;
    [[nodiscard]] std::vector<size_t> selected_rows() const {
        std::vector<size_t> out;
        out.reserve(m_selected_count);
        for (size_t i = 0; i < m_selected_mask.size(); ++i) {
            if (m_selected_mask[i]) out.push_back(i);
        }
        return out;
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
    void mark_needs_paint() override {
        m_has_hover_only_dirty = false;
        RenderBox::mark_needs_paint();
    }
    bool take_local_dirty_rect_logical(Rect& out_local_rect) noexcept override;
    bool try_direct_cpu_scroll_repaint(
        kernetile::KerneTileRenderer* renderer,
        uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
        float render_scale, bool pixel_snapping,
        Vec2 world_origin_logical,
        const Rect& clip_px,
        std::span<const kernetile::core::UiPrimitive> backdrop_prims,
        uint32_t& out_dirty_x, uint32_t& out_dirty_y,
        uint32_t& out_dirty_w, uint32_t& out_dirty_h) override;

    void set_edge_feather(bool enabled, float feather_px = 20.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_style_config.edge_feather != enabled || std::abs(m_style_config.feather_size - f) > 0.01f) {
            m_style_config.edge_feather = enabled;
            m_style_config.feather_size = f;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_style_config.edge_feather; }
    void set_show_border(bool show) noexcept {
        if (m_style_config.show_border != show) {
            m_style_config.show_border = show;
            mark_needs_paint();
        }
    }

    void set_multi_select(bool enabled) noexcept {
        if (m_multi_select != enabled) {
            m_multi_select = enabled;
            if (!enabled && m_selection_binding) {
                restore_selection(capture_selection());
                return;
            }
            if (!m_multi_select && m_selected_count > 1) {
                std::fill(m_selected_mask.begin(), m_selected_mask.end(), false);
                m_selected_count = 0;
                if (m_selected_orig_row >= 0 && static_cast<size_t>(m_selected_orig_row) < m_selected_mask.size()) {
                    m_selected_mask[static_cast<size_t>(m_selected_orig_row)] = true;
                    m_selected_count = 1;
                }
                mark_needs_paint();
            }
        }
    }
    [[nodiscard]] bool multi_select_enabled() const noexcept { return m_multi_select; }

    void set_scrollbar_layout_mode(ScrollBarLayoutMode mode) noexcept {
        if (m_style_config.scrollbar_mode != mode) {
            m_style_config.scrollbar_mode = mode;
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] ScrollBarLayoutMode scrollbar_layout_mode() const noexcept {
        return m_style_config.scrollbar_mode;
    }

    void set_tabular_nums(bool enabled) noexcept {
        if (m_style_config.tabular_nums != enabled) {
            m_style_config.tabular_nums = enabled;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool tabular_nums_enabled() const noexcept { return m_style_config.tabular_nums; }

private:
    inline static const std::string kEmpty{};

    [[nodiscard]] float total_content_height() const noexcept {
        return !m_row_tops.empty() ? m_row_tops.back()
                                   : static_cast<float>(m_rows.size()) * m_style_config.row_height;
    }

    [[nodiscard]] float row_top_y(size_t vis_row) const noexcept {
        if (!m_row_tops.empty() && vis_row < m_row_tops.size()) return m_row_tops[vis_row];
        return static_cast<float>(vis_row) * m_style_config.row_height;
    }

    [[nodiscard]] float row_bottom_y(size_t vis_row) const noexcept {
        if (!m_row_tops.empty() && vis_row + 1 < m_row_tops.size()) return m_row_tops[vis_row + 1];
        return static_cast<float>(vis_row + 1) * m_style_config.row_height;
    }

    [[nodiscard]] static std::string row_anim_key(const DataGridRow& r, const std::vector<size_t>& path);
    [[nodiscard]] float get_expand_anim(const std::string& key, bool fallback_expanded) const noexcept;
    void set_expand_anim(const std::string& key, float v);
    void sync_expand_anim_targets(const std::vector<DataGridRow>& list, std::vector<size_t>& path, bool snap);
    bool step_expand_recursive(const std::vector<DataGridRow>& list, std::vector<size_t>& path, float k, bool& changed);
    bool step_expand_animations();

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
    void show_header_column_menu(Vec2 local_pos, PointF global_pos);
    bool show_body_context_menu(Vec2 local_pos, PointF global_pos);

    Rect body_rect() const noexcept {
        const float hh = header_height();
        const float inset = m_style_config.show_border ? 1.0f : 0.0f;
        return Rect::from_xywh(inset, hh + inset,
                               std::max(0.0f, size().x - inset * 2.0f),
                               std::max(0.0f, size().y - hh - inset * 2.0f));
    }

    friend class DataGridWidget;
    friend class DataGrid;
    using IdList = std::vector<std::string>;
    struct RowKeys {
        static constexpr int missing = -1;
        static constexpr int duplicate = -2;
        IdList ids;
        std::unordered_map<std::string, int> index;
        uint64_t clear_generation{0};
        void add(size_t i);
        void rebuild();
        [[nodiscard]] int find(const std::string& id) const;
    };
    struct Selection {
        IdList ids;
        std::string anchor;
    };
    [[nodiscard]] Selection capture_selection() const;
    void restore_selection(Selection selection);
    void clear_selection();
    void publish_selection();
    void connect_selection();
    void replace_bound_rows(std::vector<std::vector<std::string>> rows, std::optional<IdList> ids,
                            bool remap, uint64_t clear_generation);
    void insert_bound_row(size_t index, std::vector<std::string> row, std::string id);
    void update_bound_row(size_t index, std::vector<std::string> row, std::string id);
    void sort_flat_rows();
    void update_bound_properties(std::vector<DataGridColumn> columns, float row_height,
                                 float width, float height, Fn<void(size_t)> on_row_selected,
                                 DataGridCellOverflow cell_overflow);
    void flatten_tree_rows(bool preserve_selection = false);
    bool hit_row_expand_chevron(size_t vis_row, Vec2 local_pos) const noexcept;
    void rebuild_row_order_preserve_sort();
    void setup_behavior();

    std::unique_ptr<IDataGridStyle> m_style;
    detail::ListSubscription<RenderDataGrid> m_subscription;
    Fn<void(const std::string&, bool)> m_on_row_expanded{nullptr};
    std::vector<DataGridRow> m_tree_rows;
    std::vector<DataGridRowVisual> m_row_visuals;
    std::vector<std::vector<size_t>> m_row_paths;
    std::vector<float> m_row_tops;
    std::vector<std::pair<std::string, float>> m_expand_anim;
    bool m_expand_anim_active{false};
    std::chrono::steady_clock::time_point m_last_expand_time{};
    DataGridStyleConfig m_style_config{};
    std::vector<DataGridColumn> m_columns;
    std::vector<std::vector<std::string>> m_rows;
    std::unique_ptr<RowKeys> m_row_keys;
    std::shared_ptr<Property<IdList>> m_selection_model;
    std::optional<TwoWayBinding<IdList>> m_selection_binding;
    bool m_preserve_selection{true};
    bool m_keep_missing_ids{false};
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
    size_t m_row_sort_count{0};
    int m_sort_col{-1};
    DataGridSortDirection m_sort_dir{DataGridSortDirection::None};
    int m_hovered_col{-1};
    int m_hover_divider{-1};
    int m_resizing_col{-1};
    float m_resize_start_x{0.0f};
    float m_resize_start_w{0.0f};
    bool m_user_resized{false};
    int m_hovered_vis_row{-1};
    int m_prev_hovered_vis_row{-1};
    bool m_has_hover_only_dirty{false};
    int32_t m_last_paint_phys_x{0};
    int32_t m_last_paint_phys_y{0};
    float m_last_paint_scale{1.0f};
    int m_last_paint_hovered_vis_row{-1};
    int m_last_paint_selected_orig_row{-1};
    size_t m_last_paint_selected_count{0};
    bool m_has_last_paint_scroll{false};
    int m_selected_orig_row{-1};
    int m_anchor_orig_row{-1};
    bool m_multi_select{true};
    float m_reserved_right{0.0f};
    float m_reserved_bottom{0.0f};
    void update_reserved_scroll_gutters() noexcept;
    bool m_marquee_tracking{false};
    bool m_marquee_active{false};
    float m_marquee_start_x{0.0f};
    float m_marquee_start_cy{0.0f};
    float m_marquee_cur_x{0.0f};
    float m_marquee_cur_cy{0.0f};
    float m_marquee_last_local_y{0.0f};
    bool m_marquee_has_tick{false};
    std::chrono::steady_clock::time_point m_marquee_last_tick{};
    size_t m_last_visible_count{0};
    ScrollableController m_scroll;
    TapGestureRecognizer m_tap{nullptr};
    HorizontalDragGestureRecognizer m_col_resize_drag{nullptr};
    bool m_arena_tap_active{false};
    bool m_arena_resize_active{false};
    Fn<void(size_t)> m_on_row_selected;
    Fn<std::vector<MenuFlyoutItem>(const DataGridContextMenuEvent&)> m_context_menu_builder{nullptr};
    std::vector<MenuFlyoutItem> m_context_menu_items;
    Fn<std::vector<MenuFlyoutItem>(const DataGridHeaderContextMenuEvent&)> m_header_context_menu_builder{nullptr};
    std::vector<MenuFlyoutItem> m_header_context_menu_items;
    PopupHandle m_popup;
    size_t m_selected_count{0};
    SmoothScrollPhysics m_hscroll;
    WinUIScrollBar m_hbar;
    float m_total_col_width{0.0f};

    void update_hscroll_bounds() noexcept;
    [[nodiscard]] Rect hscroll_viewport() const noexcept;

    // Type-Ahead 键盘首字母/前缀快速跳转 (Windows 任务管理器 / Explorer ListView 体验)
    std::string m_typeahead_buf;
    std::chrono::steady_clock::time_point m_typeahead_time{};
    void select_vis_row_single(size_t vis_row);
    void scroll_vis_row_into_view(size_t vis_row, bool center_if_far = false) noexcept;
    bool jump_to_typeahead_char(char ch);
};

struct DataGridProps {
    std::vector<DataGridColumn> columns;
    std::vector<std::vector<std::string>> rows;
    std::vector<DataGridRow> tree_rows;
    Fn<void(const std::string&, bool)> on_row_expanded{nullptr};
    Fn<std::vector<MenuFlyoutItem>(const DataGridContextMenuEvent&)> context_menu_builder{nullptr};
    std::vector<MenuFlyoutItem> context_menu_items;
    Fn<std::vector<MenuFlyoutItem>(const DataGridHeaderContextMenuEvent&)> header_context_menu_builder{nullptr};
    std::vector<MenuFlyoutItem> header_context_menu_items;
    float row_height{34.0f};
    float header_height{0.0f};
    float width{0.0f};
    float height{320.0f};
    Fn<void(size_t)> on_row_selected{nullptr};
    DataGridCellOverflow cell_overflow{DataGridCellOverflow::Ellipsis};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    bool multi_select{true};
    ScrollBarLayoutMode scrollbar_mode{ScrollBarLayoutMode::Overlay};
    bool tabular_nums{false};
    bool show_border{true};
    std::optional<Color> header_background{};
    std::optional<Color> header_text_color{};
    float header_font_size{0.0f};
    std::optional<FontWeight> header_font_weight{};
    std::string header_font_family{};
    StyleFactory<IDataGridStyle> style_factory{};
    uintptr_t style_tag{0};
    detail::ListSubscription<RenderDataGrid>::Descriptor list_binding;
    bool keyed{false};
    bool preserve_selection{true};
    bool keep_missing_selected_ids{false};
    std::optional<State<std::vector<std::string>>> selected_ids;
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 DataGrid
class DataGrid : public FluentMixin<DataGrid, RenderDataGrid> {
public:
    DataGrid() = default;
    DataGrid(std::vector<DataGridColumn> cols, std::vector<std::vector<std::string>> rows = {}) {
        m_props.columns = std::move(cols);
        m_props.rows = std::move(rows);
    }

    KTUI_FLUENT_PROP(DataGrid, m_props.columns, columns, std::vector<DataGridColumn>) ///< 固定列数或表格列定义集合
    KTUI_FLUENT_PROP(DataGrid, m_props.rows, rows, std::vector<std::vector<std::string>>) ///< 数据表格二维行数据集合
    KTUI_FLUENT_PROP(DataGrid, m_props.tree_rows, tree_rows, std::vector<DataGridRow>) ///< 可展开树形多列行集合（支持分组头、子进程展开与热力图单元格）
    KTUI_FLUENT_PROP(DataGrid, m_props.on_row_expanded, on_row_expanded, Fn<void(const std::string&, bool)>) ///< 树形行展开或折叠时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.row_height, row_height, float) ///< 数据表格单行高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.header_height, header_height, float) ///< 自定义表头高度（0.0f 为样式默认）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP(DataGrid, m_props.on_row_selected, on_row_selected, Fn<void(size_t)>) ///< 选中表格行时触发的回调
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.cell_overflow, cell_overflow, DataGridCellOverflow) ///< 表格单元格文本溢出处理策略
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.rubber_band_overscroll, rubber_band_overscroll, bool) ///< 滚动越界时是否启用物理橡皮筋回弹
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.edge_feather, edge_feather, bool) ///< 是否在滚动视口边缘启用柔和渐隐羽化
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.feather_size, feather_size, float) ///< 滚动边缘羽化区域高度/宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.multi_select, multi_select, bool) ///< 是否允许多行选择（Ctrl/Shift/拖拽框选），默认 true
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.preserve_selection, preserve_selection, bool) ///< 按唯一行键恢复整批刷新后的选择
    KTUI_FLUENT_PROP(DataGrid, m_props.selected_ids, bind_selected_ids, State<std::vector<std::string>>) ///< 双向绑定选中 ID，末项为主选
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.keep_missing_selected_ids, keep_missing_selected_ids, bool) ///< 分页时在绑定状态中保留当前页缺席的 ID
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.show_border, show_border, bool) ///< 是否绘制外围 1px 边框（嵌入 NavigationView 全铺页面时可设为 false）
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.scrollbar_mode, scrollbar_layout_mode, ScrollBarLayoutMode) ///< 滚动条布局模式（Overlay 悬浮 / ReserveSpace 占用独立空间）
    DataGrid& overlay_scrollbar(bool overlay) & noexcept {
        m_props.scrollbar_mode = overlay ? ScrollBarLayoutMode::Overlay : ScrollBarLayoutMode::ReserveSpace;
        return *this;
    }
    DataGrid&& overlay_scrollbar(bool overlay) && noexcept {
        m_props.scrollbar_mode = overlay ? ScrollBarLayoutMode::Overlay : ScrollBarLayoutMode::ReserveSpace;
        return std::move(*this);
    }
    DataGrid& reserve_scrollbar_space(bool reserve) & noexcept {
        m_props.scrollbar_mode = reserve ? ScrollBarLayoutMode::ReserveSpace : ScrollBarLayoutMode::Overlay;
        return *this;
    }
    DataGrid&& reserve_scrollbar_space(bool reserve) && noexcept {
        m_props.scrollbar_mode = reserve ? ScrollBarLayoutMode::ReserveSpace : ScrollBarLayoutMode::Overlay;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.tabular_nums, tabular_nums, bool) ///< 是否启用等宽数字（防止实时刷新数字左右抖动）
    KTUI_FLUENT_PROP(DataGrid, m_props.header_background, header_background, std::optional<Color>) ///< 自定义表头背景色
    KTUI_FLUENT_PROP(DataGrid, m_props.header_text_color, header_text_color, std::optional<Color>) ///< 自定义表头文字颜色
    KTUI_FLUENT_PROP_NOEXCEPT(DataGrid, m_props.header_font_size, header_font_size, float) ///< 自定义表头字号（0.0f 为默认）
    KTUI_FLUENT_PROP(DataGrid, m_props.header_font_weight, header_font_weight, std::optional<FontWeight>) ///< 自定义表头字重
    KTUI_FLUENT_PROP(DataGrid, m_props.header_font_family, header_font_family, std::string) ///< 自定义表头字体族
    KTUI_FLUENT_PROP(DataGrid, m_props.context_menu_builder, context_menu_builder, Fn<std::vector<MenuFlyoutItem>(const DataGridContextMenuEvent&)>) ///< 表体右键上下文菜单动态构建回调
    KTUI_FLUENT_PROP(DataGrid, m_props.context_menu_items, context_menu, std::vector<MenuFlyoutItem>) ///< 静态表体右键上下文菜单项列表

    DataGrid& context_menu(std::initializer_list<MenuFlyoutItem> items) & {
        m_props.context_menu_items.assign(items.begin(), items.end());
        return *this;
    }
    DataGrid&& context_menu(std::initializer_list<MenuFlyoutItem> items) && {
        m_props.context_menu_items.assign(items.begin(), items.end());
        return std::move(*this);
    }
    KTUI_FLUENT_PROP(DataGrid, m_props.header_context_menu_builder, header_context_menu_builder, Fn<std::vector<MenuFlyoutItem>(const DataGridHeaderContextMenuEvent&)>) ///< 表头右键上下文菜单扩展或完全重写回调（ev.default_items 含默认列显隐与重置项）
    KTUI_FLUENT_PROP(DataGrid, m_props.header_context_menu_items, header_context_menu, std::vector<MenuFlyoutItem>) ///< 静态表头右键上下文菜单项列表（设置非空时替换默认表头菜单）

    DataGrid& header_context_menu(std::initializer_list<MenuFlyoutItem> items) & {
        m_props.header_context_menu_items.assign(items.begin(), items.end());
        return *this;
    }
    DataGrid&& header_context_menu(std::initializer_list<MenuFlyoutItem> items) && {
        m_props.header_context_menu_items.assign(items.begin(), items.end());
        return std::move(*this);
    }

    DataGrid& header_background(Color c) & noexcept { m_props.header_background = c; return *this; }
    DataGrid&& header_background(Color c) && noexcept { m_props.header_background = c; return std::move(*this); }
    DataGrid& header_bg(Color c) & noexcept { m_props.header_background = c; return *this; }
    DataGrid&& header_bg(Color c) && noexcept { m_props.header_background = c; return std::move(*this); }
    DataGrid& header_text_color(Color c) & noexcept { m_props.header_text_color = c; return *this; }
    DataGrid&& header_text_color(Color c) && noexcept { m_props.header_text_color = c; return std::move(*this); }
    DataGrid& header_font_weight(FontWeight w) & noexcept { m_props.header_font_weight = w; return *this; }
    DataGrid&& header_font_weight(FontWeight w) && noexcept { m_props.header_font_weight = w; return std::move(*this); }

    // 控件级样式注入：按类型绑定自定义样式
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IDataGridStyle, ConcreteStyle>
    DataGrid& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IDataGridStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IDataGridStyle, ConcreteStyle>
    DataGrid&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    // 控件级样式注入：按带配置原型实例绑定自定义样式
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IDataGridStyle, std::decay_t<ConcreteStyle>>
    DataGrid& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IDataGridStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IDataGridStyle, std::decay_t<ConcreteStyle>>
    DataGrid&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    DataGrid& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    DataGrid&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    DataGrid& columns(std::initializer_list<DataGridColumn> cols) & { ///< 设置网格列数或表格列定义
        m_props.columns.assign(cols.begin(), cols.end());
        return *this;
    }
    DataGrid&& columns(std::initializer_list<DataGridColumn> cols) && {
        m_props.columns.assign(cols.begin(), cols.end());
        return std::move(*this);
    }

    DataGrid& rows(std::initializer_list<std::vector<std::string>> list) & { ///< 设置数据表格行数据集合
        m_props.rows.assign(list.begin(), list.end());
        return *this;
    }
    DataGrid&& rows(std::initializer_list<std::vector<std::string>> list) && {
        m_props.rows.assign(list.begin(), list.end());
        return std::move(*this);
    }

    DataGrid& tree_rows(std::initializer_list<DataGridRow> list) & { ///< 设置可展开树形多列行集合（TreeDataGrid 模式）
        m_props.tree_rows.assign(list.begin(), list.end());
        return *this;
    }
    DataGrid&& tree_rows(std::initializer_list<DataGridRow> list) && {
        m_props.tree_rows.assign(list.begin(), list.end());
        return std::move(*this);
    }

    DataGrid& rubber_band(bool enabled) & noexcept { ///< 开启/关闭滚动越界橡皮筋回弹
        m_props.rubber_band_overscroll = enabled;
        return *this;
    }
    DataGrid&& rubber_band(bool enabled) && noexcept {
        m_props.rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    DataGrid& feather(bool enabled, float size = 20.0f) & noexcept { ///< 开启/关闭滚动边缘羽化效果及尺寸
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    DataGrid&& feather(bool enabled, float size = 20.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    // 绑定 ObservableList<T> 实现表格行增删改局部 Diff 联动
    template <typename T>
    DataGrid& bind_rows(ObservableList<T>& list, std::type_identity_t<Fn<std::vector<std::string>(const T&)>> mapper,
                        std::type_identity_t<Fn<std::string(const T&)>> row_key = nullptr) & {
        m_props.rows.clear();
        m_props.keyed = static_cast<bool>(row_key);
        m_props.list_binding = detail::ListSubscription<RenderDataGrid>::make(list,
            [mapper = std::move(mapper), key = std::move(row_key)](RenderDataGrid& node,
                const ObservableList<T>* source, const ListChangeEvent& ev, bool remap) {
                if (source && (ev.type == ListChangeType::Added || ev.type == ListChangeType::Updated)
                    && ev.index < source->size()) {
                    const auto& item = (*source)[ev.index];
                    auto id = key ? key(item) : std::string{};
                    if (ev.type == ListChangeType::Added) node.insert_bound_row(ev.index, mapper(item), std::move(id));
                    else node.update_bound_row(ev.index, mapper(item), std::move(id));
                } else if (source && ev.type == ListChangeType::Removed) {
                    node.erase_row(ev.index);
                } else {
                    std::vector<std::vector<std::string>> rows;
                    std::optional<std::vector<std::string>> ids;
                    if (source) {
                        rows.reserve(source->size());
                        if (key) ids.emplace().reserve(source->size());
                        for (const auto& item : *source) {
                            if (ids) ids->push_back(key(item));
                            rows.push_back(mapper(item));
                        }
                    }
                    node.replace_bound_rows(std::move(rows), std::move(ids), remap,
                                            source ? source->clear_generation() : 0);
                }
            });
        return *this;
    }
    template <typename T>
    DataGrid&& bind_rows(ObservableList<T>& list, std::type_identity_t<Fn<std::vector<std::string>(const T&)>> mapper,
                         std::type_identity_t<Fn<std::string(const T&)>> row_key = nullptr) && {
        bind_rows(list, std::move(mapper), std::move(row_key));
        return std::move(*this);
    }

    // 绑定引用计数托管的 ListState<T>（推荐用于页面局部表格数据）
    template <typename T>
    DataGrid& bind_rows(ListState<T> state, std::type_identity_t<Fn<std::vector<std::string>(const T&)>> mapper,
                        std::type_identity_t<Fn<std::string(const T&)>> row_key = nullptr) & {
        bind_rows(state.list(), std::move(mapper), std::move(row_key));
        m_props.list_binding->owner = state.shared();
        return *this;
    }
    template <typename T>
    DataGrid&& bind_rows(ListState<T> state, std::type_identity_t<Fn<std::vector<std::string>(const T&)>> mapper,
                         std::type_identity_t<Fn<std::string(const T&)>> row_key = nullptr) && {
        bind_rows(std::move(state), std::move(mapper), std::move(row_key));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    DataGridProps m_props;
};

class DataGridWidget : public Widget {
public:
    explicit DataGridWidget(const DataGridProps& desc) : m_desc(desc) {}
    explicit DataGridWidget(DataGridProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~DataGridWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDataGrid>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderDataGrid>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                n->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderDataGrid>& node) {
        const auto binding = m_desc.tree_rows.empty() ? m_desc.list_binding : nullptr;
        const bool same_source = node->m_subscription.same_source(binding);
        auto model = binding && m_desc.keyed && m_desc.selected_ids ? m_desc.selected_ids->shared() : nullptr;
        const bool reset_model = !same_source && model && model == node->m_selection_model;
        if (!same_source || model != node->m_selection_model) {
            node->m_selection_binding.reset();
            node->m_selection_model.reset();
        }
        const bool prune = node->m_keep_missing_ids && !m_desc.keep_missing_selected_ids;
        node->m_keep_missing_ids = m_desc.keep_missing_selected_ids;
        node->m_preserve_selection = m_desc.preserve_selection;
        node->set_multi_select(m_desc.multi_select);
        if (same_source) {
            node->update_bound_properties(m_desc.columns, m_desc.row_height, m_desc.width,
                                          m_desc.height, m_desc.on_row_selected, m_desc.cell_overflow);
        } else {
            node->set_properties(m_desc.columns, m_desc.rows, m_desc.row_height, m_desc.width,
                                 m_desc.height, m_desc.on_row_selected, m_desc.cell_overflow);
        }
        node->m_subscription.bind(node, binding);
        if (reset_model) model->set({});
        node->m_selection_model = std::move(model);
        if (prune && node->m_selection_binding) node->restore_selection(node->capture_selection());
        if (!node->m_subscription.suspended()) node->connect_selection();
        node->set_on_row_expanded(m_desc.on_row_expanded);
        if (!m_desc.tree_rows.empty()) {
            node->set_tree_rows(m_desc.tree_rows);
        }
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_scrollbar_layout_mode(m_desc.scrollbar_mode);
        node->set_tabular_nums(m_desc.tabular_nums);
        node->set_show_border(m_desc.show_border);
        node->set_header_height(m_desc.header_height);
        node->set_header_background(m_desc.header_background);
        node->set_header_text_color(m_desc.header_text_color);
        node->set_header_font_size(m_desc.header_font_size);
        node->set_header_font_weight(m_desc.header_font_weight);
        node->set_header_font_family(m_desc.header_font_family);
        node->set_context_menu_builder(m_desc.context_menu_builder);
        node->set_context_menu_items(m_desc.context_menu_items);
        node->set_header_context_menu_builder(m_desc.header_context_menu_builder);
        node->set_header_context_menu_items(m_desc.header_context_menu_items);
    }

    DataGridProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline DataGrid::operator WidgetPtr() const& {
    return finalize_widget(make_widget<DataGridWidget>(m_props));
}
inline DataGrid::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<DataGridWidget>(std::move(m_props)));
}

// 语义别名：任务管理器级多列可展开树表
using TreeDataGrid = DataGrid;

} // namespace ktui
