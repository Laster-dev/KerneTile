#include <ktui/widgets/grid/grid_logic.hpp>

namespace ktui {

InputMessageResult RenderGridItem::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

InputMessageResult RenderGrid::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderGrid::perform_layout() {
    BoxConstraints inner = m_constraints.deflate(m_padding);
    const float avail_w = inner.has_bounded_width() ? inner.max_width : std::max(inner.min_width, 400.0f);

    // 1. 解析列数 (max_item_width 铺满不超宽模式 > min_item_width auto-fit > column_weights > columns)
    uint32_t cols = m_columns;
    const uint32_t min_cols = std::max<uint32_t>(1, m_min_columns);
    if (m_max_item_width > 1.0f) {
        const float denom = m_max_item_width + m_column_spacing;
        const float raw = std::ceil(((avail_w + m_column_spacing) / denom) - 1e-4f);
        cols = std::max<uint32_t>(min_cols, static_cast<uint32_t>(std::max(1.0f, raw)));
        if (m_max_columns > 0) {
            cols = std::min(cols, std::max(min_cols, m_max_columns));
        }
    } else if (m_min_item_width > 1.0f) {
        float raw = std::floor((avail_w + m_column_spacing) / (m_min_item_width + m_column_spacing));
        cols = std::max<uint32_t>(min_cols, static_cast<uint32_t>(std::max(1.0f, raw)));
        if (m_max_columns > 0) {
            cols = std::min(cols, std::max(min_cols, m_max_columns));
        }
    } else if (!m_column_weights.empty()) {
        cols = static_cast<uint32_t>(m_column_weights.size());
    }
    cols = std::max<uint32_t>(1, cols);
    m_resolved_columns = cols;

    // 2. 计算每列宽度与起始 X 坐标
    const float total_col_gap = (cols > 1) ? m_column_spacing * static_cast<float>(cols - 1) : 0.0f;
    const float track_avail_w = std::max(0.0f, avail_w - total_col_gap);

    std::vector<float> col_widths(cols, track_avail_w / static_cast<float>(cols));
    if (m_max_item_width <= 1.0f && m_min_item_width <= 1.0f && m_column_weights.size() == cols) {
        float weight_sum = 0.0f;
        for (float w : m_column_weights) weight_sum += std::max(0.01f, w);
        for (uint32_t c = 0; c < cols; ++c) {
            col_widths[c] = track_avail_w * (std::max(0.01f, m_column_weights[c]) / weight_sum);
        }
    }

    std::vector<float> col_x(cols, 0.0f);
    for (uint32_t c = 1; c < cols; ++c) {
        col_x[c] = col_x[c - 1] + col_widths[c - 1] + m_column_spacing;
    }

    // 3. 收集子节点并按行排布 (支持 GridItem 跨列)
    std::vector<RenderBox*> children;
    children.reserve(m_child_boxes.size());
    for (RenderNode* n = first_child(); n != nullptr; n = n->next_sibling()) {
        if (auto* b = n->as_render_box()) children.push_back(b);
    }

    if (children.empty()) {
        m_size = m_constraints.constrain(Vec2{avail_w + m_padding.horizontal(), m_padding.vertical()});
        return;
    }

    struct PlacedCell {
        RenderBox* box;
        uint32_t col;
        uint32_t span;
        float width;
    };

    std::vector<PlacedCell> row_cells;
    row_cells.reserve(cols);
    float cursor_y = 0.0f;
    uint32_t cur_col = 0;

    auto flush_row = [&]() {
        if (row_cells.empty()) return;
        float row_h = (m_cell_height > 0.0f) ? m_cell_height : 0.0f;
        if (m_cell_height <= 0.0f) {
            for (const auto& cell : row_cells) {
                row_h = std::max(row_h, cell.box->size().y);
            }
            // 自动行高模式下，将同行的矮子项拉伸至行高，保持整齐卡片视觉
            for (const auto& cell : row_cells) {
                if (cell.box->size().y + 0.5f < row_h) {
                    cell.box->layout(BoxConstraints::tight(Vec2{cell.width, row_h}), true);
                }
            }
        }
        for (const auto& cell : row_cells) {
            cell.box->set_offset(Vec2{m_padding.left + col_x[cell.col], m_padding.top + cursor_y});
        }
        cursor_y += row_h + m_row_spacing;
        row_cells.clear();
        cur_col = 0;
    };

    for (RenderBox* child : children) {
        uint32_t span = 1;
        const auto& fd = child->flex_data();
        if (fd.flex_grow >= 1.0f && fd.flex_shrink == 0.0f) {
            span = static_cast<uint32_t>(std::lround(fd.flex_grow));
        }
        span = std::clamp<uint32_t>(span, 1, cols);

        if (cur_col + span > cols) {
            flush_row();
        }

        float cell_w = 0.0f;
        for (uint32_t c = cur_col; c < cur_col + span; ++c) {
            cell_w += col_widths[c];
            if (c > cur_col) cell_w += m_column_spacing;
        }

        BoxConstraints cell_constraints = (m_cell_height > 0.0f)
            ? BoxConstraints::tight(Vec2{cell_w, m_cell_height})
            : BoxConstraints(cell_w, cell_w, 0.0f, inner.max_height);
        child->layout(cell_constraints, true);

        row_cells.push_back(PlacedCell{child, cur_col, span, cell_w});
        cur_col += span;
        if (cur_col >= cols) {
            flush_row();
        }
    }
    flush_row();

    float total_h = (cursor_y > m_row_spacing) ? (cursor_y - m_row_spacing) : 0.0f;
    Vec2 pad_sz{m_padding.horizontal(), m_padding.vertical()};
    m_size = m_constraints.constrain(Vec2{avail_w + pad_sz.x, total_h + pad_sz.y});
}

} // namespace ktui
