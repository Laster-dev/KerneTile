#pragma once

#include <ktui/animation/motion_settings.hpp>
#include <ktui/animation/spring_curve.hpp>
#include <ktui/pal/platform_types.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace ktui {

// ============================================================================
// 指针感知微倾斜与按压缩放物理求解器 (Pointer-Aware Micro-Tilt & Press Scale)
// 结合点击光标相对控件中心的归一化力臂 (nx, ny) 驱动二阶物理弹簧：
// - 整体按压微缩放与物理回弹超调 (press_scale)
// - 按下侧轻量下沉 + 对侧高光抬升的受光向量偏移 (micro-tilt)
// ============================================================================
class TactilePressPhysics {
public:
    explicit TactilePressPhysics(float press_scale = 0.968f, float tilt_shift = 3.5f) noexcept
        : m_press_scale(press_scale),
          m_tilt_shift(tilt_shift),
          // 临界/微过阻尼弹簧 (zeta >= 1.04)，彻底消除回弹振荡与微抖动
          m_press_spring(0.0f, SpringConfig(320.0f, 38.0f)),
          m_hover_spring(0.0f, SpringConfig(180.0f, 28.0f)),
          m_nx_spring(0.0f, SpringConfig(160.0f, 26.5f)),
          m_ny_spring(0.0f, SpringConfig(160.0f, 26.5f)) {}

    void set_enabled(bool enabled) noexcept {
        if (m_enabled != enabled) {
            m_enabled = enabled;
            if (!enabled) {
                reset();
            }
        }
    }
    [[nodiscard]] bool enabled() const noexcept { return m_enabled && MotionSettings::animations_enabled(); }

    void set_hover_weight(bool enabled) noexcept {
        if (m_hover_weight != enabled) {
            m_hover_weight = enabled;
            if (!enabled) {
                m_hover_spring.reset(0.0f);
            }
        }
    }
    [[nodiscard]] bool hover_weight() const noexcept { return m_hover_weight; }

    void set_tuning(float press_scale, float tilt_shift) noexcept {
        m_press_scale = std::clamp(press_scale, 0.85f, 1.0f);
        m_tilt_shift = std::clamp(tilt_shift, 0.0f, 16.0f);
    }

    void reset() noexcept {
        m_pressed = false;
        m_hovered = false;
        m_press_spring.reset(0.0f);
        m_hover_spring.reset(0.0f);
        m_nx_spring.reset(0.0f);
        m_ny_spring.reset(0.0f);
        m_has_tick = false;
    }

    void on_enter() noexcept {
        m_hovered = true;
        if (enabled() && m_hover_weight) {
            m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 1.0f);
            wake();
        }
    }

    bool on_move(PointF local_pos, Vec2 size) noexcept {
        if (!enabled()) return false;
        m_hovered = true;
        if (m_hover_weight) {
            m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 1.0f);
        }
        const auto lever = compute_lever(local_pos, size);
        const float factor = m_pressed ? 1.0f : (m_hover_weight ? 0.92f : 0.45f);
        m_nx_spring.rebind(m_nx_spring.value(), m_nx_spring.velocity(), lever.x * factor);
        m_ny_spring.rebind(m_ny_spring.value(), m_ny_spring.velocity(), lever.y * factor);
        const bool needs_tick = !m_press_spring.is_settled() ||
                                !m_hover_spring.is_settled() ||
                                !m_nx_spring.is_settled() ||
                                !m_ny_spring.is_settled();
        if (needs_tick) {
            wake();
        }
        return needs_tick;
    }

    void on_down(PointF local_pos, Vec2 size) noexcept {
        if (!enabled()) return;
        m_pressed = true;
        const auto lever = compute_lever(local_pos, size);
        m_press_spring.rebind(m_press_spring.value(), m_press_spring.velocity(), 1.0f);
        m_nx_spring.rebind(m_nx_spring.value(), m_nx_spring.velocity(), lever.x);
        m_ny_spring.rebind(m_ny_spring.value(), m_ny_spring.velocity(), lever.y);
        wake();
    }

    void on_up() noexcept {
        if (!enabled()) return;
        m_pressed = false;
        m_press_spring.rebind(m_press_spring.value(), m_press_spring.velocity(), 0.0f);
        if (!m_hovered) {
            m_nx_spring.rebind(m_nx_spring.value(), m_nx_spring.velocity(), 0.0f);
            m_ny_spring.rebind(m_ny_spring.value(), m_ny_spring.velocity(), 0.0f);
        }
        wake();
    }

    void on_exit() noexcept {
        m_hovered = false;
        m_pressed = false;
        if (!enabled()) return;
        m_press_spring.rebind(m_press_spring.value(), m_press_spring.velocity(), 0.0f);
        m_hover_spring.rebind(m_hover_spring.value(), m_hover_spring.velocity(), 0.0f);
        m_nx_spring.rebind(m_nx_spring.value(), m_nx_spring.velocity(), 0.0f);
        m_ny_spring.rebind(m_ny_spring.value(), m_ny_spring.velocity(), 0.0f);
        wake();
    }

    bool update() noexcept {
        if (!enabled()) {
            if (m_has_tick || std::abs(m_press_spring.value()) > 0.001f ||
                std::abs(m_hover_spring.value()) > 0.001f ||
                std::abs(m_nx_spring.value()) > 0.001f ||
                std::abs(m_ny_spring.value()) > 0.001f) {
                reset();
            }
            return false;
        }
        const auto now = std::chrono::steady_clock::now();
        float dt = 1.0f / 60.0f;
        if (m_has_tick) {
            dt = std::clamp(std::chrono::duration<float>(now - m_last_tick).count(), 0.001f, 0.05f);
        }
        m_last_tick = now;
        m_has_tick = true;

        m_press_spring.update(dt);
        m_hover_spring.update(dt);
        m_nx_spring.update(dt);
        m_ny_spring.update(dt);

        const bool active = !m_press_spring.is_settled() ||
                            !m_hover_spring.is_settled() ||
                            !m_nx_spring.is_settled() ||
                            !m_ny_spring.is_settled();
        if (!active) {
            m_has_tick = false;
        }
        return active;
    }

    bool step_for_test(float dt) noexcept {
        if (!m_enabled) return false;
        const float clamped = std::clamp(dt, 0.001f, 0.05f);
        m_press_spring.update(clamped);
        m_hover_spring.update(clamped);
        m_nx_spring.update(clamped);
        m_ny_spring.update(clamped);
        return !m_press_spring.is_settled() ||
               !m_hover_spring.is_settled() ||
               !m_nx_spring.is_settled() ||
               !m_ny_spring.is_settled();
    }

    [[nodiscard]] bool is_active() const noexcept {
        return enabled() && (
            m_pressed ||
            (m_hover_weight && m_hovered) ||
            std::abs(m_press_spring.value()) > 0.001f ||
            std::abs(m_hover_spring.value()) > 0.001f ||
            std::abs(m_nx_spring.value()) > 0.001f ||
            std::abs(m_ny_spring.value()) > 0.001f);
    }

    [[nodiscard]] float press_amount() const noexcept { return enabled() ? m_press_spring.value() : 0.0f; }
    [[nodiscard]] float hover_amount() const noexcept { return enabled() ? std::max(0.0f, m_hover_spring.value()) : 0.0f; }
    [[nodiscard]] bool is_hovered() const noexcept { return m_hovered; }
    [[nodiscard]] bool is_pressed() const noexcept { return m_pressed; }
    [[nodiscard]] float lever_x() const noexcept { return enabled() ? m_nx_spring.value() : 0.0f; }
    [[nodiscard]] float lever_y() const noexcept { return enabled() ? m_ny_spring.value() : 0.0f; }

    [[nodiscard]] float current_scale() const noexcept {
        if (!enabled()) return 1.0f;
        const float p = std::clamp(m_press_spring.value(), 0.0f, 1.2f);
        const float h = m_hover_weight ? std::clamp(m_hover_spring.value(), 0.0f, 1.0f) : 0.0f;
        const float depth = std::clamp(p + h * 0.42f * (1.0f - std::min(p, 1.0f)), 0.0f, 1.15f);
        return 1.0f - (1.0f - m_press_scale) * depth;
    }

    [[nodiscard]] Vec2 current_shift() const noexcept {
        if (!enabled()) return Vec2{0.0f, 0.0f};
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        if (p <= 0.0005f && h <= 0.0005f) return Vec2{0.0f, 0.0f};
        // 中心支点刚体在重力下压时，整体质心沿按压方向轻微下沉
        const float lever_w = std::max(p * 0.70f, h * 0.48f);
        const float sink_y = 1.4f * p + 0.85f * h * (1.0f - std::min(p, 1.0f) * 0.4f);
        return Vec2{
            m_nx_spring.value() * m_tilt_shift * lever_w,
            m_ny_spring.value() * m_tilt_shift * lever_w + sink_y
        };
    }

    // 绕正中心 X 轴俯仰角 (弧度): 压上边 ny<0 -> rx<0 (上边下沉 +Z, 下边翘起 -Z)
    [[nodiscard]] float pitch_rad() const noexcept {
        if (!enabled()) return 0.0f;
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        const float w = std::clamp(h * 0.80f + p * 0.35f, 0.0f, 1.15f);
        return m_ny_spring.value() * 0.175f * w; // 最大约 ±10°
    }

    // 绕正中心 Y 轴翻滚角 (弧度): 压右边 nx>0 -> ry>0 (右边下沉 +Z, 左边翘起 -Z)
    [[nodiscard]] float roll_rad() const noexcept {
        if (!enabled()) return 0.0f;
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        const float w = std::clamp(h * 0.80f + p * 0.35f, 0.0f, 1.15f);
        return m_nx_spring.value() * 0.175f * w; // 最大约 ±10°
    }

    // 3D 实体厚板背面 (z = +thickness) 相对正面的透视投影挤出向量
    // 压右上角 (nx>0, ny<0) -> ry>0, rx<0 -> 背面相对正面往 (-x, +y) 露出，
    // 从而在翘起最高的左下角清晰呈现左/底两条实体厚度侧壁！
    [[nodiscard]] Vec2 slab_extrude(float thickness) const noexcept {
        if (thickness <= 0.01f) return Vec2{0.0f, 0.0f};
        const float rx = pitch_rad();
        const float ry = roll_rad();
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        // 静止时保留轻微底部厚度视角 (微俯视感)，悬停/按压时由中心支点 3D 旋转实时驱动
        const float rest_y = thickness * 0.42f * std::clamp(1.0f - 0.35f * p, 0.45f, 1.0f);
        const float ex = -thickness * std::sin(ry) * 3.2f;
        const float ey = rest_y - thickness * std::sin(rx) * 3.0f;
        (void)h;
        return Vec2{ex, ey};
    }

    // 3D 旋转带来的透视前缩比例 (X 轴按 cos(roll), Y 轴按 cos(pitch))
    [[nodiscard]] Vec2 foreshorten_scale() const noexcept {
        if (!enabled()) return Vec2{1.0f, 1.0f};
        const float s = current_scale();
        const float rx = pitch_rad();
        const float ry = roll_rad();
        return Vec2{
            s * (0.985f + 0.015f * std::cos(ry)),
            s * (0.985f + 0.015f * std::cos(rx))
        };
    }

    [[nodiscard]] Rect transform_rect(const Rect& r) const noexcept {
        if (!enabled()) return r;
        const Vec2 sc = foreshorten_scale();
        const Vec2 sh = current_shift();
        const float cx = (r.min_x + r.max_x) * 0.5f + sh.x;
        const float cy = (r.min_y + r.max_y) * 0.5f + sh.y;
        const float hw = r.width() * 0.5f * sc.x;
        const float hh = r.height() * 0.5f * sc.y;
        return Rect{cx - hw, cy - hh, cx + hw, cy + hh};
    }

    [[nodiscard]] Vec2 tilted_light_dir() const noexcept {
        const float k = m_hover_weight ? 0.78f : 0.65f;
        const float lx = -0.18f - m_nx_spring.value() * k;
        const float ly = -0.98f - m_ny_spring.value() * k;
        const float len = std::hypot(lx, ly);
        return (len > 1e-4f) ? Vec2{lx / len, ly / len} : Vec2{0.0f, -1.0f};
    }

    [[nodiscard]] Vec2 tilted_shadow_dir() const noexcept {
        if (!m_enabled) return Vec2{0.0f, 1.0f};
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        const float w = std::clamp(h * 0.75f + p * 0.45f, 0.0f, 1.0f);
        return Vec2{
            -m_nx_spring.value() * 0.90f * w,
            1.0f - m_ny_spring.value() * 0.55f * w
        };
    }

    [[nodiscard]] float elevation_scale() const noexcept {
        const float p = std::max(0.0f, m_press_spring.value());
        const float h = m_hover_weight ? std::max(0.0f, m_hover_spring.value()) : 0.0f;
        return std::clamp(1.0f - 0.34f * h - 0.42f * p, 0.22f, 1.15f);
    }

private:
    static Vec2 compute_lever(PointF p, Vec2 sz) noexcept {
        const float hw = std::max(sz.x * 0.5f, 1.0f);
        const float hh = std::max(sz.y * 0.5f, 1.0f);
        return Vec2{
            std::clamp((p.x - hw) / hw, -1.0f, 1.0f),
            std::clamp((p.y - hh) / hh, -1.0f, 1.0f)
        };
    }

    void wake() noexcept {
        if (!m_has_tick) {
            m_last_tick = std::chrono::steady_clock::now();
            m_has_tick = true;
        }
    }

    bool m_enabled{false};
    bool m_hover_weight{false};
    bool m_pressed{false};
    bool m_hovered{false};
    float m_press_scale{0.968f};
    float m_tilt_shift{3.5f};

    SpringSolver m_press_spring;
    SpringSolver m_hover_spring;
    SpringSolver m_nx_spring;
    SpringSolver m_ny_spring;
    bool m_has_tick{false};
    std::chrono::steady_clock::time_point m_last_tick{};
};

} // namespace ktui
