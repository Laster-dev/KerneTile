#pragma once

#include "grid_data.hpp"
#include "grid_style.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace ktui {


// 网格跨列子项包装 (GridItem)
// 通过 flex_data().flex_grow 编码跨列数，零 RTTI 即可被 RenderGrid 识别
class RenderGridItem : public RenderBox {
public:
    explicit RenderGridItem(uint32_t col_span = 1) noexcept
        : m_col_span(std::max<uint32_t>(1, col_span)) {
        // 复用 FlexItemData 携带跨列提示 (RenderGrid 内部通过 grid_column_span() 读取)
        set_flex_data(FlexItemData{static_cast<float>(m_col_span), 0.0f, FlexFit::Tight, std::nullopt});
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_column_span(uint32_t span) noexcept {
        uint32_t s = std::max<uint32_t>(1, span);
        if (m_col_span != s) {
            m_col_span = s;
            set_flex_data(FlexItemData{static_cast<float>(m_col_span), 0.0f, FlexFit::Tight, std::nullopt});
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override {
        if (!m_child) {
            m_size = m_constraints.constrain(Vec2{0.0f, 0.0f});
            return;
        }
        m_child->layout(m_constraints, true);
        m_child->set_offset(Vec2{0.0f, 0.0f});
        m_size = m_constraints.constrain(m_child->size());
    }

private:
    uint32_t m_col_span{1};
    std::shared_ptr<RenderBox> m_child;
};

struct GridItemProps {
    uint32_t column_span{1};
    WidgetPtr child{nullptr};
};

class GridItem : public FluentMixin<GridItem, RenderGridItem> {
public:
    GridItem() = default;
    explicit GridItem(WidgetPtr child) { m_props.child = std::move(child); }
    GridItem(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(GridItem, m_props.column_span, column_span, uint32_t) ///< 当前网格项横向跨越的列数
    KTUI_FLUENT_PROP_NOEXCEPT(GridItem, m_props.column_span, span, uint32_t) ///< 网格项跨列数
    KTUI_FLUENT_PROP(GridItem, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    GridItemProps m_props;
};

class GridItemWidget : public Widget {
public:
    explicit GridItemWidget(const GridItemProps& desc) : m_desc(desc) {}
    explicit GridItemWidget(GridItemProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderGridItem>(m_desc.column_span);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto gi = std::static_pointer_cast<RenderGridItem>(node)) {
            gi->set_column_span(m_desc.column_span);
            reconcile_single_child(
                m_desc.child, *gi,
                [](const RenderGridItem& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderGridItem& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    GridItemProps m_desc;
};

inline GridItem::operator WidgetPtr() const& {
    return finalize_widget(make_widget<GridItemWidget>(m_props));
}
inline GridItem::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<GridItemWidget>(std::move(m_props)));
}

// 二维网格布局渲染盒 (RenderGrid)
// 支持：
// 1. 固定列数 (columns)
// 2. 响应式自动列数 (min_item_width > 0，等价 CSS repeat(auto-fit, minmax(min_item_width, 1fr)))
// 3. 比例权重轨道 (column_weights，等价 CSS 1fr 2fr 1fr)
// 4. 固定行高或自动行高 (cell_height <= 0 时每行自动对齐至该行最高子项)
// 5. 子项跨列 (GridItem { child }.column_span(2))
class RenderGrid : public RenderBox {
public:
    RenderGrid(uint32_t columns = 2,
               float min_item_width = 0.0f,
               std::vector<float> column_weights = {},
               float column_spacing = 8.0f,
               float row_spacing = 8.0f,
               float cell_height = -1.0f,
               EdgeInsets padding = EdgeInsets::zero()) noexcept
        : m_columns(std::max<uint32_t>(1, columns)),
          m_min_item_width(min_item_width),
          m_column_weights(std::move(column_weights)),
          m_column_spacing(column_spacing),
          m_row_spacing(row_spacing),
          m_cell_height(cell_height),
          m_padding(padding) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_columns(uint32_t cols) noexcept {
        uint32_t c = std::max<uint32_t>(1, cols);
        if (m_columns != c) { m_columns = c; mark_needs_layout(); }
    }
    void set_min_item_width(float w) noexcept {
        if (m_min_item_width != w) { m_min_item_width = w; mark_needs_layout(); }
    }
    void set_max_item_width(float w) noexcept {
        if (m_max_item_width != w) { m_max_item_width = w; mark_needs_layout(); }
    }
    void set_min_columns(uint32_t c) noexcept {
        uint32_t clamped = std::max<uint32_t>(1, c);
        if (m_min_columns != clamped) { m_min_columns = clamped; mark_needs_layout(); }
    }
    void set_max_columns(uint32_t c) noexcept {
        if (m_max_columns != c) { m_max_columns = c; mark_needs_layout(); }
    }
    void set_column_weights(std::vector<float> weights) {
        if (m_column_weights != weights) { m_column_weights = std::move(weights); mark_needs_layout(); }
    }
    void set_column_spacing(float s) noexcept {
        if (m_column_spacing != s) { m_column_spacing = s; mark_needs_layout(); }
    }
    void set_row_spacing(float s) noexcept {
        if (m_row_spacing != s) { m_row_spacing = s; mark_needs_layout(); }
    }
    void set_cell_height(float h) noexcept {
        if (m_cell_height != h) { m_cell_height = h; mark_needs_layout(); }
    }
    void set_padding(EdgeInsets p) noexcept {
        if (!(m_padding == p)) { m_padding = p; mark_needs_layout(); }
    }

    void set_child_boxes(std::vector<std::shared_ptr<RenderBox>> boxes) {
        while (first_child()) remove_child(first_child());
        m_child_boxes = std::move(boxes);
        for (auto& c : m_child_boxes) {
            if (c) append_child(c.get());
        }
        mark_needs_layout();
    }

    [[nodiscard]] uint32_t resolved_columns() const noexcept { return m_resolved_columns; }

    void perform_layout() override;

private:
    uint32_t m_columns{2};
    uint32_t m_resolved_columns{2};
    float m_min_item_width{0.0f};
    float m_max_item_width{0.0f};
    uint32_t m_min_columns{1};
    uint32_t m_max_columns{0};
    std::vector<float> m_column_weights;
    float m_column_spacing{8.0f};
    float m_row_spacing{8.0f};
    float m_cell_height{-1.0f};
    EdgeInsets m_padding{EdgeInsets::zero()};
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

struct GridProps {
    uint32_t columns{2};
    float min_item_width{0.0f};
    std::vector<float> column_weights{};
    float column_spacing{8.0f};
    float row_spacing{8.0f};
    float cell_height{-1.0f};
    EdgeInsets padding{EdgeInsets::zero()};
    float max_item_width{0.0f};
    uint32_t min_columns{1};
    uint32_t max_columns{0};
    std::vector<WidgetPtr> children{};
};

class Grid : public FluentMixin<Grid, RenderGrid> {
public:
    Grid() = default;
    Grid(std::initializer_list<WidgetPtr> items) {
        m_props.children.assign(items.begin(), items.end());
    }
    explicit Grid(std::vector<WidgetPtr> items) {
        m_props.children = std::move(items);
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.columns, columns, uint32_t) ///< 固定列数或表格列定义集合
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.min_item_width, min_item_width, float) ///< 自适应网格单列最小宽度（用于自动计算列数）
    KTUI_FLUENT_PROP(Grid, m_props.column_weights, column_weights, std::vector<float>) ///< 各列宽度分配比例权重列表
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.column_spacing, column_spacing, float) ///< 网格列间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.row_spacing, row_spacing, float) ///< 网格行间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.cell_height, cell_height, float) ///< 网格单元格固定高度（0 表示自适应）
    KTUI_FLUENT_PROP(Grid, m_props.children, children, std::vector<WidgetPtr>) ///< 子控件或子节点集合
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.max_item_width, max_item_width, float) ///< 自适应网格单列最大宽度
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.min_columns, min_columns, uint32_t) ///< 响应式网格允许的最小列数
    KTUI_FLUENT_PROP_NOEXCEPT(Grid, m_props.max_columns, max_columns, uint32_t) ///< 响应式网格允许的最大列数

    Grid& spacing(float col_and_row) & noexcept { ///< 同时设置水平与垂直间距
        m_props.column_spacing = col_and_row;
        m_props.row_spacing = col_and_row;
        return *this;
    }
    Grid&& spacing(float col_and_row) && noexcept {
        m_props.column_spacing = col_and_row;
        m_props.row_spacing = col_and_row;
        return std::move(*this);
    }
    Grid& spacing(float col, float row) & noexcept { ///< 同时设置水平与垂直间距
        m_props.column_spacing = col;
        m_props.row_spacing = row;
        return *this;
    }
    Grid&& spacing(float col, float row) && noexcept {
        m_props.column_spacing = col;
        m_props.row_spacing = row;
        return std::move(*this);
    }

    Grid& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; } ///< 设置内边距（支持单值、双值及四边）
    Grid&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    Grid& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; } ///< 设置内边距（支持单值、双值及四边）
    Grid&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    Grid& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; } ///< 设置内边距（支持单值、双值及四边）
    Grid&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }

    Grid& add(WidgetPtr child) & { ///< 追加子控件
        if (child) m_props.children.push_back(std::move(child));
        return *this;
    }
    Grid&& add(WidgetPtr child) && {
        if (child) m_props.children.push_back(std::move(child));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    GridProps m_props;
};

class GridWidget : public Widget {
public:
    explicit GridWidget(const GridProps& desc) : m_desc(desc) {}
    explicit GridWidget(GridProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderGrid>(
            m_desc.columns, m_desc.min_item_width, m_desc.column_weights,
            m_desc.column_spacing, m_desc.row_spacing, m_desc.cell_height, m_desc.padding);
        node->set_max_item_width(m_desc.max_item_width);
        node->set_min_columns(m_desc.min_columns);
        node->set_max_columns(m_desc.max_columns);
        m_child_boxes.clear();
        m_child_boxes.reserve(m_desc.children.size());
        for (auto& w : m_desc.children) {
            if (w) {
                auto cb = w->create_render_node();
                w->set_render_node(cb);
                m_child_boxes.push_back(cb);
            }
        }
        node->set_child_boxes(m_child_boxes);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto grid = std::static_pointer_cast<RenderGrid>(node)) {
            grid->set_columns(m_desc.columns);
            grid->set_min_item_width(m_desc.min_item_width);
            grid->set_max_item_width(m_desc.max_item_width);
            grid->set_min_columns(m_desc.min_columns);
            grid->set_max_columns(m_desc.max_columns);
            grid->set_column_weights(m_desc.column_weights);
            grid->set_column_spacing(m_desc.column_spacing);
            grid->set_row_spacing(m_desc.row_spacing);
            grid->set_cell_height(m_desc.cell_height);
            grid->set_padding(m_desc.padding);
            m_child_boxes.clear();
            m_child_boxes.reserve(m_desc.children.size());
            for (auto& w : m_desc.children) {
                if (w) {
                    auto existing = w->render_node();
                    if (!existing) {
                        existing = w->create_render_node();
                        w->set_render_node(existing);
                    } else {
                        w->update_render_node(existing);
                    }
                    m_child_boxes.push_back(existing);
                }
            }
            grid->set_child_boxes(m_child_boxes);
        }
        apply_bindings(node);
    }

private:
    GridProps m_desc;
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

inline Grid::operator WidgetPtr() const& {
    return finalize_widget(make_widget<GridWidget>(m_props));
}
inline Grid::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<GridWidget>(std::move(m_props)));
}

// ============================================================================
// 响应式等宽自适应网格布局 (ResponsiveGrid)
// ============================================================================
class ResponsiveGrid : public FluentMixin<ResponsiveGrid, RenderGrid> {
public:
    ResponsiveGrid() = default;
    ResponsiveGrid(std::initializer_list<WidgetPtr> items) {
        m_props.children.assign(items.begin(), items.end());
    }
    explicit ResponsiveGrid(std::vector<WidgetPtr> items) {
        m_props.children = std::move(items);
    }

    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.max_item_width, max_item_width, float) ///< 自适应网格单列最大宽度
    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.min_columns, min_columns, uint32_t) ///< 响应式网格允许的最小列数
    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.max_columns, max_columns, uint32_t) ///< 响应式网格允许的最大列数
    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.column_spacing, column_spacing, float) ///< 网格列间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.row_spacing, row_spacing, float) ///< 网格行间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ResponsiveGrid, m_props.cell_height, cell_height, float) ///< 网格单元格固定高度（0 表示自适应）
    KTUI_FLUENT_PROP(ResponsiveGrid, m_props.children, children, std::vector<WidgetPtr>) ///< 子控件或子节点集合

    ResponsiveGrid& spacing(float all) & noexcept { ///< 同时设置水平与垂直间距
        m_props.column_spacing = all;
        m_props.row_spacing = all;
        return *this;
    }
    ResponsiveGrid&& spacing(float all) && noexcept {
        m_props.column_spacing = all;
        m_props.row_spacing = all;
        return std::move(*this);
    }
    ResponsiveGrid& spacing(float col, float row) & noexcept { ///< 同时设置水平与垂直间距
        m_props.column_spacing = col;
        m_props.row_spacing = row;
        return *this;
    }
    ResponsiveGrid&& spacing(float col, float row) && noexcept {
        m_props.column_spacing = col;
        m_props.row_spacing = row;
        return std::move(*this);
    }

    ResponsiveGrid& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; } ///< 设置内边距（支持单值、双值及四边）
    ResponsiveGrid&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    ResponsiveGrid& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; } ///< 设置内边距（支持单值、双值及四边）
    ResponsiveGrid&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    ResponsiveGrid& padding(float v, float h) & noexcept { m_props.padding = EdgeInsets(v, h); return *this; } ///< 设置内边距（支持单值、双值及四边）
    ResponsiveGrid&& padding(float v, float h) && noexcept { m_props.padding = EdgeInsets(v, h); return std::move(*this); }

    ResponsiveGrid& add(WidgetPtr child) & { ///< 追加子控件
        if (child) m_props.children.push_back(std::move(child));
        return *this;
    }
    ResponsiveGrid&& add(WidgetPtr child) && {
        if (child) m_props.children.push_back(std::move(child));
        return std::move(*this);
    }

    operator WidgetPtr() const& {
        GridProps g = to_grid_props(m_props.children);
        return finalize_widget(make_widget<GridWidget>(std::move(g)));
    }

    operator WidgetPtr() && {
        GridProps g = to_grid_props(std::move(m_props.children));
        return std::move(*this).finalize_widget(make_widget<GridWidget>(std::move(g)));
    }

private:
    struct Props {
        float max_item_width{280.0f};
        uint32_t min_columns{2};
        uint32_t max_columns{0};
        float column_spacing{12.0f};
        float row_spacing{12.0f};
        float cell_height{-1.0f};
        EdgeInsets padding{EdgeInsets::zero()};
        std::vector<WidgetPtr> children{};
    } m_props;

    GridProps to_grid_props(std::vector<WidgetPtr> kids) const {
        GridProps g;
        g.columns = std::max<uint32_t>(1, m_props.min_columns);
        g.column_spacing = m_props.column_spacing;
        g.row_spacing = m_props.row_spacing;
        g.cell_height = m_props.cell_height;
        g.padding = m_props.padding;
        g.children = std::move(kids);
        g.max_item_width = m_props.max_item_width;
        g.min_columns = std::max<uint32_t>(1, m_props.min_columns);
        g.max_columns = m_props.max_columns;
        return g;
    }
};
} // namespace ktui
 // namespace ktui
