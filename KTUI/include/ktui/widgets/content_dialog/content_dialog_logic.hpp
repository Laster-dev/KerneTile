#pragma once

#include "content_dialog_data.hpp"
#include "content_dialog_style.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// WinUI 3 模态对话框浮层渲染盒 (RenderContentDialog)
class RenderContentDialog : public RenderBox {
public:
    RenderContentDialog(ContentDialogDesc desc, Fn<void(ContentDialogResult)> on_close)
        : m_desc(std::move(desc)), m_on_close(std::move(on_close)) {
        m_open_start = std::chrono::steady_clock::now();
        setup_behavior();
    }

    ~RenderContentDialog() override {
        if (Window* win = Window::active_window()) {
            win->focus_manager().pop_focus_scope(this);
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] Vec2 compute_size() const;

    void perform_layout() override {
        set_size(compute_size());
    }

    void paint(PaintContext& ctx) override;

    void set_smoke_backdrop_bounds(Vec2 dialog_global_pos, Vec2 window_size) {
        m_dialog_global_pos = dialog_global_pos;
        m_smoke_window_size = window_size;
    }

    void begin_close(Fn<void()> on_done) {
        if (m_closing) return;
        m_closing = true;
        m_close_start = std::chrono::steady_clock::now();
        m_on_close_anim_done = std::move(on_done);
        mark_needs_paint();
    }

private:
    struct ButtonHit {
        Rect rect;
        ContentDialogResult result;
    };

    static std::vector<std::string> wrap_lines(const std::string& text, float font_size, float max_w);

    static int count_wrapped_lines(const std::string& text, float font_size, float max_w) {
        return static_cast<int>(wrap_lines(text, font_size, max_w).size());
    }

    void setup_behavior();

    TapGestureRecognizer m_btn_tap{nullptr};
    bool m_arena_tap_active{false};

    ContentDialogDesc m_desc;
    Fn<void(ContentDialogResult)> m_on_close;
    std::vector<ButtonHit> m_buttons;
    int m_hovered_btn{-1};
    int m_pressed_btn{-1};
    float m_open_progress{0.0f};
    std::chrono::steady_clock::time_point m_open_start;
    bool m_closing{false};
    bool m_close_finished{false};
    std::chrono::steady_clock::time_point m_close_start;
    Fn<void()> m_on_close_anim_done;
    Vec2 m_dialog_global_pos{0.0f, 0.0f};
    Vec2 m_smoke_window_size{0.0f, 0.0f};
};

// 链式 / 静态便捷弹出器 (ContentDialog("标题").content(...).show() 或 ContentDialog::show(desc))
struct ContentDialog {
    ContentDialogDesc desc;

    ContentDialog() = default;
    explicit ContentDialog(std::string title) { desc.title = std::move(title); }

    KTUI_FLUENT_PROP(ContentDialog, desc.title, title, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.content, content, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.primary_button_text, primary_button_text, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.primary_button_text, primary_button, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.secondary_button_text, secondary_button_text, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.secondary_button_text, secondary_button, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.close_button_text, close_button_text, std::string)
    KTUI_FLUENT_PROP(ContentDialog, desc.close_button_text, close_button, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.width, width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.directional_rim, directional_rim, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ContentDialog, desc.acrylic_grain, acrylic_grain, bool)
    KTUI_FLUENT_PROP(ContentDialog, desc.on_result, on_result, Fn<void(ContentDialogResult)>)

    uint64_t show() const { return show(desc); }

    static uint64_t show(const ContentDialogDesc& desc) {
        Window* win = Window::active_window();
        if (!win || !Window::is_live_window(win) || win->is_closed()) return 0;

        auto overlay_id = std::make_shared<uint64_t>(0);
        auto on_result = desc.on_result;
        auto result_fired = std::make_shared<bool>(false);
        auto dialog_weak = std::make_shared<std::weak_ptr<RenderContentDialog>>();
        auto hide_overlay_safe = [win, overlay_id]() {
            if (*overlay_id == 0) return;
            uint64_t id = *overlay_id;
            *overlay_id = 0;
            if (win && Window::is_live_window(win) && !win->is_closed()) {
                win->hide_overlay(id);
            } else if (Window* w = Window::active_window()) {
                w->hide_overlay(id);
            }
        };

        Vec2 win_sz = win->size();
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
                    dlg->begin_close([hide_overlay_safe]() {
                        hide_overlay_safe();
                    });
                } else {
                    hide_overlay_safe();
                }
            });
        *dialog_weak = dialog;

        Vec2 dlg_sz = dialog->compute_size();
        float gx = std::max(12.0f, std::round((win_sz.x - dlg_sz.x) * 0.5f));
        float gy = std::max(win->titlebar_height() + 12.0f, std::round((win_sz.y - dlg_sz.y) * 0.5f));
        dialog->set_smoke_backdrop_bounds(Vec2{gx, gy}, win_sz);

        OverlayEntry entry;
        entry.content = dialog;
        entry.global_pos = Vec2{gx, gy};
        entry.size = dlg_sz;
        entry.dismiss_on_outside_click = false;
        entry.is_modal = true;
        entry.center_in_viewport = true;
        entry.barrier_color = Color::transparent(); // 由 RenderContentDialog 自绘平滑淡入/淡出 Smoke 遮罩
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
 // namespace ktui
