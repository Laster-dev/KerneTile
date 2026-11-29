#pragma once

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <ktui/a11y/semantics.hpp>
#include <windows.h>
#include <cstdint>

namespace ktui {

// Windows 原生 UI Automation 桥接封装 (懒加载 uiautomationcore.dll，零异常/零 RTTI)
class Win32UiaHost {
public:
    Win32UiaHost() = default;
    ~Win32UiaHost();

    Win32UiaHost(const Win32UiaHost&) = delete;
    Win32UiaHost& operator=(const Win32UiaHost&) = delete;

    void attach(HWND hwnd, IA11yBridge* bridge, float dpi_scale) noexcept;
    void set_dpi_scale(float dpi_scale) noexcept;
    void detach() noexcept;

    [[nodiscard]] bool is_active() const noexcept { return m_active; }

    // 响应 WM_GETOBJECT；若成功处理返回 true 并写入 lresult
    bool handle_get_object(WPARAM wparam, LPARAM lparam, LRESULT& out_result);

    void notify_focus_changed(uint32_t node_id);
    void notify_tree_updated();

private:
    struct Impl;
    Impl* m_impl{nullptr};
    bool m_active{false};
};

} // namespace ktui

#endif // defined(_WIN32)
