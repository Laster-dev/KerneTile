#pragma once

#include "vstack_data.hpp"
#include "vstack_style.hpp"
#include <ktui/tree/render_flex.hpp>

namespace ktui {


// 支持 Padding 的弹性容器渲染盒
class RenderFlexBox : public RenderFlex {
public:
    RenderFlexBox(FlexDirection direction,
                  JustifyContent justify = JustifyContent::FlexStart,
                  AlignItems align_items = AlignItems::FlexStart,
                  float gap = 6.0f,
                  EdgeInsets padding = EdgeInsets::zero()) noexcept
        : RenderFlex(direction, justify, align_items, gap), m_padding(padding) {}

    ~RenderFlexBox() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_padding(EdgeInsets pad) noexcept {
        if (!(m_padding == pad)) {
            m_padding = pad;
            mark_needs_layout();
        }
    }

    [[nodiscard]] EdgeInsets padding() const noexcept { return m_padding; }

    void perform_layout() override;

    void set_child_boxes(std::vector<std::shared_ptr<RenderBox>> boxes);

    [[nodiscard]] const std::vector<std::shared_ptr<RenderBox>>& child_boxes() const noexcept {
        return m_child_boxes;
    }

private:
    EdgeInsets m_padding{EdgeInsets::zero()};
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

class VStackWidget;

// C++20 指定初始化器垂直弹性容器 (VStack)
// 零开销原生字段 + 链式 .bind(...) 按需绑定任意属性
struct VStack : BindableMixin<VStack, RenderFlexBox> {
    JustifyContent justify{JustifyContent::FlexStart};
    AlignItems align_items{AlignItems::Stretch};
    float spacing{6.0f}; // 桌面紧凑标准间距 6px，绝不 16px/24px
    EdgeInsets padding{EdgeInsets::zero()};
    bool reverse{false};
    std::vector<WidgetPtr> children{};

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

// VStackWidget 包装实现
class VStackWidget : public Widget {
public:
    explicit VStackWidget(const VStack& desc) : m_desc(desc) {}
    explicit VStackWidget(VStack&& desc) noexcept : m_desc(std::move(desc)) {}
    ~VStackWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderFlexBox>(
            m_desc.reverse ? FlexDirection::ColumnReverse : FlexDirection::Column,
            m_desc.justify,
            m_desc.align_items,
            m_desc.spacing,
            m_desc.padding
        );

        m_child_render_boxes.clear();
        m_child_render_boxes.reserve(m_desc.children.size());

        for (auto& w : m_desc.children) {
            if (w) {
                auto child_box = w->create_render_node();
                w->set_render_node(child_box);
                m_child_render_boxes.push_back(child_box);
            }
        }
        node->set_child_boxes(m_child_render_boxes);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto flex_box = std::static_pointer_cast<RenderFlexBox>(node)) {
            flex_box->set_direction(m_desc.reverse ? FlexDirection::ColumnReverse : FlexDirection::Column);
            flex_box->set_justify(m_desc.justify);
            flex_box->set_align_items(m_desc.align_items);
            flex_box->set_gap(m_desc.spacing);
            flex_box->set_padding(m_desc.padding);

            // 增量同步子节点
            m_child_render_boxes.clear();
            m_child_render_boxes.reserve(m_desc.children.size());
            for (auto& w : m_desc.children) {
                if (w) {
                    auto existing = w->render_node();
                    if (!existing) {
                        existing = w->create_render_node();
                        w->set_render_node(existing);
                    } else {
                        w->update_render_node(existing);
                    }
                    m_child_render_boxes.push_back(existing);
                }
            }
            flex_box->set_child_boxes(m_child_render_boxes);
        }
    }

    [[nodiscard]] const VStack& desc() const noexcept { return m_desc; }

private:
    VStack m_desc;
    std::vector<std::shared_ptr<RenderBox>> m_child_render_boxes;
};

KTUI_NOINLINE inline VStack::operator WidgetPtr() const& {
    return make_widget<VStackWidget>(*this);
}
KTUI_NOINLINE inline VStack::operator WidgetPtr() && {
    return make_widget<VStackWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
