#include <ktui/pal/platform_backend.hpp>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <future>
#include <thread>

int main() {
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
    return 0;
}
