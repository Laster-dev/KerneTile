#pragma once

#include <ktui/app/window.hpp>
#include <ktui/tree/overlay.hpp>

#include <cstdint>
#include <memory>

namespace ktui {

// RAII 浮层弹窗句柄 (PopupHandle)
// 统一接管 OverlayEntry 生命周期：
// 1. 宿主控件析构时自动安全关闭浮层，无需手写析构清理与 m_alive 哨兵
// 2. 浮层被外部点击/Esc/窗口缩放关闭时自动归零句柄并安全回调宿主
class PopupHandle {
public:
    PopupHandle() noexcept = default;
    ~PopupHandle() { close(); }

    PopupHandle(const PopupHandle&) = delete;
    PopupHandle& operator=(const PopupHandle&) = delete;

    PopupHandle(PopupHandle&&) noexcept = default;
    PopupHandle& operator=(PopupHandle&& other) noexcept {
        if (this != &other) {
            close();
            m_state = std::move(other.m_state);
        }
        return *this;
    }

    [[nodiscard]] Window* host_window() const noexcept {
        return m_state ? m_state->window.get() : nullptr;
    }
    [[nodiscard]] bool is_open() const noexcept { return id() != 0; }
    [[nodiscard]] uint64_t id() const noexcept { return host_window() ? m_state->id : 0; }
    [[nodiscard]] std::shared_ptr<bool> lifetime_token() const noexcept {
        return m_state ? m_state->alive : nullptr;
    }

    bool open(Window& win, OverlayEntry entry, Fn<void()> on_closed = nullptr) {
        const auto host = win.ref();
        close();
        if (!host) return false;
        auto state = std::make_shared<State>();
        m_state = state;
        state->window = host;
        auto prev_dismiss = std::move(entry.on_dismiss);
        // A handle may move while open. Never capture the handle's address.
        entry.on_dismiss = [weak = std::weak_ptr<State>(state), prev = std::move(prev_dismiss),
                            on_closed = std::move(on_closed)]() mutable {
            auto current = weak.lock();
            if (!current || !*current->alive) return;
            current->id = 0;
            current->window = {};
            if (prev) prev();
            if (*current->alive && on_closed) on_closed();
            *current->alive = false;
        };
        state->id = win.show_overlay(std::move(entry));
        if (!state->id) {
            state->window = {};
            *state->alive = false;
        }
        return state->id && state->window;
    }

    void attach_external(Window* win, uint64_t id) {
        reset_tracking();
        if (id && win) {
            m_state = std::make_shared<State>();
            m_state->window = WindowRef(win);
            m_state->id = id;
        }
    }

    void reset_tracking() noexcept {
        if (m_state) *m_state->alive = false;
        m_state.reset();
    }

    void close() {
        const auto overlay_id = id();
        auto* host = host_window();
        reset_tracking();
        if (host && overlay_id) host->hide_overlay(overlay_id);
    }

private:
    struct State {
        uint64_t id{};
        WindowRef window;
        std::shared_ptr<bool> alive{std::make_shared<bool>(true)};
    };
    std::shared_ptr<State> m_state;
};

} // namespace ktui
