#pragma once

#include "breadcrumb_bar_data.hpp"
#include "breadcrumb_bar_style.hpp"
#include "../menu_flyout/menu_flyout_logic.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 BreadcrumbBar 面包屑导航渲染盒 (Logic Layer)
// 专注路径回溯点击、折叠菜单与同级兄弟下拉弹窗交互；测量排版与绘制完全委托给 IBreadcrumbBarStyle
class RenderBreadcrumbBar : public RenderBox {
public:
    RenderBreadcrumbBar() noexcept
        : m_style(StyleRegistry::create<IBreadcrumbBarStyle, FluentBreadcrumbBarStyle>()) {
        is_focusable = true;
        setup_behavior();
    }

    ~RenderBreadcrumbBar() override {
        invalidate_alive_token();
        m_popup.close();
    }

    void on_unmounted() override {
        m_popup.close();
        RenderBox::on_unmounted();
    }

    void set_style(std::unique_ptr<IBreadcrumbBarStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IBreadcrumbBarStyle, FluentBreadcrumbBarStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IBreadcrumbBarStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<BreadcrumbItem> items,
                        float font_size,
                        Fn<void(size_t, const BreadcrumbItem&)> on_item_clicked,
                        Fn<void(size_t, const std::string&)> on_sibling_selected = nullptr);

    void set_items(const std::vector<BreadcrumbItem>& items) { set_items_value(items); }
    void set_items_value(const std::vector<BreadcrumbItem>& items);

    void set_font_size(float fs) {
        const float clamped = std::max(10.0f, fs);
        if (std::abs(m_style_config.font_size - clamped) > 0.001f) {
            m_style_config.font_size = clamped;
            mark_needs_layout();
        }
    }

    [[nodiscard]] const std::vector<BreadcrumbItem>& items() const noexcept { return m_items; }
    [[nodiscard]] size_t collapsed_count() const noexcept { return m_collapsed_count; }

    [[nodiscard]] std::string full_path(const std::string& sep = "/") const {
        std::string out;
        for (size_t i = 0; i < m_items.size(); ++i) {
            if (i > 0) out += sep;
            out += m_items[i].label();
        }
        return out;
    }

    void perform_layout() override;

    void paint(PaintContext& ctx) override;

private:
    void open_collapsed_menu(const Rect& ell_rect);

    void open_sibling_menu(size_t item_idx, const Rect& anchor);

    void hit_test_slot(PointF p, int& out_slot, bool& out_chev) const noexcept;

    bool hit_test_touch(HitTestResult& result, PointF position) override {
        if (touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(position)) {
            result.add(this, position);
            return true;
        }
        return false;
    }

    void setup_behavior();

    std::unique_ptr<IBreadcrumbBarStyle> m_style;
    BreadcrumbBarStyleConfig m_style_config{};
    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::vector<BreadcrumbItem> m_items;
    Fn<void(size_t, const BreadcrumbItem&)> m_on_item_clicked;
    Fn<void(size_t, const std::string&)> m_on_sibling_selected;

    std::vector<BreadcrumbSlot> m_slots;
    size_t m_collapsed_count{0};
    int m_hovered_slot{-1};
    bool m_hovered_chev{false};
    int m_pressed_slot{-1};
    bool m_pressed_chev{false};
    PopupHandle m_popup;
};

struct BreadcrumbBarProps {
    std::vector<BreadcrumbItem> items{};
    float font_size{14.0f};
    Fn<void(size_t, const BreadcrumbItem&)> on_item_clicked{nullptr};
    Fn<void(size_t, const std::string&)> on_sibling_selected{nullptr};
    StyleFactory<IBreadcrumbBarStyle> style_factory{};
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 BreadcrumbBar
class BreadcrumbBar : public FluentMixin<BreadcrumbBar, RenderBreadcrumbBar> {
public:
    BreadcrumbBar() = default;
    BreadcrumbBar(std::initializer_list<BreadcrumbItem> list) {
        m_props.items.assign(list.begin(), list.end());
    }
    explicit BreadcrumbBar(std::vector<BreadcrumbItem> list) {
        m_props.items = std::move(list);
    }

    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.items, items, std::vector<BreadcrumbItem>) ///< 下拉选项、菜单项或子卡片集合
    KTUI_FLUENT_PROP_NOEXCEPT(BreadcrumbBar, m_props.font_size, font_size, float) ///< 文本字号（逻辑像素）
    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.on_item_clicked, on_item_clicked, Fn<void(size_t, const BreadcrumbItem&)>) ///< 点击路径节点或列表项时触发的回调
    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.on_sibling_selected, on_sibling_selected, Fn<void(size_t, const std::string&)>) ///< 从面包屑下拉选择同级目录时触发的回调

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IBreadcrumbBarStyle, ConcreteStyle>
    BreadcrumbBar& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IBreadcrumbBarStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        m_props.style_tag = style_type_tag<ConcreteStyle>();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IBreadcrumbBarStyle, ConcreteStyle>
    BreadcrumbBar&& style() && {
        style<ConcreteStyle>();
        return std::move(*this);
    }

    template <typename ConcreteStyle>
        requires std::is_base_of_v<IBreadcrumbBarStyle, std::decay_t<ConcreteStyle>>
    BreadcrumbBar& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        auto proto = std::make_shared<T>(std::forward<ConcreteStyle>(prototype));
        m_props.style_factory = [proto]() -> std::unique_ptr<IBreadcrumbBarStyle> {
            return std::make_unique<T>(*proto);
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::is_base_of_v<IBreadcrumbBarStyle, std::decay_t<ConcreteStyle>>
    BreadcrumbBar&& style(ConcreteStyle&& prototype) && {
        style(std::forward<ConcreteStyle>(prototype));
        return std::move(*this);
    }

    BreadcrumbBar& items(std::initializer_list<BreadcrumbItem> list) & { ///< 设置子项/下拉选项/菜单项列表
        m_props.items.assign(list.begin(), list.end());
        return *this;
    }
    BreadcrumbBar&& items(std::initializer_list<BreadcrumbItem> list) && {
        m_props.items.assign(list.begin(), list.end());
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

    BreadcrumbBarProps m_props;
};

class BreadcrumbBarWidget : public Widget {
public:
    explicit BreadcrumbBarWidget(const BreadcrumbBarProps& desc) : m_desc(desc) {}
    explicit BreadcrumbBarWidget(BreadcrumbBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~BreadcrumbBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderBreadcrumbBar>();
        if (m_desc.style_factory) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
        node->set_properties(m_desc.items, m_desc.font_size, m_desc.on_item_clicked, m_desc.on_sibling_selected);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto bb = std::static_pointer_cast<RenderBreadcrumbBar>(node)) {
            if (m_desc.style_factory && m_applied_style_tag != m_desc.style_tag) {
                bb->set_style(m_desc.style_factory());
                m_applied_style_tag = m_desc.style_tag;
            }
            bb->set_properties(m_desc.items, m_desc.font_size, m_desc.on_item_clicked, m_desc.on_sibling_selected);
        }
        apply_bindings(node);
    }

private:
    BreadcrumbBarProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline BreadcrumbBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<BreadcrumbBarWidget>(m_props));
}

inline BreadcrumbBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<BreadcrumbBarWidget>(std::move(m_props)));
}

} // namespace ktui
