#pragma once

#include "pivot_data.hpp"
#include "pivot_style.hpp"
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

// WinUI 3 / Fluent 2 Pivot 无边框下划线页签渲染盒 (RenderPivot)
// 适用场景：计算器 [历史记录 | 内存]、[日期差值 | 加减天数]、视图局部标签切换等。
// 特点：零外框/内框描边噪点、自然紧凑文字宽度、平滑主题色滑动下划线指示条、可选关联内容区。
class RenderPivot : public RenderBox {
public:
    RenderPivot() noexcept {
        cursor_shape = CursorShape::PointingHand;
        is_focusable = true;
        setup_behavior();
    }

    ~RenderPivot() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<PivotItem> items,
                        int selected_index,
                        float width,
                        float height,
                        float font_size,
                        float item_spacing,
                        bool equal_width,
                        bool show_divider,
                        Fn<WidgetPtr(int)> content_builder,
                        Fn<void(int)> on_selection_changed);

    void set_selected_index(int idx);

    [[nodiscard]] int selected_index() const noexcept { return m_selected; }
    [[nodiscard]] Rect item_rect(size_t idx) const noexcept {
        return idx < m_item_rects.size() ? m_item_rects[idx] : Rect{};
    }

    void select(int idx);

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

private:
    [[nodiscard]] float strip_height() const noexcept {
        return std::max(32.0f, std::ceil(m_font_size + 18.0f));
    }

    [[nodiscard]] float item_content_width(const PivotItem& it) const {
        float w = TextMeasure::measure_width(it.header, m_font_size);
        if (!it.svg_path.empty()) w += 19.0f;
        return w;
    }

    [[nodiscard]] float compute_natural_strip_width() const {
        if (m_items.empty()) return 0.0f;
        float total = 0.0f;
        for (size_t i = 0; i < m_items.size(); ++i) {
            total += std::ceil(item_content_width(m_items[i])) + 16.0f;
            if (i + 1 < m_items.size()) total += m_item_spacing;
        }
        return total;
    }

    void compute_item_rects(float w, float row_h);

    void clear_active_content() {
        if (m_active_content_box) {
            remove_child(m_active_content_box.get());
            m_active_content_box.reset();
            m_active_content_widget.reset();
        }
    }

    void rebuild_active_content();

    void trigger_slide_anim(int old_idx, int new_idx) noexcept;

    [[nodiscard]] int hit_item(Vec2 local) const noexcept {
        if (local.y < 0.0f || local.y > m_strip_total_h) return -1;
        for (size_t i = 0; i < m_item_rects.size(); ++i) {
            if (m_item_rects[i].contains(local)) return static_cast<int>(i);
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
    float m_font_size{14.0f};
    float m_item_spacing{6.0f};
    bool m_equal_width{false};
    bool m_show_divider{false};
    Fn<WidgetPtr(int)> m_content_builder;
    Fn<void(int)> m_on_selected;

    struct IndSpan { float x; float y; float w; };
    std::vector<Rect> m_item_rects;
    std::vector<IndSpan> m_ind_spans;
    bool m_ind_init{false};
    float m_strip_total_h{40.0f};
    float m_ind_x{0.0f};
    float m_ind_y{40.0f};
    float m_ind_w{0.0f};
    float m_trail_x{0.0f};
    float m_trail_w{0.0f};
    bool m_liquid_indicator{false};
    float m_content_slide_x{0.0f};
    bool m_has_last_frame{false};
    std::chrono::steady_clock::time_point m_last_frame{};
    WidgetPtr m_active_content_widget;
    std::shared_ptr<RenderBox> m_active_content_box;

public:
    void set_liquid_indicator(bool enabled) noexcept {
        if (m_liquid_indicator != enabled) { m_liquid_indicator = enabled; mark_needs_paint(); }
    }
    [[nodiscard]] bool liquid_indicator_enabled() const noexcept { return m_liquid_indicator; }
    void wrap_on_selected(Fn<void(int)> extra) {
        auto prev = std::move(m_on_selected);
        m_on_selected = [prev = std::move(prev), extra = std::move(extra)](int idx) {
            if (extra) extra(idx);
            if (prev) prev(idx);
        };
    }
};

// C++20 声明式 WinUI 3 Pivot 控件
struct Pivot : BindableMixin<Pivot, RenderPivot> {
    std::vector<PivotItem> items;
    int selected_index{0};
    float width{0.0f};
    float height{0.0f};
    float font_size{14.0f};
    float item_spacing{6.0f};
    bool equal_width{false};
    bool show_divider{false};
    bool liquid_indicator{false};
    Fn<WidgetPtr(int)> content_builder{nullptr};
    Fn<void(int)> on_change{nullptr};

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;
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
    explicit PivotWidget(const Pivot& desc) : m_desc(desc) {}
    explicit PivotWidget(Pivot&& desc) noexcept : m_desc(std::move(desc)) {}
    ~PivotWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPivot>();
        apply(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderPivot>(node)) {
            apply(n);
        }
    }

private:
    void apply(const std::shared_ptr<RenderPivot>& node) const {
        node->set_properties(
            m_desc.items,
            m_desc.selected_index,
            m_desc.width,
            m_desc.height,
            m_desc.font_size,
            m_desc.item_spacing,
            m_desc.equal_width,
            m_desc.show_divider,
            m_desc.content_builder,
            m_desc.on_change
        );
        node->set_liquid_indicator(m_desc.liquid_indicator);
    }

    Pivot m_desc;
};

inline Pivot::operator WidgetPtr() const& {
    return make_widget<PivotWidget>(*this);
}
inline Pivot::operator WidgetPtr() && {
    return make_widget<PivotWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
