#pragma once

#include "tree_view_data.hpp"
#include "tree_view_style.hpp"
#include "../common/fluent_icons.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// WinUI 3 TreeView 树形视图渲染盒
// 支持多级缩进折叠/展开、Fluent 选中指示条、Multiple 模式父子三态复选框联动、滚轮与触控滚动
class RenderTreeView : public RenderBox {
public:
    RenderTreeView() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderTreeView() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<TreeViewNode> nodes,
                        TreeViewSelectionMode selection_mode,
                        std::string selected_id,
                        float width,
                        float height,
                        Fn<void(const std::string&, const std::string&)> on_selection_changed,
                        Fn<void(const std::vector<std::string>&)> on_checked_changed,
                        std::vector<TreeListColumn> columns = {}) {
        m_nodes = std::move(nodes);
        m_columns = std::move(columns);
        m_selection_mode = selection_mode;
        m_selected_id = std::move(selected_id);
        m_width = width;
        m_height = height;
        m_on_selection_changed = std::move(on_selection_changed);
        m_on_checked_changed = std::move(on_checked_changed);
        m_user_resized = false;
        sync_expand_anim_targets(m_nodes, true);
        rebuild_flat_rows();
        mark_needs_layout();
    }

    void set_selected_id(const std::string& id) { set_selected_id_value(id); }
    void set_selected_id_value(const std::string& id) {
        if (m_selected_id != id) {
            m_selected_id = id;
            mark_needs_paint();
        }
    }

    void set_nodes(std::vector<TreeViewNode> nodes) {
        m_nodes = std::move(nodes);
        prune_caches();
        sync_expand_anim_targets(m_nodes, true);
        rebuild_flat_rows();
        mark_needs_layout();
    }

    [[nodiscard]] size_t visible_row_count() const noexcept {
        size_t cnt = 0;
        for (const auto& r : m_rows) {
            if (!r.collapsing) ++cnt;
        }
        return cnt;
    }
    [[nodiscard]] const std::string& selected_id() const noexcept { return m_selected_id; }

    bool toggle_expand_by_id(const std::string& id);

    bool toggle_check_by_id(const std::string& id);

    [[nodiscard]] std::vector<std::string> checked_ids() const {
        std::vector<std::string> out;
        collect_checked(m_nodes, out);
        return out;
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

    void set_rubber_band_enabled(bool enabled) noexcept {
        m_scroll.set_rubber_band_enabled(enabled);
    }
    [[nodiscard]] bool rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }

    void set_edge_feather(bool enabled, float feather_px = 20.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_edge_feather != enabled || std::abs(m_feather_size - f) > 0.01f) {
            m_edge_feather = enabled;
            m_feather_size = f;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_edge_feather; }

private:
    static constexpr float kRowH = 34.0f;
    static constexpr float kHeaderH = 32.0f;
    static constexpr float kIndent = 20.0f;

    struct FlatRow {
        TreeViewNode* node{nullptr};
        int depth{0};
        CheckState check_state{CheckState::Unchecked};
        float height_scale{1.0f};
        bool collapsing{false};
    };

    [[nodiscard]] float header_height() const noexcept {
        return m_columns.empty() ? 0.0f : kHeaderH;
    }

    [[nodiscard]] Rect body_rect() const noexcept {
        float hh = header_height();
        return Rect::from_xywh(1.0f, 1.0f + hh, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - hh - 2.0f));
    }

    [[nodiscard]] float total_rows_height() const noexcept {
        float sum = 0.0f;
        for (const auto& r : m_rows) sum += kRowH * r.height_scale;
        return sum;
    }

    void compute_column_widths();

    int hit_header_divider(Vec2 local) const noexcept {
        if (m_columns.empty() || local.y < 1.0f || local.y > kHeaderH + 2.0f) return -1;
        float x = 4.0f;
        for (size_t i = 0; i + 1 < m_col_widths.size(); ++i) {
            x += m_col_widths[i];
            if (std::abs(local.x - x) <= 4.5f) return static_cast<int>(i);
        }
        return -1;
    }

    float get_expand_anim(const std::string& id, bool fallback_expanded) const noexcept {
        for (const auto& kv : m_expand_anim) {
            if (kv.first == id) return kv.second;
        }
        return fallback_expanded ? 1.0f : 0.0f;
    }

    void set_expand_anim(const std::string& id, float v) {
        for (auto& kv : m_expand_anim) {
            if (kv.first == id) { kv.second = v; return; }
        }
        m_expand_anim.emplace_back(id, v);
    }

    void sync_expand_anim_targets(const std::vector<TreeViewNode>& list, bool snap) {
        for (const auto& n : list) {
            if (!n.children().empty()) {
                if (snap) set_expand_anim(n.id(), n.is_expanded() ? 1.0f : 0.0f);
                sync_expand_anim_targets(n.children(), snap);
            }
        }
    }

    bool step_expand_recursive(const std::vector<TreeViewNode>& list, float k, bool& changed);

    bool step_expand_animations();

    static TreeViewNode* find_node(std::vector<TreeViewNode>& list, const std::string& id) {
        for (auto& n : list) {
            if (n.id() == id) return &n;
            if (auto* sub = find_node(n.children(), id)) return sub;
        }
        return nullptr;
    }

    static void set_subtree_checked(TreeViewNode& node, bool checked) {
        node.is_checked(checked);
        for (auto& c : node.children()) set_subtree_checked(c, checked);
    }

    static CheckState compute_check_state(const TreeViewNode& node);

    static void collect_checked(const std::vector<TreeViewNode>& list, std::vector<std::string>& out);

    RenderCheckbox* find_checkbox(const std::string& id) const noexcept {
        for (const auto& kv : m_checkboxes) {
            if (kv.first == id) return kv.second.get();
        }
        return nullptr;
    }

    static bool contains_node_id(const std::vector<TreeViewNode>& list, const std::string& id) {
        for (const auto& n : list) {
            if (n.id() == id) return true;
            if (contains_node_id(n.children(), id)) return true;
        }
        return false;
    }

    void prune_caches() {
        m_expand_anim.erase(
            std::remove_if(m_expand_anim.begin(), m_expand_anim.end(),
                           [&](const auto& kv) { return !contains_node_id(m_nodes, kv.first); }),
            m_expand_anim.end());
        m_checkboxes.erase(
            std::remove_if(m_checkboxes.begin(), m_checkboxes.end(),
                           [&](const auto& kv) { return !contains_node_id(m_nodes, kv.first); }),
            m_checkboxes.end());
    }

    void sync_checkbox_node(const std::string& id, CheckState cs, bool animate);

    void flatten_recursive(std::vector<TreeViewNode>& list, int depth, bool animate_cb, float parent_scale, bool parent_collapsing);

    void rebuild_flat_rows(bool animate_cb = false) {
        m_rows.clear();
        if (m_selection_mode != TreeViewSelectionMode::Multiple && !m_checkboxes.empty()) {
            m_checkboxes.clear();
        }
        flatten_recursive(m_nodes, 0, animate_cb, 1.0f, false);
        clamp_scroll();
    }

    void clamp_scroll() {
        float body_h = std::max(1.0f, size().y - header_height() - 2.0f);
        float max_scroll = std::max(0.0f, total_rows_height() + 8.0f - body_h);
        m_scroll.physics().set_viewport_extent(body_h);
        m_scroll.physics().set_max_scroll(max_scroll);
    }

    int hit_row(Vec2 local) const noexcept;

    void setup_behavior();

    void update_checkbox_hover(int row_idx, bool hovered) {
        if (m_selection_mode != TreeViewSelectionMode::Multiple) return;
        if (row_idx < 0 || row_idx >= static_cast<int>(m_rows.size())) return;
        auto* cb = find_checkbox(m_rows[static_cast<size_t>(row_idx)].node->id());
        if (!cb) return;
        PointerEvent pe;
        if (hovered && cb->on_pointer_enter) cb->on_pointer_enter(pe);
        else if (!hovered && cb->on_pointer_exit) cb->on_pointer_exit(pe);
    }

    std::vector<TreeViewNode> m_nodes;
    std::vector<TreeListColumn> m_columns;
    std::vector<float> m_col_widths;
    std::vector<FlatRow> m_rows;
    std::vector<std::pair<std::string, std::shared_ptr<RenderCheckbox>>> m_checkboxes;
    std::vector<std::pair<std::string, float>> m_expand_anim;
    bool m_expand_anim_active{false};
    std::chrono::steady_clock::time_point m_last_expand_time{};
    TreeViewSelectionMode m_selection_mode{TreeViewSelectionMode::Single};
    std::string m_selected_id;
    float m_sel_anim_y{0.0f};
    bool m_sel_anim_init{false};
    bool m_has_sel_time{false};
    std::chrono::steady_clock::time_point m_last_sel_time{};
    float m_width{0.0f};
    float m_height{0.0f};
    int m_hovered_row{-1};
    int m_hover_divider{-1};
    int m_resizing_col{-1};
    float m_resize_start_x{0.0f};
    float m_resize_start_w{0.0f};
    bool m_user_resized{false};
    ScrollableController m_scroll;
    TapGestureRecognizer m_item_tap{nullptr};
    HorizontalDragGestureRecognizer m_col_resize_drag{nullptr};
    bool m_arena_tap_active{false};
    bool m_arena_resize_active{false};

    Fn<void(const std::string&, const std::string&)> m_on_selection_changed;
    Fn<void(const std::vector<std::string>&)> m_on_checked_changed;

    bool m_edge_feather{true};
    float m_feather_size{20.0f};

public:
    void wrap_on_selection_changed(Fn<void(const std::string&, const std::string&)> extra) {
        auto prev = std::move(m_on_selection_changed);
        m_on_selection_changed = [prev = std::move(prev), extra = std::move(extra)](const std::string& id, const std::string& label) {
            if (extra) extra(id, label);
            if (prev) prev(id, label);
        };
    }
};

struct TreeViewProps {
    std::vector<TreeViewNode> nodes;
    TreeViewSelectionMode selection_mode{TreeViewSelectionMode::Single};
    std::string selected_id{std::string{}};
    float width{0.0f};
    float height{0.0f};
    Fn<void(const std::string&, const std::string&)> on_change{nullptr};
    Fn<void(const std::vector<std::string>&)> on_checked_changed{nullptr};
    std::vector<TreeListColumn> columns{};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 TreeView (支持 TreeListView 多列模式)
class TreeView : public FluentMixin<TreeView, RenderTreeView> {
public:
    TreeView() = default;
    TreeView(std::initializer_list<TreeViewNode> list) {
        m_props.nodes.assign(list.begin(), list.end());
    }
    explicit TreeView(std::vector<TreeViewNode> list) {
        m_props.nodes = std::move(list);
    }

    KTUI_FLUENT_PROP(TreeView, m_props.nodes, nodes, std::vector<TreeViewNode>)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.selection_mode, selection_mode, TreeViewSelectionMode)
    KTUI_FLUENT_PROP(TreeView, m_props.selected_id, selected_id, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.height, height, float)
    KTUI_FLUENT_PROP(TreeView, m_props.on_change, on_change, Fn<void(const std::string&, const std::string&)>)
    KTUI_FLUENT_PROP(TreeView, m_props.on_checked_changed, on_checked_changed, Fn<void(const std::vector<std::string>&)>)
    KTUI_FLUENT_PROP(TreeView, m_props.columns, columns, std::vector<TreeListColumn>)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.rubber_band_overscroll, rubber_band_overscroll, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.edge_feather, edge_feather, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.feather_size, feather_size, float)

    TreeView& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    TreeView&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    TreeView& nodes(std::initializer_list<TreeViewNode> list) & {
        m_props.nodes.assign(list.begin(), list.end());
        return *this;
    }
    TreeView&& nodes(std::initializer_list<TreeViewNode> list) && {
        m_props.nodes.assign(list.begin(), list.end());
        return std::move(*this);
    }

    TreeView& columns(std::initializer_list<TreeListColumn> cols) & {
        m_props.columns.assign(cols.begin(), cols.end());
        return *this;
    }
    TreeView&& columns(std::initializer_list<TreeListColumn> cols) && {
        m_props.columns.assign(cols.begin(), cols.end());
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    TreeViewProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderTreeView>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_id_value(prop.get());
    std::weak_ptr<RenderTreeView> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& id) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_id_value(id);
        }
    });
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_selection_changed([p, guard, alive](const std::string& id, const std::string&) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(id); }
        *guard = false;
    });
}

class TreeViewWidget : public Widget {
public:
    explicit TreeViewWidget(const TreeViewProps& desc) : m_desc(desc) {}
    explicit TreeViewWidget(TreeViewProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~TreeViewWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderTreeView>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderTreeView>(node)) {
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderTreeView>& node) {
        node->set_properties(
            m_desc.nodes,
            m_desc.selection_mode,
            m_desc.selected_id,
            m_desc.width,
            m_desc.height,
            m_desc.on_change,
            m_desc.on_checked_changed,
            m_desc.columns);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
    }

    TreeViewProps m_desc;
};

inline TreeView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<TreeViewWidget>(m_props));
}
inline TreeView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<TreeViewWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
