#pragma once

#include <ktui/animation/animation_controller.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/animation/motion.hpp>
#include <ktui/app/window.hpp>
#include <ktui/material/material_painter.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme.hpp>

#include <algorithm>
#include <cmath>
#include <string>

namespace ktui {

// WinUI 3 / Fluent 2 输入框外框复用绘制器 (基于 SurfaceMaterial + MaterialPainter + Motion)
struct FluentInputChrome {
    static bool step_focus_anim(float& focus_anim, bool focused) noexcept {
        const float target = focused ? 1.0f : 0.0f;
        if (!MotionSettings::animations_enabled()) {
            focus_anim = target;
            return false;
        }
        const float dt = std::clamp(FrameClock::global().dt(), 1.0f / 240.0f, 0.05f);
        const float step = std::min(1.0f, 11.0f * dt); // ~90ms 完成中心展开
        if (std::abs(focus_anim - target) <= 0.001f) {
            focus_anim = target;
            return false;
        }
        focus_anim = (focused)
            ? std::min(1.0f, focus_anim + step)
            : std::max(0.0f, focus_anim - step);
        return std::abs(focus_anim - target) > 0.001f;
    }

    // WinUI 3 / Fluent 2 文本选中背景色 (TextControlSelectionHighlightColor) 与选中前景文字色 (TextOnAccentFillColorSelectedText)
    static Color selection_bg(const Theme& theme, bool focused = true) noexcept {
        if (!focused) {
            return theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.16f}
                                 : Color{0.0f, 0.0f, 0.0f, 0.12f};
        }
        return theme.is_dark
            ? Color{0.0f, 120.0f / 255.0f, 212.0f / 255.0f, 1.0f}  // WinUI 3 Dark #0078D4
            : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};  // WinUI 3 Light #005FB8
    }

    static Color selection_text(const Theme& /*theme*/) noexcept {
        return Color{1.0f, 1.0f, 1.0f, 1.0f}; // #FFFFFF
    }

    static void paint_box(PaintContext& ctx,
                          const Theme& theme,
                          Rect box,
                          const std::string& header,
                          bool disabled,
                          bool hovered,
                          bool focused,
                          float focus_anim) {
        Color text_col = theme.is_dark
            ? Color{1.0f, 1.0f, 1.0f, disabled ? 0.36f : 0.96f}
            : Color{0.0f, 0.0f, 0.0f, disabled ? 0.36f : 0.92f};

        if (!header.empty()) {
            ctx.draw_text(header, PointF{0.0f, 2.0f}, 13.0f, text_col);
        }

        const SurfaceMaterial mat = SurfaceMaterial::from_input(theme, disabled, hovered, focused, 4.0f);
        MaterialPainter::paint_surface(ctx, box, mat);

        if (focus_anim > 0.01f && !disabled) {
            float half_w = (box.width() - 2.0f) * 0.5f * focus_anim;
            float cx = (box.min_x + box.max_x) * 0.5f;
            ctx.draw_rect(Rect::from_xywh(cx - half_w, box.max_y - 2.0f, half_w * 2.0f, 2.0f),
                          theme.colors.primary, 1.0f, 0.0f);
        }
    }
};

// WinUI 3 / Fluent 2 弹出浮层公共底板与锚点定位器 (AnimationController + Motion 驱动 + Acrylic 材质)
class FluentPopupSurface {
public:
    struct FrameState {
        float ease{1.0f};
        float alpha{1.0f};
        float slide_y{0.0f};
        bool animating{false};
    };

    FluentPopupSurface() noexcept = default;

    void reset_open_animation() noexcept {
        m_ctrl.reset();
        m_anim_started = false;
    }

    FrameState tick(float duration_sec = 0.095f) noexcept {
        m_ctrl.set_duration(std::max(0.01f, duration_sec));
        if (!m_anim_started) {
            m_ctrl.reset();
            // 首帧从 0.35 起步，消除首帧全透明导致的体感弹出延迟
            m_ctrl.forward(0.35f);
            m_anim_started = true;
        } else if (m_ctrl.is_animating()) {
            const float dt = std::clamp(FrameClock::global().dt(), 1.0f / 240.0f, 0.05f);
            m_ctrl.update(dt);
        }
        const float ease = Motion::evaluate(Easing::EaseOutCubic, m_ctrl.value());
        const float alpha = std::clamp(ease * 1.18f, 0.0f, 1.0f);
        const float slide_y = Motion::lerp(-6.0f, 0.0f, ease);
        return FrameState{ease, alpha, slide_y, m_ctrl.is_animating()};
    }

    static void paint_panel(PaintContext& ctx, const Theme& theme, Rect panel, float alpha, float radius = 8.0f) {
        MaterialPainter::paint_surface(ctx, panel, SurfaceMaterial::from_flyout(theme, alpha, radius));
    }

    [[nodiscard]] static Vec2 compute_anchored_pos(const Window& win,
                                                   Vec2 anchor_global,
                                                   Rect anchor_box,
                                                   Vec2 popup_size,
                                                   float gap = 4.0f,
                                                   PopupPresentationMode popup_mode = PopupPresentationMode::Auto,
                                                   const RenderNode* anchor_node = nullptr) noexcept {
        float tb = win.titlebar_height();
        if (anchor_node) {
            bool in_client_tree = false;
            for (const RenderNode* p = anchor_node; p != nullptr; p = p->parent()) {
                if (p == win.root_render_box()) {
                    in_client_tree = true;
                    break;
                }
            }
            if (!in_client_tree) {
                tb = 0.0f;
            }
        }
        if (win.should_use_os_popup(popup_mode)) {
            const Rect bounds = win.monitor_work_area_in_window_coords();
            float gx = std::clamp(anchor_global.x, bounds.min_x + 4.0f,
                                  std::max(bounds.min_x + 4.0f, bounds.max_x - popup_size.x - 4.0f));
            float gy = anchor_global.y + anchor_box.max_y + tb + gap;
            if (gy + popup_size.y > bounds.max_y - 4.0f) {
                float above_y = anchor_global.y + anchor_box.min_y + tb - popup_size.y - gap;
                if (above_y >= bounds.min_y + 4.0f) {
                    gy = above_y;
                } else {
                    gy = std::clamp(gy, bounds.min_y + 4.0f,
                                    std::max(bounds.min_y + 4.0f, bounds.max_y - popup_size.y - 4.0f));
                }
            }
            return Vec2{std::round(gx), std::round(gy)};
        }
        Vec2 win_sz = win.size();
        float gx = std::clamp(anchor_global.x, 6.0f, std::max(6.0f, win_sz.x - popup_size.x - 8.0f));
        float gy = anchor_global.y + anchor_box.max_y + tb + gap;
        if (gy + popup_size.y > win_sz.y - 8.0f) {
            gy = std::max(tb + 6.0f, anchor_global.y + anchor_box.min_y + tb - popup_size.y - gap);
        }
        return Vec2{std::round(gx), std::round(gy)};
    }

private:
    AnimationController m_ctrl{0.16f};
    bool m_anim_started{false};
};

} // namespace ktui
