#pragma once

#include "breadcrumb_bar_data.hpp"
#include "breadcrumb_bar_style.hpp"
#include "../common/fluent_icons.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

// WinUI 3 BreadcrumbBar 面包屑导航渲染盒
// 支持层级点击回溯、Fluent 右箭头分隔符、末项加亮、窄宽度自动折叠前段路径至 "..." 浮层菜单，
// 以及可选的路径段同级兄弟节点下拉横跳（点击 › / ▾ 弹出 MenuFlyout）。
class RenderBreadcrumbBar : public RenderBox {
public:
    RenderBreadcrumbBar() noexcept {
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

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    void set_properties(std::vector<BreadcrumbItem> items,
                        float font_size,
                        Fn<void(size_t, const BreadcrumbItem&)> on_item_clicked,
                        Fn<void(size_t, const std::string&)> on_sibling_selected = nullptr);

    void set_items(const std::vector<BreadcrumbItem>& items) { set_items_value(items); }
    void set_items_value(const std::vector<BreadcrumbItem>& items);

    void set_font_size(float fs) {
        const float clamped = std::max(10.0f, fs);
        if (std::abs(m_font_size - clamped) > 0.001f) {
            m_font_size = clamped;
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
    static constexpr float kChevGap = 18.0f;

    struct Slot {
        bool is_ellipsis{false};
        size_t item_idx{0};
        Rect rect;
        Rect chev_rect;
    };

    [[nodiscard]] float measure_item_w(const BreadcrumbItem& item) const {
        float w = 12.0f + std::ceil(TextMeasure::measure(item.label(), m_font_size).x);
        if (!item.svg_path().empty()) w += std::clamp(m_font_size, 13.0f, 16.0f) + 6.0f;
        return w;
    }

    void rebuild_layout(float max_w, float h);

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

    TapGestureRecognizer m_tap{nullptr};
    bool m_arena_tap_active{false};

    std::vector<BreadcrumbItem> m_items;
    float m_font_size{14.0f};
    Fn<void(size_t, const BreadcrumbItem&)> m_on_item_clicked;
    Fn<void(size_t, const std::string&)> m_on_sibling_selected;

    std::vector<Slot> m_slots;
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

    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.items, items, std::vector<BreadcrumbItem>)
    KTUI_FLUENT_PROP_NOEXCEPT(BreadcrumbBar, m_props.font_size, font_size, float)
    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.on_item_clicked, on_item_clicked, Fn<void(size_t, const BreadcrumbItem&)>)
    KTUI_FLUENT_PROP(BreadcrumbBar, m_props.on_sibling_selected, on_sibling_selected, Fn<void(size_t, const std::string&)>)

    BreadcrumbBar& items(std::initializer_list<BreadcrumbItem> list) & {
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
    BreadcrumbBarProps m_props;
};

class BreadcrumbBarWidget : public Widget {
public:
    explicit BreadcrumbBarWidget(const BreadcrumbBarProps& desc) : m_desc(desc) {}
    explicit BreadcrumbBarWidget(BreadcrumbBarProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~BreadcrumbBarWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderBreadcrumbBar>();
        node->set_properties(m_desc.items, m_desc.font_size, m_desc.on_item_clicked, m_desc.on_sibling_selected);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto bb = std::static_pointer_cast<RenderBreadcrumbBar>(node)) {
            bb->set_properties(m_desc.items, m_desc.font_size, m_desc.on_item_clicked, m_desc.on_sibling_selected);
        }
        apply_bindings(node);
    }

private:
    BreadcrumbBarProps m_desc;
};

inline BreadcrumbBar::operator WidgetPtr() const& {
    return finalize_widget(make_widget<BreadcrumbBarWidget>(m_props));
}

inline BreadcrumbBar::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<BreadcrumbBarWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
