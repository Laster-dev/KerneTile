#pragma once

#include "zstack_data.hpp"
#include "zstack_style.hpp"
#include <algorithm>

namespace ktui {


// ZStack 内部边角/坐标独立定位包装节点 (RenderPositioned)
class RenderPositioned : public RenderBox {
public:
    RenderPositioned(std::optional<float> left = std::nullopt,
                     std::optional<float> top = std::nullopt,
                     std::optional<float> right = std::nullopt,
                     std::optional<float> bottom = std::nullopt,
                     std::optional<float> width = std::nullopt,
                     std::optional<float> height = std::nullopt) noexcept
        : m_left(left), m_top(top), m_right(right), m_bottom(bottom),
          m_width(width), m_height(height) {}

    [[nodiscard]] RenderPositioned* as_positioned() noexcept override { return this; }
    [[nodiscard]] const RenderPositioned* as_positioned() const noexcept override { return this; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_edges(std::optional<float> left, std::optional<float> top,
                   std::optional<float> right, std::optional<float> bottom,
                   std::optional<float> width, std::optional<float> height) noexcept {
        if (m_left != left || m_top != top || m_right != right || m_bottom != bottom ||
            m_width != width || m_height != height) {
            m_left = left; m_top = top; m_right = right; m_bottom = bottom;
            m_width = width; m_height = height;
            mark_needs_layout();
        }
    }

    [[nodiscard]] std::optional<float> left() const noexcept { return m_left; }
    [[nodiscard]] std::optional<float> top() const noexcept { return m_top; }
    [[nodiscard]] std::optional<float> right() const noexcept { return m_right; }
    [[nodiscard]] std::optional<float> bottom() const noexcept { return m_bottom; }
    [[nodiscard]] std::optional<float> fixed_width() const noexcept { return m_width; }
    [[nodiscard]] std::optional<float> fixed_height() const noexcept { return m_height; }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override {
        if (!m_child) {
            m_size = m_constraints.constrain(Vec2{0.0f, 0.0f});
            return;
        }
        m_child->layout(m_constraints, true);
        m_child->set_offset(Vec2{0.0f, 0.0f});
        m_size = m_constraints.constrain(m_child->size());
    }

private:
    std::optional<float> m_left, m_top, m_right, m_bottom, m_width, m_height;
    std::shared_ptr<RenderBox> m_child;
};

struct PositionedProps {
    std::optional<float> left{std::nullopt};
    std::optional<float> top{std::nullopt};
    std::optional<float> right{std::nullopt};
    std::optional<float> bottom{std::nullopt};
    std::optional<float> width{std::nullopt};
    std::optional<float> height{std::nullopt};
    WidgetPtr child{nullptr};
};

class Positioned : public FluentMixin<Positioned, RenderPositioned> {
public:
    Positioned() = default;
    explicit Positioned(WidgetPtr child) { m_props.child = std::move(child); }
    Positioned(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.left, left, std::optional<float>) ///< 相对左边的绝对偏移距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.top, top, std::optional<float>) ///< 相对顶边的绝对偏移距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.right, right, std::optional<float>) ///< 相对右边的绝对偏移距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.bottom, bottom, std::optional<float>) ///< 相对底边的绝对偏移距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.width, width, std::optional<float>) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Positioned, m_props.height, height, std::optional<float>) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP(Positioned, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    Positioned& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    Positioned&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    PositionedProps m_props;
};

class PositionedWidget : public Widget {
public:
    explicit PositionedWidget(const PositionedProps& desc) : m_desc(desc) {}
    explicit PositionedWidget(PositionedProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPositioned>(
            m_desc.left, m_desc.top, m_desc.right, m_desc.bottom, m_desc.width, m_desc.height);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto p = std::static_pointer_cast<RenderPositioned>(node)) {
            p->set_edges(m_desc.left, m_desc.top, m_desc.right, m_desc.bottom, m_desc.width, m_desc.height);
            reconcile_single_child(
                m_desc.child, *p,
                [](const RenderPositioned& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderPositioned& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    PositionedProps m_desc;
};

inline Positioned::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PositionedWidget>(m_props));
}
inline Positioned::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PositionedWidget>(std::move(m_props)));
}

// 层叠容器渲染盒 (RenderZStack)
// 支持九宫格对齐 (Alignment)、Padding、Loose/Expand 约束模式以及 Positioned 独立边角定位
class RenderZStack : public RenderBox {
public:
    RenderZStack(Alignment alignment = Alignment::top_left(),
                 StackFit fit = StackFit::Loose,
                 EdgeInsets padding = EdgeInsets::zero()) noexcept
        : m_alignment(alignment), m_fit(fit), m_padding(padding) {}
    ~RenderZStack() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_alignment(Alignment a) noexcept {
        if (!(m_alignment == a)) {
            m_alignment = a;
            mark_needs_layout();
        }
    }
    [[nodiscard]] Alignment alignment() const noexcept { return m_alignment; }

    void set_fit(StackFit f) noexcept {
        if (m_fit != f) {
            m_fit = f;
            mark_needs_layout();
        }
    }
    [[nodiscard]] StackFit fit() const noexcept { return m_fit; }

    void set_padding(EdgeInsets p) noexcept {
        if (!(m_padding == p)) {
            m_padding = p;
            mark_needs_layout();
        }
    }
    [[nodiscard]] EdgeInsets padding() const noexcept { return m_padding; }

    void set_width(float w) noexcept {
        if (std::abs(m_width - w) > 0.001f) {
            m_width = w;
            mark_needs_layout();
        }
    }
    void set_height(float h) noexcept {
        if (std::abs(m_height - h) > 0.001f) {
            m_height = h;
            mark_needs_layout();
        }
    }
    void set_size(float w, float h) noexcept {
        if (std::abs(m_width - w) > 0.001f || std::abs(m_height - h) > 0.001f) {
            m_width = w;
            m_height = h;
            mark_needs_layout();
        }
    }

    void set_child_boxes(std::vector<std::shared_ptr<RenderBox>> boxes);

    void perform_layout() override;

private:
    Alignment m_alignment{Alignment::top_left()};
    StackFit m_fit{StackFit::Loose};
    EdgeInsets m_padding{EdgeInsets::zero()};
    float m_width{-1.0f};
    float m_height{-1.0f};
    std::vector<std::shared_ptr<RenderBox>> m_child_boxes;
};

struct ZStackProps {
    Alignment alignment{Alignment::top_left()};
    StackFit fit{StackFit::Loose};
    EdgeInsets padding{EdgeInsets::zero()};
    float width{-1.0f};
    float height{-1.0f};
    std::vector<WidgetPtr> children{};
};

class ZStackWidget;

// SwiftUI / Flutter 风格流式链式层叠容器 (ZStack)
class ZStack : public FluentMixin<ZStack, RenderZStack> {
public:
    ZStack() = default;
    ZStack(std::initializer_list<WidgetPtr> items) {
        m_props.children.assign(items.begin(), items.end());
    }
    explicit ZStack(std::vector<WidgetPtr> items) {
        m_props.children = std::move(items);
    }

    KTUI_FLUENT_PROP_NOEXCEPT(ZStack, m_props.alignment, alignment, Alignment) ///< 内部子内容对齐方式
    KTUI_FLUENT_PROP_NOEXCEPT(ZStack, m_props.alignment, align, Alignment) ///< 交叉轴对齐方式（align_items 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(ZStack, m_props.fit, fit, StackFit) ///< 弹性或叠层容器的尺寸适配策略（Loose / Tight / Expand）
    KTUI_FLUENT_PROP_NOEXCEPT(ZStack, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ZStack, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP(ZStack, m_props.children, children, std::vector<WidgetPtr>) ///< 子控件或子节点集合

    ZStack& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    ZStack&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    ZStack& padding(EdgeInsets pad) & noexcept { m_props.padding = pad; return *this; } ///< 设置内边距（支持单值、双值及四边）
    ZStack&& padding(EdgeInsets pad) && noexcept { m_props.padding = pad; return std::move(*this); }
    ZStack& padding(float all) & noexcept { m_props.padding = EdgeInsets(all); return *this; } ///< 设置内边距（支持单值、双值及四边）
    ZStack&& padding(float all) && noexcept { m_props.padding = EdgeInsets(all); return std::move(*this); }
    ZStack& padding(float vertical, float horizontal) & noexcept { m_props.padding = EdgeInsets(vertical, horizontal); return *this; } ///< 设置内边距（支持单值、双值及四边）
    ZStack&& padding(float vertical, float horizontal) && noexcept { m_props.padding = EdgeInsets(vertical, horizontal); return std::move(*this); }
    ZStack& padding(float t, float r, float b, float l) & noexcept { m_props.padding = EdgeInsets(t, r, b, l); return *this; } ///< 设置四边内边距
    ZStack&& padding(float t, float r, float b, float l) && noexcept { m_props.padding = EdgeInsets(t, r, b, l); return std::move(*this); }

    ZStack& add(WidgetPtr child) & { ///< 追加子控件
        if (child) m_props.children.push_back(std::move(child));
        return *this;
    }
    ZStack&& add(WidgetPtr child) && {
        if (child) m_props.children.push_back(std::move(child));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ZStackProps m_props;
};

class ZStackWidget : public Widget {
public:
    explicit ZStackWidget(const ZStackProps& desc) : m_desc(desc) {}
    explicit ZStackWidget(ZStackProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderZStack>(m_desc.alignment, m_desc.fit, m_desc.padding);
        node->set_size(m_desc.width, m_desc.height);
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
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto z_box = std::static_pointer_cast<RenderZStack>(node)) {
            z_box->set_alignment(m_desc.alignment);
            z_box->set_fit(m_desc.fit);
            z_box->set_padding(m_desc.padding);
            z_box->set_size(m_desc.width, m_desc.height);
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
            z_box->set_child_boxes(m_child_render_boxes);
        }
        apply_bindings(node);
    }

    [[nodiscard]] const ZStackProps& desc() const noexcept { return m_desc; }

private:
    ZStackProps m_desc;
    std::vector<std::shared_ptr<RenderBox>> m_child_render_boxes;
};

inline ZStack::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ZStackWidget>(m_props));
}
inline ZStack::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ZStackWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
