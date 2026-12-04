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

struct GridItem {
    uint32_t column_span{1};
    WidgetPtr child{nullptr};

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;
};

class GridItemWidget : public Widget {
public:
    explicit GridItemWidget(const GridItem& desc) : m_desc(desc) {}
    explicit GridItemWidget(GridItem&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderGridItem>(m_desc.column_span);
        m_child_box = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && m_child_box) m_desc.child->set_render_node(m_child_box);
        node->set_child_box(m_child_box);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto gi = std::static_pointer_cast<RenderGridItem>(node)) {
            gi->set_column_span(m_desc.column_span);
            if (m_desc.child) {
                if (!m_child_box) {
                    m_child_box = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(m_child_box);
                    gi->set_child_box(m_child_box);
                } else {
                    m_desc.child->update_render_node(m_child_box);
                }
            } else if (m_child_box) {
                m_child_box = nullptr;
                gi->set_child_box(nullptr);
            }
        }
    }

private:
    GridItem m_desc;
    std::shared_ptr<RenderBox> m_child_box;
};

inline GridItem::operator WidgetPtr() const& { return make_widget<GridItemWidget>(*this); }
inline GridItem::operator WidgetPtr() && { return make_widget<GridItemWidget>(std::move(*this)); }

// 二维网格布局渲染盒 (RenderGrid)
// 支持：
// 1. 固定列数 (columns)
// 2. 响应式自动列数 (min_item_width > 0，等价 CSS repeat(auto-fit, minmax(min_item_width, 1fr)))
// 3. 比例权重轨道 (column_weights，等价 CSS 1fr 2fr 1fr)
// 4. 固定行高或自动行高 (cell_height <= 0 时每行自动对齐至该行最高子项)
// 5. 子项跨列 (GridItem { .column_span = 2, ... })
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

struct Grid : BindableMixin<Grid, RenderGrid> {
    uint32_t columns{2};
    float min_item_width{0.0f};
    std::vector<float> column_weights{};
    float column_spacing{8.0f};
    float row_spacing{8.0f};
    float cell_height{-1.0f};
    EdgeInsets padding{EdgeInsets::zero()};
    std::vector<WidgetPtr> children{};
    float max_item_width{0.0f};
    uint32_t min_columns{1};
    uint32_t max_columns{0};

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;
};

class GridWidget : public Widget {
public:
    explicit GridWidget(const Grid& desc) : m_desc(desc) {}
    explicit GridWidget(Grid&& desc) noexcept : m_desc(std::move(desc)) {}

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
    }

private:
    Grid m_desc;
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

inline Grid::operator WidgetPtr() const& { return make_widget<GridWidget>(*this); }
inline Grid::operator WidgetPtr() && { return make_widget<GridWidget>(std::move(*this)); }

// ============================================================================
// 响应式等宽自适应网格布局 (ResponsiveGrid)
// 根据容器可用宽度自动计算列数：
// - 每行至少保留 min_columns 列（默认 2 列）
// - 当单列宽度超过 max_item_width 时自动增加一列并按比例等宽收缩
// - 始终 100% 铺满可用行宽，不留右侧空白
// ============================================================================
struct ResponsiveGrid : BindableMixin<ResponsiveGrid, RenderGrid> {
    float max_item_width{280.0f};
    uint32_t min_columns{2};
    uint32_t max_columns{0};
    float column_spacing{12.0f};
    float row_spacing{12.0f};
    float cell_height{-1.0f};
    EdgeInsets padding{EdgeInsets::zero()};
    std::vector<WidgetPtr> children{};

    operator WidgetPtr() const& {
        Grid g{};
        g.columns = std::max<uint32_t>(1, min_columns);
        g.column_spacing = column_spacing;
        g.row_spacing = row_spacing;
        g.cell_height = cell_height;
        g.padding = padding;
        g.children = children;
        g.max_item_width = max_item_width;
        g.min_columns = std::max<uint32_t>(1, min_columns);
        g.max_columns = max_columns;
        return make_widget<GridWidget>(std::move(g));
    }

    operator WidgetPtr() && {
        Grid g{};
        g.columns = std::max<uint32_t>(1, min_columns);
        g.column_spacing = column_spacing;
        g.row_spacing = row_spacing;
        g.cell_height = cell_height;
        g.padding = padding;
        g.children = std::move(children);
        g.max_item_width = max_item_width;
        g.min_columns = std::max<uint32_t>(1, min_columns);
        g.max_columns = max_columns;
        return make_widget<GridWidget>(std::move(g));
    }
};
} // namespace ktui
 // namespace ktui
