#pragma once

#include "tree_view_data.hpp"
#include "tree_view_style.hpp"
#include "../checkbox/checkbox_logic.hpp"
#include "../common/fluent_icons.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ktui {

// ==============================================================================
// RenderTreeView (Logic Layer)
// 职责：只负责树形数据展平、展开/折叠状态、三态复选框联动、列宽拖拽、滚动与点击交互
// 视觉绘制、表头、选中条滑动动画、折叠箭头旋转与行排版 100% 委托给 ITreeViewStyle！
// ==============================================================================
class RenderTreeView : public RenderBox, public StyleHost {
public:
    RenderTreeView()
        : m_style(StyleRegistry::create<ITreeViewStyle, FluentTreeViewStyle>()) {
        is_focusable = true;
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderTreeView() override = default;

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<ITreeViewStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<ITreeViewStyle, FluentTreeViewStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] ITreeViewStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    template <typename T>
    [[nodiscard]] static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    [[nodiscard]] static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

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
        m_style_config.width = width;
        m_style_config.height = height;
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
            if (m_style) m_style->on_selection_changed(*this);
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

    void set_rubber_band_enabled(bool enabled) noexcept { m_scroll.set_rubber_band_enabled(enabled); }
    [[nodiscard]] bool rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }

    void set_edge_feather(bool enabled, float feather_px = 20.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_style_config.edge_feather != enabled || std::abs(m_style_config.feather_size - f) > 0.01f) {
            m_style_config.edge_feather = enabled;
            m_style_config.feather_size = f;
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_style_config.edge_feather; }

    // 行高、表头高度/字体/背景/图标与列定义动态修改接口
    void set_columns(std::vector<TreeListColumn> cols);
    bool update_column(size_t col_idx, const TreeListColumn& col);
    bool set_column_title(size_t col_idx, std::string title);
    bool set_column_icon(size_t col_idx, std::string icon_svg, std::optional<Color> tint = std::nullopt);
    bool set_column_width(size_t col_idx, float width);
    void insert_column(size_t index, TreeListColumn col);
    bool erase_column(size_t index);
    [[nodiscard]] const std::vector<TreeListColumn>& columns() const noexcept { return m_columns; }

    void set_row_height(float rh) noexcept {
        const float v = (rh > 0.0f) ? std::max(24.0f, rh) : 0.0f;
        if (std::abs(m_style_config.row_height - v) > 0.01f) {
            m_style_config.row_height = v;
            clamp_scroll();
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] float row_height() const noexcept {
        return m_style ? m_style->effective_row_height(m_style_config)
                       : (m_style_config.row_height > 0.0f ? std::max(24.0f, m_style_config.row_height) : 34.0f);
    }

    void set_header_height(float hh) noexcept {
        const float v = (hh > 0.0f) ? std::max(20.0f, hh) : 0.0f;
        if (std::abs(m_style_config.header_height - v) > 0.01f) {
            m_style_config.header_height = v;
            clamp_scroll();
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] float header_height() const noexcept {
        return m_style ? m_style->effective_header_height(m_style_config, !m_columns.empty())
                       : (m_columns.empty() ? 0.0f : (m_style_config.header_height > 0.0f ? std::max(20.0f, m_style_config.header_height) : 32.0f));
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

    void wrap_on_selection_changed(Fn<void(const std::string&, const std::string&)> extra) {
        auto prev = std::move(m_on_selection_changed);
        m_on_selection_changed = [prev = std::move(prev), extra = std::move(extra)](const std::string& id, const std::string& label) {
            if (extra) extra(id, label);
            if (prev) prev(id, label);
        };
    }

private:
    [[nodiscard]] float indent_width() const noexcept { return m_style ? m_style->indent_width() : 20.0f; }

    [[nodiscard]] Rect body_rect() const noexcept {
        const float hh = header_height();
        return Rect::from_xywh(1.0f, 1.0f + hh, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - hh - 2.0f));
    }

    [[nodiscard]] float total_rows_height() const noexcept {
        const float rh = row_height();
        float sum = 0.0f;
        for (const auto& r : m_rows) sum += rh * r.height_scale;
        return sum;
    }

    void compute_column_widths();

    [[nodiscard]] int hit_header_divider(Vec2 local) const noexcept {
        const float hh = header_height();
        if (m_columns.empty() || local.y < 1.0f || local.y > hh + 2.0f) return -1;
        float x = 4.0f;
        for (size_t i = 0; i + 1 < m_col_widths.size(); ++i) {
            x += m_col_widths[i];
            if (std::abs(local.x - x) <= 4.5f) return static_cast<int>(i);
        }
        return -1;
    }

    [[nodiscard]] float get_expand_anim(const std::string& id, bool fallback_expanded) const noexcept {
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
        const float body_h = std::max(1.0f, size().y - header_height() - 2.0f);
        const float max_scroll = std::max(0.0f, total_rows_height() + 8.0f - body_h);
        m_scroll.physics().set_viewport_extent(body_h);
        m_scroll.physics().set_max_scroll(max_scroll);
    }

    [[nodiscard]] int hit_row(Vec2 local) const noexcept;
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
    std::vector<TreeViewFlatRow> m_rows;
    std::vector<std::pair<std::string, std::shared_ptr<RenderCheckbox>>> m_checkboxes;
    std::vector<std::pair<std::string, float>> m_expand_anim;
    bool m_expand_anim_active{false};
    std::chrono::steady_clock::time_point m_last_expand_time{};
    TreeViewSelectionMode m_selection_mode{TreeViewSelectionMode::Single};
    std::string m_selected_id;

    TreeViewInteractiveState m_state;
    TreeViewStyleConfig m_style_config;
    std::unique_ptr<ITreeViewStyle> m_style;
    uintptr_t m_style_tag{0};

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
};

struct TreeViewProps {
    std::vector<TreeViewNode> nodes;
    TreeViewSelectionMode selection_mode{TreeViewSelectionMode::Single};
    std::string selected_id{std::string{}};
    float width{0.0f};
    float height{0.0f};
    float row_height{0.0f};
    float header_height{0.0f};
    Fn<void(const std::string&, const std::string&)> on_change{nullptr};
    Fn<void(const std::vector<std::string>&)> on_checked_changed{nullptr};
    std::vector<TreeListColumn> columns{};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    std::optional<Color> header_background{};
    std::optional<Color> header_text_color{};
    float header_font_size{0.0f};
    std::optional<FontWeight> header_font_weight{};
    std::string header_font_family{};

    StyleFactory<ITreeViewStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
};

class TreeView : public FluentMixin<TreeView, RenderTreeView> {
public:
    TreeView() = default;
    TreeView(std::initializer_list<TreeViewNode> list) {
        m_props.nodes.assign(list.begin(), list.end());
    }
    explicit TreeView(std::vector<TreeViewNode> list) {
        m_props.nodes = std::move(list);
    }

    KTUI_FLUENT_PROP(TreeView, m_props.nodes, nodes, std::vector<TreeViewNode>) ///< 树形目录根节点列表
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.selection_mode, selection_mode, TreeViewSelectionMode) ///< 树形视图选择模式（单选 / 多选 / 禁用）
    KTUI_FLUENT_PROP(TreeView, m_props.selected_id, selected_id, std::string) ///< 当前选中项的唯一字符串 ID
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.row_height, row_height, float) ///< 自定义单行行高（0.0f 为样式默认）
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.header_height, header_height, float) ///< 自定义多列表头高度（0.0f 为样式默认）
    KTUI_FLUENT_PROP(TreeView, m_props.on_change, on_change, Fn<void(const std::string&, const std::string&)>) ///< 值或选中状态发生变化时触发的回调
    KTUI_FLUENT_PROP(TreeView, m_props.on_checked_changed, on_checked_changed, Fn<void(const std::vector<std::string>&)>) ///< 节点勾选状态变化时触发的回调
    KTUI_FLUENT_PROP(TreeView, m_props.columns, columns, std::vector<TreeListColumn>) ///< 固定列数或表格列定义集合
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.rubber_band_overscroll, rubber_band_overscroll, bool) ///< 滚动越界时是否启用物理橡皮筋回弹
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.edge_feather, edge_feather, bool) ///< 是否在滚动视口边缘启用柔和渐隐羽化
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.feather_size, feather_size, float) ///< 滚动边缘羽化区域高度/宽度（逻辑像素）
    KTUI_FLUENT_PROP(TreeView, m_props.header_background, header_background, std::optional<Color>) ///< 自定义表头背景色
    KTUI_FLUENT_PROP(TreeView, m_props.header_text_color, header_text_color, std::optional<Color>) ///< 自定义表头文字颜色
    KTUI_FLUENT_PROP_NOEXCEPT(TreeView, m_props.header_font_size, header_font_size, float) ///< 自定义表头字号（0.0f 为默认）
    KTUI_FLUENT_PROP(TreeView, m_props.header_font_weight, header_font_weight, std::optional<FontWeight>) ///< 自定义表头字重
    KTUI_FLUENT_PROP(TreeView, m_props.header_font_family, header_font_family, std::string) ///< 自定义表头字体族

    TreeView& header_background(Color c) & noexcept { m_props.header_background = c; return *this; }
    TreeView&& header_background(Color c) && noexcept { m_props.header_background = c; return std::move(*this); }
    TreeView& header_bg(Color c) & noexcept { m_props.header_background = c; return *this; }
    TreeView&& header_bg(Color c) && noexcept { m_props.header_background = c; return std::move(*this); }
    TreeView& header_text_color(Color c) & noexcept { m_props.header_text_color = c; return *this; }
    TreeView&& header_text_color(Color c) && noexcept { m_props.header_text_color = c; return std::move(*this); }
    TreeView& header_font_weight(FontWeight w) & noexcept { m_props.header_font_weight = w; return *this; }
    TreeView&& header_font_weight(FontWeight w) && noexcept { m_props.header_font_weight = w; return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ITreeViewStyle> && std::default_initializable<ConcreteStyle>
    TreeView& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ITreeViewStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderTreeView::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, ITreeViewStyle> && std::default_initializable<ConcreteStyle>
    TreeView&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ITreeViewStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    TreeView& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<ITreeViewStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderTreeView::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, ITreeViewStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    TreeView&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    TreeView& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    TreeView&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    TreeView& nodes(std::initializer_list<TreeViewNode> list) & { ///< 设置树形目录节点集合
        m_props.nodes.assign(list.begin(), list.end());
        return *this;
    }
    TreeView&& nodes(std::initializer_list<TreeViewNode> list) && {
        m_props.nodes.assign(list.begin(), list.end());
        return std::move(*this);
    }

    TreeView& columns(std::initializer_list<TreeListColumn> cols) & { ///< 设置网格列数或表格列定义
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
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderTreeView>(node)) {
            if (m_desc.style_factory && n->style_tag() != m_desc.style_tag) {
                n->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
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
        node->set_row_height(m_desc.row_height);
        node->set_header_height(m_desc.header_height);
        node->set_header_background(m_desc.header_background);
        node->set_header_text_color(m_desc.header_text_color);
        node->set_header_font_size(m_desc.header_font_size);
        node->set_header_font_weight(m_desc.header_font_weight);
        node->set_header_font_family(m_desc.header_font_family);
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
