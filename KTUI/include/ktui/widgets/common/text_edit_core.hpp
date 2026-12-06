#pragma once

#include <ktui/event/event_types.hpp>
#include <ktui/pal/clipboard.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <string>

namespace ktui {

// 单行 UTF-8 文本编辑与光标闪烁复用内核 (供 PasswordBox / NumberBox / AutoSuggestBox 等共享)
class SingleLineTextEditCore {
public:
    struct KeyActionResult {
        bool handled{false};
        bool text_changed{false};
        bool caret_moved{false};
        bool submitted{false};
    };

    [[nodiscard]] static size_t prev_utf8(const std::string& s, size_t pos) noexcept {
        if (pos == 0) return 0;
        size_t i = pos - 1;
        while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) --i;
        return i;
    }

    [[nodiscard]] static size_t next_utf8(const std::string& s, size_t pos) noexcept {
        if (pos >= s.size()) return s.size();
        size_t i = pos + 1;
        while (i < s.size() && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80) ++i;
        return i;
    }

    [[nodiscard]] static size_t clamp_utf8(const std::string& s, size_t pos) noexcept {
        size_t p = std::min(pos, s.size());
        while (p > 0 && p < s.size() && (static_cast<unsigned char>(s[p]) & 0xC0) == 0x80) --p;
        return p;
    }

    [[nodiscard]] size_t caret() const noexcept { return m_caret; }
    [[nodiscard]] bool select_all() const noexcept { return m_select_all; }
    [[nodiscard]] bool caret_visible() const noexcept { return m_caret_visible; }

    void clamp_caret(const std::string& text) noexcept {
        m_caret = clamp_utf8(text, m_caret);
    }

    void set_caret(size_t pos, const std::string& text) noexcept {
        m_caret = clamp_utf8(text, pos);
        m_select_all = false;
        reset_blink();
    }

    void clear_selection() noexcept { m_select_all = false; }
    void set_select_all(bool v) noexcept { m_select_all = v; }

    void reset_blink() noexcept {
        m_caret_visible = true;
        m_blink_time = std::chrono::steady_clock::now();
    }

    bool tick_blink(bool focused, bool disabled) noexcept {
        if (!focused || disabled) return false;
        auto now = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_blink_time).count();
        if (ms >= 530) {
            m_caret_visible = !m_caret_visible;
            m_blink_time = now;
            return true;
        }
        return false;
    }

    [[nodiscard]] uint32_t time_until_next_blink_ms(bool focused, bool disabled) const noexcept {
        if (!focused || disabled) return 1000;
        auto now = std::chrono::steady_clock::now();
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_blink_time).count();
        return (ms >= 530) ? 16 : static_cast<uint32_t>(530 - ms);
    }

    static size_t count_utf8_codepoints(const std::string& s) noexcept {
        size_t count = 0;
        for (unsigned char c : s) {
            if ((c & 0xC0) != 0x80) ++count;
        }
        return count;
    }

    bool insert_text(std::string& text, const std::string& incoming, size_t max_length = 0) {
        if (incoming.empty()) return false;
        if (m_select_all) {
            text.clear();
            m_caret = 0;
            m_select_all = false;
        }
        if (max_length > 0 && count_utf8_codepoints(text) + count_utf8_codepoints(incoming) > max_length) {
            return false;
        }
        m_caret = clamp_utf8(text, m_caret);
        text.insert(m_caret, incoming);
        m_caret += incoming.size();
        reset_blink();
        return true;
    }

    KeyActionResult handle_key(std::string& text,
                               const KeyEvent& e,
                               bool allow_copy_cut = true,
                               size_t max_length = 0) {
        KeyActionResult res;
        if (!e.is_down_or_repeat()) return res;

        const LogicalKeyboardKey lk = e.logical_key;
        if (e.modifiers.primary_shortcut()) {
            if (lk == LogicalKey::key_a) {
                m_select_all = !text.empty();
                m_caret = text.size();
                res.handled = true;
                res.caret_moved = true;
                return res;
            }
            if (allow_copy_cut && lk == LogicalKey::key_c) {
                if (!text.empty()) Clipboard::set_text(text);
                res.handled = true;
                return res;
            }
            if (allow_copy_cut && lk == LogicalKey::key_x) {
                if (!text.empty()) {
                    Clipboard::set_text(text);
                    text.clear();
                    m_caret = 0;
                    m_select_all = false;
                    reset_blink();
                    res.text_changed = true;
                }
                res.handled = true;
                return res;
            }
            if (!allow_copy_cut && (lk == LogicalKey::key_c || lk == LogicalKey::key_x)) {
                if (lk == LogicalKey::key_x) {
                    text.clear();
                    m_caret = 0;
                    m_select_all = false;
                    reset_blink();
                    res.text_changed = true;
                }
                res.handled = true;
                return res;
            }
            if (lk == LogicalKey::key_v) {
                std::string clip = Clipboard::get_text();
                if (!clip.empty() && insert_text(text, clip, max_length)) {
                    res.text_changed = true;
                }
                res.handled = true;
                return res;
            }
        }

        if (lk == LogicalKey::backspace) {
            if (m_select_all) {
                text.clear();
                m_caret = 0;
                m_select_all = false;
                reset_blink();
                res.text_changed = true;
            } else if (m_caret > 0) {
                size_t p = prev_utf8(text, m_caret);
                text.erase(p, m_caret - p);
                m_caret = p;
                reset_blink();
                res.text_changed = true;
            }
            res.handled = true;
            return res;
        }
        if (lk == LogicalKey::del) {
            if (m_select_all) {
                text.clear();
                m_caret = 0;
                m_select_all = false;
                reset_blink();
                res.text_changed = true;
            } else if (m_caret < text.size()) {
                size_t n = next_utf8(text, m_caret);
                text.erase(m_caret, n - m_caret);
                reset_blink();
                res.text_changed = true;
            }
            res.handled = true;
            return res;
        }
        if (lk == LogicalKey::arrow_left) {
            m_select_all = false;
            m_caret = prev_utf8(text, m_caret);
            reset_blink();
            res.handled = true;
            res.caret_moved = true;
            return res;
        }
        if (lk == LogicalKey::arrow_right) {
            m_select_all = false;
            m_caret = next_utf8(text, m_caret);
            reset_blink();
            res.handled = true;
            res.caret_moved = true;
            return res;
        }
        if (lk == LogicalKey::home) {
            m_select_all = false;
            m_caret = 0;
            reset_blink();
            res.handled = true;
            res.caret_moved = true;
            return res;
        }
        if (lk == LogicalKey::end) {
            m_select_all = false;
            m_caret = text.size();
            reset_blink();
            res.handled = true;
            res.caret_moved = true;
            return res;
        }
        if (lk == LogicalKey::enter || lk == LogicalKey::numpad_enter) {
            res.handled = true;
            res.submitted = true;
            return res;
        }
        return res;
    }

private:
    size_t m_caret{0};
    bool m_select_all{false};
    bool m_caret_visible{true};
    std::chrono::steady_clock::time_point m_blink_time{std::chrono::steady_clock::now()};
};

} // namespace ktui
