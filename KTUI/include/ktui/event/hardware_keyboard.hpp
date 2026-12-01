#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 HardwareKeyboard 全局物理按键状态机
// 1. 维护 physical_keys_pressed / logical_keys_pressed 双映射表
// 2. 自动校验并合成一致的状态转换事件（窗口失焦时自动释放残留按键、重复 Down 合成 Up 等）
// 3. 统一以 PhysicalKeyboardKey + LogicalKeyboardKey 驱动 KeyDown / KeyRepeat / KeyUp
// ==============================================================================
class HardwareKeyboard {
public:
    using KeyHandler = Fn<KeyEventResult(const KeyEvent&)>;
    using HandlerId = uint64_t;

    HardwareKeyboard() = default;

    HandlerId add_handler(KeyHandler handler) {
        if (!handler) return 0;
        const HandlerId id = m_next_handler_id++;
        m_handlers.push_back({id, std::move(handler)});
        return id;
    }

    void remove_handler(HandlerId id) {
        if (id == 0) return;
        for (auto it = m_handlers.begin(); it != m_handlers.end(); ++it) {
            if (it->id == id) {
                m_handlers.erase(it);
                return;
            }
        }
    }

    [[nodiscard]] bool is_physical_key_pressed(PhysicalKeyboardKey key) const noexcept {
        return key.valid() && m_pressed_keys.find(key) != m_pressed_keys.end();
    }

    [[nodiscard]] bool is_logical_key_pressed(LogicalKeyboardKey key) const noexcept {
        if (!key.valid()) return false;
        for (const auto& kv : m_pressed_keys) {
            if (kv.second == key) return true;
        }
        return false;
    }

    [[nodiscard]] bool is_shift_pressed() const noexcept {
        return is_logical_key_pressed(LogicalKey::shift_left) ||
               is_logical_key_pressed(LogicalKey::shift_right) ||
               m_fallback_mods.shift;
    }

    [[nodiscard]] bool is_control_pressed() const noexcept {
        return is_logical_key_pressed(LogicalKey::control_left) ||
               is_logical_key_pressed(LogicalKey::control_right) ||
               m_fallback_mods.ctrl;
    }

    [[nodiscard]] bool is_alt_pressed() const noexcept {
        return is_logical_key_pressed(LogicalKey::alt_left) ||
               is_logical_key_pressed(LogicalKey::alt_right) ||
               m_fallback_mods.alt;
    }

    [[nodiscard]] bool is_meta_pressed() const noexcept {
        return is_logical_key_pressed(LogicalKey::meta_left) ||
               is_logical_key_pressed(LogicalKey::meta_right) ||
               m_fallback_mods.meta;
    }

    [[nodiscard]] KeyModifiers current_modifiers() const noexcept {
        return KeyModifiers{is_shift_pressed(), is_control_pressed(), is_alt_pressed(), is_meta_pressed()};
    }

    [[nodiscard]] const std::unordered_map<PhysicalKeyboardKey, LogicalKeyboardKey>& pressed_keys() const noexcept {
        return m_pressed_keys;
    }

    // 处理来自 PAL 层的 KeyDown / KeyRepeat / KeyUp，生成状态一致的 KeyEvent 序列
    // 注意：当物理键已按下再次收到 KeyDown 时自动转为 KeyRepeat（兼容未区分 repeat 的后端）
    std::vector<KeyEvent> process_platform_key(const PlatformEvent& pe) {
        std::vector<KeyEvent> events;
        m_fallback_mods = pe.modifiers;

        PhysicalKeyboardKey phys = pe.physical_key;
        const LogicalKeyboardKey logi = pe.logical_key;
        if (!phys.valid() && logi.valid()) {
            // 若极少数合成测试未指定物理键，则用逻辑键低位构造确定性合成物理键
            phys = PhysicalKeyboardKey{0x00FF0000u | static_cast<uint32_t>(logi.key_id & 0xFFFFu)};
        }

        const KeyModifiers mods = pe.modifiers;
        const uint64_t ts = pe.timestamp_ms;

        if (pe.type == PlatformEventType::KeyDown) {
            if (phys.valid()) {
                auto it = m_pressed_keys.find(phys);
                if (it != m_pressed_keys.end()) {
                    if (it->second == logi) {
                        events.emplace_back(KeyEventKind::Repeat, phys, logi, pe.character, mods, ts, pe.synthesized);
                        return events;
                    }
                    // 不同逻辑键抢占了同一物理键：先合成释放旧键
                    events.emplace_back(KeyEventKind::Up, phys, it->second, "", mods, ts, true);
                    m_pressed_keys.erase(it);
                }
                if (logi.valid()) {
                    m_pressed_keys[phys] = logi;
                }
            }
            events.emplace_back(KeyEventKind::Down, phys, logi, pe.character, mods, ts, pe.synthesized);
        } else if (pe.type == PlatformEventType::KeyRepeat) {
            if (phys.valid() && m_pressed_keys.find(phys) == m_pressed_keys.end()) {
                if (logi.valid()) {
                    m_pressed_keys[phys] = logi;
                }
                events.emplace_back(KeyEventKind::Down, phys, logi, pe.character, mods, ts, true);
            }
            events.emplace_back(KeyEventKind::Repeat, phys, logi, pe.character, mods, ts, pe.synthesized);
        } else if (pe.type == PlatformEventType::KeyUp) {
            LogicalKeyboardKey up_logi = logi;
            if (phys.valid()) {
                auto it = m_pressed_keys.find(phys);
                if (it != m_pressed_keys.end()) {
                    if (!up_logi.valid()) up_logi = it->second;
                    m_pressed_keys.erase(it);
                }
            }
            events.emplace_back(KeyEventKind::Up, phys, up_logi, "", mods, ts, pe.synthesized);
        }
        return events;
    }

    // 窗口失焦或重置时，为所有仍处于按下状态的键合成 KeyUp，防止卡键 (Sticky Keys)
    std::vector<KeyEvent> clear_pressed_keys(uint64_t timestamp_ms = 0) {
        std::vector<KeyEvent> releases;
        releases.reserve(m_pressed_keys.size());
        m_fallback_mods = KeyModifiers{};
        for (const auto& kv : m_pressed_keys) {
            releases.emplace_back(KeyEventKind::Up, kv.first, kv.second, "", KeyModifiers{}, timestamp_ms, true);
        }
        m_pressed_keys.clear();
        return releases;
    }

    KeyEventResult dispatch_global_handlers(const KeyEvent& ev) {
        if (m_handlers.empty()) return KeyEventResult::Ignored;
        std::vector<HandlerEntry> snapshot = m_handlers;
        for (const auto& h : snapshot) {
            if (h.cb) {
                const KeyEventResult res = h.cb(ev);
                if (res != KeyEventResult::Ignored) {
                    return res;
                }
            }
        }
        return KeyEventResult::Ignored;
    }

    void reset() {
        m_pressed_keys.clear();
        m_fallback_mods = KeyModifiers{};
    }

private:
    struct HandlerEntry {
        HandlerId id{0};
        KeyHandler cb;
    };

    HandlerId m_next_handler_id{1};
    std::vector<HandlerEntry> m_handlers;
    std::unordered_map<PhysicalKeyboardKey, LogicalKeyboardKey> m_pressed_keys;
    KeyModifiers m_fallback_mods{};
};

} // namespace ktui
