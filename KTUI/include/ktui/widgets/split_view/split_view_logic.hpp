#pragma once

#include "split_view_data.hpp"
#include "split_view_style.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// 可拖拽分隔面板渲染盒 (RenderSplitView - Logic Layer)
// 支持水平/垂直双栏分割、悬停/拖拽分隔条、ResizeEW/ResizeNS 光标、最小尺寸保护与双击重置
// 分隔条视觉绘制委托给可插拔的 ISplitViewStyle
class RenderSplitView : public RenderBox {
public:
    RenderSplitView(bool vertical = false,
                    float ratio = 0.35f,
                    float min_first = 80.0f,
                    float min_second = 80.0f,
                    float splitter_size = 8.0f,
                    Fn<void(float)> on_ratio_changed = nullptr) noexcept
        : m_style(StyleRegistry::create<ISplitViewStyle, FluentSplitViewStyle>()),
          m_vertical(vertical),
          m_ratio(std::clamp(ratio, 0.05f, 0.95f)),
          m_default_ratio(std::clamp(ratio, 0.05f, 0.95f)),
          m_min_first(std::max(0.0f, min_first)),
          m_min_second(std::max(0.0f, min_second)),
          m_splitter_size(std::max(4.0f, splitter_size)),
          m_on_ratio_changed(std::move(on_ratio_changed)) {
        setup_behavior();
    }

    void set_style(std::unique_ptr<ISplitViewStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<ISplitViewStyle, FluentSplitViewStyle>();
        mark_needs_paint();
    }

    [[nodiscard]] ISplitViewStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_vertical(bool v) noexcept {
        if (m_vertical != v) { m_vertical = v; mark_needs_layout(); }
    }
    void set_ratio(float r) noexcept {
        float clamped = std::clamp(r, 0.05f, 0.95f);
        if (std::abs(m_ratio - clamped) > 0.0005f) {
            m_ratio = clamped;
            mark_needs_layout();
        }
    }
    [[nodiscard]] float ratio() const noexcept { return m_ratio; }

    void set_limits(float min_first, float min_second, float splitter_size) noexcept {
        m_min_first = std::max(0.0f, min_first);
        m_min_second = std::max(0.0f, min_second);
        m_splitter_size = std::max(4.0f, splitter_size);
        mark_needs_layout();
    }

    void set_on_ratio_changed(Fn<void(float)> cb) {
        m_on_ratio_changed = std::move(cb);
    }

    void wrap_on_ratio_changed(Fn<void(float)> extra) {
        auto prev = std::move(m_on_ratio_changed);
        m_on_ratio_changed = [prev = std::move(prev), extra = std::move(extra)](float r) {
            if (prev) prev(r);
            if (extra) extra(r);
        };
    }

    void set_panes(std::shared_ptr<RenderBox> first, std::shared_ptr<RenderBox> second) {
        while (first_child()) remove_child(first_child());
        m_first = std::move(first);
        m_second = std::move(second);
        if (m_first) append_child(m_first.get());
        if (m_second) append_child(m_second.get());
        mark_needs_layout();
    }

    [[nodiscard]] float first_extent() const noexcept { return m_first_extent; }
    [[nodiscard]] float second_extent() const noexcept { return m_second_extent; }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF position) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (!bounds().contains(position)) return false;
        if (m_dragging || touch::expand_hit_rect(m_splitter_rect, touch::kSplitterTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return RenderBox::hit_test_touch(result, position);
    }

    // 公共可复用分隔条绘制兼容入口（供 DockPanel 复用）
    static void paint_splitter(PaintContext& context,
                               Rect splitter_rect,
                               bool vertical,
                               bool hovered,
                               bool dragging,
                               bool draw_resting_hairline = false);

    void paint(PaintContext& context) override;

private:
    void apply_drag_pos(PointF local_pos);

    void setup_behavior();

    std::unique_ptr<ISplitViewStyle> m_style;
    bool m_vertical{false};
    float m_ratio{0.35f};
    float m_default_ratio{0.35f};
    float m_min_first{80.0f};
    float m_min_second{80.0f};
    float m_splitter_size{8.0f};
    float m_first_extent{0.0f};
    float m_second_extent{0.0f};
    Rect m_splitter_rect{};
    bool m_hovered{false};
    bool m_dragging{false};
    HorizontalDragGestureRecognizer m_h_splitter_drag;
    VerticalDragGestureRecognizer m_v_splitter_drag;
    TapGestureRecognizer m_splitter_tap{nullptr};
    std::chrono::steady_clock::time_point m_last_click_time{};
    Fn<void(float)> m_on_ratio_changed{nullptr};
    std::shared_ptr<RenderBox> m_first;
    std::shared_ptr<RenderBox> m_second;
};

struct SplitViewProps {
    bool vertical{false};
    float ratio{0.35f};
    float min_first{80.0f};
    float min_second{80.0f};
    float splitter_size{8.0f};
    Fn<void(float)> on_ratio_changed{nullptr};
    WidgetPtr first{nullptr};
    WidgetPtr second{nullptr};
    StyleFactory<ISplitViewStyle> style_factory{};
    uintptr_t style_tag{0};
};

class SplitView : public FluentMixin<SplitView, RenderSplitView> {
public:
    SplitView() = default;
    SplitView(WidgetPtr first_pane, WidgetPtr second_pane = nullptr) {
        m_props.first = std::move(first_pane);
        m_props.second = std::move(second_pane);
    }
    SplitView(std::initializer_list<WidgetPtr> items) {
        auto it = items.begin();
        if (it != items.end()) m_props.first = *it++;
        if (it != items.end()) m_props.second = *it;
    }

    KTUI_FLUENT_PROP_NOEXCEPT(SplitView, m_props.vertical, vertical, bool) ///< 是否切换为垂直方向布局
    KTUI_FLUENT_PROP_NOEXCEPT(SplitView, m_props.ratio, ratio, float) ///< 分屏比例或固定宽高比（width / height）
    KTUI_FLUENT_PROP_NOEXCEPT(SplitView, m_props.min_first, min_first, float) ///< 分屏第一栏允许缩小的最小尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(SplitView, m_props.min_second, min_second, float) ///< 分屏第二栏允许缩小的最小尺寸
    KTUI_FLUENT_PROP_NOEXCEPT(SplitView, m_props.splitter_size, splitter_size, float) ///< 分屏分割线拖拽热区宽度（逻辑像素）
    KTUI_FLUENT_PROP(SplitView, m_props.first, first, WidgetPtr) ///< 分屏容器第一栏（左侧或上方）子控件
    KTUI_FLUENT_PROP(SplitView, m_props.second, second, WidgetPtr) ///< 分屏容器第二栏（右侧或下方）子控件
    KTUI_FLUENT_PROP(SplitView, m_props.on_ratio_changed, on_ratio_changed, Fn<void(float)>) ///< 拖拽分屏线导致比例变化时触发的回调

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISplitViewStyle, ConcreteStyle>
    SplitView& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<ISplitViewStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISplitViewStyle, ConcreteStyle>
    SplitView&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISplitViewStyle, std::decay_t<ConcreteStyle>>
    SplitView& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<ISplitViewStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<ISplitViewStyle, std::decay_t<ConcreteStyle>>
    SplitView&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template <typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return (seq.fetch_add(1, std::memory_order_relaxed) << 1) | uintptr_t{1};
    }

    SplitViewProps m_props;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderSplitView>& node, Property<float>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_ratio(prop.get());
    std::weak_ptr<RenderSplitView> weak = node;
    bg.subscribe(prop, [weak, guard](float r) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_ratio(r);
        }
    });
    Property<float>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_ratio_changed([p, guard, alive](float r) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(r); }
        *guard = false;
    });
}

class SplitViewWidget : public Widget {
public:
    explicit SplitViewWidget(const SplitViewProps& desc) : m_desc(desc) {}
    explicit SplitViewWidget(SplitViewProps&& desc) noexcept : m_desc(std::move(desc)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderSplitView>(
            m_desc.vertical, m_desc.ratio, m_desc.min_first, m_desc.min_second,
            m_desc.splitter_size, m_desc.on_ratio_changed);
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        m_first_box = m_desc.first ? m_desc.first->create_render_node() : nullptr;
        m_second_box = m_desc.second ? m_desc.second->create_render_node() : nullptr;
        if (m_desc.first && m_first_box) m_desc.first->set_render_node(m_first_box);
        if (m_desc.second && m_second_box) m_desc.second->set_render_node(m_second_box);
        node->set_panes(m_first_box, m_second_box);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto sv = std::static_pointer_cast<RenderSplitView>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                sv->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            sv->set_vertical(m_desc.vertical);
            sv->set_ratio(m_desc.ratio);
            sv->set_limits(m_desc.min_first, m_desc.min_second, m_desc.splitter_size);
            sv->set_on_ratio_changed(m_desc.on_ratio_changed);
            auto sync = [](WidgetPtr& w, std::shared_ptr<RenderBox>& box) {
                if (w) {
                    if (!box) { box = w->create_render_node(); w->set_render_node(box); }
                    else { w->update_render_node(box); }
                } else {
                    box.reset();
                }
            };
            sync(m_desc.first, m_first_box);
            sync(m_desc.second, m_second_box);
            sv->set_panes(m_first_box, m_second_box);
        }
        apply_bindings(node);
    }

private:
    SplitViewProps m_desc;
    uintptr_t m_applied_style_tag{0};
    std::shared_ptr<RenderBox> m_first_box;
    std::shared_ptr<RenderBox> m_second_box;
};

inline SplitView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<SplitViewWidget>(m_props));
}
inline SplitView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<SplitViewWidget>(std::move(m_props)));
}

// 语义别名：对齐 Qt QSplitter / WPF GridSplitter，避免与 WinUI 3 侧边栏 SplitView 产生歧义
using Splitter = SplitView;

} // namespace ktui
