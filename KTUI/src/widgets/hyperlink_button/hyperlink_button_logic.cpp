#include <ktui/widgets/hyperlink_button/hyperlink_button_logic.hpp>

#include <cctype>
#include <cstdlib>
#include <string_view>

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  include <windows.h>
#  include <shellapi.h>
#  undef min
#  undef max
#  undef DrawText
#  undef CreateWindow
#  undef LoadImage
#elif defined(__EMSCRIPTEN__)
#  include <emscripten.h>
#elif !defined(__ANDROID__)
#  include <unistd.h>
#endif

namespace ktui {

namespace {

bool starts_with_ascii_ci(std::string_view s, std::string_view prefix) noexcept {
    if (s.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(s[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i]))) {
            return false;
        }
    }
    return true;
}

} // namespace

bool RenderHyperlinkButton::is_safe_system_uri(const std::string& uri) noexcept {
    if (uri.empty()) return false;
    return starts_with_ascii_ci(uri, "https://") ||
           starts_with_ascii_ci(uri, "http://") ||
           starts_with_ascii_ci(uri, "mailto:") ||
           starts_with_ascii_ci(uri, "ms-settings:") ||
           starts_with_ascii_ci(uri, "ms-windows-store:");
}

bool RenderHyperlinkButton::launch_system_uri(const std::string& uri) {
    if (!is_safe_system_uri(uri)) {
        return false;
    }
#if defined(_WIN32)
    int wlen = ::MultiByteToWideChar(CP_UTF8, 0, uri.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return false;
    std::wstring wuri(static_cast<size_t>(wlen), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, uri.c_str(), -1, wuri.data(), wlen);
    INT_PTR res = reinterpret_cast<INT_PTR>(::ShellExecuteW(
        nullptr, L"open", wuri.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    return res > 32;
#elif defined(__EMSCRIPTEN__)
    EM_ASM({
        try {
            var u = UTF8ToString($0);
            window.open(u, '_blank', 'noopener,noreferrer');
        } catch (e) {}
    }, uri.c_str());
    return true;
#elif defined(__APPLE__)
    pid_t pid = ::fork();
    if (pid == 0) {
        ::execlp("open", "open", uri.c_str(), static_cast<char*>(nullptr));
        ::_exit(127);
    }
    return pid > 0;
#elif !defined(__ANDROID__)
    pid_t pid = ::fork();
    if (pid == 0) {
        ::execlp("xdg-open", "xdg-open", uri.c_str(), static_cast<char*>(nullptr));
        ::_exit(127);
    }
    return pid > 0;
#else
    return false;
#endif
}

void RenderHyperlinkButton::set_child_box(std::shared_ptr<RenderBox> child) {
    if (m_child_box == child) return;
    if (m_child_box) {
        remove_child(m_child_box.get());
    }
    m_child_box = std::move(child);
    if (m_child_box) {
        append_child(m_child_box.get());
    }
    mark_needs_layout();
}

InputMessageResult RenderHyperlinkButton::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderHyperlinkButton::set_disabled(bool disabled) {
    m_data.disabled = disabled;
    if (m_state.is_disabled != disabled) {
        m_state.is_disabled = disabled;
        cursor_shape = m_state.is_disabled ? CursorShape::Forbidden : CursorShape::PointingHand;
        if (m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            is_active = false;
            dispatch_style_event(HyperlinkButtonStyleEvent{HyperlinkButtonStyleEvent::Kind::StateReset});
        }
        mark_needs_paint();
    }
}

void RenderHyperlinkButton::apply_custom_overrides(std::optional<Color> bg,
                                                   std::optional<Color> hover,
                                                   std::optional<Color> active,
                                                   std::optional<Color> txt,
                                                   std::optional<Color> hover_txt,
                                                   std::optional<Color> pressed_txt,
                                                   std::optional<Color> visited_txt,
                                                   std::optional<Color> border,
                                                   std::optional<float> h,
                                                   std::optional<float> radius,
                                                   std::optional<EdgeInsets> pad,
                                                   std::optional<float> font_sz,
                                                   float border_w,
                                                   bool border_w_explicit) {
    m_style_config.custom_bg = bg;
    m_style_config.custom_hover = hover;
    m_style_config.custom_active = active;
    m_style_config.custom_text = txt;
    m_style_config.custom_hover_text = hover_txt;
    m_style_config.custom_pressed_text = pressed_txt;
    m_style_config.custom_visited_text = visited_txt;
    m_style_config.custom_border = border;
    m_style_config.custom_height = h;
    m_style_config.custom_radius = radius;
    m_style_config.custom_padding = pad;
    m_style_config.custom_font_size = font_sz;
    m_style_config.border_width = border_w;
    m_style_config.border_width_explicit = border_w_explicit;
}

ResolvedHyperlinkButtonStyle RenderHyperlinkButton::resolve_current_style() const {
    const Theme& theme = ThemeContext::current();
    return m_style ? m_style->resolve_tokens(m_style_config, m_state, theme)
                   : HyperlinkButtonStyleResolver::resolve(m_style_config, m_state, theme);
}

void RenderHyperlinkButton::perform_layout() {
    if (!m_style) {
        m_style = StyleRegistry::create<IHyperlinkButtonStyle, FluentHyperlinkButtonStyle>();
    }
    m_size = m_style->measure(m_data, m_state, m_style_config,
                              m_constraints, ThemeContext::current(), m_child_box.get());
}

void RenderHyperlinkButton::paint(PaintContext& context) {
    if (!m_style) {
        m_style = StyleRegistry::create<IHyperlinkButtonStyle, FluentHyperlinkButtonStyle>();
    }
    m_style->paint(context, bounds(), m_data, m_state, m_style_config,
                   ThemeContext::current(), material_override(), m_child_box.get(), *this);
}

void RenderHyperlinkButton::trigger_activate() {
    if (m_state.is_disabled) return;

    if (m_data.track_visited && !m_state.is_visited) {
        m_data.visited = true;
        m_state.is_visited = true;
        mark_needs_paint();
    }

    if (m_on_click) {
        m_on_click();
    }

    if (!m_data.navigate_uri.empty()) {
        if (m_on_navigate) {
            m_on_navigate(m_data.navigate_uri);
        } else if (!m_suppress_os_navigation) {
            launch_system_uri(m_data.navigate_uri);
        }
    }
}

void RenderHyperlinkButton::dispatch_style_event(const HyperlinkButtonStyleEvent& ev) {
    if (m_style) {
        m_style->on_event(ev, m_data, m_state, m_style_config, ThemeContext::current(), *this);
    }
}

void RenderHyperlinkButton::setup_behavior() {
    m_tap_recognizer.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.button == PointerButton::Primary;
    };

    m_tap_recognizer.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        is_active = true;

        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::PressDown;
        sev.local_pos = ev.local_position;
        sev.bounds_size = m_size;
        sev.is_touch = ev.is_touch();
        dispatch_style_event(sev);
        mark_needs_paint();
    };

    m_tap_recognizer.on_tap = [this](const PointerEvent& ev) {
        m_arena_tap_active = false;
        const bool inside = ev.is_touch()
            ? touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(ev.local_position)
            : bounds().contains(ev.local_position);
        m_state.is_pressed = false;
        is_active = false;
        if (ev.is_touch()) {
            m_state.is_hovered = false;
            is_hovered = false;
        }

        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::PressUp;
        sev.local_pos = ev.local_position;
        sev.bounds_size = m_size;
        sev.is_touch = ev.is_touch();
        dispatch_style_event(sev);
        mark_needs_paint();

        if (inside && !m_state.is_disabled) {
            trigger_activate();
        }
    };

    m_tap_recognizer.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        const bool was_pressed = m_state.is_pressed || is_active;
        m_state.is_pressed = false;
        is_active = false;

        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::PointerCancel;
        sev.bounds_size = m_size;
        dispatch_style_event(sev);

        if (was_pressed) {
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap_recognizer);

    on_pointer_enter = [this](PointerEvent& ev) {
        if (!m_state.is_disabled) {
            m_state.is_hovered = true;
            is_hovered = true;

            HyperlinkButtonStyleEvent sev;
            sev.kind = HyperlinkButtonStyleEvent::Kind::PointerEnter;
            sev.local_pos = ev.local_position;
            sev.bounds_size = m_size;
            sev.is_touch = ev.is_touch();
            dispatch_style_event(sev);
            mark_needs_paint();
        }
    };

    on_pointer_hover = [this](PointerEvent& ev) {
        if (!m_state.is_disabled) {
            HyperlinkButtonStyleEvent sev;
            sev.kind = HyperlinkButtonStyleEvent::Kind::PointerHover;
            sev.local_pos = ev.local_position;
            sev.bounds_size = m_size;
            sev.is_touch = (ev.device_kind == PointerDeviceKind::Touch);
            dispatch_style_event(sev);
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = false;
        if (!m_state.is_disabled) {
            if (m_state.is_hovered || m_state.is_pressed || is_hovered || is_active) {
                need_paint = true;
            }
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            is_active = false;
        }
        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::PointerExit;
        sev.bounds_size = m_size;
        dispatch_style_event(sev);
        if (need_paint) {
            mark_needs_paint();
        }
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        const bool need_paint = m_state.is_pressed || m_state.is_hovered;
        m_state.is_pressed = false;
        m_state.is_hovered = false;
        is_hovered = false;
        is_active = false;

        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::PointerCancel;
        sev.bounds_size = m_size;
        dispatch_style_event(sev);
        if (need_paint) {
            mark_needs_paint();
        }
    };

    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            is_active = true;

            HyperlinkButtonStyleEvent sev;
            sev.kind = HyperlinkButtonStyleEvent::Kind::PressDown;
            sev.local_pos = ev.local_position;
            sev.bounds_size = m_size;
            sev.is_touch = ev.is_touch();
            dispatch_style_event(sev);
            mark_needs_paint();
        }
    };

    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (!m_state.is_disabled && ev.button == PointerButton::Primary) {
            if (!m_state.is_pressed) return;
            const bool inside = ev.is_touch()
                ? touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(ev.local_position)
                : m_state.is_hovered;
            const bool should_click = inside;
            m_state.is_pressed = false;
            is_active = false;

            HyperlinkButtonStyleEvent sev;
            sev.kind = HyperlinkButtonStyleEvent::Kind::PressUp;
            sev.local_pos = ev.local_position;
            sev.bounds_size = m_size;
            sev.is_touch = ev.is_touch();
            dispatch_style_event(sev);
            mark_needs_paint();

            if (should_click) {
                trigger_activate();
            }
        }
    };

    on_focus = [this](FocusEvent& ev) {
        m_state.is_focused = ev.gained_focus;
        HyperlinkButtonStyleEvent sev;
        sev.kind = HyperlinkButtonStyleEvent::Kind::FocusChanged;
        sev.gained_focus = ev.gained_focus;
        sev.bounds_size = m_size;
        dispatch_style_event(sev);
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (!m_state.is_disabled && ev.is_down()) {
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                HyperlinkButtonStyleEvent sev;
                sev.kind = HyperlinkButtonStyleEvent::Kind::Activate;
                sev.bounds_size = m_size;
                dispatch_style_event(sev);
                mark_needs_paint();
                trigger_activate();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
