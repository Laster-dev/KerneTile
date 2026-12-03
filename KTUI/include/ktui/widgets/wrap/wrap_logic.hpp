#pragma once

#include "wrap_data.hpp"
#include "wrap_style.hpp"
#include <algorithm>

namespace ktui {


// 流式自动换行布局渲染盒 (RenderWrap)
// 沿主轴顺序排布子项，超出主轴上限时自动折行/折列，支持行内主轴对齐、行内交叉轴对齐与行列间距
class RenderWrap : public RenderBox {
public:
    RenderWrap(FlexDirection direction = FlexDirection::Row,
               float spacing = 6.0f,
               float run_spacing = 6.0f,
               JustifyContent alignment = JustifyContent::FlexStart,
               AlignItems cross_alignment = AlignItems::Center,
               EdgeInsets padding = EdgeInsets::zero()) noexcept
        : m_direction(direction),
          m_spacing(spacing),
          m_run_spacing(run_spacing),
          m_alignment(alignment),
          m_cross_alignment(cross_alignment),
          m_padding(padding) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_direction(FlexDirection dir) noexcept {
        if (m_direction != dir) { m_direction = dir; mark_needs_layout(); }
    }
    void set_spacing(float s) noexcept {
        if (m_spacing != s) { m_spacing = s; mark_needs_layout(); }
    }
    void set_run_spacing(float rs) noexcept {
        if (m_run_spacing != rs) { m_run_spacing = rs; mark_needs_layout(); }
    }
    void set_alignment(JustifyContent j) noexcept {
        if (m_alignment != j) { m_alignment = j; mark_needs_layout(); }
    }
    void set_cross_alignment(AlignItems a) noexcept {
        if (m_cross_alignment != a) { m_cross_alignment = a; mark_needs_layout(); }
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

    void perform_layout() override;

private:
    FlexDirection m_direction{FlexDirection::Row};
    float m_spacing{6.0f};
    float m_run_spacing{6.0f};
    JustifyContent m_alignment{JustifyContent::FlexStart};
    AlignItems m_cross_alignment{AlignItems::Center};
    EdgeInsets m_padding{EdgeInsets::zero()};
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

struct Wrap : BindableMixin<Wrap, RenderWrap> {
    FlexDirection direction{FlexDirection::Row};
    float spacing{6.0f};
    float run_spacing{6.0f};
    JustifyContent alignment{JustifyContent::FlexStart};
    AlignItems cross_alignment{AlignItems::Center};
    EdgeInsets padding{EdgeInsets::zero()};
    std::vector<WidgetPtr> children{};

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;
};

class WrapWidget : public Widget {
public:
    explicit WrapWidget(const Wrap& desc) : m_desc(desc) {}
    explicit WrapWidget(Wrap&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderWrap>(
            m_desc.direction, m_desc.spacing, m_desc.run_spacing,
            m_desc.alignment, m_desc.cross_alignment, m_desc.padding);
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
        if (auto wrap = std::static_pointer_cast<RenderWrap>(node)) {
            wrap->set_direction(m_desc.direction);
            wrap->set_spacing(m_desc.spacing);
            wrap->set_run_spacing(m_desc.run_spacing);
            wrap->set_alignment(m_desc.alignment);
            wrap->set_cross_alignment(m_desc.cross_alignment);
            wrap->set_padding(m_desc.padding);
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
            wrap->set_child_boxes(m_child_boxes);
        }
    }

private:
    Wrap m_desc;
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

inline Wrap::operator WidgetPtr() const& { return make_widget<WrapWidget>(*this); }
inline Wrap::operator WidgetPtr() && { return make_widget<WrapWidget>(std::move(*this)); }
} // namespace ktui
 // namespace ktui
