#pragma once

#include "content_dialog_data.hpp"
#include "content_dialog_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace ktui {

// ==============================================================================
// RenderContentDialog (Logic Layer)
// 职责：只负责模态焦点作用域、返回键拦截、按钮命中与结果回调
// 遮罩、投影、开关动画、文字折行与按钮绘制 100% 委托给 IContentDialogStyle！
// ==============================================================================
class RenderContentDialog : public RenderBox, public StyleHost {
public:
    RenderContentDialog(ContentDialogDesc desc,
                        Fn<void(ContentDialogResult)> on_close,
                        std::unique_ptr<IContentDialogStyle> custom_style = nullptr)
        : m_style(custom_style ? std::move(custom_style)
                               : StyleRegistry::create<IContentDialogStyle, FluentContentDialogStyle>()),
          m_on_close(std::move(on_close)) {
        m_data.title = std::move(desc.title);
        m_data.content = std::move(desc.content);
        m_data.primary_button_text = std::move(desc.primary_button_text);
        m_data.secondary_button_text = std::move(desc.secondary_button_text);
        m_data.close_button_text = std::move(desc.close_button_text);
        m_style_config.width = desc.width;
        m_style_config.directional_rim = desc.directional_rim;
        m_style_config.acrylic_grain = desc.acrylic_grain;
        if (desc.content_widget) {
            m_content_widget = std::move(desc.content_widget);
            m_content_box = m_content_widget->create_render_node();
            if (m_content_box) {
                append_child(m_content_box.get());
            }
        }
        setup_behavior();
    }

    ~RenderContentDialog() override {
        if (m_content_box && m_content_box->parent() == this) {
            remove_child(m_content_box.get());
        }
        if (Window* win = Window::active_window()) {
            win->focus_manager().pop_focus_scope(this);
        }
    }

    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IContentDialogStyle> style) {
        m_style = style ? std::move(style)
                        : StyleRegistry::create<IContentDialogStyle, FluentContentDialogStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }
    [[nodiscard]] IContentDialogStyle* style() const noexcept { return m_style.get(); }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_size();

    void perform_layout() override { set_size(compute_size()); }
    bool hit_test(HitTestResult& result, PointF local_position) override;
    bool hit_test_touch(HitTestResult& result, PointF local_position) override;
    void paint(PaintContext& ctx) override;

    void set_smoke_backdrop_bounds(Vec2 dialog_global_pos, Vec2 window_size) {
        m_dialog_global_pos = dialog_global_pos;
        m_smoke_window_size = window_size;
    }

    void request_dismiss() {
        if (!m_state.is_closing && m_on_close) m_on_close(ContentDialogResult::None);
    }

    void begin_close(Fn<void()> on_done) {
        if (m_state.is_closing) return;
        m_state.is_closing = true;
        m_on_close_anim_done = std::move(on_done);
        if (m_style) {
            m_style->on_begin_close(*this);
        } else if (m_on_close_anim_done) {
            m_on_close_anim_done();
        }
        mark_needs_paint();
    }

private:
    void setup_behavior();

    TapGestureRecognizer m_btn_tap{nullptr};
    bool m_arena_tap_active{false};

    ContentDialogData m_data;
    ContentDialogInteractiveState m_state;
    ContentDialogStyleConfig m_style_config;
    std::unique_ptr<IContentDialogStyle> m_style;
    WidgetPtr m_content_widget;
    std::shared_ptr<RenderBox> m_content_box;

    Fn<void(ContentDialogResult)> m_on_close;
    Fn<void()> m_on_close_anim_done;
    std::vector<ContentDialogButtonHit> m_buttons;
    Vec2 m_dialog_global_pos{0.0f, 0.0f};
    Vec2 m_smoke_window_size{0.0f, 0.0f};
};

// 链式 / 静态便捷弹出器 (ContentDialog("标题").content(...).style<MyStyle>().show())
struct ContentDialog {
    ContentDialogDesc desc;
    StyleFactory<IContentDialogStyle> style_factory{nullptr};

    ContentDialog() = default;
    explicit ContentDialog(std::string title) { desc.title = std::move(title); }

    KTUI_FLUENT_PROP(ContentDialog, desc.title, title, std::string) ///< 主标题文案
    KTUI_FLUENT_PROP(ContentDialog, desc.content, content, std::string) ///< 主体文本内容或自定义内容
    KTUI_FLUENT_PROP(ContentDialog, desc.content_widget, content_widget, WidgetPtr) ///< 内嵌自定义子控件树
    KTUI_FLUENT_PROP(ContentDialog, desc.content_widget, child, WidgetPtr) ///< 内嵌自定义子控件树（别名）
    KTUI_FLUENT_PROP(ContentDialog, desc.primary_button_text, primary_button_text, std::string) ///< 主确认按钮文案
    KTUI_FLUENT_PROP(ContentDialog, desc.primary_button_text, primary_button, std::string) ///< 主确认按钮文案
    KTUI_FLUENT_PROP(ContentDialog, desc.secondary_button_text, secondary_button_text, std::string) ///< 次要操作按钮文案
    KTUI_FLUENT_PROP(ContentDialog, desc.secondary_button_text, secondary_button, std::string) ///< 次要操作按钮文案
    KTUI_FLUENT_PROP(ContentDialog, desc.close_button_text, close_button_text, std::string) ///< 关闭/取消按钮文案
    KTUI_FLUENT_PROP(ContentDialog, desc.close_button_text, close_button, std::string) ///< 关闭/取消按钮文案
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.width, width, float) ///< 显式宽度（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.directional_rim, directional_rim, bool) ///< 是否开启光源方向性高光边框
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.acrylic_grain, acrylic_grain, bool) ///< 是否启用亚克力微颗粒噪点质感
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.dismiss_on_outside_click, dismiss_on_outside_click, bool) ///< 点击遮罩时关闭对话框并返回 None
    KTUI_FLUENT_PROP(ContentDialog, desc.on_result, on_result, Fn<void(ContentDialogResult)>) ///< 模态对话框点击主/次/取消按钮返回结果的回调

    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IContentDialogStyle> && std::default_initializable<ConcreteStyle>
    ContentDialog& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        style_factory = []() -> std::unique_ptr<IContentDialogStyle> {
            return std::make_unique<ConcreteStyle>();
        };
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<ConcreteStyle, IContentDialogStyle> && std::default_initializable<ConcreteStyle>
    ContentDialog&& style() && { style<ConcreteStyle>(); return std::move(*this); }

    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IContentDialogStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    ContentDialog& style(ConcreteStyle&& prototype) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        using T = std::decay_t<ConcreteStyle>;
        style_factory = [proto = T(std::forward<ConcreteStyle>(prototype))]() -> std::unique_ptr<IContentDialogStyle> {
            return std::make_unique<T>(proto);
        };
        return *this;
    }
    template <typename ConcreteStyle>
        requires std::derived_from<std::decay_t<ConcreteStyle>, IContentDialogStyle> &&
                 std::copy_constructible<std::decay_t<ConcreteStyle>>
    ContentDialog&& style(ConcreteStyle&& prototype) && { style(std::forward<ConcreteStyle>(prototype)); return std::move(*this); }

    uint64_t show() const { return show(desc, style_factory ? style_factory() : nullptr); }

    static uint64_t show(const ContentDialogDesc& desc,
                         std::unique_ptr<IContentDialogStyle> custom_style = nullptr) {
        Window* win = Window::active_window();
        if (!win || !Window::is_live_window(win) || win->is_closed()) return 0;

        auto overlay_id = std::make_shared<uint64_t>(0);
        auto on_result = desc.on_result;
        auto result_fired = std::make_shared<bool>(false);
        auto dialog_weak = std::make_shared<std::weak_ptr<RenderContentDialog>>();
        auto hide_overlay_safe = [win, overlay_id]() {
            if (*overlay_id == 0) return;
            const uint64_t id = *overlay_id;
            *overlay_id = 0;
            if (win && Window::is_live_window(win) && !win->is_closed()) {
                win->hide_overlay(id);
            } else if (Window* w = Window::active_window()) {
                w->hide_overlay(id);
            }
        };

        const Vec2 win_sz = win->size();
        ContentDialogDesc clamped_desc = desc;
        if (win_sz.x > 1.0f) {
            clamped_desc.width = std::min(clamped_desc.width, std::max(240.0f, win_sz.x - 24.0f));
        }

        auto dialog = make_render_node<RenderContentDialog>(
            clamped_desc,
            [on_result, result_fired, dialog_weak, hide_overlay_safe](ContentDialogResult res) {
                if (*result_fired) return;
                *result_fired = true;
                if (on_result) on_result(res);
                if (auto dlg = dialog_weak->lock()) {
                    dlg->begin_close(hide_overlay_safe);
                } else {
                    hide_overlay_safe();
                }
            },
            std::move(custom_style));
        *dialog_weak = dialog;

        const Vec2 dlg_sz = dialog->compute_size();
        const float gx = std::max(12.0f, std::round((win_sz.x - dlg_sz.x) * 0.5f));
        const float gy = std::max(win->titlebar_height() + 12.0f, std::round((win_sz.y - dlg_sz.y) * 0.5f));
        dialog->set_smoke_backdrop_bounds(Vec2{gx, gy}, win_sz);

        OverlayEntry entry;
        entry.content = dialog;
        entry.global_pos = Vec2{gx, gy};
        entry.size = dlg_sz;
        entry.dismiss_on_outside_click = desc.dismiss_on_outside_click;
        if (desc.dismiss_on_outside_click) {
            entry.on_request_dismiss = [dialog]() {
                dialog->request_dismiss();
                return true;
            };
        }
        entry.is_modal = true;
        entry.center_in_viewport = true;
        entry.barrier_color = Color::transparent();
        auto raw_dlg = dialog.get();
        entry.on_dismiss = [win, on_result, result_fired, raw_dlg]() {
            if (win && Window::is_live_window(win) && !win->is_closed()) {
                win->focus_manager().pop_focus_scope(raw_dlg);
            } else if (Window* w = Window::active_window()) {
                w->focus_manager().pop_focus_scope(raw_dlg);
            }
            if (!*result_fired && on_result) {
                *result_fired = true;
                on_result(ContentDialogResult::None);
            }
        };

        *overlay_id = win->show_overlay(std::move(entry));
        if (*overlay_id == 0) return 0;
        win->focus_manager().push_focus_scope(raw_dlg, true);
        return *overlay_id;
    }
};

} // namespace ktui
