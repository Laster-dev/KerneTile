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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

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

    void set_child_box(std::shared_ptr<RenderBox> child);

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

    void scroll_child_into_view(RenderBox* descendant, float bottom_inset = 0.0f) override;

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF local_position) override;

    bool hit_test_touch(HitTestResult& result, PointF local_position) override;

    void paint(PaintContext& ctx) override;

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
    void setup_behavior();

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

struct ScrollViewProps {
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
};

// SwiftUI / Flutter 风格流式链式滚动容器 (ScrollView)
class ScrollView : public FluentMixin<ScrollView, RenderScrollView> {
public:
    ScrollView() = default;
    explicit ScrollView(WidgetPtr child) { m_props.child = std::move(child); }
    ScrollView(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.max_height, max_height, float)
    KTUI_FLUENT_PROP(ScrollView, m_props.child, child, WidgetPtr)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.rubber_band_overscroll, rubber_band_overscroll, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.edge_feather, edge_feather, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.feather_size, feather_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.scroll_hairline, scroll_hairline, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.hairline_fade_range, hairline_fade_range, float)
    KTUI_FLUENT_PROP(ScrollView, m_props.on_scroll, on_scroll, Fn<void(float, float)>)

    ScrollView& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    ScrollView&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    ScrollView& rubber_band(bool enabled) & noexcept {
        m_props.rubber_band_overscroll = enabled;
        return *this;
    }
    ScrollView&& rubber_band(bool enabled) && noexcept {
        m_props.rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    ScrollView& feather(bool enabled, float size = 28.0f) & noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    ScrollView&& feather(bool enabled, float size = 28.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    ScrollView& hairline(bool enabled, float fade_range = 18.0f) & noexcept {
        m_props.scroll_hairline = enabled;
        m_props.hairline_fade_range = fade_range;
        return *this;
    }
    ScrollView&& hairline(bool enabled, float fade_range = 18.0f) && noexcept {
        m_props.scroll_hairline = enabled;
        m_props.hairline_fade_range = fade_range;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ScrollViewProps m_props;
};

class ScrollViewWidget : public Widget {
public:
    explicit ScrollViewWidget(const ScrollViewProps& desc) : m_desc(desc) {}
    explicit ScrollViewWidget(ScrollViewProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ScrollViewWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderScrollView>();
        node->set_dimensions(m_desc.width, m_desc.height, m_desc.max_height);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
        node->set_on_scroll(m_desc.on_scroll);
        if (m_desc.child) {
            auto cb = m_desc.child->create_render_node();
            m_desc.child->set_render_node(cb);
            node->set_child_box(std::move(cb));
        }
        apply_bindings(node);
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
                    auto cb = m_desc.child->create_render_node();
                    m_desc.child->set_render_node(cb);
                    sv->set_child_box(std::move(cb));
                }
            }
        }
        apply_bindings(node);
    }

private:
    ScrollViewProps m_desc;
};

inline ScrollView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ScrollViewWidget>(m_props));
}
inline ScrollView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ScrollViewWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
