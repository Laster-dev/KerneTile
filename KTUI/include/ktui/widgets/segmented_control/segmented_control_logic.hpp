#pragma once

#include "segmented_control_data.hpp"
#include "segmented_control_style.hpp"
#include <ktui/animation/frame_clock.hpp>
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

// WinUI 3 / Fluent 2 分段选择器渲染盒 (RenderSegmentedControl)
// 内置 FrameClock 驱动的平滑滑动激活胶囊底板，支持图标+文字分段与双向 selected_index 绑定
class RenderSegmentedControl : public RenderBox {
public:
    RenderSegmentedControl() noexcept {
        is_focusable = true;
        cursor_shape = CursorShape::PointingHand;
        setup_behavior();
        on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
            if (m_disabled) return KeyEventResult::Ignored;
            if (ev.is_down() && !m_items.empty()) {
                const int n = static_cast<int>(m_items.size());
                if (ev.logical_key == LogicalKey::arrow_left) {
                    for (int step = 1; step <= n; ++step) {
                        int cand = (m_selected - step + n) % n;
                        if (!m_items[static_cast<size_t>(cand)].disabled()) {
                            select(cand);
                            return KeyEventResult::Handled;
                        }
                    }
                } else if (ev.logical_key == LogicalKey::arrow_right) {
                    for (int step = 1; step <= n; ++step) {
                        int cand = (m_selected + step) % n;
                        if (!m_items[static_cast<size_t>(cand)].disabled()) {
                            select(cand);
                            return KeyEventResult::Handled;
                        }
                    }
                }
            }
            return KeyEventResult::Ignored;
        };
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::TabList;
        if (m_disabled) out.state |= A11yState_Disabled;
        if (m_selected >= 0 && m_selected < static_cast<int>(m_items.size())) {
            out.value = m_items[static_cast<size_t>(m_selected)].label();
        }
    }

    [[nodiscard]] bool is_focus_disabled() const noexcept override {
        return m_disabled;
    }

    void set_disabled(bool disabled) noexcept {
        if (m_disabled != disabled) {
            m_disabled = disabled;
            is_focusable = !disabled;
            cursor_shape = disabled ? CursorShape::Arrow : CursorShape::PointingHand;
            if (disabled) {
                m_hovered = -1;
                m_pressed = -1;
                m_reveal_active = false;
            }
            mark_needs_paint();
        }
    }
    [[nodiscard]] bool disabled() const noexcept { return m_disabled; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    ~RenderSegmentedControl() override = default;

    void set_properties(std::vector<SegmentedItem> items,
                        int selected_index,
                        float width,
                        Fn<void(int)> on_selected_changed) {
        m_items = std::move(items);
        m_item_rects.clear();
        m_hovered = -1;
        m_pressed = -1;
        int max_idx = std::max(0, static_cast<int>(m_items.size()) - 1);
        m_selected = std::clamp(selected_index, 0, max_idx);
        m_width = width;
        m_on_selected = std::move(on_selected_changed);
        mark_needs_layout();
    }

    void set_selected_index(int idx) {
        int max_idx = std::max(0, static_cast<int>(m_items.size()) - 1);
        int clamped = std::clamp(idx, 0, max_idx);
        if (m_selected != clamped) {
            m_selected = clamped;
            mark_needs_paint();
        }
    }

    [[nodiscard]] int selected_index() const noexcept { return m_selected; }

    void select(int idx) {
        if (m_disabled || m_items.empty()) return;
        int max_idx = std::max(0, static_cast<int>(m_items.size()) - 1);
        int clamped = std::clamp(idx, 0, max_idx);
        if (m_items[static_cast<size_t>(clamped)].disabled()) return;
        if (clamped != m_selected) {
            m_selected = clamped;
            mark_needs_paint();
            if (m_on_selected) m_on_selected(m_selected);
        }
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

private:
    Rect segment_rect(int idx) const noexcept {
        if (idx >= 0 && idx < static_cast<int>(m_item_rects.size())) {
            return m_item_rects[static_cast<size_t>(idx)];
        }
        if (m_items.empty()) return Rect{};
        float inner_w = std::max(1.0f, size().x - 4.0f);
        float seg_w = inner_w / static_cast<float>(m_items.size());
        return Rect::from_xywh(2.0f + static_cast<float>(idx) * seg_w, 2.0f, seg_w, std::max(24.0f, size().y - 4.0f));
    }

    int hit_segment(Vec2 local) const noexcept {
        for (size_t i = 0; i < m_item_rects.size(); ++i) {
            if (m_item_rects[i].contains(local)) return static_cast<int>(i);
        }
        return -1;
    }

    void setup_behavior();

    std::vector<SegmentedItem> m_items;
    std::vector<Rect> m_item_rects;
    int m_selected{0};
    int m_hovered{-1};
    int m_pressed{-1};
    bool m_touch_dragging{false};
    bool m_arena_tap_active{false};
    TapGestureRecognizer m_tap{nullptr};
    HorizontalDragGestureRecognizer m_touch_drag;
    float m_width{0.0f};
    bool m_pill_init{false};
    float m_pill_x{2.0f};
    float m_pill_y{2.0f};
    float m_pill_w{60.0f};
    float m_pill_h{28.0f};
    bool m_inset_shadow{false};
    std::optional<bool> m_pointer_reveal{std::nullopt};
    bool m_reveal_active{false};
    PointF m_reveal_pos{0.0f, 0.0f};
    bool m_disabled{false};
    bool m_has_last_frame{false};
    std::chrono::steady_clock::time_point m_last_frame{};
    Fn<void(int)> m_on_selected;

public:
    [[nodiscard]] float surface_corner_radius() const noexcept override { return 6.0f; }
    void set_inset_shadow(bool enabled) noexcept {
        if (m_inset_shadow != enabled) { m_inset_shadow = enabled; mark_needs_paint(); }
    }
    [[nodiscard]] bool pointer_reveal_enabled() const noexcept {
        return ThemeContext::current().resolve_pointer_reveal(m_pointer_reveal);
    }
    void set_pointer_reveal_enabled(std::optional<bool> enabled) noexcept {
        if (m_pointer_reveal != enabled) {
            m_pointer_reveal = enabled;
            if (!pointer_reveal_enabled()) m_reveal_active = false;
            mark_needs_paint();
        }
    }
    void wrap_on_selected(Fn<void(int)> extra) {
        auto prev = std::move(m_on_selected);
        m_on_selected = [prev = std::move(prev), extra = std::move(extra)](int idx) {
            if (extra) extra(idx);
            if (prev) prev(idx);
        };
    }
};

struct SegmentedControlProps {
    std::vector<SegmentedItem> items;
    int selected_index{0};
    float width{0.0f};
    bool inset_shadow{false};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    Fn<void(int)> on_change{nullptr};
    bool disabled{false};
};

class SegmentedControl : public FluentMixin<SegmentedControl, RenderSegmentedControl> {
public:
    SegmentedControl() = default;
    SegmentedControl(std::initializer_list<SegmentedItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit SegmentedControl(std::vector<SegmentedItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(SegmentedControl, m_props.items, items, std::vector<SegmentedItem>)
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.selected_index, selected_index, int)
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.inset_shadow, inset_shadow, bool)
    KTUI_FLUENT_PROP(SegmentedControl, m_props.on_change, on_change, Fn<void(int)>)
    KTUI_FLUENT_PROP_NOEXCEPT(SegmentedControl, m_props.disabled, disabled, bool)

    SegmentedControl& items(std::initializer_list<SegmentedItem> list) & {
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    SegmentedControl&& items(std::initializer_list<SegmentedItem> list) && {
        m_props.items.assign(list.begin(), list.end());
        return std::move(*this);
    }

    SegmentedControl& pointer_reveal(bool enabled) & noexcept {
        m_props.enable_pointer_reveal = enabled;
        return *this;
    }
    SegmentedControl&& pointer_reveal(bool enabled) && noexcept {
        m_props.enable_pointer_reveal = enabled;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SegmentedControlProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderSegmentedControl>& node, Property<int>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_selected_index(prop.get());
    std::weak_ptr<RenderSegmentedControl> weak = node;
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

class SegmentedControlWidget : public Widget {
public:
    explicit SegmentedControlWidget(const SegmentedControlProps& desc) : m_desc(desc) {}
    explicit SegmentedControlWidget(SegmentedControlProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~SegmentedControlWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSegmentedControl>();
        apply(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderSegmentedControl>(node)) {
            apply(n);
        }
        apply_bindings(node);
    }

private:
    void apply(const std::shared_ptr<RenderSegmentedControl>& node) {
        int sel = has_bindings() ? node->selected_index() : m_desc.selected_index;
        node->set_properties(m_desc.items, sel, m_desc.width, m_desc.on_change);
        node->set_inset_shadow(m_desc.inset_shadow);
        node->set_pointer_reveal_enabled(m_desc.enable_pointer_reveal);
        node->set_disabled(m_desc.disabled);
    }

    SegmentedControlProps m_desc;
};

inline SegmentedControl::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SegmentedControlWidget>(m_props));
}
inline SegmentedControl::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SegmentedControlWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
