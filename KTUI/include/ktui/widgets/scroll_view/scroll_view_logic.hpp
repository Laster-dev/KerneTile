#pragma once

#include "scroll_view_data.hpp"
#include "scroll_view_style.hpp"
#include "../scroll/scrollable_controller.hpp"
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

// 通用垂直滚动容器渲染盒 (RenderScrollView)
// 内置 Chromium / Edge Impulse 平滑滚动算法 + WinUI 3 像素级对齐自动展开滚动条
class RenderScrollView : public RenderBox, public StyleHost {
public:
    RenderScrollView() noexcept {
        setup_behavior();
    }

    ~RenderScrollView() override = default;

    // StyleHost 接口
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    // 样式注入接口
    void set_style(std::unique_ptr<IScrollViewStyle> style) {
        m_style = std::move(style);
        mark_needs_paint();
    }
    void reset_style() { set_style(nullptr); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_scroll.max_scroll(); }
    [[nodiscard]] float content_height() const noexcept { return m_content_height; }
    [[nodiscard]] float scroll_offset_x() const noexcept { return m_hscroll.offset(); }
    [[nodiscard]] float max_scroll_x() const noexcept { return m_hscroll.max_scroll(); }
    [[nodiscard]] float content_width() const noexcept { return m_content_width; }
    [[nodiscard]] bool horizontal_scroll_enabled() const noexcept { return m_horizontal_scroll; }
    void set_horizontal_scroll(bool enabled) noexcept {
        if (m_horizontal_scroll != enabled) {
            m_horizontal_scroll = enabled;
            if (!enabled) m_hscroll.jump_to(0.0f);
            mark_needs_layout();
        }
    }
    [[nodiscard]] ScrollBarLayoutMode scrollbar_layout_mode() const noexcept { return m_scrollbar_mode; }
    void set_scrollbar_layout_mode(ScrollBarLayoutMode mode) noexcept {
        if (m_scrollbar_mode != mode) {
            m_scrollbar_mode = mode;
            mark_needs_layout();
        }
    }
    [[nodiscard]] bool reserves_scrollbar_space() const noexcept {
        return m_scrollbar_mode == ScrollBarLayoutMode::ReserveSpace;
    }
    [[nodiscard]] const WinUIScrollBar& scrollbar() const noexcept { return m_scroll.scrollbar(); }

    void set_rubber_band_enabled(bool enabled) noexcept {
        m_scroll.set_rubber_band_enabled(enabled);
        m_hscroll.set_rubber_band_enabled(enabled);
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

    bool try_direct_cpu_scroll_repaint(
        kernetile::KerneTileRenderer* renderer,
        uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
        float render_scale, bool pixel_snapping,
        Vec2 world_origin_logical,
        const Rect& clip_px,
        std::span<const kernetile::core::UiPrimitive> backdrop_prims,
        uint32_t& out_dirty_x, uint32_t& out_dirty_y,
        uint32_t& out_dirty_w, uint32_t& out_dirty_h) override;

    void set_on_scroll(Fn<void(float, float)> cb) {
        m_on_scroll = std::move(cb);
    }

private:
    IScrollViewStyle& active_style() const;
    void setup_behavior();

    float m_width{0.0f};
    float m_height{0.0f};
    float m_max_height{0.0f};
    float m_content_height{0.0f};
    float m_content_width{0.0f};
    bool m_horizontal_scroll{false};
    ScrollBarLayoutMode m_scrollbar_mode{ScrollBarLayoutMode::Overlay};
    float m_reserved_right{0.0f};
    float m_reserved_bottom{0.0f};
    std::shared_ptr<RenderBox> m_child_box;
    ScrollableController m_scroll;
    SmoothScrollPhysics m_hscroll;
    WinUIScrollBar m_hbar;
    bool m_edge_feather{true};
    float m_feather_size{20.0f};
    Fn<void(float, float)> m_on_scroll;
    int32_t m_last_paint_phys_x{0};
    int32_t m_last_paint_phys_y{0};
    float m_last_paint_scale{0.0f};
    float m_last_paint_reserved_right{-1.0f};
    float m_last_paint_reserved_bottom{-1.0f};
    float m_last_paint_content_w{0.0f};
    float m_last_paint_content_h{0.0f};
    Vec2 m_last_paint_vp_size{0.0f, 0.0f};
    bool m_has_last_paint_pos{false};

    // 滚动位图搬移(Scroll-Blit)仅在连续两帧的视口/滚动条占位/内容尺寸完全不变时才安全：
    // 折叠动画收缩内容或滚动条 gutter 消失时 set_max_scroll 会立即钳制滚动偏移，
    // 此时画面并非纯平移，必须回退到脏瓦片完整重绘，避免旧宽度/旧位置像素残留。
    [[nodiscard]] bool layout_stable_for_scroll_blit(float rs) const noexcept {
        return m_has_last_paint_pos &&
               std::abs(m_last_paint_scale - rs) < 0.001f &&
               std::abs(m_last_paint_reserved_right - m_reserved_right) < 0.01f &&
               std::abs(m_last_paint_reserved_bottom - m_reserved_bottom) < 0.01f &&
               std::abs(m_last_paint_content_w - m_content_width) < 0.5f &&
               std::abs(m_last_paint_content_h - m_content_height) < 0.5f &&
               std::abs(m_last_paint_vp_size.x - size().x) < 0.01f &&
               std::abs(m_last_paint_vp_size.y - size().y) < 0.01f;
    }
    void record_paint_layout_state(float rs) noexcept {
        m_last_paint_scale = rs;
        m_last_paint_reserved_right = m_reserved_right;
        m_last_paint_reserved_bottom = m_reserved_bottom;
        m_last_paint_content_w = m_content_width;
        m_last_paint_content_h = m_content_height;
        m_last_paint_vp_size = size();
        m_has_last_paint_pos = true;
    }

    [[nodiscard]] Rect hscroll_viewport() const noexcept;

    mutable std::unique_ptr<IScrollViewStyle> m_style;
};

struct ScrollViewProps {
    float width{0.0f};
    float height{0.0f};
    float max_height{0.0f};
    bool horizontal_scroll{false};
    ScrollBarLayoutMode scrollbar_mode{ScrollBarLayoutMode::Overlay};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    Fn<void(float, float)> on_scroll{nullptr};
    WidgetPtr child{nullptr};
    std::function<std::unique_ptr<IScrollViewStyle>()> style_factory{nullptr};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式滚动容器 (ScrollView)
class ScrollView : public FluentMixin<ScrollView, RenderScrollView> {
public:
    ScrollView() = default;
    explicit ScrollView(WidgetPtr child) { m_props.child = std::move(child); }
    ScrollView(std::initializer_list<WidgetPtr> items) {
        if (items.size() > 0) m_props.child = *items.begin();
    }

    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.max_height, max_height, float) ///< 最大高度约束（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.horizontal_scroll, horizontal_scroll, bool) ///< 是否启用平滑横向滚动
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.scrollbar_mode, scrollbar_layout_mode, ScrollBarLayoutMode) ///< 滚动条布局模式（Overlay 悬浮 / ReserveSpace 占用独立空间）
    ScrollView& overlay_scrollbar(bool overlay) & noexcept { ///< 设置滚动条是否悬浮于内容之上（false 表示占用独立空间）
        m_props.scrollbar_mode = overlay ? ScrollBarLayoutMode::Overlay : ScrollBarLayoutMode::ReserveSpace;
        return *this;
    }
    ScrollView&& overlay_scrollbar(bool overlay) && noexcept {
        m_props.scrollbar_mode = overlay ? ScrollBarLayoutMode::Overlay : ScrollBarLayoutMode::ReserveSpace;
        return std::move(*this);
    }
    ScrollView& reserve_scrollbar_space(bool reserve) & noexcept { ///< 设置滚动条是否占用独立空间（true 占位不遮挡内容，false 悬浮）
        m_props.scrollbar_mode = reserve ? ScrollBarLayoutMode::ReserveSpace : ScrollBarLayoutMode::Overlay;
        return *this;
    }
    ScrollView&& reserve_scrollbar_space(bool reserve) && noexcept {
        m_props.scrollbar_mode = reserve ? ScrollBarLayoutMode::ReserveSpace : ScrollBarLayoutMode::Overlay;
        return std::move(*this);
    }
    KTUI_FLUENT_PROP(ScrollView, m_props.child, child, WidgetPtr) ///< 嵌套的单个子控件
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.rubber_band_overscroll, rubber_band_overscroll, bool) ///< 滚动越界时是否启用物理橡皮筋回弹
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.edge_feather, edge_feather, bool) ///< 是否在滚动视口边缘启用柔和渐隐羽化
    KTUI_FLUENT_PROP_NOEXCEPT(ScrollView, m_props.feather_size, feather_size, float) ///< 滚动边缘羽化区域高度/宽度（逻辑像素）
    KTUI_FLUENT_PROP(ScrollView, m_props.on_scroll, on_scroll, Fn<void(float, float)>) ///< 滚动偏移量发生变化时触发的回调

    ScrollView& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    ScrollView&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    ScrollView& rubber_band(bool enabled) & noexcept { ///< 开启/关闭滚动越界橡皮筋回弹
        m_props.rubber_band_overscroll = enabled;
        return *this;
    }
    ScrollView&& rubber_band(bool enabled) && noexcept {
        m_props.rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    ScrollView& feather(bool enabled, float size = 28.0f) & noexcept { ///< 开启/关闭滚动边缘羽化效果及尺寸
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    ScrollView&& feather(bool enabled, float size = 28.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    // 控件级样式覆盖
    template<typename StyleT>
    ScrollView& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        static_assert(std::is_base_of_v<IScrollViewStyle, StyleT>, "StyleT must derive from IScrollViewStyle");
        m_props.style_factory = []() -> std::unique_ptr<IScrollViewStyle> { return std::make_unique<StyleT>(); };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }
    template<typename StyleT>
    ScrollView&& style() && { style<StyleT>(); return std::move(*this); }

    template<typename StyleT, typename = std::enable_if_t<std::is_base_of_v<IScrollViewStyle, std::decay_t<StyleT>>>>
    ScrollView& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared]() -> std::unique_ptr<IScrollViewStyle> { return shared->clone(); };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template<typename StyleT, typename = std::enable_if_t<std::is_base_of_v<IScrollViewStyle, std::decay_t<StyleT>>>>
    ScrollView&& style(StyleT&& proto) && { style(std::forward<StyleT>(proto)); return std::move(*this); }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char tag = 0;
        return reinterpret_cast<uintptr_t>(&tag);
    }
    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> seq{1};
        return seq.fetch_add(1, std::memory_order_relaxed) | (uintptr_t{1} << (sizeof(uintptr_t) * 8 - 1));
    }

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
        node->set_horizontal_scroll(m_desc.horizontal_scroll);
        node->set_scrollbar_layout_mode(m_desc.scrollbar_mode);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_on_scroll(m_desc.on_scroll);
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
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
            sv->set_horizontal_scroll(m_desc.horizontal_scroll);
            sv->set_scrollbar_layout_mode(m_desc.scrollbar_mode);
            sv->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
            sv->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
            sv->set_on_scroll(m_desc.on_scroll);
            if (m_desc.style_tag != m_applied_style_tag) {
                sv->set_style(m_desc.style_factory ? m_desc.style_factory() : nullptr);
                m_applied_style_tag = m_desc.style_tag;
            }
            reconcile_single_child(
                m_desc.child, *sv,
                [](const RenderScrollView& n) -> const std::shared_ptr<RenderBox>& { return n.child_box(); },
                [](RenderScrollView& n, std::shared_ptr<RenderBox> c) { n.set_child_box(std::move(c)); });
        }
        apply_bindings(node);
    }

private:
    ScrollViewProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline ScrollView::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ScrollViewWidget>(m_props));
}
inline ScrollView::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ScrollViewWidget>(std::move(m_props)));
}
} // namespace ktui
