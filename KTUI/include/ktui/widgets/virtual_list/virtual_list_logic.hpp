#pragma once

#include "virtual_list_data.hpp"
#include "virtual_list_style.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// 高性能视口虚拟化列表渲染盒 (RenderVirtualList)
// 仅在可见视口 [scroll_offset - overscan, scroll_offset + viewport_h + overscan] 内按需实例化、排版与绘制子项，
// 100,000+ 行数据依然保持 O(1) 内存与 120 FPS 恒定帧率，完整复用 SmoothScrollPhysics 与 WinUI 3 滚动条。
class RenderVirtualList : public RenderBox {
public:
    RenderVirtualList() noexcept {
        setup_behavior();
    }

    ~RenderVirtualList() override {
        clear_pool();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(size_t item_count,
                        float item_height,
                        float width,
                        float height,
                        size_t overscan,
                        Fn<WidgetPtr(size_t)> item_builder);

    [[nodiscard]] size_t item_count() const noexcept { return m_item_count; }
    [[nodiscard]] size_t rendered_item_count() const noexcept { return m_pool.size(); }
    [[nodiscard]] size_t first_visible_index() const noexcept { return m_first_visible; }
    [[nodiscard]] size_t last_visible_index() const noexcept { return m_last_visible; }
    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_scroll.max_scroll(); }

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

    void scroll_to(float offset) { m_scroll.scroll_to(offset); }
    void scroll_by(float delta_px) { m_scroll.scroll_by(delta_px); }

    void perform_layout() override;

    bool hit_test(HitTestResult& result, PointF position) override;

    bool hit_test_touch(HitTestResult& result, PointF position) override;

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

private:
    RenderBox* find_in_pool(size_t idx) const noexcept {
        for (const auto& kv : m_pool) {
            if (kv.first == idx) return kv.second.get();
        }
        return nullptr;
    }

    void clear_pool();

    void sync_visible_window();

    void setup_behavior();

    size_t m_item_count{0};
    float m_item_height{36.0f};
    float m_width{0.0f};
    float m_height{300.0f};
    size_t m_overscan{3};
    Fn<WidgetPtr(size_t)> m_item_builder;

    ScrollableController m_scroll;
    std::vector<std::pair<size_t, std::shared_ptr<RenderBox>>> m_pool;
    size_t m_first_visible{0};
    size_t m_last_visible{0};

    float m_last_synced_offset{0.0f};
    bool m_edge_feather{true};
    float m_feather_size{20.0f};
    bool m_scroll_hairline{false};
    float m_hairline_fade_range{18.0f};
};

struct VirtualListProps {
    size_t item_count{0};
    float item_height{36.0f};
    float width{0.0f};
    float height{300.0f};
    size_t overscan{3};
    Fn<WidgetPtr(size_t)> item_builder{nullptr};
    bool rubber_band_overscroll{true};
    bool edge_feather{true};
    float feather_size{20.0f};
    bool scroll_hairline{false};
    float hairline_fade_range{18.0f};
};

// SwiftUI / Flutter 风格流式链式虚拟化列表 VirtualList
class VirtualList : public FluentMixin<VirtualList, RenderVirtualList> {
public:
    VirtualList() = default;
    explicit VirtualList(size_t item_count) noexcept { m_props.item_count = item_count; }

    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.item_count, item_count, size_t)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.item_height, item_height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.height, height, float)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.overscan, overscan, size_t)
    KTUI_FLUENT_PROP(VirtualList, m_props.item_builder, item_builder, Fn<WidgetPtr(size_t)>)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.rubber_band_overscroll, rubber_band_overscroll, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.edge_feather, edge_feather, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.feather_size, feather_size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.scroll_hairline, scroll_hairline, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.hairline_fade_range, hairline_fade_range, float)

    VirtualList& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; }
    VirtualList&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    VirtualList& rubber_band(bool enabled) & noexcept {
        m_props.rubber_band_overscroll = enabled;
        return *this;
    }
    VirtualList&& rubber_band(bool enabled) && noexcept {
        m_props.rubber_band_overscroll = enabled;
        return std::move(*this);
    }

    VirtualList& feather(bool enabled, float size = 28.0f) & noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    VirtualList&& feather(bool enabled, float size = 28.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    VirtualListProps m_props;
};

class VirtualListWidget : public Widget {
public:
    explicit VirtualListWidget(const VirtualListProps& desc) : m_desc(desc) {}
    explicit VirtualListWidget(VirtualListProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~VirtualListWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderVirtualList>();
        node->set_properties(m_desc.item_count, m_desc.item_height, m_desc.width, m_desc.height, m_desc.overscan, m_desc.item_builder);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        node->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderVirtualList>(node)) {
            n->set_properties(m_desc.item_count, m_desc.item_height, m_desc.width, m_desc.height, m_desc.overscan, m_desc.item_builder);
            n->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
            n->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
            n->set_scroll_hairline(m_desc.scroll_hairline, m_desc.hairline_fade_range);
        }
        apply_bindings(node);
    }

private:
    VirtualListProps m_desc;
};

inline VirtualList::operator WidgetPtr() const& {
    return finalize_widget(make_widget<VirtualListWidget>(m_props));
}
inline VirtualList::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<VirtualListWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
