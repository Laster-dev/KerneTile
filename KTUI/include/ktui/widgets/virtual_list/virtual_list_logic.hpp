#pragma once

#include "virtual_list_data.hpp"
#include "virtual_list_style.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/binding/observable_list.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace ktui {

// ==============================================================================
// RenderVirtualList (Logic Layer)
// 职责：视口虚拟化节点池管理、滚动物理与命中测试
// 容器外观、边框与裁剪区 100% 委托给可插拔的 IVirtualListStyle！
// ==============================================================================
class RenderVirtualList : public RenderBox {
public:
    RenderVirtualList()
        : m_style(StyleRegistry::create<IVirtualListStyle, FluentVirtualListStyle>()) {
        setup_behavior();
    }

    ~RenderVirtualList() override {
        detach_list_binding();
        clear_pool();
    }

    void on_unmounted() override {
        detach_list_binding();
        RenderBox::on_unmounted();
    }

    // 响应 ObservableList<T> 增删改局部 Diff，按需增量刷新可视节点池
    void apply_list_change(const ListChangeEvent& ev, size_t new_count);

    // 挂载列表退订器（析构或卸载时自动清理）
    void set_list_unsub(Fn<void()> unsub) {
        detach_list_binding();
        m_list_unsub = std::move(unsub);
    }

    void set_style(std::unique_ptr<IVirtualListStyle> style, uintptr_t tag = 0) {
        if (!style) {
            style = StyleRegistry::create<IVirtualListStyle, FluentVirtualListStyle>();
            tag = 0;
        }
        m_style = std::move(style);
        m_style_tag = tag;
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IVirtualListStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] uintptr_t style_tag() const noexcept { return m_style_tag; }

    template <typename T>
    [[nodiscard]] static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    [[nodiscard]] static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(size_t item_count,
                        float item_height,
                        float width,
                        float height,
                        size_t overscan,
                        Fn<WidgetPtr(size_t)> item_builder);

    [[nodiscard]] size_t item_count() const noexcept { return m_data.item_count; }
    [[nodiscard]] size_t rendered_item_count() const noexcept { return m_pool.size(); }
    [[nodiscard]] size_t first_visible_index() const noexcept { return m_first_visible; }
    [[nodiscard]] size_t last_visible_index() const noexcept { return m_last_visible; }
    [[nodiscard]] float scroll_offset() const noexcept { return m_scroll.offset(); }
    [[nodiscard]] float max_scroll() const noexcept { return m_scroll.max_scroll(); }

    void set_rubber_band_enabled(bool enabled) noexcept { m_scroll.set_rubber_band_enabled(enabled); }
    [[nodiscard]] bool is_rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }
    [[nodiscard]] bool rubber_band_enabled() const noexcept { return m_scroll.is_rubber_band_enabled(); }

    void set_edge_feather(bool enabled, float feather_px = 28.0f) noexcept {
        const float f = std::max(0.0f, feather_px);
        if (m_style_config.edge_feather != enabled || std::abs(m_style_config.feather_size - f) > 0.01f) {
            m_style_config.edge_feather = enabled;
            m_style_config.feather_size = f;
            mark_needs_paint();
        }
    }
    void set_edge_feather_enabled(bool enabled) noexcept { set_edge_feather(enabled, m_style_config.feather_size); }
    void set_feather_size(float feather_px) noexcept { set_edge_feather(m_style_config.edge_feather, feather_px); }
    [[nodiscard]] bool edge_feather_enabled() const noexcept { return m_style_config.edge_feather; }
    [[nodiscard]] float feather_size() const noexcept { return m_style_config.feather_size; }

    void scroll_to(float offset) { m_scroll.scroll_to(offset); }
    void scroll_by(float delta_px) { m_scroll.scroll_by(delta_px); }
    void scroll_to_index(size_t index) {
        if (m_data.item_count == 0) return;
        const size_t clamped = std::min(index, m_data.item_count - 1);
        m_scroll.scroll_to(static_cast<float>(clamped) * m_style_config.item_height);
    }

    void perform_layout() override;
    bool hit_test(HitTestResult& result, PointF position) override;
    bool hit_test_touch(HitTestResult& result, PointF position) override;
    void paint(PaintContext& ctx) override;

private:
    struct PoolEntry {
        size_t index{0};
        std::shared_ptr<RenderBox> node;
        WidgetPtr widget;
    };

    RenderBox* find_in_pool(size_t idx) const noexcept {
        for (const auto& entry : m_pool) {
            if (entry.index == idx) return entry.node.get();
        }
        return nullptr;
    }

    void detach_list_binding() {
        if (m_list_unsub) {
            auto fn = std::move(m_list_unsub);
            m_list_unsub = nullptr;
            fn();
        }
    }

    void clear_pool();
    void sync_visible_window();
    void setup_behavior();

    VirtualListData m_data;
    VirtualListStyleConfig m_style_config;
    std::unique_ptr<IVirtualListStyle> m_style;
    uintptr_t m_style_tag{0};
    Fn<void()> m_list_unsub{nullptr};

    ScrollableController m_scroll;
    std::vector<PoolEntry> m_pool;
    bool m_pool_dirty{false};
    size_t m_first_visible{0};
    size_t m_last_visible{0};
    float m_last_synced_offset{0.0f};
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

    StyleFactory<IVirtualListStyle> style_factory{nullptr};
    uintptr_t style_tag{0};
    Fn<void(const std::shared_ptr<RenderVirtualList>&)> list_binder{nullptr};
};

class VirtualList : public FluentMixin<VirtualList, RenderVirtualList> {
public:
    VirtualList() = default;
    explicit VirtualList(size_t item_count) noexcept { m_props.item_count = item_count; }

    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.item_count, item_count, size_t) ///< 虚拟化列表总数据行数
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.item_height, item_height, float) ///< 单行或单个下拉选项的固定高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.height, height, float) ///< 显式高度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.overscan, overscan, size_t) ///< 虚拟列表在可视区上下额外预挂载的缓冲行数
    KTUI_FLUENT_PROP(VirtualList, m_props.item_builder, item_builder, Fn<WidgetPtr(size_t)>) ///< 按行索引按需构建虚拟化列表项的回调
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.rubber_band_overscroll, rubber_band_overscroll, bool) ///< 滚动越界时是否启用物理橡皮筋回弹
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.edge_feather, edge_feather, bool) ///< 是否在滚动视口边缘启用柔和渐隐羽化
    KTUI_FLUENT_PROP_NOEXCEPT(VirtualList, m_props.feather_size, feather_size, float) ///< 滚动边缘羽化区域高度/宽度（逻辑像素）

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IVirtualListStyle> && std::default_initializable<ConcreteStyle>
    VirtualList& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IVirtualListStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = RenderVirtualList::style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IVirtualListStyle> && std::default_initializable<ConcreteStyle>
    VirtualList&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IVirtualListStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    VirtualList& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        m_props.style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IVirtualListStyle> {
            return std::make_unique<T>(proto);
        };
        m_props.style_tag = RenderVirtualList::next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IVirtualListStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    VirtualList&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    VirtualList& size(float w, float h) & noexcept { m_props.width = w; m_props.height = h; return *this; } ///< 同时设置控件宽高或预设尺寸规格
    VirtualList&& size(float w, float h) && noexcept { m_props.width = w; m_props.height = h; return std::move(*this); }

    VirtualList& rubber_band(bool enabled) & noexcept { m_props.rubber_band_overscroll = enabled; return *this; } ///< 开启/关闭滚动越界橡皮筋回弹
    VirtualList&& rubber_band(bool enabled) && noexcept { m_props.rubber_band_overscroll = enabled; return std::move(*this); }

    VirtualList& feather(bool enabled, float size = 28.0f) & noexcept { ///< 开启/关闭滚动边缘羽化效果及尺寸
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return *this;
    }
    VirtualList&& feather(bool enabled, float size = 28.0f) && noexcept {
        m_props.edge_feather = enabled;
        m_props.feather_size = size;
        return std::move(*this);
    }

    // 绑定 ObservableList<T> 实现增删改局部 Diff 自动刷新虚拟列表行
    template <typename T>
    VirtualList& bind_items(ObservableList<T>& list, std::type_identity_t<Fn<WidgetPtr(size_t, const T&)>> builder) & { ///< 绑定 ObservableList<T> 实现增删改局部 Diff 刷新
        ObservableList<T>* raw = &list;
        auto list_alive = list.alive_token();
        m_props.item_count = list.size();
        m_props.item_builder = [raw, list_alive, builder](size_t idx) -> WidgetPtr {
            auto g = list_alive.lock();
            if (!g || !*g || idx >= raw->size()) return nullptr;
            return builder(idx, (*raw)[idx]);
        };
        m_props.list_binder = [raw, list_alive](const std::shared_ptr<RenderVirtualList>& node) {
            auto g = list_alive.lock();
            if (!g || !*g) return;
            std::weak_ptr<RenderVirtualList> weak_node = node;
            const uint64_t sid = raw->subscribe([weak_node, raw, list_alive](const ListChangeEvent& ev) {
                auto lg = list_alive.lock();
                auto n = weak_node.lock();
                if (lg && *lg && n) {
                    n->apply_list_change(ev, raw->size());
                }
            });
            node->set_list_unsub([raw, list_alive, sid]() {
                if (auto lg = list_alive.lock(); lg && *lg) {
                    raw->unsubscribe(sid);
                }
            });
        };
        return *this;
    }
    template <typename T>
    VirtualList&& bind_items(ObservableList<T>& list, std::type_identity_t<Fn<WidgetPtr(size_t, const T&)>> builder) && {
        bind_items(list, std::move(builder));
        return std::move(*this);
    }

    // 绑定引用计数托管的 ListState<T>（推荐用于页面局部列表状态）
    template <typename T>
    VirtualList& bind_items(ListState<T> state, std::type_identity_t<Fn<WidgetPtr(size_t, const T&)>> builder) & { ///< 绑定 ListState<T> 实现生命周期安全的局部 Diff 刷新
        auto shared_list = state.shared();
        m_props.item_count = shared_list->size();
        m_props.item_builder = [shared_list, builder](size_t idx) -> WidgetPtr {
            if (!shared_list || idx >= shared_list->size()) return nullptr;
            return builder(idx, (*shared_list)[idx]);
        };
        m_props.list_binder = [shared_list](const std::shared_ptr<RenderVirtualList>& node) {
            if (!shared_list) return;
            std::weak_ptr<RenderVirtualList> weak_node = node;
            const uint64_t sid = shared_list->subscribe([weak_node, shared_list](const ListChangeEvent& ev) {
                if (auto n = weak_node.lock()) {
                    n->apply_list_change(ev, shared_list->size());
                }
            });
            node->set_list_unsub([shared_list, sid]() {
                if (shared_list) shared_list->unsubscribe(sid);
            });
        };
        return *this;
    }
    template <typename T>
    VirtualList&& bind_items(ListState<T> state, std::type_identity_t<Fn<WidgetPtr(size_t, const T&)>> builder) && {
        bind_items(std::move(state), std::move(builder));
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
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory(), m_desc.style_tag);
        }
        node->set_properties(m_desc.item_count, m_desc.item_height, m_desc.width, m_desc.height, m_desc.overscan, m_desc.item_builder);
        node->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
        node->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
        if (m_desc.list_binder) {
            m_desc.list_binder(node);
        }
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderVirtualList>(node)) {
            if (m_desc.style_factory && n->style_tag() != m_desc.style_tag) {
                n->set_style(m_desc.style_factory(), m_desc.style_tag);
            }
            n->set_properties(m_desc.item_count, m_desc.item_height, m_desc.width, m_desc.height, m_desc.overscan, m_desc.item_builder);
            n->set_rubber_band_enabled(m_desc.rubber_band_overscroll);
            n->set_edge_feather(m_desc.edge_feather, m_desc.feather_size);
            if (m_desc.list_binder) {
                m_desc.list_binder(n);
            }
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
