#pragma once

#include <optional>

namespace ktui {

// ============================================================================
// 全局动效与鼠标光晕配置中心 (MotionSettings)
//
// 1. 全局动画开关 (animations_enabled):
//    - 默认跟随操作系统辅助功能设置（Windows「动画效果」SPI_GETCLIENTAREAANIMATION、
//      macOS Reduce Motion、Linux GTK_ENABLE_ANIMATIONS、Web prefers-reduced-motion）。
//    - 宿主/用户可调用 set_animations_enabled(false/true) 一键显式关闭或开启全部动画，
//      或调用 reset_to_system_animations() 恢复跟随系统。
// 2. 鼠标光晕独立开关 (pointer_reveal_enabled):
//    - 在开启动画时，可独立关闭鼠标光晕（Pointer Reveal）。
//    - 在关闭动画时，鼠标光晕强制关闭（effective_pointer_reveal_enabled() 恒为 false），
//      重新开启动画后自动恢复此前保存的鼠标光晕偏好。
// ============================================================================
class MotionSettings {
public:
    using ChangeCallback = void (*)();

    // 当前全局动画是否生效（用户显式覆写 > 系统辅助功能设置）
    [[nodiscard]] static bool animations_enabled() noexcept {
        const auto& s = state();
        if (s.user_animations_override.has_value()) {
            return *s.user_animations_override;
        }
        return s.system_animations_enabled;
    }

    // 便捷别名：当前是否处于减少动态效果 / 动画关闭状态
    [[nodiscard]] static bool reduced_motion() noexcept {
        return !animations_enabled();
    }

    // 一键显式开启/关闭全局动画（覆盖系统设置）
    static void set_animations_enabled(bool enabled) noexcept {
        auto& s = state();
        const bool prev_eff_anim = animations_enabled();
        const bool prev_eff_reveal = effective_pointer_reveal_enabled();
        s.user_animations_override = enabled;
        if (prev_eff_anim != animations_enabled() ||
            prev_eff_reveal != effective_pointer_reveal_enabled()) {
            notify_change();
        }
    }

    // 清除显式覆写，恢复跟随操作系统动画设置
    static void reset_to_system_animations() noexcept {
        auto& s = state();
        const bool prev_eff_anim = animations_enabled();
        const bool prev_eff_reveal = effective_pointer_reveal_enabled();
        s.user_animations_override = std::nullopt;
        if (prev_eff_anim != animations_enabled() ||
            prev_eff_reveal != effective_pointer_reveal_enabled()) {
            notify_change();
        }
    }

    // 获取显式覆写状态（std::nullopt 表示当前跟随系统设置）
    [[nodiscard]] static std::optional<bool> animations_override() noexcept {
        return state().user_animations_override;
    }

    // 系统辅助功能报告的动画开关状态（由平台后端在启动与系统设置变更时同步）
    [[nodiscard]] static bool system_animations_enabled() noexcept {
        return state().system_animations_enabled;
    }

    static void set_system_animations_enabled(bool enabled) noexcept {
        auto& s = state();
        if (s.system_animations_enabled == enabled) return;
        const bool prev_eff_anim = animations_enabled();
        const bool prev_eff_reveal = effective_pointer_reveal_enabled();
        s.system_animations_enabled = enabled;
        if (prev_eff_anim != animations_enabled() ||
            prev_eff_reveal != effective_pointer_reveal_enabled()) {
            notify_change();
        }
    }

    // 鼠标光晕（Pointer Reveal）独立偏好开关（可在开启动画时单独关闭）
    [[nodiscard]] static bool pointer_reveal_enabled() noexcept {
        return state().pointer_reveal_enabled;
    }

    static void set_pointer_reveal_enabled(bool enabled) noexcept {
        auto& s = state();
        if (s.pointer_reveal_enabled == enabled) return;
        const bool prev_eff_reveal = effective_pointer_reveal_enabled();
        s.pointer_reveal_enabled = enabled;
        if (prev_eff_reveal != effective_pointer_reveal_enabled()) {
            notify_change();
        }
    }

    // 当前全局鼠标光晕实际生效状态（全局动画关闭时强制为 false）
    [[nodiscard]] static bool effective_pointer_reveal_enabled() noexcept {
        return animations_enabled() && state().pointer_reveal_enabled;
    }

    // 鼠标光晕当前是否因全局动画关闭而被强制禁用
    [[nodiscard]] static bool is_pointer_reveal_forced_off() noexcept {
        return !animations_enabled();
    }

    // 由 Application 注册，配置变更时自动通知全部窗口重绘
    static void set_on_change_callback(ChangeCallback cb) noexcept {
        state().on_change = cb;
    }

private:
    struct State {
        std::optional<bool> user_animations_override{std::nullopt};
        bool system_animations_enabled{true};
        bool pointer_reveal_enabled{true};
        ChangeCallback on_change{nullptr};
    };

    static State& state() noexcept {
        static State s;
        return s;
    }

    static void notify_change() noexcept {
        if (auto cb = state().on_change) {
            cb();
        }
    }
};

} // namespace ktui
