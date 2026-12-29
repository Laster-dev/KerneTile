#include <ktui/widgets/data_grid/data_grid_logic.hpp>

#include <limits>
#include <unordered_set>

namespace ktui {

InputMessageResult RenderDataGrid::handle_input_message(const InputMessage& msg) {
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

void RenderDataGrid::set_properties(std::vector<DataGridColumn> columns,
                                    std::vector<std::vector<std::string>> rows,
                                    float row_height,
                                    float width,
                                    float height,
                                    Fn<void(size_t)> on_row_selected,
                                    DataGridCellOverflow cell_overflow) {
    m_columns = std::move(columns);
    m_rows = std::move(rows);
    m_style_config.row_height = std::max(26.0f, row_height);
    m_style_config.width = width;
    m_style_config.height = height;
    m_on_row_selected = std::move(on_row_selected);
    m_style_config.cell_overflow = cell_overflow;
    m_sort_col = -1;
    m_sort_dir = DataGridSortDirection::None;
    m_row_keys.reset();
    clear_selection();
    m_user_resized = false;
    m_marquee_tracking = false;
    m_marquee_active = false;
    m_resizing_col = -1;
    m_hover_divider = -1;
    m_hovered_col = -1;
    m_hovered_vis_row = -1;
    m_popup.close();
    m_col_order.resize(m_columns.size());
    std::iota(m_col_order.begin(), m_col_order.end(), size_t{0});
    m_col_visible.assign(m_columns.size(), true);
    m_drag_col_tracking = false;
    m_dragging_col = -1;
    m_drop_vis_slot = -1;
    m_order.resize(m_rows.size());
    std::iota(m_order.begin(), m_order.end(), size_t{0});
    m_tree_rows.clear();
    m_row_visuals.clear();
    m_row_paths.clear();
    m_row_tops.clear();
    m_expand_anim.clear();
    m_expand_anim_active = false;
    m_has_last_paint_scroll = false;
    mark_needs_layout();
}

void RenderDataGrid::update_bound_properties(std::vector<DataGridColumn> columns, float row_height,
                                             float width, float height, Fn<void(size_t)> on_row_selected,
                                             DataGridCellOverflow cell_overflow) {
    m_style_config.row_height = std::max(26.0f, row_height);
    m_style_config.width = width;
    m_style_config.height = height;
    m_style_config.cell_overflow = cell_overflow;
    m_on_row_selected = std::move(on_row_selected);
    const bool was_sorted = m_sort_col >= 0;
    const bool invalid = was_sorted && (static_cast<size_t>(m_sort_col) >= columns.size()
                                        || !columns[m_sort_col].sortable());
    const bool resort = was_sorted && (invalid || columns[m_sort_col].numeric() != m_columns[m_sort_col].numeric());
    set_columns(std::move(columns));
    if (invalid) {
        m_sort_col = -1;
        m_sort_dir = DataGridSortDirection::None;
    }
    if (resort) rebuild_row_order_preserve_sort();
    mark_needs_layout();
}

namespace {

// 解析带千分位逗号的数值文本（如 "1,341.7 MB" -> 1341.7）
bool parse_numeric_cell(const std::string& s, double& out_val) {
    if (s.empty()) return false;
    std::string cleaned;
    cleaned.reserve(s.size());
    bool started = false;
    for (char ch : s) {
        if (!started && (ch == ' ' || ch == '\t')) continue;
        if (ch == ',') {
            if (started) continue;
            return false;
        }
        if ((ch >= '0' && ch <= '9') || ch == '.' || (!started && (ch == '-' || ch == '+'))) {
            cleaned.push_back(ch);
            started = true;
        } else if (started) {
            break;
        } else {
            return false;
        }
    }
    if (cleaned.empty()) return false;
    char* end = nullptr;
    double v = std::strtod(cleaned.c_str(), &end);
    if (end == cleaned.c_str() || !std::isfinite(v)) return false;
    out_val = v;
    return true;
}

bool compare_cell_values(const std::string& sa, const std::string& sb, bool numeric, bool asc) {
    if (numeric) {
        double da = 0.0, db = 0.0;
        const bool va = parse_numeric_cell(sa, da);
        const bool vb = parse_numeric_cell(sb, db);
        if (va != vb) return va;
        if (!va && !vb) return asc ? (sa < sb) : (sa > sb);
        return asc ? (da < db) : (da > db);
    }
    return asc ? (sa < sb) : (sa > sb);
}

void sort_tree_level(std::vector<DataGridRow>& nodes, size_t col_idx, bool numeric, bool asc) {
    static const std::string kEmptyStr;
    // 分组头不参与重排，只对其内部子集合递归排序
    bool has_groups = false;
    for (const auto& n : nodes) {
        if (n.is_group_header()) { has_groups = true; break; }
    }
    if (!has_groups) {
        std::stable_sort(nodes.begin(), nodes.end(), [&](const DataGridRow& a, const DataGridRow& b) {
            const std::string& sa = (col_idx < a.cells().size()) ? a.cells()[col_idx] : kEmptyStr;
            const std::string& sb = (col_idx < b.cells().size()) ? b.cells()[col_idx] : kEmptyStr;
            return compare_cell_values(sa, sb, numeric, asc);
        });
    }
    for (auto& n : nodes) {
        if (!n.children().empty()) {
            sort_tree_level(n.children_mut(), col_idx, numeric, asc);
        }
    }
}

} // namespace

void RenderDataGrid::sort_by_column(size_t col_idx) {
    if (col_idx >= m_columns.size() || !m_columns[col_idx].sortable()) return;
    if (m_sort_col == static_cast<int>(col_idx)) {
        if (m_sort_dir == DataGridSortDirection::Ascending) m_sort_dir = DataGridSortDirection::Descending;
        else if (m_sort_dir == DataGridSortDirection::Descending) {
            m_sort_dir = DataGridSortDirection::None;
            m_sort_col = -1;
        } else {
            m_sort_dir = DataGridSortDirection::Ascending;
        }
    } else {
        m_sort_col = static_cast<int>(col_idx);
        m_sort_dir = DataGridSortDirection::Ascending;
    }

    if (!m_tree_rows.empty()) {
        // 树形多列模式：按分组与父子层级保序排序，父子永不拆散
        if (m_sort_dir != DataGridSortDirection::None && m_sort_col >= 0) {
            const bool asc = (m_sort_dir == DataGridSortDirection::Ascending);
            const bool num = m_columns[col_idx].numeric();
            sort_tree_level(m_tree_rows, col_idx, num, asc);
            m_expand_anim.clear();
            std::vector<size_t> p;
            sync_expand_anim_targets(m_tree_rows, p, true);
            m_expand_anim_active = false;
            flatten_tree_rows();
        }
        m_scroll.physics().scroll_to(0.0f);
        mark_needs_paint();
        return;
    }

    if (m_sort_dir == DataGridSortDirection::None || m_sort_col < 0) {
        std::iota(m_order.begin(), m_order.end(), size_t{0});
    } else {
        sort_flat_rows();
    }
    m_scroll.physics().scroll_to(0.0f);
    mark_needs_paint();
}

void RenderDataGrid::sort_flat_rows() {
    const size_t col = static_cast<size_t>(m_sort_col);
    const bool asc = m_sort_dir == DataGridSortDirection::Ascending;
    const auto cell = [&](size_t index) -> const std::string& {
        return col < m_rows[index].size() ? m_rows[index][col] : kEmpty;
    };
    // Parse each numeric cell once per sort. Non-numeric cells follow valid
    // numbers in either direction, then use the existing lexical ordering.
    std::vector<double> keys;
    if (m_columns[col].numeric()) {
        keys.resize(m_rows.size(), std::numeric_limits<double>::quiet_NaN());
        for (size_t i = 0; i < m_rows.size(); ++i) parse_numeric_cell(cell(i), keys[i]);
    }
    ++m_row_sort_count;
    std::stable_sort(m_order.begin(), m_order.end(), [&](size_t a, size_t b) {
        if (!keys.empty()) {
            const bool va = std::isfinite(keys[a]);
            const bool vb = std::isfinite(keys[b]);
            if (va != vb) return va;
            if (va) return asc ? keys[a] < keys[b] : keys[a] > keys[b];
        }
        return asc ? cell(a) < cell(b) : cell(a) > cell(b);
    });
}

void RenderDataGrid::rebuild_row_order_preserve_sort() {
    m_order.resize(m_rows.size());
    std::iota(m_order.begin(), m_order.end(), size_t{0});
    if (m_sort_dir != DataGridSortDirection::None &&
        m_sort_col >= 0 &&
        static_cast<size_t>(m_sort_col) < m_columns.size()) {
        sort_flat_rows();
    }
    update_reserved_scroll_gutters();
    mark_needs_paint();
}

void RenderDataGrid::RowKeys::add(size_t i) {
    if (ids[i].empty()) return;
    auto [it, inserted] = index.emplace(ids[i], static_cast<int>(i));
    if (!inserted) it->second = duplicate;
}

void RenderDataGrid::RowKeys::rebuild() {
    index.clear();
    index.reserve(ids.size());
    for (size_t i = 0; i < ids.size(); ++i) add(i);
}

int RenderDataGrid::RowKeys::find(const std::string& id) const {
    const auto it = index.find(id);
    return it == index.end() ? missing : it->second;
}

void RenderDataGrid::clear_selection() {
    m_selected_orig_row = m_anchor_orig_row = -1;
    m_selected_mask.assign(m_rows.size(), false);
    m_selected_count = 0;
    if (m_style) m_style->reset_selection_anim();
}

RenderDataGrid::IdList RenderDataGrid::selected_ids() const {
    IdList ids;
    if (!m_row_keys || !m_selected_count) return ids;
    ids.reserve(m_selected_count);
    const auto append = [&](size_t i) {
        const auto& id = m_row_keys->ids[i];
        if (m_selected_mask[i] && m_row_keys->find(id) == static_cast<int>(i)) ids.push_back(id);
    };
    for (size_t i = 0; i < m_selected_mask.size(); ++i) {
        if (static_cast<int>(i) != m_selected_orig_row && m_selected_mask[i]) append(i);
    }
    if (m_selected_orig_row >= 0) append(static_cast<size_t>(m_selected_orig_row));
    return ids;
}

RenderDataGrid::Selection RenderDataGrid::capture_selection() const {
    Selection result;
    result.ids = m_selection_binding ? m_selection_binding->get() : selected_ids();
    if (m_row_keys && m_anchor_orig_row >= 0 && static_cast<size_t>(m_anchor_orig_row) < m_row_keys->ids.size()) {
        const auto& id = m_row_keys->ids[m_anchor_orig_row];
        if (m_row_keys->find(id) == m_anchor_orig_row) result.anchor = id;
    }
    return result;
}

void RenderDataGrid::restore_selection(Selection selection) {
    clear_selection();
    IdList valid;
    if (m_row_keys && !selection.ids.empty()) {
        // Process the primary first. A deleted primary yields to another selected ID.
        std::unordered_set<std::string_view> seen;
        for (auto it = selection.ids.rbegin(); it != selection.ids.rend(); ++it) {
            if (it->empty() || !seen.insert(*it).second) continue;
            const int row = m_row_keys->find(*it);
            if (row >= 0) {
                m_selected_mask[row] = true;
                if (m_selected_count == 0) m_selected_orig_row = row;
                ++m_selected_count;
            } else if (row != RowKeys::missing || !m_selection_binding || !m_keep_missing_ids) {
                continue;
            }
            valid.push_back(*it);
            if (!m_multi_select) break;
        }
        std::reverse(valid.begin(), valid.end());
        const int anchor = m_row_keys->find(selection.anchor);
        m_anchor_orig_row = anchor >= 0 && m_selected_mask[anchor] ? anchor : m_selected_orig_row;
    }
    m_has_last_paint_scroll = false;
    mark_needs_paint();
    if (m_selection_binding) m_selection_binding->set_from_ui(valid);
}

void RenderDataGrid::connect_selection() {
    if (!m_selection_model || m_selection_binding) return;
    m_selection_binding.emplace(*m_selection_model);
    m_selection_binding->on_view_update([this](const IdList& ids) {
        restore_selection({ids, {}});
    });
    if (!m_subscription.suspended()) restore_selection({m_selection_model->get(), {}});
}

void RenderDataGrid::publish_selection() {
    if (!m_selection_binding || !m_row_keys) return;
    auto ids = selected_ids();
    const bool invalid = ids.size() != m_selected_count;
    if (m_multi_select && m_keep_missing_ids) {
        IdList hidden;
        for (const auto& id : m_selection_binding->get()) {
            if (m_row_keys->find(id) == RowKeys::missing) hidden.push_back(id);
        }
        ids.insert(ids.begin(), hidden.begin(), hidden.end());
    }
    if (invalid) restore_selection({std::move(ids), {}});
    else m_selection_binding->set_from_ui(ids);
}

void RenderDataGrid::insert_row(size_t index, std::vector<std::string> row) {
    insert_bound_row(index, std::move(row), {});
}

void RenderDataGrid::insert_bound_row(size_t index, std::vector<std::string> row, std::string id) {
    if (index > m_rows.size()) index = m_rows.size();
    auto selection = capture_selection();
    m_rows.insert(m_rows.begin() + static_cast<std::ptrdiff_t>(index), std::move(row));
    if (m_row_keys) {
        m_row_keys->ids.insert(m_row_keys->ids.begin() + static_cast<std::ptrdiff_t>(index), std::move(id));
        if (index + 1 == m_rows.size()) m_row_keys->add(index);
        else m_row_keys->rebuild();
    } else {
        m_selected_mask.insert(m_selected_mask.begin() + static_cast<std::ptrdiff_t>(index), false);
        if (m_selected_orig_row >= static_cast<int>(index)) ++m_selected_orig_row;
        if (m_anchor_orig_row >= static_cast<int>(index)) ++m_anchor_orig_row;
    }
    rebuild_row_order_preserve_sort();
    if (m_row_keys) restore_selection(std::move(selection));
}

void RenderDataGrid::erase_row(size_t index) {
    if (index >= m_rows.size()) return;
    if (m_row_keys) {
        auto selection = capture_selection();
        std::erase(selection.ids, m_row_keys->ids[index]);
        m_row_keys->ids.erase(m_row_keys->ids.begin() + static_cast<std::ptrdiff_t>(index));
        m_row_keys->rebuild();
        m_rows.erase(m_rows.begin() + static_cast<std::ptrdiff_t>(index));
        rebuild_row_order_preserve_sort();
        restore_selection(std::move(selection));
        return;
    }
    if (index < m_selected_mask.size() && m_selected_mask[index]) {
        if (m_selected_count > 0) --m_selected_count;
    }
    m_rows.erase(m_rows.begin() + static_cast<std::ptrdiff_t>(index));
    if (index < m_selected_mask.size()) {
        m_selected_mask.erase(m_selected_mask.begin() + static_cast<std::ptrdiff_t>(index));
    }
    if (m_selected_orig_row == static_cast<int>(index)) {
        m_selected_orig_row = -1;
    } else if (m_selected_orig_row > static_cast<int>(index)) {
        --m_selected_orig_row;
    }
    if (m_anchor_orig_row == static_cast<int>(index)) m_anchor_orig_row = -1;
    else if (m_anchor_orig_row > static_cast<int>(index)) --m_anchor_orig_row;
    rebuild_row_order_preserve_sort();
}

void RenderDataGrid::update_bound_row(size_t index, std::vector<std::string> row, std::string id) {
    if (index >= m_rows.size()) return;
    if (m_row_keys && m_row_keys->ids[index] != id) {
        auto selection = capture_selection();
        auto& old = m_row_keys->ids[index];
        std::erase(selection.ids, old);
        const bool was_duplicate = m_row_keys->find(old) == RowKeys::duplicate;
        m_row_keys->index.erase(old);
        old = std::move(id);
        if (was_duplicate) m_row_keys->rebuild();
        else m_row_keys->add(index);
        update_row(index, std::move(row));
        restore_selection(std::move(selection));
        return;
    }
    update_row(index, std::move(row));
}

void RenderDataGrid::update_row(size_t index, std::vector<std::string> row) {
    if (index >= m_rows.size()) return;
    const auto key = [col = static_cast<size_t>(m_sort_col)](const auto& cells) -> const std::string& {
        return col < cells.size() ? cells[col] : kEmpty;
    };
    const bool resort = m_sort_dir != DataGridSortDirection::None && m_sort_col >= 0
                     && key(m_rows[index]) != key(row);
    m_rows[index] = std::move(row);
    if (resort) {
        rebuild_row_order_preserve_sort();
    } else {
        mark_needs_paint();
    }
}

void RenderDataGrid::reset_rows(std::vector<std::vector<std::string>> rows) {
    replace_bound_rows(std::move(rows), std::nullopt, false, 0);
}

void RenderDataGrid::replace_bound_rows(std::vector<std::vector<std::string>> rows,
                                        std::optional<IdList> ids, bool remap, uint64_t clear_generation) {
    // Only a live rebind of the same unkeyed source is a presentation-only update.
    const bool same_items = remap && !m_row_keys && !ids && rows.size() == m_rows.size();
    Selection selection;
    const bool cleared = m_row_keys && m_row_keys->clear_generation != clear_generation;
    if (ids && !cleared && (!m_row_keys || remap || m_preserve_selection)) selection = capture_selection();
    m_rows = std::move(rows);
    if (ids) {
        m_row_keys = std::make_unique<RowKeys>();
        m_row_keys->ids = std::move(*ids);
        m_row_keys->clear_generation = clear_generation;
        m_row_keys->rebuild();
    } else {
        m_row_keys.reset();
    }
    m_marquee_tracking = m_marquee_active = false;
    m_has_last_paint_scroll = false;
    rebuild_row_order_preserve_sort();
    if (!same_items) restore_selection(std::move(selection));
}

void RenderDataGrid::set_tree_rows(std::vector<DataGridRow> tree_rows) {
    m_selection_binding.reset();
    m_selection_model.reset();
    m_row_keys.reset();
    m_has_last_paint_scroll = false;
    m_tree_rows = std::move(tree_rows);
    m_expand_anim.clear();
    std::vector<size_t> path;
    sync_expand_anim_targets(m_tree_rows, path, true);
    m_expand_anim_active = false;
    flatten_tree_rows(true);
}

bool RenderDataGrid::select_row_by_id(const std::string& row_id, bool scroll_into_view) {
    if (row_id.empty()) return false;
    const int flat = m_row_keys ? m_row_keys->find(row_id) : -1;
    for (size_t v = 0; v < m_order.size(); ++v) {
        const size_t orig = m_order[v];
        if (static_cast<int>(orig) == flat || (orig < m_row_visuals.size() && m_row_visuals[orig].row_id == row_id)) {
            m_selected_mask.assign(m_rows.size(), false);
            if (orig < m_selected_mask.size()) {
                m_selected_mask[orig] = true;
                m_selected_count = 1;
                m_selected_orig_row = static_cast<int>(orig);
                m_anchor_orig_row = m_selected_orig_row;
            }
            if (scroll_into_view) {
                const float body_h = std::max(0.0f, size().y - header_height());
                const float target_y = std::max(0.0f, static_cast<float>(v) * m_style_config.row_height - body_h * 0.35f);
                const float max_s = std::max(0.0f, total_content_height() - body_h);
                m_scroll.physics().jump_to(std::clamp(target_y, 0.0f, max_s));
            }
            if (m_style) m_style->on_selection_changed(*this);
            mark_needs_paint();
            publish_selection();
            return true;
        }
    }
    return false;
}

std::string RenderDataGrid::row_anim_key(const DataGridRow& r, const std::vector<size_t>& path) {
    if (!r.id().empty()) return "id:" + r.id();
    std::string k = "path:";
    for (size_t i = 0; i < path.size(); ++i) {
        if (i > 0) k.push_back('/');
        k += std::to_string(path[i]);
    }
    return k;
}

float RenderDataGrid::get_expand_anim(const std::string& key, bool fallback_expanded) const noexcept {
    for (const auto& kv : m_expand_anim) {
        if (kv.first == key) return kv.second;
    }
    return fallback_expanded ? 1.0f : 0.0f;
}

void RenderDataGrid::set_expand_anim(const std::string& key, float v) {
    for (auto& kv : m_expand_anim) {
        if (kv.first == key) { kv.second = v; return; }
    }
    m_expand_anim.emplace_back(key, v);
}

void RenderDataGrid::sync_expand_anim_targets(const std::vector<DataGridRow>& list, std::vector<size_t>& path, bool snap) {
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& r = list[i];
        path.push_back(i);
        if (!r.children().empty()) {
            if (snap) set_expand_anim(row_anim_key(r, path), r.is_expanded() ? 1.0f : 0.0f);
            sync_expand_anim_targets(r.children(), path, snap);
        }
        path.pop_back();
    }
}

bool RenderDataGrid::step_expand_recursive(const std::vector<DataGridRow>& list, std::vector<size_t>& path, float k, bool& changed) {
    bool moving = false;
    for (size_t i = 0; i < list.size(); ++i) {
        const auto& r = list[i];
        path.push_back(i);
        if (!r.children().empty()) {
            const float target = r.is_expanded() ? 1.0f : 0.0f;
            const std::string key = row_anim_key(r, path);
            const float cur = get_expand_anim(key, r.is_expanded());
            if (std::abs(cur - target) > 0.008f) {
                set_expand_anim(key, (k >= 0.999f) ? target : (cur + (target - cur) * k));
                if (k < 0.999f) moving = true;
                changed = true;
            } else if (cur != target) {
                set_expand_anim(key, target);
                changed = true;
            }
            if (step_expand_recursive(r.children(), path, k, changed)) moving = true;
        }
        path.pop_back();
    }
    return moving;
}

bool RenderDataGrid::step_expand_animations() {
    if (!m_expand_anim_active) return false;
    const auto now = std::chrono::steady_clock::now();
    const float dt = std::clamp(std::chrono::duration<float>(now - m_last_expand_time).count(), 0.001f, 0.05f);
    m_last_expand_time = now;
    const float k = MotionSettings::animations_enabled() ? (1.0f - std::exp(-dt * 18.0f)) : 1.0f;
    bool changed = false;
    std::vector<size_t> path;
    const bool moving = step_expand_recursive(m_tree_rows, path, k, changed);
    m_expand_anim_active = moving;
    return changed;
}

void RenderDataGrid::flatten_tree_rows(bool preserve_selection) {
    m_has_last_paint_scroll = false;
    std::vector<std::vector<size_t>> prev_sel_paths;
    std::vector<size_t> prev_primary_path;
    std::vector<std::string> prev_sel_ids;
    std::string prev_primary_id;
    if (preserve_selection) {
        for (size_t i = 0; i < m_selected_mask.size() && i < m_row_paths.size(); ++i) {
            if (m_selected_mask[i]) {
                prev_sel_paths.push_back(m_row_paths[i]);
                if (i < m_row_visuals.size() && !m_row_visuals[i].row_id.empty()) {
                    prev_sel_ids.push_back(m_row_visuals[i].row_id);
                }
            }
        }
        if (m_selected_orig_row >= 0 && static_cast<size_t>(m_selected_orig_row) < m_row_paths.size()) {
            prev_primary_path = m_row_paths[static_cast<size_t>(m_selected_orig_row)];
            if (static_cast<size_t>(m_selected_orig_row) < m_row_visuals.size()) {
                prev_primary_id = m_row_visuals[static_cast<size_t>(m_selected_orig_row)].row_id;
            }
        }
    }

    m_rows.clear();
    m_row_visuals.clear();
    m_row_paths.clear();

    auto dfs = [&](auto& self, const std::vector<DataGridRow>& nodes, uint16_t depth,
                   std::vector<size_t>& path, float parent_scale, bool parent_collapsing) -> void {
        for (size_t i = 0; i < nodes.size(); ++i) {
            const auto& r = nodes[i];
            path.push_back(i);
            const std::string anim_key = row_anim_key(r, path);
            const float anim = !r.children().empty() ? get_expand_anim(anim_key, r.is_expanded()) : 0.0f;

            m_rows.push_back(r.cells());
            DataGridRowVisual vis;
            vis.depth = depth;
            vis.has_children = !r.children().empty();
            vis.is_expanded = r.is_expanded();
            vis.is_group_header = r.is_group_header();
            vis.height_scale = parent_scale;
            vis.expand_anim = anim;
            vis.collapsing = parent_collapsing;
            vis.row_id = r.id();
            vis.icon_svg = r.icon_svg();
            vis.group_badge = r.group_badge();
            vis.group_accent = r.group_accent();
            vis.cell_meta = r.cell_meta();
            m_row_visuals.push_back(std::move(vis));
            m_row_paths.push_back(path);

            if (!r.children().empty() && (r.is_expanded() || anim > 0.01f)) {
                // 分组集合头下的子进程第 0 列向右缩进一级，右侧各数据列仍保持对齐
                const uint16_t child_depth = static_cast<uint16_t>(depth + 1);
                const float child_scale = parent_scale * (r.is_expanded() ? std::max(0.02f, anim) : anim);
                self(self, r.children(), child_depth, path, child_scale, parent_collapsing || !r.is_expanded());
            }
            path.pop_back();
        }
    };

    std::vector<size_t> cur_path;
    dfs(dfs, m_tree_rows, 0, cur_path, 1.0f, false);

    m_selected_mask.assign(m_rows.size(), false);
    m_selected_count = 0;
    m_selected_orig_row = -1;
    if (preserve_selection && (!prev_sel_ids.empty() || !prev_sel_paths.empty())) {
        for (size_t i = 0; i < m_row_paths.size(); ++i) {
            if (m_row_visuals[i].collapsing) continue;
            bool matched = false;
            if (!prev_sel_ids.empty() && !m_row_visuals[i].row_id.empty()) {
                for (const auto& sid : prev_sel_ids) {
                    if (m_row_visuals[i].row_id == sid) {
                        matched = true;
                        break;
                    }
                }
            } else {
                for (const auto& sp : prev_sel_paths) {
                    if (m_row_paths[i] == sp) {
                        matched = true;
                        break;
                    }
                }
            }
            if (matched) {
                m_selected_mask[i] = true;
                ++m_selected_count;
            }
            if (!prev_primary_id.empty()) {
                if (m_row_visuals[i].row_id == prev_primary_id) {
                    m_selected_orig_row = static_cast<int>(i);
                }
            } else if (!prev_primary_path.empty() && m_row_paths[i] == prev_primary_path) {
                m_selected_orig_row = static_cast<int>(i);
            }
        }
    }

    m_order.resize(m_rows.size());
    std::iota(m_order.begin(), m_order.end(), size_t{0});

    m_anchor_orig_row = m_selected_orig_row;
    bool has_scaled = false;
    for (const auto& rv : m_row_visuals) {
        if (rv.height_scale < 0.999f) { has_scaled = true; break; }
    }
    if (has_scaled) {
        m_row_tops.resize(m_order.size() + 1);
        float acc = 0.0f;
        m_row_tops[0] = 0.0f;
        for (size_t i = 0; i < m_order.size(); ++i) {
            acc += m_style_config.row_height * m_row_visuals[m_order[i]].height_scale;
            m_row_tops[i + 1] = acc;
        }
    } else {
        m_row_tops.clear();
    }

    update_reserved_scroll_gutters();
    mark_needs_paint();
}

bool RenderDataGrid::toggle_row_expanded(size_t flat_row_idx) {
    if (flat_row_idx >= m_row_paths.size()) return false;
    const auto& path = m_row_paths[flat_row_idx];
    if (path.empty()) return false;

    DataGridRow* target = nullptr;
    std::vector<DataGridRow>* list = &m_tree_rows;
    for (size_t idx : path) {
        if (idx >= list->size()) return false;
        target = &(*list)[idx];
        list = &target->children_mut();
    }
    if (!target || target->children().empty()) return false;

    const bool next_state = !target->is_expanded();
    target->set_expanded(next_state);
    const std::string row_id = target->id();
    m_expand_anim_active = true;
    m_last_expand_time = std::chrono::steady_clock::now();
    flatten_tree_rows(true);
    if (m_on_row_expanded) {
        m_on_row_expanded(row_id, next_state);
    }
    return true;
}

void RenderDataGrid::update_column_summary(size_t col_idx, std::string summary) {
    if (col_idx >= m_columns.size()) return;
    const bool had_sum = has_summary_header();
    m_columns[col_idx].set_summary(std::move(summary));
    if (had_sum != has_summary_header()) {
        mark_needs_layout();
    }
    mark_needs_paint();
}

void RenderDataGrid::set_columns(std::vector<DataGridColumn> columns) {
    m_has_last_paint_scroll = false;
    const bool had_sum = has_summary_header();
    const bool same_count = (columns.size() == m_columns.size());
    m_columns = std::move(columns);
    if (!same_count) {
        m_col_order.resize(m_columns.size());
        std::iota(m_col_order.begin(), m_col_order.end(), size_t{0});
        m_col_visible.assign(m_columns.size(), true);
        m_user_resized = false;
        if (m_sort_col >= static_cast<int>(m_columns.size())) {
            m_sort_col = -1;
            m_sort_dir = DataGridSortDirection::None;
        }
        compute_column_widths();
    } else if (!m_user_resized) {
        compute_column_widths();
    }
    if (had_sum != has_summary_header() || !same_count) {
        mark_needs_layout();
    }
    mark_needs_paint();
}

bool RenderDataGrid::update_column(size_t col_idx, const DataGridColumn& col) {
    if (col_idx >= m_columns.size()) return false;
    const bool had_sum = has_summary_header();
    const float prev_w = m_columns[col_idx].width();
    m_columns[col_idx] = col;
    if (!m_user_resized && std::abs(prev_w - col.width()) > 0.01f) {
        compute_column_widths();
    }
    if (had_sum != has_summary_header()) {
        mark_needs_layout();
    }
    mark_needs_paint();
    return true;
}

bool RenderDataGrid::set_column_title(size_t col_idx, std::string title) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_title(std::move(title));
    mark_needs_paint();
    return true;
}

bool RenderDataGrid::set_column_icon(size_t col_idx, std::string icon_svg, std::optional<Color> tint) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_icon_svg(std::move(icon_svg));
    m_columns[col_idx].set_icon_tint(tint);
    mark_needs_paint();
    return true;
}

bool RenderDataGrid::set_column_width(size_t col_idx, float width) {
    if (col_idx >= m_columns.size()) return false;
    m_columns[col_idx].set_width(width);
    if (col_idx < m_col_widths.size()) {
        if (width > 0.0f) {
            m_col_widths[col_idx] = std::max(40.0f, width);
            m_user_resized = true;
        } else if (!m_user_resized) {
            compute_column_widths();
        }
    }
    mark_needs_paint();
    return true;
}

bool RenderDataGrid::set_column_visible(size_t col_idx, bool visible) {
    if (col_idx >= m_columns.size()) return false;
    if (m_col_visible.size() != m_columns.size()) {
        m_col_visible.assign(m_columns.size(), true);
    }
    if (!visible) {
        size_t vis_cnt = 0;
        for (bool v : m_col_visible) if (v) ++vis_cnt;
        if (m_col_visible[col_idx] && vis_cnt <= 1) return false;
    }
    if (m_col_visible[col_idx] != visible) {
        m_col_visible[col_idx] = visible;
        if (!m_user_resized) compute_column_widths();
        mark_needs_paint();
    }
    return true;
}

void RenderDataGrid::insert_column(size_t index, DataGridColumn col) {
    if (index > m_columns.size()) index = m_columns.size();
    const bool had_sum = has_summary_header();
    m_columns.insert(m_columns.begin() + static_cast<std::ptrdiff_t>(index), std::move(col));
    if (m_col_order.size() + 1 == m_columns.size()) {
        for (auto& o : m_col_order) {
            if (o >= index) ++o;
        }
        m_col_order.insert(m_col_order.begin() + static_cast<std::ptrdiff_t>(index), index);
    } else {
        m_col_order.resize(m_columns.size());
        std::iota(m_col_order.begin(), m_col_order.end(), size_t{0});
    }
    if (m_col_visible.size() + 1 == m_columns.size()) {
        m_col_visible.insert(m_col_visible.begin() + static_cast<std::ptrdiff_t>(index), true);
    } else {
        m_col_visible.assign(m_columns.size(), true);
    }
    if (m_sort_col >= static_cast<int>(index)) ++m_sort_col;
    if (!m_user_resized) compute_column_widths();
    else m_col_widths.insert(m_col_widths.begin() + static_cast<std::ptrdiff_t>(index),
                             m_columns[index].width() > 0.0f ? m_columns[index].width() : 120.0f);
    if (had_sum != has_summary_header()) mark_needs_layout();
    mark_needs_paint();
}

bool RenderDataGrid::erase_column(size_t index) {
    if (index >= m_columns.size() || m_columns.size() <= 1) return false;
    const bool had_sum = has_summary_header();
    m_columns.erase(m_columns.begin() + static_cast<std::ptrdiff_t>(index));
    m_col_order.erase(std::remove(m_col_order.begin(), m_col_order.end(), index), m_col_order.end());
    for (auto& o : m_col_order) {
        if (o > index) --o;
    }
    if (index < m_col_visible.size()) {
        m_col_visible.erase(m_col_visible.begin() + static_cast<std::ptrdiff_t>(index));
    }
    bool any_vis = false;
    for (bool v : m_col_visible) if (v) { any_vis = true; break; }
    if (!any_vis && !m_col_visible.empty()) m_col_visible[0] = true;
    if (index < m_col_widths.size()) {
        m_col_widths.erase(m_col_widths.begin() + static_cast<std::ptrdiff_t>(index));
    }
    if (m_sort_col == static_cast<int>(index)) {
        m_sort_col = -1;
        m_sort_dir = DataGridSortDirection::None;
    } else if (m_sort_col > static_cast<int>(index)) {
        --m_sort_col;
    }
    if (!m_user_resized) compute_column_widths();
    if (had_sum != has_summary_header()) mark_needs_layout();
    mark_needs_paint();
    return true;
}

bool RenderDataGrid::hit_row_expand_chevron(size_t vis_row, Vec2 local_pos) const noexcept {
    if (vis_row >= m_order.size() || m_row_visuals.empty()) return false;
    const size_t orig = m_order[vis_row];
    if (orig >= m_row_visuals.size()) return false;
    const auto& rv = m_row_visuals[orig];
    if (!rv.has_children) return false;
    const float chevron_x0 = body_rect().min_x + static_cast<float>(rv.depth) * 18.0f + 4.0f;
    return local_pos.x >= chevron_x0 && local_pos.x <= chevron_x0 + 24.0f;
}

void RenderDataGrid::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IDataGridStyle, FluentDataGridStyle>();
    }
    set_size(m_style->measure(m_style_config, m_constraints));
    if (!m_user_resized) compute_column_widths();
    update_reserved_scroll_gutters();
}

void RenderDataGrid::update_reserved_scroll_gutters() noexcept {
    const float full_body_w = std::max(1.0f, size().x - 2.0f);
    const float full_body_h = std::max(0.0f, size().y - header_height());
    const float total_h = total_content_height();

    auto vis_cols = visible_col_indices();
    float total_w = 0.0f;
    for (size_t c : vis_cols) {
        total_w += (c < m_col_widths.size()) ? m_col_widths[c] : 120.0f;
    }
    m_total_col_width = total_w;

    m_reserved_right = 0.0f;
    m_reserved_bottom = 0.0f;
    if (m_style_config.scrollbar_mode == ScrollBarLayoutMode::ReserveSpace) {
        constexpr float kGutter = WinUIScrollBar::kTrackWidth + WinUIScrollBar::kRightMargin + 2.0f;
        bool need_v = (total_h > full_body_h + 0.5f);
        bool need_h = (total_w > full_body_w + 0.5f);
        if (need_v && !need_h && (total_w > std::max(1.0f, full_body_w - kGutter) + 0.5f)) {
            need_h = true;
        }
        if (need_h && !need_v && (total_h > std::max(0.0f, full_body_h - kGutter) + 0.5f)) {
            need_v = true;
        }
        m_reserved_right = need_v ? kGutter : 0.0f;
        m_reserved_bottom = need_h ? kGutter : 0.0f;
    }

    const float eff_w = std::max(1.0f, full_body_w - m_reserved_right);
    const float eff_h = std::max(0.0f, full_body_h - m_reserved_bottom);
    m_scroll.physics().set_viewport_extent(eff_h);
    m_scroll.physics().set_max_scroll(std::max(0.0f, total_h - eff_h));
    m_hscroll.set_viewport_extent(eff_w);
    m_hscroll.set_max_scroll(std::max(0.0f, total_w - eff_w));
}

void RenderDataGrid::paint(PaintContext& ctx) {
    if (!is_repaint_boundary()) {
        set_repaint_boundary(true);
    }
    const size_t pre_prims = ctx.recorded_primitive_count();
    const bool anim_exp_changed = step_expand_animations();
    if (anim_exp_changed) {
        flatten_tree_rows(true);
    }
    const bool anim_scroll_or_bar = m_scroll.update_frame();
    const bool anim_hscroll = m_hscroll.update();
    const bool anim_hbar = m_hbar.update_animations(m_scroll.is_viewport_hovered());
    if (m_expand_anim_active || anim_scroll_or_bar || anim_hscroll || anim_hbar) {
        mark_needs_paint();
    }

    const Rect body_vp = body_rect();
    // 拉框边缘自动滚动逻辑 (Behavior Layer)
    if (m_marquee_active && body_vp.height() > 0.0f) {
        constexpr float kEdgeZone = 18.0f;
        float dir = 0.0f;
        float overshoot = 0.0f;
        if (m_marquee_last_local_y > body_vp.max_y - kEdgeZone) {
            dir = 1.0f;
            overshoot = m_marquee_last_local_y - (body_vp.max_y - kEdgeZone);
        } else if (m_marquee_last_local_y < body_vp.min_y + kEdgeZone) {
            dir = -1.0f;
            overshoot = (body_vp.min_y + kEdgeZone) - m_marquee_last_local_y;
        }
        const float cur_off = m_scroll.offset();
        const float max_off = m_scroll.max_scroll();
        const bool can_scroll = (dir > 0.0f && cur_off < max_off - 0.5f) || (dir < 0.0f && cur_off > 0.5f);
        if (can_scroll) {
            auto now = std::chrono::steady_clock::now();
            float dt = m_marquee_has_tick
                ? std::clamp(std::chrono::duration<float>(now - m_marquee_last_tick).count(), 0.001f, 0.05f)
                : (1.0f / 60.0f);
            m_marquee_last_tick = now;
            m_marquee_has_tick = true;
            float speed = std::clamp(160.0f + overshoot * 9.0f, 160.0f, 960.0f);
            float next_off = std::clamp(cur_off + dir * speed * dt, 0.0f, max_off);
            m_scroll.jump_to(next_off);
            float clamped_y = std::clamp(m_marquee_last_local_y, body_vp.min_y, body_vp.max_y);
            m_marquee_cur_cy = std::max(0.0f, clamped_y - body_vp.min_y + next_off);
            update_marquee_selection();
            mark_needs_paint();
        } else {
            m_marquee_has_tick = false;
        }
    } else {
        m_marquee_has_tick = false;
    }

    if (!m_style) {
        m_style = StyleRegistry::create<IDataGridStyle, FluentDataGridStyle>();
    }

    const auto vis_cols = visible_col_indices();
    DataGridInteractiveState inter;
    inter.hovered_col = m_hovered_col;
    inter.hover_divider = m_hover_divider;
    inter.resizing_col = m_resizing_col;
    inter.dragging_col = m_dragging_col;
    inter.drop_vis_slot = m_drop_vis_slot;
    inter.drag_cur_x = m_drag_cur_x;
    inter.hovered_vis_row = m_hovered_vis_row;
    inter.marquee_active = m_marquee_active;
    inter.marquee_start_x = m_marquee_start_x;
    inter.marquee_start_cy = m_marquee_start_cy;
    inter.marquee_cur_x = m_marquee_cur_x;
    inter.marquee_cur_cy = m_marquee_cur_cy;

    DataGridPaintState state{
        .columns = m_columns,
        .rows = m_rows,
        .order = m_order,
        .vis_cols = vis_cols,
        .col_widths = m_col_widths,
        .selected_mask = m_selected_mask,
        .selected_count = m_selected_count,
        .primary_vis_row = find_visible_index(m_selected_orig_row),
        .sort_col = m_sort_col,
        .sort_dir = m_sort_dir,
        .interactive = inter,
        .body_rect = body_vp,
        .scroll = &m_scroll,
        .out_visible_count = &m_last_visible_count,
        .row_visuals = m_row_visuals.empty() ? nullptr : &m_row_visuals,
        .row_tops = m_row_tops.empty() ? nullptr : &m_row_tops,
        .total_content_height = total_content_height(),
        .expand_anim_active = m_expand_anim_active,
        .has_summary_header = has_summary_header(),
        .scroll_x = m_hscroll.offset(),
        .max_scroll_x = m_hscroll.max_scroll(),
        .total_content_width = m_total_col_width,
        .hscrollbar = &m_hbar,
        .reserved_right = m_reserved_right,
        .reserved_bottom = m_reserved_bottom
    };

    m_style->paint(ctx, size(), m_style_config, state, ThemeContext::current(), *this);

    const float rs = std::max(0.5f, ctx.render_scale());
    const int32_t cur_phys_x = static_cast<int32_t>(std::lround(m_hscroll.offset() * rs));
    const int32_t cur_phys_y = static_cast<int32_t>(std::lround(m_scroll.offset() * rs));
    const int32_t dpy_paint = cur_phys_y - m_last_paint_phys_y;
    const bool pure_vscroll =
        !m_expand_anim_active && !m_marquee_active &&
        !anim_hscroll && !anim_hbar &&
        m_dragging_col < 0 && m_resizing_col < 0 &&
        m_has_last_paint_scroll &&
        std::abs(m_last_paint_scale - rs) < 0.001f &&
        cur_phys_x == m_last_paint_phys_x &&
        dpy_paint != 0;

    if (pure_vscroll &&
        m_selected_orig_row == m_last_paint_selected_orig_row &&
        m_selected_count == m_last_paint_selected_count) {
        const float row_h = std::max(24.0f, m_style_config.row_height);
        bool has_group_headers = false;
        for (const auto& rv : m_row_visuals) {
            if (rv.is_group_header) { has_group_headers = true; break; }
        }
        const float sticky_pad = has_group_headers ? (row_h + 2.0f) : 0.0f;
        const float feather_pad = (m_style_config.edge_feather && m_style_config.feather_size > 0.5f)
            ? (m_style_config.feather_size + 2.0f) : 0.0f;
        const float top_pad = sticky_pad + feather_pad;
        const float bot_pad = m_reserved_bottom + feather_pad;
        const float sb_reserve = (m_scroll.max_scroll() > 0.5f)
            ? std::max(m_reserved_right, WinUIScrollBar::kTrackWidth + 6.0f)
            : 0.0f;
        Rect safe_vp{
            body_vp.min_x,
            body_vp.min_y + top_pad,
            std::max(body_vp.min_x, body_vp.max_x - sb_reserve),
            std::max(body_vp.min_y + top_pad, body_vp.max_y - bot_pad)
        };
        if (safe_vp.width() >= 64.0f && safe_vp.height() >= 64.0f) {
            ctx.report_scroll_blit(safe_vp, -dpy_paint);
            if (m_hovered_vis_row != m_last_paint_hovered_vis_row && ctx.scroll_blit_hint().valid) {
                const float cur_scroll_log = m_scroll.offset();
                auto mark_row_dirty = [&](int vi) {
                    if (vi < 0 || static_cast<size_t>(vi) >= m_order.size()) return;
                    const float top_log = row_top_y(static_cast<size_t>(vi));
                    const float bot_log = row_bottom_y(static_cast<size_t>(vi));
                    const float ry0 = std::max(safe_vp.min_y, body_vp.min_y + top_log - cur_scroll_log - 2.0f);
                    const float ry1 = std::min(safe_vp.max_y, body_vp.min_y + bot_log - cur_scroll_log + 2.0f);
                    if (ry1 > ry0) {
                        ctx.add_scroll_blit_extra_dirty(Rect{safe_vp.min_x, ry0, safe_vp.max_x, ry1});
                    }
                };
                mark_row_dirty(m_last_paint_hovered_vis_row);
                mark_row_dirty(m_hovered_vis_row);
            }
        }
    }

    const bool eligible_direct_scroll = anim_scroll_or_bar && pure_vscroll;

    m_last_paint_phys_x = cur_phys_x;
    m_last_paint_phys_y = cur_phys_y;
    m_last_paint_scale = rs;
    m_last_paint_hovered_vis_row = m_hovered_vis_row;
    m_last_paint_selected_orig_row = m_selected_orig_row;
    m_last_paint_selected_count = m_selected_count;
    m_has_last_paint_scroll = true;

    if (eligible_direct_scroll && !ctx.scroll_blit_hint().blocked && !ctx.direct_repaint_candidate().valid) {
        ctx.register_direct_repaint_candidate(this, bounds(), true, pre_prims);
    } else {
        ctx.register_local_widget_repaint(this, bounds(), pre_prims, ctx.recorded_primitive_count());
    }
}

bool RenderDataGrid::try_direct_cpu_scroll_repaint(
    kernetile::KerneTileRenderer* renderer,
    uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
    float render_scale, bool pixel_snapping,
    Vec2 world_origin_logical,
    const Rect& clip_px,
    std::span<const kernetile::core::UiPrimitive> backdrop_prims,
    uint32_t& out_dirty_x, uint32_t& out_dirty_y,
    uint32_t& out_dirty_w, uint32_t& out_dirty_h)
{
    out_dirty_x = out_dirty_y = out_dirty_w = out_dirty_h = 0u;
    if (!renderer || !dst_bgra || fb_w == 0 || fb_h == 0 || !m_style) return false;
    if (!m_has_last_paint_scroll || m_expand_anim_active || m_marquee_active ||
        m_dragging_col >= 0 || m_resizing_col >= 0 ||
        m_selected_orig_row != m_last_paint_selected_orig_row ||
        m_selected_count != m_last_paint_selected_count) {
        return false;
    }

    const float rs = std::max(0.5f, render_scale);
    if (std::abs(m_last_paint_scale - rs) >= 0.001f) return false;

    const bool anim_scroll_or_bar = m_scroll.update_frame();
    const bool anim_hscroll = m_hscroll.update();
    const bool anim_hbar = m_hbar.update_animations(m_scroll.is_viewport_hovered());
    if (anim_hscroll || anim_hbar) return false;

    const int32_t phys_x = static_cast<int32_t>(std::lround(m_hscroll.offset() * rs));
    if (phys_x != m_last_paint_phys_x) return false;

    const int32_t phys_y = static_cast<int32_t>(std::lround(m_scroll.offset() * rs));
    const int32_t dpy = phys_y - m_last_paint_phys_y;
    if (dpy == 0) {
        if (m_hovered_vis_row != m_last_paint_hovered_vis_row) {
            return false;
        }
        if (anim_scroll_or_bar) mark_needs_paint();
        return true; // 物理像素未变：0 光栅、0 BitBlt
    }
    const float cur_scroll_log = static_cast<float>(phys_y) / rs;

    const Rect body_vp = body_rect();
    if (body_vp.width() < 64.0f || body_vp.height() < 64.0f) return false;

    const float row_h = std::max(24.0f, m_style_config.row_height);
    const bool has_group_headers = [&]() noexcept {
        for (const auto& rv : m_row_visuals) {
            if (rv.is_group_header) return true;
        }
        return false;
    }();
    const float sticky_pad = has_group_headers ? (row_h + 2.0f) : 0.0f;
    const float feather_pad = (m_style_config.edge_feather && m_style_config.feather_size > 0.5f)
        ? (m_style_config.feather_size + 2.0f) : 0.0f;
    const float top_pad = sticky_pad + feather_pad;
    const float bot_pad = m_reserved_bottom + feather_pad;
    const float sb_reserve = (m_scroll.max_scroll() > 0.5f)
        ? std::max(m_reserved_right, WinUIScrollBar::kTrackWidth + 6.0f)
        : 0.0f;

    const int32_t vp_x0 = std::max<int32_t>(0, static_cast<int32_t>(std::ceil(std::max(clip_px.min_x, (world_origin_logical.x + body_vp.min_x) * rs))));
    const int32_t vp_y0 = std::max<int32_t>(0, static_cast<int32_t>(std::ceil(std::max(clip_px.min_y, (world_origin_logical.y + body_vp.min_y) * rs))));
    const int32_t vp_x1 = std::min<int32_t>(static_cast<int32_t>(fb_w), static_cast<int32_t>(std::floor(std::min(clip_px.max_x, (world_origin_logical.x + body_vp.max_x) * rs))));
    const int32_t vp_y1 = std::min<int32_t>(static_cast<int32_t>(fb_h), static_cast<int32_t>(std::floor(std::min(clip_px.max_y, (world_origin_logical.y + body_vp.max_y) * rs))));
    if (vp_x1 - vp_x0 < 64 || vp_y1 - vp_y0 < 64) return false;

    const int32_t safe_x0 = vp_x0;
    const int32_t safe_x1 = std::max(safe_x0, vp_x1 - static_cast<int32_t>(std::ceil(sb_reserve * rs)));
    const int32_t safe_y0 = std::min(vp_y1, vp_y0 + static_cast<int32_t>(std::ceil(top_pad * rs)));
    const int32_t safe_y1 = std::max(safe_y0, vp_y1 - static_cast<int32_t>(std::ceil(bot_pad * rs)));
    const int32_t safe_w = safe_x1 - safe_x0;
    const int32_t safe_h = safe_y1 - safe_y0;
    const int32_t shift = std::abs(dpy);
    if (safe_w < 64 || safe_h < 64 || shift >= safe_h / 2) return false;

    // 1. 直接在目标 BGRA8 DIB 上垂直 memcpy 搬移表格主体像素 (~0.10 ms)
    const size_t row_bytes = static_cast<size_t>(safe_w) * 4u;
    const size_t stride_bytes = static_cast<size_t>(fb_w) * 4u;
    const size_t x_off_bytes = static_cast<size_t>(safe_x0) * 4u;
    const int32_t dy = -dpy;
    int32_t dirty_strip_y0 = 0, dirty_strip_y1 = 0;
    if (dy < 0) {
        for (int32_t y = safe_y0; y < safe_y1 - shift; ++y) {
            std::memcpy(dst_bgra + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                        dst_bgra + static_cast<size_t>(y + shift) * stride_bytes + x_off_bytes,
                        row_bytes);
        }
        dirty_strip_y0 = std::max(safe_y0, safe_y1 - shift - 2);
        dirty_strip_y1 = vp_y1;
    } else {
        for (int32_t y = safe_y1 - 1; y >= safe_y0 + shift; --y) {
            std::memcpy(dst_bgra + static_cast<size_t>(y) * stride_bytes + x_off_bytes,
                        dst_bgra + static_cast<size_t>(y - shift) * stride_bytes + x_off_bytes,
                        row_bytes);
        }
        dirty_strip_y0 = vp_y0;
        dirty_strip_y1 = std::min(safe_y1, safe_y0 + shift + 2);
    }

    const auto vis_cols = visible_col_indices();
    DataGridInteractiveState inter;
    inter.hovered_col = m_hovered_col;
    inter.hover_divider = m_hover_divider;
    inter.resizing_col = m_resizing_col;
    inter.dragging_col = m_dragging_col;
    inter.drop_vis_slot = m_drop_vis_slot;
    inter.drag_cur_x = m_drag_cur_x;
    inter.hovered_vis_row = m_hovered_vis_row;

    DataGridPaintState state{
        .columns = m_columns,
        .rows = m_rows,
        .order = m_order,
        .vis_cols = vis_cols,
        .col_widths = m_col_widths,
        .selected_mask = m_selected_mask,
        .selected_count = m_selected_count,
        .primary_vis_row = find_visible_index(m_selected_orig_row),
        .sort_col = m_sort_col,
        .sort_dir = m_sort_dir,
        .interactive = inter,
        .body_rect = body_vp,
        .scroll = &m_scroll,
        .out_visible_count = &m_last_visible_count,
        .row_visuals = m_row_visuals.empty() ? nullptr : &m_row_visuals,
        .row_tops = m_row_tops.empty() ? nullptr : &m_row_tops,
        .total_content_height = total_content_height(),
        .expand_anim_active = false,
        .has_summary_header = has_summary_header(),
        .scroll_x = m_hscroll.offset(),
        .max_scroll_x = m_hscroll.max_scroll(),
        .total_content_width = m_total_col_width,
        .hscrollbar = &m_hbar,
        .reserved_right = m_reserved_right,
        .reserved_bottom = m_reserved_bottom
    };

    const Theme& theme = ThemeContext::current();
    thread_local std::vector<uint8_t> tl_dg_top;
    thread_local std::vector<uint8_t> tl_dg_bot;
    thread_local std::vector<uint8_t> tl_dg_left;
    thread_local std::vector<uint8_t> tl_dg_right;

    auto paint_strip_region = [&](int32_t rx0, int32_t ry0, int32_t rx1, int32_t ry1) {
        if (rx1 <= rx0 || ry1 <= ry0) return;
        const int32_t ax0 = rx0 & ~15;
        const int32_t ay0 = ry0 & ~15;
        const int32_t ax1 = std::min<int32_t>(static_cast<int32_t>(fb_w), (rx1 + 15) & ~15);
        const int32_t ay1 = std::min<int32_t>(static_cast<int32_t>(fb_h), (ry1 + 15) & ~15);
        const int32_t aw = ax1 - ax0;
        const int32_t top_h = ry0 - ay0;
        const int32_t bot_h = ay1 - ry1;
        const int32_t left_w = rx0 - ax0;
        const int32_t right_w = ax1 - rx1;
        const int32_t mid_h = ry1 - ry0;

        if (top_h > 0) {
            tl_dg_top.resize(static_cast<size_t>(top_h) * aw * 4u);
            for (int32_t y = 0; y < top_h; ++y) {
                std::memcpy(tl_dg_top.data() + static_cast<size_t>(y) * aw * 4u,
                            dst_bgra + (static_cast<size_t>(ay0 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (bot_h > 0) {
            tl_dg_bot.resize(static_cast<size_t>(bot_h) * aw * 4u);
            for (int32_t y = 0; y < bot_h; ++y) {
                std::memcpy(tl_dg_bot.data() + static_cast<size_t>(y) * aw * 4u,
                            dst_bgra + (static_cast<size_t>(ry1 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (left_w > 0 && mid_h > 0) {
            tl_dg_left.resize(static_cast<size_t>(mid_h) * left_w * 4u);
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(tl_dg_left.data() + static_cast<size_t>(y) * left_w * 4u,
                            dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + ax0) * 4u,
                            static_cast<size_t>(left_w) * 4u);
            }
        }
        if (right_w > 0 && mid_h > 0) {
            tl_dg_right.resize(static_cast<size_t>(mid_h) * right_w * 4u);
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(tl_dg_right.data() + static_cast<size_t>(y) * right_w * 4u,
                            dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + rx1) * 4u,
                            static_cast<size_t>(right_w) * 4u);
            }
        }

        renderer->begin_frame();
        if (!backdrop_prims.empty()) {
            renderer->push_raw_primitives(backdrop_prims);
        }
        PaintContext ctx(renderer, rs, pixel_snapping);
        const Rect strip_world_log{
            static_cast<float>(rx0) / rs, static_cast<float>(ry0) / rs,
            static_cast<float>(rx1) / rs, static_cast<float>(ry1) / rs
        };
        ctx.push_clip(strip_world_log, 0.0f);
        {
            PaintContext::OffsetScope origin_scope(ctx, world_origin_logical);
            m_style->paint(ctx, size(), m_style_config, state, theme, *this);
        }
        ctx.pop_clip();
        renderer->render_region_to_bgra8(
            dst_bgra,
            static_cast<uint32_t>(rx0), static_cast<uint32_t>(ry0),
            static_cast<uint32_t>(rx1 - rx0), static_cast<uint32_t>(ry1 - ry0));

        if (top_h > 0) {
            for (int32_t y = 0; y < top_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ay0 + y) * fb_w + ax0) * 4u,
                            tl_dg_top.data() + static_cast<size_t>(y) * aw * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (bot_h > 0) {
            for (int32_t y = 0; y < bot_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry1 + y) * fb_w + ax0) * 4u,
                            tl_dg_bot.data() + static_cast<size_t>(y) * aw * 4u,
                            static_cast<size_t>(aw) * 4u);
            }
        }
        if (left_w > 0 && mid_h > 0) {
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + ax0) * 4u,
                            tl_dg_left.data() + static_cast<size_t>(y) * left_w * 4u,
                            static_cast<size_t>(left_w) * 4u);
            }
        }
        if (right_w > 0 && mid_h > 0) {
            for (int32_t y = 0; y < mid_h; ++y) {
                std::memcpy(dst_bgra + (static_cast<size_t>(ry0 + y) * fb_w + rx1) * 4u,
                            tl_dg_right.data() + static_cast<size_t>(y) * right_w * 4u,
                            static_cast<size_t>(right_w) * 4u);
            }
        }
    };

    // 2. 仅光栅化新露出窄条 + 悬停变化行（如有）+ 顶部吸顶分组头（如有）+ 右侧滚动条
    paint_strip_region(safe_x0, dirty_strip_y0, safe_x1, dirty_strip_y1);
    if (m_hovered_vis_row != m_last_paint_hovered_vis_row) {
        auto repaint_row_strip = [&](int vi) {
            if (vi < 0 || static_cast<size_t>(vi) >= m_order.size()) return;
            const float top_log = row_top_y(static_cast<size_t>(vi));
            const float bot_log = row_bottom_y(static_cast<size_t>(vi));
            const int32_t ry0 = std::max(safe_y0, static_cast<int32_t>(std::floor((world_origin_logical.y + body_vp.min_y + top_log - cur_scroll_log - 1.0f) * rs)));
            const int32_t ry1 = std::min(safe_y1, static_cast<int32_t>(std::ceil((world_origin_logical.y + body_vp.min_y + bot_log - cur_scroll_log + 1.0f) * rs)));
            if (ry1 > ry0) {
                paint_strip_region(safe_x0, ry0, safe_x1, ry1);
            }
        };
        repaint_row_strip(m_last_paint_hovered_vis_row);
        repaint_row_strip(m_hovered_vis_row);
    }
    if (safe_y0 > vp_y0 && dirty_strip_y0 > vp_y0) {
        paint_strip_region(safe_x0, vp_y0, safe_x1, safe_y0);
    }
    if (safe_y1 < vp_y1 && dirty_strip_y1 < vp_y1) {
        paint_strip_region(safe_x0, safe_y1, safe_x1, vp_y1);
    }
    if (vp_x1 > safe_x1) {
        paint_strip_region(safe_x1, vp_y0, vp_x1, vp_y1);
    }

    m_last_paint_phys_x = phys_x;
    m_last_paint_phys_y = phys_y;
    m_last_paint_hovered_vis_row = m_hovered_vis_row;
    if (anim_scroll_or_bar) mark_needs_paint();
    out_dirty_x = static_cast<uint32_t>(vp_x0);
    out_dirty_y = static_cast<uint32_t>(vp_y0);
    out_dirty_w = static_cast<uint32_t>(vp_x1 - vp_x0);
    out_dirty_h = static_cast<uint32_t>(vp_y1 - vp_y0);
    renderer->invalidate_dirty_region(out_dirty_x, out_dirty_y, out_dirty_w, out_dirty_h);
    return true;
}

bool RenderDataGrid::take_local_dirty_rect_logical(Rect& out_local_rect) noexcept {
    if (!m_has_hover_only_dirty) return false;
    m_has_hover_only_dirty = false;
    const Rect body_vp = body_rect();
    if (body_vp.is_empty()) return false;
    const float row_h = std::max(24.0f, m_style_config.row_height);
    auto row_y_range = [&](int vi, float& y0, float& y1) -> bool {
        if (vi < 0 || static_cast<size_t>(vi) >= m_order.size()) return false;
        float top = static_cast<float>(vi) * row_h;
        float h = row_h;
        if (!m_row_tops.empty() && static_cast<size_t>(vi) < m_row_tops.size()) {
            top = m_row_tops[static_cast<size_t>(vi)];
            if (static_cast<size_t>(vi) + 1 < m_row_tops.size()) {
                h = std::max(1.0f, m_row_tops[static_cast<size_t>(vi) + 1] - top);
            }
        }
        y0 = body_vp.min_y + top - m_scroll.offset() - 2.0f;
        y1 = body_vp.min_y + top + h - m_scroll.offset() + 2.0f;
        return true;
    };
    float min_y = body_vp.max_y, max_y = body_vp.min_y;
    float ry0 = 0.0f, ry1 = 0.0f;
    bool any = false;
    if (row_y_range(m_prev_hovered_vis_row, ry0, ry1)) {
        min_y = std::min(min_y, ry0);
        max_y = std::max(max_y, ry1);
        any = true;
    }
    if (row_y_range(m_hovered_vis_row, ry0, ry1)) {
        min_y = std::min(min_y, ry0);
        max_y = std::max(max_y, ry1);
        any = true;
    }
    if (!any) return false;
    min_y = std::clamp(min_y, body_vp.min_y, body_vp.max_y);
    max_y = std::clamp(max_y, min_y, body_vp.max_y);
    if (max_y <= min_y) return false;
    out_local_rect = Rect{body_vp.min_x, min_y, body_vp.max_x, max_y};
    return true;
}

std::vector<size_t> RenderDataGrid::visible_col_indices() const {
    std::vector<size_t> out;
    out.reserve(m_columns.size());
    if (m_col_order.size() != m_columns.size()) {
        for (size_t i = 0; i < m_columns.size(); ++i) {
            if (i >= m_col_visible.size() || m_col_visible[i]) out.push_back(i);
        }
        return out;
    }
    for (size_t orig : m_col_order) {
        if (orig < m_columns.size() && (orig >= m_col_visible.size() || m_col_visible[orig])) {
            out.push_back(orig);
        }
    }
    return out;
}

int RenderDataGrid::hit_header_divider(Vec2 local) const noexcept {
    const float hh = header_height();
    if (local.y < 1.0f || local.y > hh + 2.0f) return -1;
    auto vis_cols = visible_col_indices();
    float x = 1.0f - std::round(m_hscroll.offset());
    for (size_t vc = 0; vc + 1 < vis_cols.size(); ++vc) {
        size_t c = vis_cols[vc];
        x += (c < m_col_widths.size()) ? m_col_widths[c] : 120.0f;
        if (std::abs(local.x - x) <= 4.5f) return static_cast<int>(c);
    }
    return -1;
}

void RenderDataGrid::update_marquee_selection() {
    float y0 = std::min(m_marquee_start_cy, m_marquee_cur_cy);
    float y1 = std::max(m_marquee_start_cy, m_marquee_cur_cy);
    std::fill(m_selected_mask.begin(), m_selected_mask.end(), false);
    size_t sel_count = 0;
    int last_orig = -1;
    for (size_t vi = 0; vi < m_order.size(); ++vi) {
        size_t orig = m_order[vi];
        if (!m_row_visuals.empty() && orig < m_row_visuals.size() &&
            (m_row_visuals[orig].is_group_header || m_row_visuals[orig].collapsing)) {
            continue;
        }
        float ry0 = row_top_y(vi);
        float ry1 = row_bottom_y(vi);
        if (ry1 >= y0 && ry0 <= y1) {
            if (orig < m_selected_mask.size()) {
                if (!m_selected_mask[orig]) {
                    m_selected_mask[orig] = true;
                    ++sel_count;
                }
                last_orig = static_cast<int>(orig);
            }
        }
    }
    m_selected_count = sel_count;
    m_selected_orig_row = last_orig;
    publish_selection();
}

void RenderDataGrid::compute_column_widths() {
    m_col_widths.assign(m_columns.size(), 120.0f);
    auto vis_cols = visible_col_indices();
    float avail = std::max(40.0f, size().x - 14.0f);
    float fixed_sum = 0.0f;
    int flex_cnt = 0;
    for (size_t i : vis_cols) {
        if (m_columns[i].width() > 0.0f) {
            m_col_widths[i] = m_columns[i].width();
            fixed_sum += m_columns[i].width();
        } else {
            ++flex_cnt;
        }
    }
    if (flex_cnt > 0) {
        float flex_w = std::max(80.0f, (avail - fixed_sum) / static_cast<float>(flex_cnt));
        for (size_t i : vis_cols) {
            if (m_columns[i].width() <= 0.0f) m_col_widths[i] = flex_w;
        }
    }
    update_hscroll_bounds();
}

void RenderDataGrid::update_hscroll_bounds() noexcept {
    update_reserved_scroll_gutters();
}

Rect RenderDataGrid::hscroll_viewport() const noexcept {
    const bool has_v = (m_scroll.max_scroll() > 0.5f);
    const float right_reserve = has_v ? (WinUIScrollBar::kTrackWidth + 2.0f) : 0.0f;
    const float hh = header_height();
    return Rect::from_xywh(1.0f, hh + 1.0f, std::max(0.0f, size().x - 2.0f - right_reserve),
                           std::max(0.0f, size().y - hh - 2.0f));
}

int RenderDataGrid::hit_header_col(Vec2 local) const noexcept {
    if (local.y < 1.0f || local.y > header_height()) return -1;
    auto vis_cols = visible_col_indices();
    float x = 1.0f - std::round(m_hscroll.offset());
    for (size_t c : vis_cols) {
        float cw = (c < m_col_widths.size()) ? m_col_widths[c] : 120.0f;
        if (local.x >= x && local.x < x + cw) return static_cast<int>(c);
        x += cw;
    }
    return -1;
}

int RenderDataGrid::hit_body_col(Vec2 local) const noexcept {
    if (local.y <= header_height() || local.y >= size().y - 1.0f) return -1;
    auto vis_cols = visible_col_indices();
    float x = 1.0f - std::round(m_hscroll.offset());
    for (size_t c : vis_cols) {
        float cw = (c < m_col_widths.size()) ? m_col_widths[c] : 120.0f;
        if (local.x >= x && local.x < x + cw) return static_cast<int>(c);
        x += cw;
    }
    return -1;
}

int RenderDataGrid::hit_sticky_group_header_orig(Vec2 local) const noexcept {
    const float hh = header_height();
    const float rh = m_style_config.row_height;
    const float top_y = 1.0f + hh;
    if (local.y < top_y || local.y >= top_y + rh || local.y >= size().y - 1.0f) return -1;
    const float scroll_y = std::round(m_scroll.offset());
    if (scroll_y <= 0.5f || m_order.empty() || m_row_visuals.empty()) return -1;

    const bool has_tops = (!m_row_tops.empty() && m_row_tops.size() == m_order.size() + 1);
    int sticky_vi = -1;
    int next_vi = -1;
    for (size_t vi = 0; vi < m_order.size(); ++vi) {
        const size_t orig = m_order[vi];
        if (orig >= m_row_visuals.size() || !m_row_visuals[orig].is_group_header) continue;
        const float y0 = has_tops ? m_row_tops[vi] : static_cast<float>(vi) * rh;
        if (std::round(y0) < scroll_y) {
            sticky_vi = static_cast<int>(vi);
        } else {
            next_vi = static_cast<int>(vi);
            break;
        }
    }
    if (sticky_vi < 0) return -1;
    const size_t sticky_orig = m_order[static_cast<size_t>(sticky_vi)];
    const auto& rv = m_row_visuals[sticky_orig];
    if (!rv.has_children || rv.expand_anim <= 0.01f) return -1;

    float sticky_y = top_y;
    if (next_vi >= 0) {
        const float next_y0 = has_tops ? m_row_tops[static_cast<size_t>(next_vi)] : static_cast<float>(next_vi) * rh;
        const float next_ry = top_y + std::round(next_y0) - scroll_y;
        if (next_ry < top_y + rh) {
            sticky_y = next_ry - rh;
        }
    }
    if (local.y >= sticky_y && local.y < sticky_y + rh) {
        return static_cast<int>(sticky_orig);
    }
    return -1;
}

int RenderDataGrid::compute_drop_vis_slot(float local_x) const noexcept {
    auto vis_cols = visible_col_indices();
    float x = 1.0f - std::round(m_hscroll.offset());
    for (size_t vc = 0; vc < vis_cols.size(); ++vc) {
        size_t c = vis_cols[vc];
        float cw = (c < m_col_widths.size()) ? m_col_widths[c] : 120.0f;
        if (local_x < x + cw * 0.5f) return static_cast<int>(vc);
        x += cw;
    }
    return static_cast<int>(vis_cols.size());
}

void RenderDataGrid::reorder_column(size_t orig_col, int target_vis_slot) {
    auto vis_cols = visible_col_indices();
    if (vis_cols.size() < 2) return;
    if (m_col_order.size() != m_columns.size()) {
        m_col_order.resize(m_columns.size());
        std::iota(m_col_order.begin(), m_col_order.end(), size_t{0});
    }
    int clamped_slot = std::clamp(target_vis_slot, 0, static_cast<int>(vis_cols.size()));
    size_t insert_before_orig = (clamped_slot < static_cast<int>(vis_cols.size()))
        ? vis_cols[static_cast<size_t>(clamped_slot)]
        : m_columns.size();
    if (insert_before_orig == orig_col) return;

    auto src_it = std::find(m_col_order.begin(), m_col_order.end(), orig_col);
    if (src_it == m_col_order.end()) return;
    m_col_order.erase(src_it);

    if (insert_before_orig >= m_columns.size()) {
        m_col_order.push_back(orig_col);
    } else {
        auto dst_it = std::find(m_col_order.begin(), m_col_order.end(), insert_before_orig);
        m_col_order.insert(dst_it, orig_col);
    }
    mark_needs_paint();
}

void RenderDataGrid::show_header_column_menu(PointF global_pos) {
    show_header_column_menu(Vec2{-1.0f, -1.0f}, global_pos);
}

void RenderDataGrid::show_header_column_menu(Vec2 local_pos, PointF global_pos) {
    if (m_columns.empty()) return;
    Window* win = Window::active_window();
    if (!win) return;
    if (m_col_visible.size() != m_columns.size()) {
        m_col_visible.assign(m_columns.size(), true);
    }
    size_t vis_cnt = 0;
    for (bool v : m_col_visible) if (v) ++vis_cnt;

    auto alive = alive_token();
    std::vector<MenuFlyoutItem> default_items;
    default_items.reserve(m_columns.size() + 2);
    for (size_t i = 0; i < m_columns.size(); ++i) {
        bool is_vis = m_col_visible[i];
        default_items.push_back(MenuFlyoutItem(m_columns[i].title())
            .is_checkable(true)
            .checked(is_vis)
            .disabled(is_vis && vis_cnt <= 1)
            .on_click([this, alive, i]() {
                if (alive.expired() || i >= m_col_visible.size()) return;
                size_t cur_vis = 0;
                for (bool v : m_col_visible) if (v) ++cur_vis;
                if (m_col_visible[i] && cur_vis <= 1) return;
                m_col_visible[i] = !m_col_visible[i];
                if (!m_user_resized) compute_column_widths();
                mark_needs_paint();
            }));
    }
    default_items.push_back(MenuFlyoutItem::separator());
    default_items.push_back(MenuFlyoutItem("重置列顺序与显隐")
        .on_click([this, alive]() {
            if (alive.expired()) return;
            m_col_order.resize(m_columns.size());
            std::iota(m_col_order.begin(), m_col_order.end(), size_t{0});
            m_col_visible.assign(m_columns.size(), true);
            m_user_resized = false;
            compute_column_widths();
            mark_needs_paint();
        }));

    std::vector<MenuFlyoutItem> items;
    if (m_header_context_menu_builder) {
        const int orig_col = (local_pos.y >= 0.0f) ? hit_header_col(local_pos) : -1;
        int vis_col = -1;
        if (orig_col >= 0) {
            const auto vis_cols = visible_col_indices();
            for (size_t vi = 0; vi < vis_cols.size(); ++vi) {
                if (static_cast<int>(vis_cols[vi]) == orig_col) {
                    vis_col = static_cast<int>(vi);
                    break;
                }
            }
        }
        DataGridHeaderContextMenuEvent ev{
            .grid = this,
            .vis_col = vis_col,
            .orig_col = orig_col,
            .local_pos = local_pos,
            .global_pos = global_pos,
            .default_items = std::move(default_items)
        };
        items = m_header_context_menu_builder(ev);
    } else if (!m_header_context_menu_items.empty()) {
        items = m_header_context_menu_items;
    } else {
        items = std::move(default_items);
    }

    if (items.empty()) return;

    m_popup.close();
    Vec2 win_pos{global_pos.x, global_pos.y + win->titlebar_height()};
    uint64_t overlay_id = MenuFlyout::show_at(std::move(items), win_pos, [this, alive]() {
        if (alive.expired()) return;
        m_popup.reset_tracking();
    });
    if (overlay_id != 0) m_popup.attach_external(win, overlay_id);
}

bool RenderDataGrid::show_body_context_menu(Vec2 local_pos, PointF global_pos) {
    if (!m_context_menu_builder && m_context_menu_items.empty()) return false;
    Window* win = Window::active_window();
    if (!win) return false;

    const int vis_row = hit_body_row(local_pos);
    const int orig_row = (vis_row >= 0 && static_cast<size_t>(vis_row) < m_order.size())
        ? static_cast<int>(m_order[static_cast<size_t>(vis_row)])
        : -1;
    const int col = hit_body_col(local_pos);

    DataGridContextMenuEvent ev{
        .grid = this,
        .vis_row = vis_row,
        .orig_row = orig_row,
        .col = col,
        .local_pos = local_pos,
        .global_pos = global_pos
    };

    std::vector<MenuFlyoutItem> items = m_context_menu_builder
        ? m_context_menu_builder(ev)
        : m_context_menu_items;
    if (items.empty()) return false;

    auto alive = alive_token();
    m_popup.close();
    Vec2 win_pos{global_pos.x, global_pos.y + win->titlebar_height()};
    uint64_t overlay_id = MenuFlyout::show_at(std::move(items), win_pos, [this, alive]() {
        if (alive.expired()) return;
        m_popup.reset_tracking();
    });
    if (overlay_id != 0) m_popup.attach_external(win, overlay_id);
    return true;
}

void RenderDataGrid::setup_behavior() {
    m_hbar.set_horizontal(true);
    m_scroll.attach(*this, ScrollableController::Config{
        .get_viewport = [this]() { return body_rect(); },
        .get_content_height = [this]() { return total_content_height(); },
        .on_scroll_changed = nullptr,
        .can_start_touch_drag = [this](const PointerEvent& e) { return e.local_position.y > header_height(); },
        .line_step = 32.0f,
        .enable_touch_drag = true
    });

    auto select_body_row = [this](int hr, const KeyModifiers& mods) {
        if (hr < 0 || hr >= static_cast<int>(m_order.size())) return;
        size_t orig = m_order[static_cast<size_t>(hr)];
        const int anchor = mods.shift ? find_visible_index(m_anchor_orig_row) : -1;
        if (m_multi_select && mods.primary_shortcut()) {
            if (orig < m_selected_mask.size()) {
                bool next = !m_selected_mask[orig];
                m_selected_mask[orig] = next;
                m_selected_count += next ? 1 : (m_selected_count > 0 ? -1 : 0);
            }
            if (m_selected_mask[orig]) m_selected_orig_row = static_cast<int>(orig);
            else if (m_selected_orig_row == static_cast<int>(orig)) {
                const auto first = std::find(m_selected_mask.begin(), m_selected_mask.end(), true);
                m_selected_orig_row = first == m_selected_mask.end() ? -1 : static_cast<int>(first - m_selected_mask.begin());
            }
            if (m_anchor_orig_row < 0 || !m_selected_mask[m_anchor_orig_row]) m_anchor_orig_row = m_selected_orig_row;
        } else if (m_multi_select && anchor >= 0) {
            int lo = std::min(anchor, hr);
            int hi = std::max(anchor, hr);
            std::fill(m_selected_mask.begin(), m_selected_mask.end(), false);
            size_t sel_count = 0;
            for (int vi = lo; vi <= hi && vi < static_cast<int>(m_order.size()); ++vi) {
                size_t o = m_order[static_cast<size_t>(vi)];
                if (o < m_selected_mask.size() && !m_selected_mask[o]) {
                    m_selected_mask[o] = true;
                    ++sel_count;
                }
            }
            m_selected_count = sel_count;
            m_selected_orig_row = static_cast<int>(orig);
        } else {
            std::fill(m_selected_mask.begin(), m_selected_mask.end(), false);
            size_t sel_count = 0;
            if (orig < m_selected_mask.size()) {
                m_selected_mask[orig] = true;
                sel_count = 1;
            }
            m_selected_count = sel_count;
            m_selected_orig_row = static_cast<int>(orig);
            m_anchor_orig_row = static_cast<int>(orig);
        }
        if (m_style) m_style->on_selection_changed(*this);
        mark_needs_paint();
        publish_selection();
        if (m_on_row_selected) m_on_row_selected(orig);
    };

    m_col_resize_drag.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        int hdiv = hit_header_divider(e.local_position);
        return hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size());
    };
    m_col_resize_drag.should_eager_accept_on_down = [](const PointerEvent&) {
        return true;
    };
    m_col_resize_drag.on_start = [this](const DragStartDetails& d) {
        m_arena_resize_active = true;
        int hdiv = hit_header_divider(d.local_position);
        if (hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size())) {
            m_resizing_col = hdiv;
            m_resize_start_x = d.local_position.x;
            m_resize_start_w = m_col_widths[static_cast<size_t>(hdiv)];
            mark_needs_paint();
        }
    };
    m_col_resize_drag.on_update = [this](const DragUpdateDetails& d) {
        if (m_resizing_col >= 0 && m_resizing_col < static_cast<int>(m_col_widths.size())) {
            float dx = d.local_position.x - m_resize_start_x;
            m_col_widths[static_cast<size_t>(m_resizing_col)] = std::max(56.0f, m_resize_start_w + dx);
            m_user_resized = true;
            mark_needs_paint();
        }
    };
    m_col_resize_drag.on_end = [this](const DragEndDetails&) {
        m_arena_resize_active = false;
        m_resizing_col = -1;
        mark_needs_paint();
    };
    m_col_resize_drag.on_cancel = [this]() {
        m_arena_resize_active = false;
        m_resizing_col = -1;
        mark_needs_paint();
    };
    add_recognizer(&m_col_resize_drag);

    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        if (e.button != PointerButton::Primary) return false;
        if (hit_header_divider(e.local_position) >= 0) return false;
        if (e.local_position.y > header_height() && m_scroll.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
        return hit_header_col(e.local_position) >= 0 || hit_body_row(e.local_position) >= 0;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
    };
    m_tap.on_tap = [this, select_body_row](const PointerEvent& e) {
        m_arena_tap_active = false;
        if (e.is_touch()) {
            m_hovered_col = -1;
            m_hovered_vis_row = -1;
        }
        int hc = hit_header_col(e.local_position);
        if (hc >= 0) {
            sort_by_column(static_cast<size_t>(hc));
            mark_needs_paint();
            return;
        }
        if (int sticky_orig = hit_sticky_group_header_orig(e.local_position); sticky_orig >= 0) {
            if (static_cast<size_t>(sticky_orig) < m_row_visuals.size() &&
                m_row_visuals[static_cast<size_t>(sticky_orig)].has_children) {
                toggle_row_expanded(static_cast<size_t>(sticky_orig));
            }
            return;
        }
        int hr = hit_body_row(e.local_position);
        if (hr >= 0) {
            const size_t vis_idx = static_cast<size_t>(hr);
            if (hit_row_expand_chevron(vis_idx, e.local_position)) {
                toggle_row_expanded(m_order[vis_idx]);
                return;
            }
            if (!m_row_visuals.empty() && vis_idx < m_order.size()) {
                const size_t orig = m_order[vis_idx];
                if (orig < m_row_visuals.size() && m_row_visuals[orig].is_group_header) {
                    if (m_row_visuals[orig].has_children) {
                        toggle_row_expanded(orig);
                    }
                    return;
                }
            }
            select_body_row(hr, e.modifiers);
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        m_scroll.handle_pointer_enter(false);
    };

    on_pointer_exit = [this](PointerEvent&) {
        m_hovered_col = -1;
        m_hover_divider = -1;
        m_hovered_vis_row = -1;
        m_hbar.handle_pointer_exit();
        m_scroll.handle_pointer_exit();
    };

    on_pointer_scroll = [this](PointerEvent& e) {
        update_hscroll_bounds();
        const bool horiz_intent = (std::abs(e.delta.x) > 0.01f) ||
                                  (e.modifiers.shift && std::abs(e.delta.y) > 0.01f);
        if (horiz_intent && m_hscroll.max_scroll() > 0.5f) {
            const float delta = (std::abs(e.delta.x) > 0.01f) ? e.delta.x : e.delta.y;
            m_hscroll.add_wheel_delta(delta);
            m_hbar.notify_activity();
            mark_needs_paint();
            e.stop_propagation();
            return;
        }
        m_scroll.handle_pointer_wheel(e);
    };

    on_pointer_hover = [this](PointerEvent& e) {
        bool h_consumed = false;
        if (m_hbar.handle_pointer_hover(e.local_position, hscroll_viewport(), m_total_col_width, m_hscroll.offset(), h_consumed)) {
            mark_needs_paint();
        }
        if (h_consumed) {
            cursor_shape = CursorShape::Arrow;
            return;
        }
        bool consumed = false;
        m_scroll.handle_pointer_hover(e, &consumed);
        if (consumed) return;
        int hdiv = hit_header_divider(e.local_position);
        int hc = (hdiv >= 0) ? -1 : hit_header_col(e.local_position);
        int hr = (hdiv >= 0) ? -1 : hit_body_row(e.local_position);
        cursor_shape = (hdiv >= 0) ? CursorShape::ResizeEW : CursorShape::Arrow;
        if (hdiv != m_hover_divider || hc != m_hovered_col || hr != m_hovered_vis_row) {
            const bool row_hover_only = (hdiv == m_hover_divider && hc == m_hovered_col && hr != m_hovered_vis_row);
            const int prev_hr = m_hovered_vis_row;
            m_hover_divider = hdiv;
            m_hovered_col = hc;
            m_hovered_vis_row = hr;
            mark_needs_paint();
            if (row_hover_only) {
                m_prev_hovered_vis_row = prev_hr;
                m_has_hover_only_dirty = true;
            }
        }
    };

    on_pointer_move = [this](PointerEvent& e) {
        if (m_arena_resize_active) return;
        if (m_hbar.is_dragging()) {
            bool h_consumed = false;
            if (m_hbar.handle_pointer_move(e.local_position, hscroll_viewport(), m_total_col_width, m_hscroll, h_consumed)) {
                mark_needs_paint();
            }
            return;
        }
        if (m_scroll.is_touch_dragging() && e.device_kind == PointerDeviceKind::Touch) return;
        if (m_resizing_col >= 0 && m_resizing_col < static_cast<int>(m_col_widths.size())) {
            float dx = e.local_position.x - m_resize_start_x;
            m_col_widths[static_cast<size_t>(m_resizing_col)] = std::max(56.0f, m_resize_start_w + dx);
            m_user_resized = true;
            update_hscroll_bounds();
            mark_needs_paint();
            return;
        }
        if (m_drag_col_tracking) {
            m_drag_cur_x = e.local_position.x;
            if (m_dragging_col < 0 && std::abs(m_drag_cur_x - m_drag_start_x) >= 6.0f) {
                m_dragging_col = m_drag_col_candidate;
            }
            if (m_dragging_col >= 0) {
                m_drop_vis_slot = compute_drop_vis_slot(m_drag_cur_x);
                cursor_shape = CursorShape::PointingHand;
                mark_needs_paint();
                return;
            }
        }
        if (m_marquee_tracking) {
            Rect vp = body_rect();
            m_marquee_last_local_y = e.local_position.y;
            float cur_x = std::clamp(e.local_position.x, vp.min_x, vp.max_x);
            float clamped_y = std::clamp(e.local_position.y, vp.min_y, vp.max_y);
            float cur_cy = std::max(0.0f, clamped_y - vp.min_y + m_scroll.offset());
            if (!m_marquee_active) {
                float dist = std::hypot(cur_x - m_marquee_start_x, cur_cy - m_marquee_start_cy);
                if (dist >= 5.0f) {
                    m_marquee_active = true;
                    m_marquee_has_tick = false;
                }
            }
            if (m_marquee_active) {
                m_marquee_cur_x = cur_x;
                m_marquee_cur_cy = cur_cy;
                update_marquee_selection();
                mark_needs_paint();
                return;
            }
        }
        m_scroll.handle_pointer_move(e);
    };

    on_pointer_down = [this, select_body_row](PointerEvent& e) {
        const float hh = header_height();
        if (e.button == PointerButton::Secondary) {
            if (e.local_position.y >= 1.0f && e.local_position.y <= hh) {
                show_header_column_menu(e.local_position, e.position);
                e.stop_propagation();
            } else if (e.local_position.y > hh && (m_context_menu_builder || !m_context_menu_items.empty())) {
                const int hr = hit_body_row(e.local_position);
                if (hr >= 0 && static_cast<size_t>(hr) < m_order.size()) {
                    const size_t orig = m_order[static_cast<size_t>(hr)];
                    const bool is_grp = (!m_row_visuals.empty() && orig < m_row_visuals.size() && m_row_visuals[orig].is_group_header);
                    if (!is_grp && orig < m_selected_mask.size() && !m_selected_mask[orig]) {
                        select_body_row(hr, KeyModifiers{});
                    }
                }
                if (show_body_context_menu(e.local_position, e.position)) {
                    e.stop_propagation();
                }
            }
            return;
        }
        if (e.button != PointerButton::Primary) return;
        if (m_arena_resize_active) return;

        Rect vp = body_rect();
        if (e.local_position.y > hh &&
            m_hbar.handle_pointer_down(e.local_position, hscroll_viewport(), m_total_col_width, m_hscroll, 48.0f, e.device_kind)) {
            mark_needs_paint();
            return;
        }
        if (e.local_position.y > hh && m_scroll.handle_pointer_down(e)) {
            return;
        }

        if (e.is_touch()) {
            return;
        }

        int hdiv = hit_header_divider(e.local_position);
        if (!m_arena_tap_active && hdiv >= 0 && hdiv < static_cast<int>(m_col_widths.size())) {
            m_resizing_col = hdiv;
            m_resize_start_x = e.local_position.x;
            m_resize_start_w = m_col_widths[static_cast<size_t>(hdiv)];
            mark_needs_paint();
            return;
        }
        int hc = hit_header_col(e.local_position);
        if (hc >= 0) {
            m_drag_col_tracking = true;
            m_drag_col_candidate = hc;
            m_dragging_col = -1;
            m_drop_vis_slot = -1;
            m_drag_start_x = m_drag_cur_x = e.local_position.x;
            return;
        }
        if (m_multi_select && e.local_position.y > hh) {
            m_marquee_tracking = true;
            m_marquee_active = false;
            m_marquee_has_tick = false;
            m_marquee_last_local_y = e.local_position.y;
            float clamped_y = std::clamp(e.local_position.y, vp.min_y, vp.max_y);
            m_marquee_start_x = m_marquee_cur_x = std::clamp(e.local_position.x, vp.min_x, vp.max_x);
            m_marquee_start_cy = m_marquee_cur_cy = std::max(0.0f, clamped_y - vp.min_y + m_scroll.offset());
        }
        if (!m_arena_tap_active) {
            int hr = hit_body_row(e.local_position);
            if (hr >= 0) select_body_row(hr, e.modifiers);
        }
    };

    on_pointer_up = [this](PointerEvent& e) {
        if (m_hbar.handle_pointer_up()) {
            mark_needs_paint();
            return;
        }
        if (m_arena_resize_active) return;
        if (m_resizing_col >= 0) { m_resizing_col = -1; mark_needs_paint(); return; }
        if (m_drag_col_tracking) {
            int dragged = m_dragging_col;
            int cand = m_drag_col_candidate;
            int slot = m_drop_vis_slot;
            m_drag_col_tracking = false;
            m_dragging_col = -1;
            m_drag_col_candidate = -1;
            m_drop_vis_slot = -1;
            if (dragged >= 0 && slot >= 0) {
                reorder_column(static_cast<size_t>(dragged), slot);
            } else if (!m_arena_tap_active && cand >= 0) {
                sort_by_column(static_cast<size_t>(cand));
            }
            mark_needs_paint();
            return;
        }
        if (m_marquee_tracking || m_marquee_active) {
            bool was_marquee = m_marquee_active;
            m_marquee_tracking = false;
            m_marquee_active = false;
            m_marquee_has_tick = false;
            if (was_marquee && m_selected_orig_row >= 0 && m_on_row_selected) {
                m_on_row_selected(static_cast<size_t>(m_selected_orig_row));
            }
            mark_needs_paint();
            return;
        }
        m_scroll.handle_pointer_up(e);
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        m_arena_resize_active = false;
        m_hovered_col = -1;
        m_hover_divider = -1;
        m_hovered_vis_row = -1;
        m_resizing_col = -1;
        m_drag_col_tracking = false;
        m_dragging_col = -1;
        m_drag_col_candidate = -1;
        m_drop_vis_slot = -1;
        m_marquee_tracking = false;
        m_marquee_active = false;
        m_marquee_has_tick = false;
        m_hbar.handle_pointer_up();
        m_hbar.handle_pointer_exit();
        m_scroll.handle_pointer_cancel();
    };

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down() || m_order.empty()) return KeyEventResult::Ignored;

        auto is_selectable = [this](size_t vi) -> bool {
            if (vi >= m_order.size()) return false;
            size_t orig = m_order[vi];
            if (!m_row_visuals.empty() && orig < m_row_visuals.size() &&
                (m_row_visuals[orig].is_group_header || m_row_visuals[orig].collapsing)) {
                return false;
            }
            return true;
        };

        auto current_vis_row = [this]() -> int {
            if (m_selected_orig_row < 0) return -1;
            for (size_t v = 0; v < m_order.size(); ++v) {
                if (static_cast<int>(m_order[v]) == m_selected_orig_row) return static_cast<int>(v);
            }
            return -1;
        };

        auto move_to_vis = [this, &is_selectable](int target_vi, int step_dir) -> bool {
            const int n = static_cast<int>(m_order.size());
            if (n <= 0) return false;
            int vi = std::clamp(target_vi, 0, n - 1);
            while (vi >= 0 && vi < n && !is_selectable(static_cast<size_t>(vi))) {
                vi += (step_dir >= 0) ? 1 : -1;
            }
            if (vi < 0 || vi >= n) return false;
            select_vis_row_single(static_cast<size_t>(vi));
            scroll_vis_row_into_view(static_cast<size_t>(vi), false);
            return true;
        };

        // 1. 方向键 / Home / End / PageUp / PageDown 导航
        if (e.logical_key == LogicalKey::arrow_down) {
            int cur = current_vis_row();
            return move_to_vis(cur < 0 ? 0 : cur + 1, 1) ? KeyEventResult::Handled : KeyEventResult::Ignored;
        }
        if (e.logical_key == LogicalKey::arrow_up) {
            int cur = current_vis_row();
            return move_to_vis(cur < 0 ? static_cast<int>(m_order.size()) - 1 : cur - 1, -1)
                ? KeyEventResult::Handled : KeyEventResult::Ignored;
        }
        if (e.logical_key == LogicalKey::home) {
            return move_to_vis(0, 1) ? KeyEventResult::Handled : KeyEventResult::Ignored;
        }
        if (e.logical_key == LogicalKey::end) {
            return move_to_vis(static_cast<int>(m_order.size()) - 1, -1)
                ? KeyEventResult::Handled : KeyEventResult::Ignored;
        }
        if (e.logical_key == LogicalKey::page_down || e.logical_key == LogicalKey::page_up) {
            const float body_h = std::max(1.0f, body_rect().height() - m_reserved_bottom);
            const int page_rows = std::max(1, static_cast<int>(body_h / std::max(16.0f, m_style_config.row_height)));
            int cur = current_vis_row();
            int dir = (e.logical_key == LogicalKey::page_down) ? 1 : -1;
            int target = (cur < 0) ? 0 : (cur + dir * page_rows);
            return move_to_vis(target, dir) ? KeyEventResult::Handled : KeyEventResult::Ignored;
        }

        // 2. Type-Ahead 字母/数字快速首字母跳转（对齐 Windows 原生任务管理器）
        if (!e.modifiers.ctrl && !e.modifiers.alt) {
            char ch = 0;
            if (e.character.size() == 1) {
                unsigned char uc = static_cast<unsigned char>(e.character[0]);
                if (uc >= 0x21 && uc <= 0x7E) {
                    ch = static_cast<char>(uc);
                }
            }
            if (ch == 0) {
                uint64_t kid = e.logical_key.key_id;
                if ((kid >= 'a' && kid <= 'z') || (kid >= 'A' && kid <= 'Z') || (kid >= '0' && kid <= '9')) {
                    ch = static_cast<char>(kid);
                }
            }
            if (ch != 0) {
                if (jump_to_typeahead_char(ch)) {
                    return KeyEventResult::Handled;
                }
            }
        }
        return KeyEventResult::Ignored;
    };
}

void RenderDataGrid::select_vis_row_single(size_t vis_row) {
    if (vis_row >= m_order.size()) return;
    const size_t orig = m_order[vis_row];
    if (orig >= m_selected_mask.size()) return;
    if (!m_row_visuals.empty() && orig < m_row_visuals.size() &&
        (m_row_visuals[orig].is_group_header || m_row_visuals[orig].collapsing)) {
        return;
    }
    std::fill(m_selected_mask.begin(), m_selected_mask.end(), false);
    m_selected_mask[orig] = true;
    m_selected_count = 1;
    m_selected_orig_row = static_cast<int>(orig);
    m_anchor_orig_row = m_selected_orig_row;
    if (m_style) m_style->on_selection_changed(*this);
    mark_needs_paint();
    publish_selection();
    if (m_on_row_selected) m_on_row_selected(orig);
}

void RenderDataGrid::scroll_vis_row_into_view(size_t vis_row, bool center_if_far) noexcept {
    if (vis_row >= m_order.size()) return;
    const float body_h = std::max(0.0f, body_rect().height() - m_reserved_bottom);
    if (body_h <= 1.0f) return;
    const float top = row_top_y(vis_row);
    const float bot = row_bottom_y(vis_row);
    const float cur = m_scroll.offset();
    const float max_s = std::max(0.0f, total_content_height() - body_h);
    if (top >= cur && bot <= cur + body_h) return;

    float target = cur;
    if (center_if_far) {
        target = std::max(0.0f, top - body_h * 0.25f);
    } else if (top < cur) {
        target = top;
    } else {
        target = bot - body_h;
    }
    m_scroll.physics().jump_to(std::clamp(target, 0.0f, max_s));
    mark_needs_paint();
}

bool RenderDataGrid::jump_to_typeahead_char(char ch) {
    if (m_order.empty()) return false;
    auto to_lower_ch = [](char c) noexcept -> char {
        return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
    };
    const char low_ch = to_lower_ch(ch);
    const auto now = std::chrono::steady_clock::now();
    const bool expired = m_typeahead_buf.empty() ||
                         std::chrono::duration_cast<std::chrono::milliseconds>(now - m_typeahead_time).count() > 750;
    m_typeahead_time = now;

    bool cycle_same_single = false;
    if (expired) {
        m_typeahead_buf.assign(1, low_ch);
    } else if (m_typeahead_buf.size() == 1 && m_typeahead_buf[0] == low_ch) {
        // 连续按同一个字母（例如连续按 k），循环跳到下一个 k 开头的行
        cycle_same_single = true;
    } else {
        m_typeahead_buf.push_back(low_ch);
    }

    // 确定用于匹配的列（优先第 0 个可见列）
    auto vis_cols = visible_col_indices();
    const size_t match_col = vis_cols.empty() ? 0u : vis_cols[0];

    int cur_vis = -1;
    if (m_selected_orig_row >= 0) {
        for (size_t v = 0; v < m_order.size(); ++v) {
            if (static_cast<int>(m_order[v]) == m_selected_orig_row) {
                cur_vis = static_cast<int>(v);
                break;
            }
        }
    }

    auto row_matches = [&](size_t vi, const std::string& prefix) -> bool {
        if (vi >= m_order.size()) return false;
        size_t orig = m_order[vi];
        if (!m_row_visuals.empty() && orig < m_row_visuals.size() &&
            (m_row_visuals[orig].is_group_header || m_row_visuals[orig].collapsing)) {
            return false;
        }
        if (orig >= m_rows.size() || match_col >= m_rows[orig].size()) return false;
        const std::string& cell = m_rows[orig][match_col];
        // 跳过前导空格
        size_t start = 0;
        while (start < cell.size() && (cell[start] == ' ' || cell[start] == '\t')) ++start;
        if (cell.size() - start < prefix.size()) return false;
        for (size_t i = 0; i < prefix.size(); ++i) {
            if (to_lower_ch(cell[start + i]) != prefix[i]) return false;
        }
        return true;
    };

    const size_t n = m_order.size();
    // 循环查找：同字母连按从 cur_vis + 1 开始；新前缀从 cur_vis（或 0）开始
    size_t start_vi = 0;
    if (cycle_same_single && cur_vis >= 0) {
        start_vi = (static_cast<size_t>(cur_vis) + 1) % n;
    } else if (!cycle_same_single && m_typeahead_buf.size() == 1 && cur_vis >= 0 && row_matches(static_cast<size_t>(cur_vis), m_typeahead_buf)) {
        start_vi = (static_cast<size_t>(cur_vis) + 1) % n;
    }

    auto find_from = [&](const std::string& prefix, size_t from) -> int {
        for (size_t step = 0; step < n; ++step) {
            size_t vi = (from + step) % n;
            if (row_matches(vi, prefix)) return static_cast<int>(vi);
        }
        return -1;
    };

    int hit = find_from(m_typeahead_buf, start_vi);
    if (hit < 0 && m_typeahead_buf.size() > 1) {
        // 多字符前缀未命中时回退到单字符匹配（类似 Explorer 行为）
        m_typeahead_buf.assign(1, low_ch);
        size_t fb_start = (cur_vis >= 0) ? ((static_cast<size_t>(cur_vis) + 1) % n) : 0;
        hit = find_from(m_typeahead_buf, fb_start);
    }

    if (hit >= 0) {
        select_vis_row_single(static_cast<size_t>(hit));
        scroll_vis_row_into_view(static_cast<size_t>(hit), true);
        return true;
    }
    return false;
}

} // namespace ktui
