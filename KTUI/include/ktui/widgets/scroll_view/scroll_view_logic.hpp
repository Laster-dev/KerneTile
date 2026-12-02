#pragma once

#include "scroll_view_data.hpp"
#include "scroll_view_style.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// 通用垂直滚动容器渲染盒 (RenderScrollView)
// 内置 Chromium / Edge Impulse 平滑滚动算法 + WinUI 3 像素级对齐自动展开滚动条
class RenderScrollView : public RenderBox {
public:
    RenderScrollView() noexcept {
        setup_behavior();
    }

    ~RenderScrollView() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override {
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

    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_scroll.max_scroll(); }
    [[nodiscard]] float content_height() const noexcept { return m_content_height; }
    [[nodiscard]] const WinUIScrollBar& scrollbar() const noexcept { return m_scroll.scrollbar(); }

    void set_rubber_band_enabled(bool enabled) noexcept {
        m_scroll.set_rubber_band_enabled(enabled);
    }
    [[nodiscard]] bool is_rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }
    [[nodiscard]] bool rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }

    void set_edge_feather(bool enabled, float feather_px = 28.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_edge_feather != enabled || std::abs(m_feather_size - f) > 0.01f) {
            m_edge_feather = enabled;
            m_feather_size = f;
            mark_needs_paint();
        }
    }
    void set_edge_feather_enabled(bool enabled) noexcept {
        set_edge_feather(enabled, m_feather_size);
    }
    void set_feather_size(float feather_px) noexcept {
        set_edge_feather(m_edge_feather, feather_px);
    }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_edge_feather; }
    [[nodiscard]] float feather_size() const noexcept { return m_feather_size; }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child_box == child) return;
        if (m_child_box) {
            remove_child(m_child_box.get());
        }
        m_child_box = std::move(child);
        if (m_child_box) {
            append_child(m_child_box.get());
        }
        mark_needs_layout();
    }

    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child_box; }

    void set_dimensions(float w, float h, float max_h) {
        bool changed = false;
        if (std::abs(m_width - w) > 0.001f) { m_width = w; changed = true; }
        if (std::abs(m_height - h) > 0.001f) { m_height = h; changed = true; }
        if (std::abs(m_max_height - max_h) > 0.001f) { m_max_height = max_h; changed = true; }
        if (changed) mark_needs_layout();
    }

    void scroll_to(float offset) { m_scroll.scroll_to(offset); }
    void jump_to(float offset) { m_scroll.jump_to(offset); }
    void scroll_by(float delta_px) { m_scroll.scroll_by(delta_px); }

    void scroll_child_into_view(RenderBox* descendant, float bottom_inset = 0.0f) override {
        if (!descendant || m_size.y <= 0.0f || m_scroll.max_scroll() <= 0.0f) return;
        const float effective_h = std::max(24.0f, m_size.y - std::max(0.0f, bottom_inset));
        const float rel_top = descendant->global_offset().y - global_offset().y;
        const float rel_bot = rel_top + descendant->size().y;
        constexpr float kMargin = 16.0f;
        float target = m_scroll.offset();
        if (rel_top < kMargin) {
            target += (rel_top - kMargin);
        } else if (rel_bot > effective_h - kMargin) {
            target += (rel_bot - (effective_h - kMargin));
        } else {
            return;
        }
        m_scroll.jump_to(std::clamp(target, 0.0f, m_scroll.max_scroll()));
    }

    void perform_layout() override {
        float target_w = m_width > 0.0f ? m_constraints.constrain_width(m_width)
                                        : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 240.0f);

        float child_h = 0.0f;
        if (auto* child = (first_child() ? first_child()->as_render_box() : nullptr)) {
            BoxConstraints child_c;
            child_c.min_width = target_w;
            child_c.max_width = target_w;
            child_c.min_height = 0.0f;
            child_c.max_height = std::numeric_limits<float>::infinity();
            child->layout(child_c);
            child->set_offset(Vec2{0.0f, 0.0f});
            child_h = child->size().y;
        }
        m_content_height = child_h;

        float desired_h = m_height > 0.0f ? m_height : child_h;
        if (m_max_height > 0.0f) {
            desired_h = std::min(desired_h, m_max_height);
        }
        float final_h = m_constraints.constrain_height(desired_h);
        set_size(Vec2{target_w, final_h});
        m_scroll.physics().set_viewport_extent(final_h);
        m_scroll.physics().set_max_scroll(std::max(0.0f, m_content_height - final_h));
        if (m_child_box) {
            m_child_box->set_offset(Vec2{0.0f, -m_scroll.offset()});
        }
    }

    bool hit_test(HitTestResult& result, PointF local_position) override {
        if (local_position.x < 0.0f || local_position.y < 0.0f ||
            local_position.x > size().x || local_position.y > size().y) {
            return false;
        }

        // 若命中滚动条区域，直接由 ScrollView 自身捕获，避免误触底层子控件
        if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Mouse)) {
            result.add(this, local_position);
            return true;
        }

        // 否则转换到滚动后坐标命中测试子节点
        if (m_child_box) {
            PointF child_pos{local_position.x, local_position.y + m_scroll.offset()};
            m_child_box->hit_test(result, child_pos);
        }
        result.add(this, local_position);
        return true;
    }

    bool hit_test_touch(HitTestResult& result, PointF local_position) override {
        if (!bounds().contains(local_position)) return false;
        if (m_scroll.hit_test_scrollbar(local_position, PointerDeviceKind::Touch)) {
            result.add(this, local_position);
            return true;
        }
        if (m_child_box) {
            PointF child_pos{local_position.x, local_position.y + m_scroll.offset()};
            m_child_box->hit_test_touch(result, child_pos);
        }
        result.add(this, local_position);
        return true;
    }

    void paint(PaintContext& ctx) override {
        const float prev_offset = m_scroll.offset();
        if (m_scroll.update_frame()) {
            mark_needs_paint();
        }
        if (m_on_scroll && std::abs(m_scroll.offset() - prev_offset) > 0.01f) {
            m_on_scroll(m_scroll.offset(), m_scroll.physics().velocity());
        }

        Rect vp = Rect::from_xywh(0.0f, 0.0f, size().x, size().y);
        ScrollableController::push_feathered_clip(ctx, vp, 0.0f, m_scroll.physics(), m_edge_feather, m_feather_size);
        if (m_child_box) {
            // 像素对齐滚动平移 (std::round)，确保内容与文字随滚动整像素同步移动，杜绝子像素抖动
            const float snapped_scroll = std::round(m_scroll.offset());
            m_child_box->set_offset(Vec2{0.0f, -snapped_scroll});
            PaintContext::OffsetScope scroll_scope(ctx, m_child_box->offset());
            m_child_box->paint(ctx);
        }
        ctx.pop_clip();

        if (m_scroll_hairline && m_scroll.offset() > 0.25f) {
            const float t = std::clamp(m_scroll.offset() / std::max(1.0f, m_hairline_fade_range), 0.0f, 1.0f);
            const Theme& theme = ThemeContext::current();
            const Color hl = theme.is_dark
                ? Color{1.0f, 1.0f, 1.0f, 0.14f * t}
                : Color{0.0f, 0.0f, 0.0f, 0.12f * t};
            const Color sh = theme.is_dark
                ? Color{0.0f, 0.0f, 0.0f, 0.24f * t}
                : Color{0.0f, 0.0f, 0.0f, 0.07f * t};
            ctx.draw_rect(Rect::from_xywh(vp.min_x, vp.min_y, vp.width(), 1.0f), hl, 0.0f, 0.0f);
            ctx.draw_linear_gradient(
                Rect::from_xywh(vp.min_x, vp.min_y + 1.0f, vp.width(), 9.0f),
                sh, Color{0.0f, 0.0f, 0.0f, 0.0f},
                PointF{vp.min_x, vp.min_y + 1.0f}, PointF{vp.min_x, vp.min_y + 10.0f},
                0.0f, 0.0f, false);
        }

        ctx.push_clip(vp, 0.0f);
        m_scroll.paint_scrollbar(ctx, ThemeContext::current());
        ctx.pop_clip();
    }

    void set_scroll_hairline(bool enabled, float fade_range = 18.0f) noexcept {
        const float fr = std::max(1.0f, fade_range);
        if (m_scroll_hairline != enabled || std::abs(m_hairline_fade_range - fr) > 0.01f) {
            m_scroll_hairline = enabled;
            m_hairline_fade_range = fr;
            mark_needs_paint();
        }
    }
    void set_scroll_hairline_enabled(bool enabled) noexcept {
        set_scroll_hairline(enabled, m_hairline_fade_range);
    }
    void set_hairline_fade_range(float fade_range) noexcept {
        set_scroll_hairline(m_scroll_hairline, fade_range);
    }
    void set_on_scroll(Fn<void(float, float)> cb) {
        m_on_scroll = std::move(cb);
    }

private:
    void setup_behavior() {
        m_scroll.attach(*this, ScrollableController::Config{
            .get_viewport = [this]() { return Rect::from_xywh(0.0f, 0.0f, size().x, size().y); },
            .get_content_height = [this]() { return m_content_height; },
            .on_scroll_changed = [this]() {
                if (auto* content = m_child_box ? m_child_box.get() : (first_child() ? first_child()->as_render_box() : nullptr)) {
                    content->set_offset(Vec2{0.0f, -m_scroll.offset()});
                }
            },
            .line_step = 32.0f,
            .enable_touch_drag = true
        });
        m_scroll.bind_standard_handlers(*this, true);
    }

    float m_width{0.0f};
    float m_height{0.0f};
    float m_max_height{0.0f};
    float m_content_height{0.0f};
    std::shared_ptr<RenderBox> m_child_box;
    ScrollableController m_scroll;
    bool m_edge_feather{true};
    float m_feather_size{20.0f};
    bool m_scroll_hairline{false};
    float m_hairline_fade_range{18.0f};
    Fn<void(float, float)> m_on_scroll;
};

// C++20 指定初始化器声明式滚动容器 (ScrollView DSL Wrapper)
struct ScrollView : BindableMixin<ScrollView, RenderScrollView> {
    float width{0.0f};
    float height{0.0f};
    float max_height{0.0f};
    WidgetPtr child{nullptr};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    bool scroll_hairline{false};
    float hairline_fade_range{18.0f};
    Fn<void(float, float)> on_scroll{nullptr};

    ScrollView& rubber_band(bool enabled) & noexcept {
        rubber_band_overscroll = enabled;
        return *this;
    }
    ScrollView&& rubber_band(bool enabled) && noexcept {
        rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    ScrollView& feather(bool enabled, float size = 28.0f) & noexcept {
        edge_feather = enabled;
        feather_size = size;
        return *this;
    }
    ScrollView&& feather(bool enabled, float size = 28.0f) && noexcept {
        edge_feather = enabled;
        feather_size = size;
        return std::move(*this);
    }

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

class ScrollViewWidget : public Widget {
public:
    explicit ScrollViewWidget(const ScrollView& desc) : m_desc(desc) {}
    explicit ScrollViewWidget(ScrollView&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ScrollViewWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderScrollView>();
        node->set_dimensions(m_desc.width, m_desc.height, m_desc.max_height);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
        node->set_on_scroll(m_desc.on_scroll);
        if (m_desc.child) {
            node->set_child_box(m_desc.child->create_render_node());
        }
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto sv = std::static_pointer_cast<RenderScrollView>(node)) {
            sv->set_dimensions(m_desc.width, m_desc.height, m_desc.max_height);
            sv->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
            sv->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
            sv->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
            sv->set_on_scroll(m_desc.on_scroll);
            if (m_desc.child) {
                if (sv->child_box()) {
                    m_desc.child->update_render_node(sv->child_box());
                } else {
                    sv->set_child_box(m_desc.child->create_render_node());
                }
            }
        }
    }

private:
    ScrollView m_desc;
};

inline ScrollView::operator WidgetPtr() const& {
    return make_widget<ScrollViewWidget>(*this);
}
inline ScrollView::operator WidgetPtr() && {
    return make_widget<ScrollViewWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
