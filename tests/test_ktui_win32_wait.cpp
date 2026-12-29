#include <ktui/app/application.hpp>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <thread>

static int test_message_pump() {
    using namespace std::chrono_literals;
    auto backend = ktui::create_platform_backend();
    if (!backend || !backend->init()) return 1;

    // Keep the real HWND hidden so the test neither takes focus nor receives desktop input.
    auto window = backend->create_window(ktui::WindowDesc{});
    if (!window) return 1;
    auto hwnd = static_cast<HWND>(window->get_native_handle());
    if (!IsWindow(hwnd)) return 1;

    int hovers = 0;
    float last_x = 0.0f;
    backend->set_event_callback([&](const ktui::PlatformEvent& event) {
        if (event.type == ktui::PlatformEventType::PointerHover) {
            ++hovers;
            last_x = event.position.x;
        }
    });
    for (int x : {10, 20, 30}) {
        if (!PostMessageW(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(x, 10))) return 1;
    }
    backend->poll_events();
    if (hovers != 1 || std::abs(last_x * window->dpi_scale() - 30.0f) > 0.01f) {
        std::fprintf(stderr, "Expected one coalesced move at the last position\n");
        return 1;
    }

    // Simulate a live chart after the mouse stops. Query from another thread without
    // sending a message to the window, which would itself reset the hung window timer.
    auto probe = std::async(std::launch::async, [hwnd] {
        std::this_thread::sleep_for(6s);
        return IsHungAppWindow(hwnd);
    });
    while (probe.wait_for(0s) != std::future_status::ready) {
        backend->wait_events_us(6000);
    }
    if (probe.get()) {
        std::fprintf(stderr, "Windows marked a continuously pumping window as hung\n");
        return 1;
    }

    int paints = 0, resizes = 0;
    window->on_paint_requested([&] { ++paints; });
    window->on_resized([&](ktui::Vec2) { ++resizes; });
    const auto original = window->size();
    SendMessageW(hwnd, WM_SIZE, SIZE_MINIMIZED, 0);
    SendMessageW(hwnd, WM_PAINT, 0, 0);
    if (paints || resizes || window->size().x != original.x || window->size().y != original.y) {
        std::fprintf(stderr, "Minimizing triggered a layout or paint\n");
        return 1;
    }
    SendMessageW(hwnd, WM_SIZE, SIZE_RESTORED, MAKELPARAM(640, 480));
    if (resizes != 1 || paints) return 1;
    SendMessageW(hwnd, WM_PAINT, 0, 0);
    if (paints != 1) return 1;

    // A forwarded input callback may destroy the HWND before its window procedure returns.
    backend->set_event_callback([&](const ktui::PlatformEvent& event) {
        if (event.type == ktui::PlatformEventType::PointerHover) window->close();
    });
    SendMessageW(hwnd, WM_MOUSEMOVE, 0, MAKELPARAM(15, 10));
    if (IsWindow(hwnd) || window->get_native_handle()) return 1;
    return 0;
}

int main() {
    if (test_message_pump() != 0) return 1;
    ktui::Application app;
    auto win = app.create_window();
    if (!win) return 1;
    HWND hwnd = static_cast<HWND>(win->platform_window()->get_native_handle());
    int requests = 0;
    win->on_close([&] { ++requests; return false; });
    SendMessageW(hwnd, WM_CLOSE, 0, 0);
    if (requests != 1 || !IsWindow(hwnd)) return 1;
    bool closed_immediately = false;
    app.dispatcher().post_task([&] {
        win->close();
        closed_immediately = !IsWindow(hwnd);
        app.quit(0);
    });
    app.run();
    if (!closed_immediately || requests != 1 || IsWindow(hwnd)) {
        std::fprintf(stderr, "Programmatic close must destroy the HWND before quit\n");
        return 1;
    }
    return 0;
}
