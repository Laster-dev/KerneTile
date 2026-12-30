#include <ktui/app/application.hpp>
#include <ktui/animation/frame_clock.hpp>
#include <ktui/animation/motion.hpp>
#include <ktui/pal/clipboard.hpp>
#include <algorithm>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#endif

namespace ktui {

namespace {
LightMutex& app_dispatch_gate_mutex() noexcept {
    static LightMutex s_mtx;
    return s_mtx;
}
bool g_app_accepting_bg_tasks = false;
} // namespace

bool Application::post_task_if_alive(Fn<void()> task) {
    if (!task) return false;
    LightLock lock(app_dispatch_gate_mutex());
    if (!g_app_accepting_bg_tasks || !s_instance) return false;
    s_instance->m_dispatcher.post_task(std::move(task));
    return true;
}

// ==================== ThemeContext 实现 ====================

const Theme& ThemeContext::current() noexcept {
    if (!scope_stack().empty()) {
        return scope_stack().back();
    }
    if (Application* app = Application::current()) {
        return app->current_theme();
    }
    return fallback_theme();
}

// ==================== Application 实现 ====================

Application::Application(std::unique_ptr<IPlatformBackend> backend)
    : theme(Theme::dark()) {
    assert(s_instance == nullptr && "Only one Application instance can exist per process!");
    s_instance = this;

    if (backend) {
        m_backend = std::move(backend);
    } else {
        m_backend = create_platform_backend(false);
    }

    if (m_backend) {
        m_backend->init();
        Clipboard::bind_backend(m_backend.get());
        m_backend->set_event_callback([this](const PlatformEvent& pe) {
            Window* target_raw = nullptr;
            std::shared_ptr<Window> owner_guard;
            if (pe.window_handle != nullptr) {
                for (auto& win : m_windows) {
                    if (!win || win->is_closed()) continue;
                    if (win->platform_window() &&
                        win->platform_window()->get_native_handle() == pe.window_handle) {
                        owner_guard = win;
                        target_raw = win.get();
                        break;
                    }
                    if (Window* popup = win->find_os_popup_by_native_handle(pe.window_handle)) {
                        owner_guard = win;
                        target_raw = popup;
                        break;
                    }
                }
                if (!target_raw) {
                    return; // 已关闭/待销毁窗口的迟到消息直接丢弃，避免误发给主窗口
                }
            } else if (!m_windows.empty()) {
                owner_guard = m_windows.front();
                target_raw = owner_guard.get();
            }
            if (target_raw && !target_raw->is_closed()) {
                target_raw->handle_platform_event(pe);
            }
        });
    }

    m_dispatcher.bind_current_thread_as_ui_thread();
    if (m_backend) {
        IPlatformBackend* backend_raw = m_backend.get();
        auto wake_mtx = m_wake_mutex;
        auto alive = m_backend_alive;
        m_dispatcher.set_wake_callback([backend_raw, wake_mtx, alive]() {
            LightLock lock(*wake_mtx);
            if (*alive && backend_raw) {
                backend_raw->wake();
            }
        });
    }
    {
        LightLock lock(app_dispatch_gate_mutex());
        g_app_accepting_bg_tasks = true;
    }

    // 主题切换时自动刷新全部窗口及其独立 OS 浮窗
    m_theme_sub_id = theme.subscribe([this](const Theme&) {
        auto wins = m_windows;
        for (auto& win : wins) {
            if (win && !win->is_closed()) {
                win->request_redraw();
                if (win->platform_window()) {
                    win->platform_window()->invalidate();
                }
                win->request_redraw_os_popups();
            }
        }
    });

    // 全局动画 / 鼠标光晕开关变更时实时刷新全部窗口
    MotionSettings::set_on_change_callback([]() {
        if (Application* app = Application::current()) {
            auto wins = app->m_windows;
            for (auto& win : wins) {
                if (win && !win->is_closed()) {
                    win->request_redraw();
                    if (win->platform_window()) {
                        win->platform_window()->invalidate();
                    }
                    win->request_redraw_os_popups();
                }
            }
        }
    });
}

Application::~Application() {
    {
        LightLock lock(app_dispatch_gate_mutex());
        g_app_accepting_bg_tasks = false;
    }
    MotionSettings::set_on_change_callback(nullptr);
    {
        LightLock lock(*m_wake_mutex);
        if (m_backend_alive) *m_backend_alive = false;
        m_dispatcher.set_wake_callback(nullptr);
    }
    if (m_theme_sub_id != 0) {
        theme.unsubscribe(m_theme_sub_id);
        m_theme_sub_id = 0;
    }
    // 先销毁所有窗口
    m_windows.clear();

    if (m_backend) {
        Clipboard::bind_backend(nullptr);
        m_backend->shutdown();
    }

    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void Application::step_frame() {
    pump_events(false, 0);
    FrameClock::global().begin_frame();
    FrameClock::global().set_app_tick_active(true);
    AnimationManager::instance().tick_all(FrameClock::global().dt());

    {
        auto wins = m_windows;
        for (auto& win : wins) {
            if (win && !win->is_closed()) {
                if (win->has_pending_gesture_timers()) {
                    win->tick_gestures();
                }
                if (win->has_blinking_cursor()) {
                    win->tick_blinking_cursor();
                }
                win->tick_os_popups();
            }
        }
    }

    {
        auto wins = m_windows;
        for (auto& win : wins) {
            if (win && !win->is_closed() && win->root_render_box()) {
                bool needs_paint = win->needs_redraw() ||
                    win->root_render_box()->needs_paint() || win->root_render_box()->child_needs_paint() ||
                    win->root_render_box()->needs_layout() || win->root_render_box()->child_needs_layout();
                if (needs_paint) {
                    win->render_frame();
                }
                win->render_dirty_os_popups();
            }
        }
    }
    FrameClock::global().set_app_tick_active(false);

    cleanup_closed_windows();

#if defined(__EMSCRIPTEN__)
    if (m_windows.empty()) {
        quit(0);
        emscripten_cancel_main_loop();
    }
#endif
}

int Application::run() {
    m_running = true;
    m_exit_code = 0;

#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop_arg([](void* arg) {
        static_cast<Application*>(arg)->step_frame();
    }, this, 0, 1);
    return m_exit_code;
#elif defined(__ANDROID__)
    // Android 端由 Choreographer 按屏幕刷新率回调 Application::step_frame()
    return m_exit_code;
#else
    auto active_refresh_hz = [this]() -> uint32_t {
        uint32_t max_hz = 0;
        for (const auto& win : m_windows) {
            if (win && !win->is_closed() && win->platform_window()) {
                uint32_t hz = win->platform_window()->refresh_rate();
                if (hz > max_hz) max_hz = hz;
            }
        }
        if (max_hz == 0) max_hz = 60;
        return std::clamp(max_hz, 30u, 240u);
    };

    constexpr auto kFrameJitterTolerance = std::chrono::microseconds(500);
    auto last_render_time = std::chrono::steady_clock::now() - std::chrono::microseconds(1000000 / active_refresh_hz());

    while (m_running) {
        cleanup_closed_windows();
        if (m_windows.empty() || (m_backend && m_backend->quit_requested())) {
            quit(0);
            break;
        }

        const uint32_t hz = active_refresh_hz();
        const auto frame_interval = std::chrono::microseconds(1000000 / hz);
        auto now = std::chrono::steady_clock::now();
        auto elapsed_since_render = now - last_render_time;

        auto check_pending_render = [this]() -> bool {
            bool any_visible = false;
            for (const auto& win : m_windows) {
                if (win && !win->is_closed() && !win->is_minimized() && win->root_render_box()) {
                    any_visible = true;
                    if (win->needs_redraw() ||
                        win->root_render_box()->needs_paint() || win->root_render_box()->child_needs_paint() ||
                        win->root_render_box()->needs_layout() || win->root_render_box()->child_needs_layout() ||
                        win->has_dirty_os_popups()) {
                        return true;
                    }
                }
            }
            return any_visible && AnimationManager::instance().has_active_animations();
        };

        bool has_pending_render = check_pending_render();

        if (has_pending_render) {
            if (elapsed_since_render + kFrameJitterTolerance >= frame_interval) {
                // 到达显示器原生刷新周期，按固定相位步进推进（防止等待截断引入累积帧间隔抖动）
                if (elapsed_since_render > frame_interval * 2) {
                    last_render_time = now;
                } else {
                    last_render_time += frame_interval;
                }
                FrameClock::global().begin_frame(1.0f / static_cast<float>(hz));
                FrameClock::global().set_app_tick_active(true);
                AnimationManager::instance().tick_all(FrameClock::global().dt());
                auto wins = m_windows;
                for (auto& win : wins) {
                    if (win && !win->is_closed() && !win->is_minimized() && win->root_render_box()) {
                        bool needs_paint = win->needs_redraw() ||
                            win->root_render_box()->needs_paint() ||
                            win->root_render_box()->needs_layout() || win->root_render_box()->child_needs_layout();
                        if (needs_paint) {
                            win->render_frame();
                        }
                        win->render_dirty_os_popups();
                    }
                }
                FrameClock::global().set_app_tick_active(false);
                // 渲染完成后重新检查是否仍有后续动画/脏标：单帧交互完毕后立刻进入空闲等待，避免多余 6ms 鼠移盲区
                has_pending_render = check_pending_render();
            }
        }

        uint32_t wait_ms = compute_wait_timeout();
        bool wait_needed = true;
        uint64_t wait_us = static_cast<uint64_t>(wait_ms) * 1000ULL;
        // 若仍有待渲染帧（连续滚动/动效）但未到原生帧节拍，按微秒级高精度定时器精准休眠到下一帧周期
        if (has_pending_render) {
            now = std::chrono::steady_clock::now();
            auto remaining = frame_interval - (now - last_render_time);
            if (remaining > std::chrono::microseconds(250)) {
                const uint64_t rem_us = static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::microseconds>(remaining).count());
                wait_us = (wait_us == 0) ? rem_us : std::min(wait_us, rem_us);
            } else {
                wait_needed = false;
            }
        }

        cleanup_closed_windows();
        if (!m_running || m_windows.empty() || (m_backend && m_backend->quit_requested())) {
            quit(0);
            break;
        }

        if (wait_needed) {
            if (m_backend) {
                m_backend->wait_events_us(wait_us);
            }
            m_dispatcher.process_tasks();
        } else {
            pump_events(false, 0);
        }
        if (m_backend && m_backend->quit_requested()) {
            quit(0);
            break;
        }

        // 精确推进活跃手势定时器 (如长按) 与光标闪烁定时翻转
        {
            auto wins = m_windows;
            for (auto& win : wins) {
                if (win && !win->is_closed()) {
                    if (win->has_pending_gesture_timers()) {
                        win->tick_gestures();
                    }
                    if (win->has_blinking_cursor()) {
                        win->tick_blinking_cursor();
                    }
                    win->tick_os_popups();
                }
            }
        }

        cleanup_closed_windows();

        // 当所有窗口均已关闭且未显示指定保持运行，则退出
        if (m_windows.empty()) {
            quit(0);
            break;
        }
    }

    return m_exit_code;
#endif
}

uint32_t Application::compute_wait_timeout() const {
    bool has_dirty = false;
    bool any_visible = false;
    uint32_t min_blink_wait = 0;
    for (const auto& win : m_windows) {
        if (win && !win->is_closed() && !win->is_minimized()) {
            any_visible = true;
            if (win->needs_redraw()) {
                has_dirty = true;
                break;
            }
            if (win->root_render_box() && (win->root_render_box()->needs_paint() || win->root_render_box()->child_needs_paint() || win->root_render_box()->needs_layout() || win->root_render_box()->child_needs_layout())) {
                has_dirty = true;
                break;
            }
            if (win->has_pending_gesture_timers()) {
                min_blink_wait = (min_blink_wait == 0) ? 16u : std::min(min_blink_wait, 16u);
            }
            if (win->has_blinking_cursor()) {
                uint32_t rem = win->time_until_next_blink_ms();
                if (rem > 0) {
                    min_blink_wait = (min_blink_wait == 0) ? rem : std::min(min_blink_wait, rem);
                } else {
                    has_dirty = true;
                    break;
                }
            }
        }
    }
    if (m_dispatcher.has_pending_tasks()) return 1;
    if (has_dirty || (any_visible && AnimationManager::instance().has_active_animations())) return 8; // 连续动效兜底，run() 中会按微秒级原生帧周期精确收窄
    if (min_blink_wait > 0) return min_blink_wait; // 精确休眠直到下次光标闪烁，0% CPU！
    return 0; // 完全闲置，平台消息队列彻底挂起休眠，0% CPU！
}

void Application::quit(int exit_code) {
    m_running = false;
    m_exit_code = exit_code;
    if (m_backend) {
        m_backend->post_quit(exit_code);
    }
}

void Application::pump_events(bool wait, uint32_t timeout_ms) {
    if (m_backend) {
        if (wait) {
            m_backend->wait_events(timeout_ms);
        } else {
            m_backend->poll_events();
        }
    }

    // 优先消费处理积压的 UI 线程调度任务
    m_dispatcher.process_tasks();
}

void Application::step(float dt) {
    if (dt > 0.0f) {
        FrameClock::global().advance_virtual(dt);
        AnimationManager::instance().tick_all(dt);
    }
    pump_events(false);
    const auto windows = m_windows;
    for (const auto& win : windows) {
        if (win && !win->is_closed() && win->root_render_box()) {
            bool needs_paint = win->needs_redraw() ||
                win->root_render_box()->needs_paint() ||
                win->root_render_box()->needs_layout() || win->root_render_box()->child_needs_layout();
            if (needs_paint) {
                win->render_frame();
            }
            win->render_dirty_os_popups();
        }
    }
    cleanup_closed_windows();
}

std::shared_ptr<Window> Application::create_window(const WindowDesc& desc) {
    if (!m_backend) return nullptr;

    WindowDesc effective_desc = desc;
    if (!effective_desc.transparent && effective_desc.type != WindowType::Popup &&
        Window::hardware_acceleration_enabled()) {
        effective_desc.use_composition = true;
    }
    auto plat_win = m_backend->create_window(effective_desc);
    if (!plat_win) return nullptr;

#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    bool show_titlebar = false;
#else
    bool show_titlebar = desc.custom_titlebar && (desc.type != WindowType::Popup);
#endif
    auto win = std::make_shared<Window>(m_next_window_id++, std::move(plat_win), show_titlebar);
    win->set_dithering_enabled(desc.dithering_enabled);
    win->set_pixel_snapping_enabled(desc.pixel_snapping_enabled);
    win->set_font_gamma_enabled(desc.font_gamma_enabled);
    win->set_acrylic_grain_enabled(desc.acrylic_grain_enabled);
    win->titlebar().on_theme_toggle = [this]() {
        set_theme(current_theme().is_dark ? Theme::light() : Theme::dark());
    };
    m_windows.push_back(win);
    return win;
}

void Application::close_window(uint32_t window_id) {
    for (auto& win : m_windows) {
        if (win && win->id() == window_id) {
            win->close();
            break;
        }
    }
    cleanup_closed_windows();
}

std::shared_ptr<Window> Application::main_window() const {
    return m_windows.empty() ? nullptr : m_windows.front();
}

void Application::cleanup_closed_windows() {
    if (DeferredUnmountQueue::global().is_dispatching()) return;
    const auto windows = m_windows;
    for (const auto& win : windows) {
        if (win) win->flush_closing_os_popups();
    }
    std::erase_if(m_windows, [](const std::shared_ptr<Window>& win) {
        return !win || win->is_closed();
    });
}

} // namespace ktui
