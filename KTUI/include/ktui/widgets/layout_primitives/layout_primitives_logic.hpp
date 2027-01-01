#pragma once

#include "layout_primitives_data.hpp"
#include "layout_primitives_style.hpp"
#include <ktui/animation/motion.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <algorithm>

namespace ktui {


// ==================== 1. Flexible / Expanded (Flex 子项弹性包装) ====================
class RenderFlexItem : public RenderBox {
public:
    explicit RenderFlexItem(FlexItemData data = {}) noexcept {
        set_flex_data(data);
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child, std::move(child));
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

    [[nodiscard]] Vec2 compute_intrinsic_size(const BoxConstraints& constraints) const override {
        return m_child ? m_child->compute_intrinsic_size(constraints) : constraints.constrain(Vec2{0.0f, 0.0f});
    }

private:
    std::shared_ptr<RenderBox> m_child;
};

struct FlexibleProps {
    float flex_grow{0.0f};
    float flex_shrink{1.0f};
    FlexFit fit{FlexFit::Loose};
    std::optional<AlignItems> align_self{std::nullopt};
    WidgetPtr child{nullptr};
};

class Flexible : public FluentMixin<Flexible, RenderFlexItem> {
public:
    Flexible() = default;
    explicit Flexible(WidgetPtr child) { m_props.child = std::move(child); }
    Flexible(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Flexible, m_props.flex_grow, flex_grow, float) ///< 主轴存在剩余空间时的放大权重
    KTUI_FLUENT_PROP_NOEXCEPT(Flexible, m_props.flex_grow, flex, float) ///< 在主轴上分配剩余空间的弹性权重
    KTUI_FLUENT_PROP_NOEXCEPT(Flexible, m_props.flex_shrink, flex_shrink, float) ///< 主轴空间不足时的收缩权重
    KTUI_FLUENT_PROP_NOEXCEPT(Flexible, m_props.fit, fit, FlexFit) ///< 弹性或叠层容器的尺寸适配策略（Loose / Tight / Expand）
    KTUI_FLUENT_PROP_NOEXCEPT(Flexible, m_props.align_self, align_self, std::optional<AlignItems>) ///< 覆盖父容器对齐设置，单独指定自身在交叉轴的对齐方式
    KTUI_FLUENT_PROP(Flexible, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    FlexibleProps m_props;
};

class FlexibleWidget : public Widget {
public:
    explicit FlexibleWidget(const FlexibleProps& desc) : m_desc(desc) {}
    explicit FlexibleWidget(FlexibleProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        FlexItemData fd{m_desc.flex_grow, m_desc.flex_shrink, m_desc.fit, m_desc.align_self, m_desc.flex_grow <= 0.0f};
        auto node = make_render_node<RenderFlexItem>(fd);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto item = std::static_pointer_cast<RenderFlexItem>(node)) {
            item->set_flex_data(FlexItemData{m_desc.flex_grow, m_desc.flex_shrink, m_desc.fit, m_desc.align_self, m_desc.flex_grow <= 0.0f});
            reconcile_single_child(
                m_desc.child, *item,
                [](const RenderFlexItem& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderFlexItem& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    FlexibleProps m_desc;
};

inline Flexible::operator WidgetPtr() const& {
    return finalize_widget(make_widget<FlexibleWidget>(m_props));
}
inline Flexible::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<FlexibleWidget>(std::move(m_props)));
}

class Expanded : public FluentMixin<Expanded, RenderFlexItem> {
public:
    Expanded() = default;
    explicit Expanded(WidgetPtr child) { m_child = std::move(child); }
    Expanded(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Expanded, m_flex, flex, float) ///< 在主轴上分配剩余空间的弹性权重
    KTUI_FLUENT_PROP_NOEXCEPT(Expanded, m_align_self, align_self, std::optional<AlignItems>) ///< 覆盖父容器对齐设置，单独指定自身在交叉轴的对齐方式
    KTUI_FLUENT_PROP(Expanded, m_child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const& {
        FlexibleProps p;
        p.flex_grow = m_flex;
        p.flex_shrink = 1.0f;
        p.fit = FlexFit::Tight;
        p.align_self = m_align_self;
        p.child = m_child;
        return finalize_widget(make_widget<FlexibleWidget>(p));
    }
    operator WidgetPtr() && {
        FlexibleProps p;
        p.flex_grow = m_flex;
        p.flex_shrink = 1.0f;
        p.fit = FlexFit::Tight;
        p.align_self = m_align_self;
        p.child = std::move(m_child);
        return std::move(*this).finalize_widget(make_widget<FlexibleWidget>(std::move(p)));
    }

private:
    float m_flex{1.0f};
    std::optional<AlignItems> m_align_self{std::nullopt};
    WidgetPtr m_child{nullptr};
};

// ==================== 2. Spacer (弹性占位间隔) ====================
class RenderSpacer : public RenderBox {
public:
    RenderSpacer(float flex = 1.0f, float min_length = 0.0f) noexcept
        : m_min_length(min_length) {
        set_flex_data(FlexItemData{flex, 1.0f, FlexFit::Tight, std::nullopt});
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_params(float flex, float min_len) noexcept {
        const auto cur = flex_data();
        const bool flex_changed = std::abs(cur.flex_grow - flex) > 0.001f;
        set_flex_data(FlexItemData{flex, 1.0f, FlexFit::Tight, std::nullopt});
        if (m_min_length != min_len || flex_changed) {
            m_min_length = min_len;
            mark_needs_layout();
        }
    }

    void perform_layout() override {
        m_size = m_constraints.constrain(Vec2{m_min_length, m_min_length});
    }

    [[nodiscard]] bool hit_test(HitTestResult&, PointF) override { return false; }
    [[nodiscard]] bool hit_test_touch(HitTestResult&, PointF) override { return false; }

private:
    float m_min_length{0.0f};
};

struct SpacerProps {
    float flex{1.0f};
    float min_length{0.0f};
};

class Spacer : public FluentMixin<Spacer, RenderSpacer> {
public:
    Spacer() = default;
    explicit Spacer(float flex) noexcept { m_props.flex = flex; }

    KTUI_FLUENT_PROP_NOEXCEPT(Spacer, m_props.flex, flex, float) ///< 在主轴上分配剩余空间的弹性权重
    KTUI_FLUENT_PROP_NOEXCEPT(Spacer, m_props.min_length, min_length, float) ///< 空白占位器或分割线的最小长度

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    SpacerProps m_props;
};

class SpacerWidget : public Widget {
public:
    explicit SpacerWidget(const SpacerProps& desc) : m_desc(desc) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSpacer>(m_desc.flex, m_desc.min_length);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto sp = std::static_pointer_cast<RenderSpacer>(node)) {
            sp->set_params(m_desc.flex, m_desc.min_length);
        }
        apply_bindings(node);
    }

private:
    SpacerProps m_desc;
};

inline Spacer::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SpacerWidget>(m_props));
}
inline Spacer::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SpacerWidget>(m_props));
}

// ==================== 3. Align & Center (对齐容器) ====================
class RenderAlign : public RenderBox {
public:
    RenderAlign(Alignment alignment = Alignment::center(),
                float width_factor = -1.0f,
                float height_factor = -1.0f) noexcept
        : m_alignment(alignment), m_width_factor(width_factor), m_height_factor(height_factor) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_alignment(Alignment a) noexcept {
        if (!(m_alignment == a)) {
            m_alignment = a;
            mark_needs_layout();
        }
    }

    void set_factors(float wf, float hf) noexcept {
        if (m_width_factor != wf || m_height_factor != hf) {
            m_width_factor = wf;
            m_height_factor = hf;
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child, std::move(child));
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override;

    // Align 是纯排版对齐容器，空白区域绝不吞噬命中事件，避免在 ZStack 中遮挡底层兄弟控件
    [[nodiscard]] bool hit_test_self(PointF) const noexcept override { return false; }

private:
    Alignment m_alignment{Alignment::center()};
    float m_width_factor{-1.0f};
    float m_height_factor{-1.0f};
    std::shared_ptr<RenderBox> m_child;
};

struct AlignProps {
    Alignment alignment{Alignment::center()};
    float width_factor{-1.0f};
    float height_factor{-1.0f};
    WidgetPtr child{nullptr};
};

class Align : public FluentMixin<Align, RenderAlign> {
public:
    Align() = default;
    explicit Align(WidgetPtr child) { m_props.child = std::move(child); }
    Align(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Align, m_props.alignment, alignment, Alignment) ///< 内部子内容对齐方式
    KTUI_FLUENT_PROP_NOEXCEPT(Align, m_props.alignment, align, Alignment) ///< 交叉轴对齐方式（align_items 的简写）
    KTUI_FLUENT_PROP_NOEXCEPT(Align, m_props.width_factor, width_factor, float) ///< 相对子控件宽度的缩放系数
    KTUI_FLUENT_PROP_NOEXCEPT(Align, m_props.height_factor, height_factor, float) ///< 相对子控件高度的缩放系数
    KTUI_FLUENT_PROP(Align, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    AlignProps m_props;
};

class AlignWidget : public Widget {
public:
    explicit AlignWidget(const AlignProps& desc) : m_desc(desc) {}
    explicit AlignWidget(AlignProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderAlign>(m_desc.alignment, m_desc.width_factor, m_desc.height_factor);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto a = std::static_pointer_cast<RenderAlign>(node)) {
            a->set_alignment(m_desc.alignment);
            a->set_factors(m_desc.width_factor, m_desc.height_factor);
            reconcile_single_child(
                m_desc.child, *a,
                [](const RenderAlign& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderAlign& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    AlignProps m_desc;
};

inline Align::operator WidgetPtr() const& {
    return finalize_widget(make_widget<AlignWidget>(m_props));
}
inline Align::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<AlignWidget>(std::move(m_props)));
}

class Center : public FluentMixin<Center, RenderAlign> {
public:
    Center() = default;
    explicit Center(WidgetPtr child) { m_child = std::move(child); }
    Center(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Center, m_width_factor, width_factor, float) ///< 相对子控件宽度的缩放系数
    KTUI_FLUENT_PROP_NOEXCEPT(Center, m_height_factor, height_factor, float) ///< 相对子控件高度的缩放系数
    KTUI_FLUENT_PROP(Center, m_child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const& {
        AlignProps p;
        p.alignment = Alignment::center();
        p.width_factor = m_width_factor;
        p.height_factor = m_height_factor;
        p.child = m_child;
        return finalize_widget(make_widget<AlignWidget>(p));
    }
    operator WidgetPtr() && {
        AlignProps p;
        p.alignment = Alignment::center();
        p.width_factor = m_width_factor;
        p.height_factor = m_height_factor;
        p.child = std::move(m_child);
        return std::move(*this).finalize_widget(make_widget<AlignWidget>(std::move(p)));
    }

private:
    float m_width_factor{-1.0f};
    float m_height_factor{-1.0f};
    WidgetPtr m_child{nullptr};
};

// ==================== 4. Padding (轻量内边距包装) ====================
class RenderPadding : public RenderBox {
public:
    explicit RenderPadding(EdgeInsets insets = EdgeInsets::zero()) noexcept : m_insets(insets) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_insets(EdgeInsets insets) noexcept {
        if (!(m_insets == insets)) {
            m_insets = insets;
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child, std::move(child));
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override;

    // Align 是纯排版对齐容器，空白区域绝不吞噬命中事件，避免在 ZStack 中遮挡底层兄弟控件
    [[nodiscard]] bool hit_test_self(PointF) const noexcept override { return false; }

private:
    EdgeInsets m_insets{EdgeInsets::zero()};
    std::shared_ptr<RenderBox> m_child;
};

struct PaddingProps {
    EdgeInsets insets{EdgeInsets::zero()};
    WidgetPtr child{nullptr};
};

class Padding : public FluentMixin<Padding, RenderPadding> {
public:
    Padding() = default;
    explicit Padding(WidgetPtr child) { m_props.child = std::move(child); }
    Padding(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }
    Padding(EdgeInsets pad, WidgetPtr child) {
        m_props.insets = pad;
        m_props.child = std::move(child);
    }

    Padding& insets(EdgeInsets pad) & noexcept { m_props.insets = pad; return *this; } ///< 设置四边内边距（padding 的别名）
    Padding&& insets(EdgeInsets pad) && noexcept { m_props.insets = pad; return std::move(*this); }
    Padding& insets(float all) & noexcept { m_props.insets = EdgeInsets(all); return *this; } ///< 设置四边内边距（padding 的别名）
    Padding&& insets(float all) && noexcept { m_props.insets = EdgeInsets(all); return std::move(*this); }
    Padding& insets(float v, float h) & noexcept { m_props.insets = EdgeInsets(v, h); return *this; } ///< 设置四边内边距（padding 的别名）
    Padding&& insets(float v, float h) && noexcept { m_props.insets = EdgeInsets(v, h); return std::move(*this); }
    Padding& insets(float t, float r, float b, float l) & noexcept { m_props.insets = EdgeInsets(t, r, b, l); return *this; } ///< 设置四边内边距（padding 的别名）
    Padding&& insets(float t, float r, float b, float l) && noexcept { m_props.insets = EdgeInsets(t, r, b, l); return std::move(*this); }
    Padding& padding(EdgeInsets pad) & noexcept { m_props.insets = pad; return *this; } ///< 设置四边内边距
    Padding&& padding(EdgeInsets pad) && noexcept { m_props.insets = pad; return std::move(*this); }
    Padding& padding(float all) & noexcept { m_props.insets = EdgeInsets(all); return *this; } ///< 设置四边内边距
    Padding&& padding(float all) && noexcept { m_props.insets = EdgeInsets(all); return std::move(*this); }
    Padding& padding(float v, float h) & noexcept { m_props.insets = EdgeInsets(v, h); return *this; } ///< 设置四边内边距
    Padding&& padding(float v, float h) && noexcept { m_props.insets = EdgeInsets(v, h); return std::move(*this); }
    Padding& padding(float t, float r, float b, float l) & noexcept { m_props.insets = EdgeInsets(t, r, b, l); return *this; } ///< 设置四边内边距
    Padding&& padding(float t, float r, float b, float l) && noexcept { m_props.insets = EdgeInsets(t, r, b, l); return std::move(*this); }
    KTUI_FLUENT_PROP(Padding, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    PaddingProps m_props;
};

class PaddingWidget : public Widget {
public:
    explicit PaddingWidget(const PaddingProps& desc) : m_desc(desc) {}
    explicit PaddingWidget(PaddingProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPadding>(m_desc.insets);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto p = std::static_pointer_cast<RenderPadding>(node)) {
            p->set_insets(m_desc.insets);
            reconcile_single_child(
                m_desc.child, *p,
                [](const RenderPadding& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderPadding& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    PaddingProps m_desc;
};

inline Padding::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PaddingWidget>(m_props));
}
inline Padding::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PaddingWidget>(std::move(m_props)));
}

// ==================== 5. AspectRatio (固定宽高比容器) ====================
class RenderAspectRatio : public RenderBox {
public:
    explicit RenderAspectRatio(float ratio = 16.0f / 9.0f) noexcept
        : m_ratio(ratio > 0.001f ? ratio : 1.0f) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_ratio(float r) noexcept {
        float clamped = (std::isfinite(r) && r > 0.001f) ? r : 1.0f;
        if (m_ratio != clamped) {
            m_ratio = clamped;
            mark_needs_layout();
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child, std::move(child));
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override;

    // Align 是纯排版对齐容器，空白区域绝不吞噬命中事件，避免在 ZStack 中遮挡底层兄弟控件
    [[nodiscard]] bool hit_test_self(PointF) const noexcept override { return false; }

private:
    float m_ratio{16.0f / 9.0f};
    std::shared_ptr<RenderBox> m_child;
};

struct AspectRatioProps {
    float ratio{16.0f / 9.0f};
    WidgetPtr child{nullptr};
};

class AspectRatio : public FluentMixin<AspectRatio, RenderAspectRatio> {
public:
    AspectRatio() = default;
    explicit AspectRatio(WidgetPtr child) { m_props.child = std::move(child); }
    AspectRatio(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }
    AspectRatio(float ratio, WidgetPtr child) {
        m_props.ratio = ratio;
        m_props.child = std::move(child);
    }

    KTUI_FLUENT_PROP_NOEXCEPT(AspectRatio, m_props.ratio, ratio, float) ///< 分屏比例或固定宽高比（width / height）
    KTUI_FLUENT_PROP(AspectRatio, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    AspectRatioProps m_props;
};

class AspectRatioWidget : public Widget {
public:
    explicit AspectRatioWidget(const AspectRatioProps& desc) : m_desc(desc) {}
    explicit AspectRatioWidget(AspectRatioProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderAspectRatio>(m_desc.ratio);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto ar = std::static_pointer_cast<RenderAspectRatio>(node)) {
            ar->set_ratio(m_desc.ratio);
            reconcile_single_child(
                m_desc.child, *ar,
                [](const RenderAspectRatio& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderAspectRatio& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    AspectRatioProps m_desc;
};

inline AspectRatio::operator WidgetPtr() const& {
    return finalize_widget(make_widget<AspectRatioWidget>(m_props));
}
inline AspectRatio::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<AspectRatioWidget>(std::move(m_props)));
}

// ==================== 6. Divider (主题自适应分隔线) ====================
class RenderDivider : public RenderBox {
public:
    RenderDivider(bool vertical = false, float thickness = 1.0f, float length = -1.0f,
                  float indent = 0.0f, float end_indent = 0.0f,
                  std::optional<Color> color = std::nullopt) noexcept
        : m_vertical(vertical), m_thickness(thickness), m_length(length),
          m_indent(indent), m_end_indent(end_indent), m_color(color) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_props(bool vertical, float thickness, float length, float indent, float end_indent,
                   std::optional<Color> color) noexcept {
        m_vertical = vertical;
        m_thickness = thickness;
        m_length = length;
        m_indent = indent;
        m_end_indent = end_indent;
        m_color = color;
        mark_needs_layout();
    }

    void perform_layout() override;

    // Align 是纯排版对齐容器，空白区域绝不吞噬命中事件，避免在 ZStack 中遮挡底层兄弟控件
    [[nodiscard]] bool hit_test_self(PointF) const noexcept override { return false; }

    void paint(PaintContext& context) override;

    [[nodiscard]] bool hit_test(HitTestResult&, PointF) override { return false; }
    [[nodiscard]] bool hit_test_touch(HitTestResult&, PointF) override { return false; }

private:
    bool m_vertical{false};
    float m_thickness{1.0f};
    float m_length{-1.0f};
    float m_indent{0.0f};
    float m_end_indent{0.0f};
    std::optional<Color> m_color{std::nullopt};
};

struct DividerProps {
    bool vertical{false};
    float thickness{1.0f};
    float length{-1.0f};
    float indent{0.0f};
    float end_indent{0.0f};
    std::optional<Color> color{std::nullopt};
};

class Divider : public FluentMixin<Divider, RenderDivider> {
public:
    Divider() = default;
    explicit Divider(bool vertical) noexcept { m_props.vertical = vertical; }

    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.vertical, vertical, bool) ///< 是否切换为垂直方向布局
    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.thickness, thickness, float) ///< 分割线线条粗细（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.length, length, float) ///< 分割线长度或最小占位长度
    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.indent, indent, float) ///< 分割线起始端缩进距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.end_indent, end_indent, float) ///< 分割线末端缩进距离（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(Divider, m_props.color, color, std::optional<Color>) ///< 前景色 / 文本或分割线颜色

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    DividerProps m_props;
};

class DividerWidget : public Widget {
public:
    explicit DividerWidget(const DividerProps& desc) : m_desc(desc) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderDivider>(
            m_desc.vertical, m_desc.thickness, m_desc.length,
            m_desc.indent, m_desc.end_indent, m_desc.color);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto d = std::static_pointer_cast<RenderDivider>(node)) {
            d->set_props(m_desc.vertical, m_desc.thickness, m_desc.length,
                         m_desc.indent, m_desc.end_indent, m_desc.color);
        }
        apply_bindings(node);
    }

private:
    DividerProps m_desc;
};

inline Divider::operator WidgetPtr() const& {
    return finalize_widget(make_widget<DividerWidget>(m_props));
}
inline Divider::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<DividerWidget>(m_props));
}

// ==================== 7. Visibility (响应式显隐容器: Collapse / Hidden / Spring Slide+Fade) ====================
class RenderVisibility : public RenderBox {
public:
    RenderVisibility(bool visible = true, bool maintain_size = false,
                     bool animated = false, Vec2 slide_offset = Vec2{0.0f, 0.0f}) noexcept
        : m_visible(visible),
          m_maintain_size(maintain_size),
          m_animated(animated),
          m_slide_offset(slide_offset),
          m_anim(this, visible ? 1.0f : 0.0f) {}

    ~RenderVisibility() override {
        AnimationManager::instance().unregister_tickable(&m_anim);
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_visible(bool v) noexcept {
        if (m_visible != v) {
            m_visible = v;
            if (m_animated) {
                if (v) mark_needs_layout();
                m_anim.solver.rebind(m_anim.solver.value(), m_anim.solver.velocity(), v ? 1.0f : 0.0f);
                if (!m_anim.solver.is_settled()) {
                    AnimationManager::instance().register_tickable(&m_anim);
                } else {
                    AnimationManager::instance().unregister_tickable(&m_anim);
                    if (!v) mark_needs_layout();
                }
                mark_needs_paint();
            } else {
                mark_needs_layout();
                mark_needs_paint();
            }
        }
    }
    [[nodiscard]] bool is_visible() const noexcept { return m_visible; }

    void set_maintain_size(bool m) noexcept {
        if (m_maintain_size != m) {
            m_maintain_size = m;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool maintain_size() const noexcept { return m_maintain_size; }

    void set_animated_slide(bool animated, Vec2 slide_offset) noexcept {
        m_animated = animated;
        m_slide_offset = slide_offset;
        if (!m_animated) {
            AnimationManager::instance().unregister_tickable(&m_anim);
            m_anim.solver = SpringSolver(m_visible ? 1.0f : 0.0f, SpringConfig(460.0f, 36.0f, 1.0f, 0.002f, 0.01f));
        }
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        replace_owned_child(m_child, std::move(child));
    }
    [[nodiscard]] const std::shared_ptr<RenderBox>& child_box() const noexcept { return m_child; }

    void perform_layout() override {
        const bool active = m_visible || m_maintain_size || (m_animated && m_anim.solver.value() > 0.005f);
        if (!m_child || !active) {
            m_size = m_constraints.constrain(Vec2{0.0f, 0.0f});
            return;
        }
        m_child->layout(m_constraints, true);
        m_child->set_offset(Vec2{0.0f, 0.0f});
        m_size = m_constraints.constrain(m_child->size());
    }

    void paint(PaintContext& context) override {
        if (!m_animated) {
            if (!m_visible) return;
            RenderBox::paint(context);
            return;
        }
        const float p = m_anim.solver.value();
        const float alpha = std::clamp(p, 0.0f, 1.0f);
        if (alpha <= 0.005f) return;
        const float s = 1.0f - std::clamp(p, 0.0f, 1.06f);
        PaintContext::OpacityScope op_scope(context, alpha);
        PaintContext::OffsetScope off_scope(context, Vec2{std::round(m_slide_offset.x * s),
                                                          std::round(m_slide_offset.y * s)});
        RenderBox::paint(context);
    }

    bool hit_test(HitTestResult& result, PointF position) override {
        if (!m_visible) return false;
        return RenderBox::hit_test(result, position);
    }

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (!m_visible) return false;
        return RenderBox::hit_test_touch(result, position);
    }

private:
    struct AnimBridge final : IAnimationTickable {
        RenderVisibility* owner{nullptr};
        SpringSolver solver;

        AnimBridge(RenderVisibility* o, float init_val) noexcept
            : owner(o), solver(init_val, SpringConfig(460.0f, 36.0f, 1.0f, 0.002f, 0.01f)) {}

        void update_animation(float dt) override {
            if (solver.is_settled()) return;
            solver.update(dt);
            if (owner) owner->mark_needs_paint();
            if (solver.is_settled()) {
                AnimationManager::instance().unregister_tickable(this);
                if (owner && !owner->m_visible) owner->mark_needs_layout();
            }
        }
        [[nodiscard]] bool is_animation_settled() const override {
            return solver.is_settled();
        }
    };

    bool m_visible{true};
    bool m_maintain_size{false};
    bool m_animated{false};
    Vec2 m_slide_offset{0.0f, 0.0f};
    AnimBridge m_anim;
    std::shared_ptr<RenderBox> m_child;
};

struct VisibilityProps {
    bool visible{true};
    bool maintain_size{false};
    bool animated{false};
    Vec2 slide_offset{0.0f, 0.0f};
    WidgetPtr child{nullptr};
};

class Visibility : public FluentMixin<Visibility, RenderVisibility> {
public:
    Visibility() = default;
    explicit Visibility(WidgetPtr child) { m_props.child = std::move(child); }
    Visibility(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(Visibility, m_props.visible, visible, bool) ///< 当前是否可见
    KTUI_FLUENT_PROP_NOEXCEPT(Visibility, m_props.maintain_size, maintain_size, bool) ///< 隐藏控件时是否保留原有布局占位空间
    KTUI_FLUENT_PROP(Visibility, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件

    Visibility& animate_slide(Vec2 slide_offset) & noexcept {
        m_props.animated = true;
        m_props.slide_offset = slide_offset;
        return *this;
    }
    Visibility&& animate_slide(Vec2 slide_offset) && noexcept {
        m_props.animated = true;
        m_props.slide_offset = slide_offset;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    VisibilityProps m_props;
};

class VisibilityWidget : public Widget {
public:
    explicit VisibilityWidget(const VisibilityProps& desc) : m_desc(desc) {}
    explicit VisibilityWidget(VisibilityProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderVisibility>(
            m_desc.visible, m_desc.maintain_size, m_desc.animated, m_desc.slide_offset);
        auto cb = m_desc.child ? m_desc.child->create_render_node() : nullptr;
        if (m_desc.child && cb) m_desc.child->set_render_node(cb);
        node->set_child_box(std::move(cb));
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto v = std::static_pointer_cast<RenderVisibility>(node)) {
            v->set_animated_slide(m_desc.animated, m_desc.slide_offset);
            v->set_visible(m_desc.visible);
            v->set_maintain_size(m_desc.maintain_size);
            reconcile_single_child(
                m_desc.child, *v,
                [](const RenderVisibility& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderVisibility& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    VisibilityProps m_desc;
};

inline Visibility::operator WidgetPtr() const& {
    return finalize_widget(make_widget<VisibilityWidget>(m_props));
}
inline Visibility::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<VisibilityWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
