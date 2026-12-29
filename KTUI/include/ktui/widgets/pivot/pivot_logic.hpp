#pragma once

#include "pivot_data.hpp"
#include "pivot_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 / Fluent 2 Pivot 无边框下划线页签渲染盒 (RenderPivot - Pure Logic Layer)
class RenderPivot : public RenderBox, public StyleHost {
public:
    RenderPivot() noexcept
        : m_style(StyleRegistry::create<IPivotStyle, FluentPivotStyle>()) {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;
        setup_behavior();
    }

    ~RenderPivot() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IPivotStyle> style, uintptr_t tag = 0) {
        m_style = style ? std::move(style) : StyleRegistry::create<IPivotStyle, FluentPivotStyle>();
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IPivotStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::TabList;
        if (m_selected >= 0 && static_cast<size_t>(m_selected) < m_items.size()) {
            out.name = m_items[static_cast<size_t>(m_selected)].header();
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<PivotItem> items,
                        int selected_index,
                        float width,
                        float height,
                        float font_size,
                        float item_spacing,
                        bool equal_width,
                        bool show_divider,
                        PivotOverflowMode overflow_mode,
                        Fn<WidgetPtr(int)> content_builder,
                        Fn<void(int)> on_selection_changed);

    void set_selected_index(int idx);

    [[nodiscard]] int selected_index() const noexcept { return m_selected; }
    [[nodiscard]] Rect item_rect(size_t idx) const noexcept {
        return idx < m_strip_layout.item_rects.size() ? m_strip_layout.item_rects[idx] : Rect{};
    }

    void select(int idx);

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

private:
    void clear_active_content() {
        if (m_active_content_box) {
            detach_owned_child(m_active_content_box);
            m_active_content_box.reset();
            m_active_content_widget.reset();
        }
    }

    void rebuild_active_content();

    void trigger_slide_anim(int old_idx, int new_idx) noexcept;

    [[nodiscard]] bool is_strip_scrollable() const noexcept {
        return m_overflow_mode == PivotOverflowMode::Scroll &&
               m_strip_layout.content_width > m_strip_layout.width + 0.5f;
    }

    [[nodiscard]] float max_scroll_x() const noexcept {
        return is_strip_scrollable()
            ? std::max(0.0f, m_strip_layout.content_width - m_strip_layout.width)
            : 0.0f;
    }

    void clamp_scroll() noexcept {
        m_scroll_x = std::clamp(m_scroll_x, 0.0f, max_scroll_x());
    }

    void ensure_selected_visible() noexcept {
        if (!is_strip_scrollable()) {
            m_scroll_x = 0.0f;
            return;
        }
        if (m_selected < 0 || static_cast<size_t>(m_selected) >= m_strip_layout.item_rects.size()) return;
        const Rect& r = m_strip_layout.item_rects[static_cast<size_t>(m_selected)];
        const float margin = 28.0f;
        if (r.min_x < m_scroll_x + margin) {
            m_scroll_x = std::max(0.0f, r.min_x - margin);
        } else if (r.max_x > m_scroll_x + m_strip_layout.width - margin) {
            m_scroll_x = std::min(max_scroll_x(), r.max_x - m_strip_layout.width + margin);
        }
        clamp_scroll();
    }

    // 返回 -1 表示左侧翻页箭头，+1 表示右侧翻页箭头，0 表示非箭头区域
    [[nodiscard]] int hit_scroll_arrow(Vec2 local) const noexcept {
        if (!is_strip_scrollable() || local.y < 0.0f || local.y > m_strip_layout.strip_total_h) return 0;
        const float btn_w = 24.0f;
        const float ms = max_scroll_x();
        if (m_scroll_x > 1.0f && local.x >= 0.0f && local.x <= btn_w) return -1;
        if (m_scroll_x < ms - 1.0f && local.x >= m_strip_layout.width - btn_w && local.x <= m_strip_layout.width) return 1;
        return 0;
    }

    [[nodiscard]] int hit_item(Vec2 local) const noexcept {
        if (local.y < 0.0f || local.y > m_strip_layout.strip_total_h) return -1;
        if (hit_scroll_arrow(local) != 0) return -1;
        Vec2 pt = local;
        if (is_strip_scrollable()) pt.x += m_scroll_x;
        for (size_t i = 0; i < m_strip_layout.item_rects.size(); ++i) {
            if (m_strip_layout.item_rects[i].contains(pt)) return static_cast<int>(i);
        }
        return -1;
    }

    void setup_behavior();

    std::vector<PivotItem> m_items;
    int m_selected{0};
    int m_hovered{-1};
    int m_pressed{-1};
    TapGestureRecognizer m_header_tap{nullptr};
    HorizontalDragGestureRecognizer m_swipe_drag{nullptr};
    bool m_arena_tap_active{false};
    bool m_touch_swiping{false};
    float m_touch_start_x{0.0f};
    float m_touch_start_y{0.0f};
    float m_width{0.0f};
    float m_height{0.0f};
    float m_header_height{0.0f};
    float m_font_size{18.0f};
    float m_item_spacing{4.0f};
    bool m_equal_width{false};
    bool m_show_divider{false};
    PivotOverflowMode m_overflow_mode{PivotOverflowMode::Wrap};
    float m_scroll_x{0.0f};
    Fn<WidgetPtr(int)> m_content_builder;
    Fn<void(int)> m_on_selected;

    PivotStripLayout m_strip_layout{};
    WidgetPtr m_active_content_widget;
    std::shared_ptr<RenderBox> m_active_content_box;
    std::unique_ptr<IPivotStyle> m_style;
    uintptr_t m_style_tag{0};

public:
    void set_header_height(float h) {
        float clamped = std::max(0.0f, h);
        if (std::abs(m_header_height - clamped) > 0.01f) {
            m_header_height = clamped;
            mark_needs_layout();
            mark_needs_paint();
        }
    }
    [[nodiscard]] float header_height() const noexcept { return m_header_height; }

    void wrap_on_selected(Fn<void(int)> extra) {
        auto prev = std::move(m_on_selected);
        m_on_selected = [prev = std::move(prev), extra = std::move(extra)](int idx) {
            if (extra) extra(idx);
            if (prev) prev(idx);
        };
    }
};

struct PivotProps {
    std::vector<PivotItem> items;
    int selected_index{0};
    float width{0.0f};
    float height{0.0f};
    float header_height{0.0f};
    float font_size{18.0f};
    float item_spacing{4.0f};
    bool equal_width{false};
    bool show_divider{false};
    PivotOverflowMode overflow_mode{PivotOverflowMode::Wrap};
    Fn<WidgetPtr(int)> content_builder{nullptr};
    Fn<void(int)> on_change{nullptr};
    std::function<std::unique_ptr<IPivotStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 Pivot 控件
class Pivot : public FluentMixin<Pivot, RenderPivot> {
public:
    Pivot() = default;
    Pivot(std::initializer_list<PivotItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit Pivot(std::vector<PivotItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(Pivot, m_props.items, items, std::vector<PivotItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.selected_index, selected_index, int) ///< 当前选中项的索引（从 0 开始）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.header_height, header_height, float) ///< 页签标题栏自定义高度（0 表示采用默认 WinUI 3 高度）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.item_spacing, item_spacing, float) ///< 子项之间的间距（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.equal_width, equal_width, bool) ///< 各页签是否采用等宽分布
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.show_divider, show_divider, bool) ///< 是否在页签栏底部显示细分割线
    KTUI_FLUENT_PROP_NOEXCEPT(Pivot, m_props.overflow_mode, overflow_mode, PivotOverflowMode) ///< 标题栏宽度不足时的溢出模式（Scroll 横向滚动 / Wrap 自动换行）
    KTUI_FLUENT_PROP(Pivot, m_props.content_builder, content_builder, Fn<WidgetPtr(int)>) ///< 按选中索引动态构建页签/内容视图的回调
    KTUI_FLUENT_PROP(Pivot, m_props.on_change, on_change, Fn<void(int)>) ///< 值或选中状态发生变化时触发的回调

    Pivot& scrollable(bool enable) & noexcept {
        m_props.overflow_mode = enable ? PivotOverflowMode::Scroll : PivotOverflowMode::Wrap;
        return *this;
    }
    Pivot&& scrollable(bool enable) && noexcept {
        m_props.overflow_mode = enable ? PivotOverflowMode::Scroll : PivotOverflowMode::Wrap;
        return std::move(*this);
    }

    Pivot& items(std::initializer_list<PivotItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    Pivot&& items(std::initializer_list<PivotItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    Pivot& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Pivot&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    // 方式 1: 按样式类型直接替换 (例如 Pivot({"A", "B"}).style<CustomPivotStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IPivotStyle>
    Pivot& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IPivotStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IPivotStyle>
    Pivot&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPivotStyle>
    Pivot& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IPivotStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPivotStyle>
    Pivot&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    PivotProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderPivot>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_index(prop.get());
    std::weak_ptr<RenderPivot> weak = node;
    bg.subscribe(prop, [weak, guard](int idx) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_selected_index(idx);
        }
    });
    Property<int>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_selected([p, guard, alive](int idx) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(idx); }
        *guard = false;
    });
}

class PivotWidget : public Widget {
public:
    explicit PivotWidget(const PivotProps& desc) : m_desc(desc) {}
    explicit PivotWidget(PivotProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~PivotWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPivot>();
        apply_style_to_node(node);
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderPivot>(node)) {
            apply_style_to_node(n);
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderPivot>& node) {
        if (m_desc.style_factory && m_desc.style_tag != node->style_tag()) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
    }

    void apply(const std::shared_ptr<RenderPivot>& node) const {
        const int target_idx = has_bindings() ? node->selected_index() : m_desc.selected_index;
        node->set_properties(
            m_desc.items,
            target_idx,
            m_desc.width,
            m_desc.height,
            m_desc.font_size,
            m_desc.item_spacing,
            m_desc.equal_width,
            m_desc.show_divider,
            m_desc.overflow_mode,
            m_desc.content_builder,
            m_desc.on_change
        );
        node->set_header_height(m_desc.header_height);
    }

    PivotProps m_desc;
};

inline Pivot::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PivotWidget>(m_props));
}
inline Pivot::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PivotWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
