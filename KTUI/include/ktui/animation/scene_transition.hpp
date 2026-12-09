#pragma once

#include "animation_controller.hpp"
#include "motion.hpp"
#include "motion_settings.hpp"
#include <ktui/pal/platform_types.hpp>
#include <ktui/theme/theme.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// 场景级转场与窗口材质焦点动画控制器 (SceneTransitionController)
// 统一收口 Window 的主题水波纹 (ThemeRipple)、主题渐隐交叉 (ThemeCrossfade) 与云母焦点阻尼 (MicaFocus)，
// 内部全部基于 AnimationController 与 Motion 缓动引擎驱动。
class SceneTransitionController {
public:
    SceneTransitionController() noexcept = default;

    void start_theme_ripple(const Theme& old_theme, const Theme& new_theme,
                            Vec2 origin, Vec2 win_size) noexcept {
        if (!MotionSettings::animations_enabled()) {
            m_ripple_active = false;
            m_crossfade_active = false;
            m_ripple_ctrl.stop();
            m_crossfade_ctrl.stop();
            return;
        }
        if (win_size.x <= 1.0f || win_size.y <= 1.0f) return;
        const float ox = std::clamp(origin.x, 0.0f, win_size.x);
        const float oy = std::clamp(origin.y, 0.0f, win_size.y);
        const float d1 = std::hypot(ox, oy);
        const float d2 = std::hypot(win_size.x - ox, oy);
        const float d3 = std::hypot(ox, win_size.y - oy);
        const float d4 = std::hypot(win_size.x - ox, win_size.y - oy);

        m_ripple_max_radius = std::max({d1, d2, d3, d4}) + 24.0f;
        m_ripple_origin = Vec2{ox, oy};
        m_ripple_old_theme = old_theme;
        m_ripple_new_theme = new_theme;
        m_ripple_ctrl.set_duration(0.52f);
        m_ripple_ctrl.reset();
        m_ripple_ctrl.forward(0.0f);
        m_ripple_active = true;

        m_crossfade_active = false;
        m_crossfade_ctrl.stop();
        m_last_time = std::chrono::steady_clock::now();
    }

    void start_theme_crossfade(const Theme& old_theme, const Theme& new_theme,
                               float duration_sec = 0.32f) noexcept {
        if (!MotionSettings::animations_enabled()) {
            m_ripple_active = false;
            m_crossfade_active = false;
            m_ripple_ctrl.stop();
            m_crossfade_ctrl.stop();
            return;
        }
        m_crossfade_old_theme = old_theme;
        m_crossfade_new_theme = new_theme;
        m_crossfade_ctrl.set_duration(std::max(0.05f, duration_sec));
        m_crossfade_ctrl.reset();
        m_crossfade_ctrl.forward(0.0f);
        m_crossfade_active = true;

        m_ripple_active = false;
        m_ripple_ctrl.stop();
        m_last_time = std::chrono::steady_clock::now();
    }

    void reset_clock() noexcept {
        m_last_time = std::chrono::steady_clock::now();
    }

    // 推进一帧场景级动画；若下一帧仍需重绘则返回 true
    bool tick(bool window_focused) noexcept {
        const auto now = std::chrono::steady_clock::now();
        if (!MotionSettings::animations_enabled()) {
            m_last_time = now;
            m_mica_focus_progress = window_focused ? 1.0f : 0.0f;
            if (m_ripple_active) {
                m_ripple_active = false;
                m_ripple_ctrl.stop();
            }
            if (m_crossfade_active) {
                m_crossfade_active = false;
                m_crossfade_ctrl.stop();
            }
            return false;
        }
        const float dt = (m_last_time.time_since_epoch().count() == 0)
            ? 0.016f
            : std::clamp(std::chrono::duration<float>(now - m_last_time).count(), 0.0f, 0.05f);
        m_last_time = now;

        bool needs_redraw = false;

        // 1. 自算云母焦点平滑阻尼
        const float target_focus = window_focused ? 1.0f : 0.0f;
        if (std::abs(m_mica_focus_progress - target_focus) > 0.002f) {
            const float k = 1.0f - std::exp(-dt * 9.5f);
            m_mica_focus_progress = Motion::lerp(m_mica_focus_progress, target_focus, k);
            if (std::abs(m_mica_focus_progress - target_focus) <= 0.003f) {
                m_mica_focus_progress = target_focus;
            } else {
                needs_redraw = true;
            }
        } else {
            m_mica_focus_progress = target_focus;
        }

        // 2. 主题圆形水波纹转场
        if (m_ripple_active) {
            m_ripple_ctrl.update(dt);
            needs_redraw = true;
        }

        // 3. 主题全局交叉淡入淡出转场
        if (m_crossfade_active) {
            m_crossfade_ctrl.update(dt);
            needs_redraw = true;
        }

        return needs_redraw;
    }

    void settle_completed_transitions() noexcept {
        if (m_ripple_active && !m_ripple_ctrl.is_animating()) {
            m_ripple_active = false;
        }
        if (m_crossfade_active && !m_crossfade_ctrl.is_animating()) {
            m_crossfade_active = false;
        }
    }

    [[nodiscard]] float mica_focus_progress() const noexcept { return m_mica_focus_progress; }

    [[nodiscard]] bool is_ripple_active() const noexcept { return m_ripple_active; }
    [[nodiscard]] float ripple_ease() const noexcept {
        return Motion::evaluate(Easing::EaseOutCubic, m_ripple_ctrl.value());
    }
    [[nodiscard]] float ripple_radius() const noexcept {
        return std::max(1.0f, m_ripple_max_radius * ripple_ease());
    }
    [[nodiscard]] Vec2 ripple_origin() const noexcept { return m_ripple_origin; }
    [[nodiscard]] const Theme& ripple_old_theme() const noexcept { return m_ripple_old_theme; }
    [[nodiscard]] const Theme& ripple_new_theme() const noexcept { return m_ripple_new_theme; }

    [[nodiscard]] bool is_crossfade_active() const noexcept { return m_crossfade_active; }
    [[nodiscard]] float crossfade_ease() const noexcept {
        return Motion::evaluate(Easing::EaseOutCubic, m_crossfade_ctrl.value());
    }
    [[nodiscard]] const Theme& crossfade_old_theme() const noexcept { return m_crossfade_old_theme; }
    [[nodiscard]] const Theme& crossfade_new_theme() const noexcept { return m_crossfade_new_theme; }

private:
    std::chrono::steady_clock::time_point m_last_time{};
    float m_mica_focus_progress{1.0f};

    bool m_ripple_active{false};
    AnimationController m_ripple_ctrl{0.52f};
    Theme m_ripple_old_theme{Theme::dark()};
    Theme m_ripple_new_theme{Theme::dark()};
    Vec2 m_ripple_origin{0.0f, 0.0f};
    float m_ripple_max_radius{0.0f};

    bool m_crossfade_active{false};
    AnimationController m_crossfade_ctrl{0.32f};
    Theme m_crossfade_old_theme{Theme::dark()};
    Theme m_crossfade_new_theme{Theme::dark()};
};

} // namespace ktui
