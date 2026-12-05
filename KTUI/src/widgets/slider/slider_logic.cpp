#include <ktui/widgets/slider/slider_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderSlider::handle_input_message(const InputMessage& msg) {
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

void RenderSlider::set_value(float val, bool notify) {
    float clamped = quantize_val(val);
    if (std::abs(m_data.value - clamped) > 0.0001f) {
        m_data.value = clamped;
        if (notify && m_data.on_change) {
            m_data.on_change(m_data.value);
        }
        mark_needs_paint();
    }
}

void RenderSlider::set_range_values(float start_val, float end_val, bool notify) {
    float s = quantize_val(start_val);
    float e = quantize_val(end_val);
    if (s > e) std::swap(s, e);
    if (std::abs(m_data.range_start - s) > 0.0001f || std::abs(m_data.range_end - e) > 0.0001f) {
        m_data.range_start = s;
        m_data.range_end = e;
        if (notify && m_data.on_range_changed) {
            m_data.on_range_changed(m_data.range_start, m_data.range_end);
        }
        mark_needs_paint();
    }
}

bool RenderSlider::perform_a11y_action(const A11yAction& action) {
    if (m_state.is_disabled) return false;
    const float step = m_data.step > 0.0f ? m_data.step : (m_data.max_value - m_data.min_value) * 0.05f;
    auto apply_val = [&](float target) {
        if (m_data.range_mode) {
            if (m_active_thumb == 0) {
                set_range_values(std::min(target, m_data.range_end), m_data.range_end, true);
            } else {
                set_range_values(m_data.range_start, std::max(target, m_data.range_start), true);
            }
        } else {
            set_value(target, true);
        }
    };
    const float cur = m_data.range_mode
        ? ((m_active_thumb == 0) ? m_data.range_start : m_data.range_end)
        : m_data.value;
    if (action.kind == A11yActionKind::SetRangeValue) {
        apply_val(static_cast<float>(action.numeric_value));
        return true;
    }
    if (action.kind == A11yActionKind::Increment) {
        apply_val(cur + step);
        return true;
    }
    if (action.kind == A11yActionKind::Decrement) {
        apply_val(cur - step);
        return true;
    }
    return false;
}

void RenderSlider::set_extended_props(SliderOrientation orientation,
                            float height,
                            float tick_frequency,
                            bool show_ticks,
                            bool range_mode,
                            float range_start,
                            float range_end,
                            Fn<void(float, float)> on_range_changed) {
    bool layout_dirty = (m_data.orientation != orientation) ||
                        (std::abs(m_data.height - height) > 0.001f) ||
                        (m_data.show_ticks != show_ticks) ||
                        (std::abs(m_data.tick_frequency - tick_frequency) > 0.001f);
    m_data.orientation = orientation;
    if (height > 0.0f) m_data.height = height;
    m_data.tick_frequency = std::max(0.0f, tick_frequency);
    m_data.show_ticks = show_ticks;
    m_data.range_mode = range_mode;
    m_data.on_range_changed = std::move(on_range_changed);
    set_range_values(range_start, range_end, false);
    if (layout_dirty) mark_needs_layout();
    else mark_needs_paint();
}

void RenderSlider::set_track_size(float track_h, float thumb_r, float width) {
    bool changed = false;
    if (track_h > 0.0f && std::abs(m_data.track_height - track_h) > 0.001f) {
        m_data.track_height = track_h;
        changed = true;
    }
    if (thumb_r > 0.0f && std::abs(m_data.thumb_radius - thumb_r) > 0.001f) {
        m_data.thumb_radius = thumb_r;
        changed = true;
    }
    if (width > 0.0f && std::abs(m_data.width - width) > 0.001f) {
        m_data.width = width;
        changed = true;
    }
    if (changed) {
        mark_needs_layout();
    }
}

void RenderSlider::perform_layout() {
    const bool has_ticks = (m_data.tick_frequency > 0.0f || m_data.show_ticks);
    if (m_data.orientation == SliderOrientation::Vertical) {
        float pref_w = has_ticks ? 40.0f : 32.0f;
        float pref_h = (m_data.height > 40.0f) ? m_data.height : 180.0f;
        set_size(Vec2{m_constraints.constrain_width(pref_w), m_constraints.constrain_height(pref_h)});
    } else {
        float pref_w = m_data.width > 0.0f ? m_data.width : 180.0f;
        float pref_h = has_ticks ? std::max(38.0f, m_data.height) : (m_data.height > 0.0f ? m_data.height : 32.0f);
        set_size(Vec2{m_constraints.constrain_width(pref_w), m_constraints.constrain_height(pref_h)});
    }
}

void RenderSlider::paint(PaintContext& ctx) {
    update_animations();

    const Theme& theme = ThemeContext::current();
    const bool vertical = (m_data.orientation == SliderOrientation::Vertical);
    ResolvedSliderStyle style = SliderStyleResolver::resolve(
        m_data, m_state, theme, m_hover_progress, m_press_progress);

    const float thumb_r = style.thumb_radius;
    const float span = m_data.max_value - m_data.min_value;
    const bool smooth_drag = m_state.is_dragging && (m_data.step <= 0.0f || (span > 0.0f && m_data.step <= span * 0.02f));

    auto draw_thumb = [&](float cx, float cy, float hover_p, float press_p) {
        ResolvedSliderStyle ts = SliderStyleResolver::resolve(m_data, m_state, theme, hover_p, press_p);
        float cur_r = thumb_r * ts.thumb_scale;
        Rect thumb_rect = Rect::from_xywh(cx - cur_r, cy - cur_r, cur_r * 2.0f, cur_r * 2.0f);

        if (!m_state.is_disabled && ts.shadow_color.a > 0.001f) {
            Color shadow_outer = ts.shadow_color;
            shadow_outer.a *= 0.45f;
            float sr1 = cur_r + 1.5f;
            ctx.draw_rect(Rect::from_xywh(cx - sr1, cy - sr1 + 1.5f, sr1 * 2.0f, sr1 * 2.0f),
                          shadow_outer, sr1, 0.0f);

            Color shadow_inner = ts.shadow_color;
            shadow_inner.a *= 0.80f;
            float sr2 = cur_r + 0.5f;
            ctx.draw_rect(Rect::from_xywh(cx - sr2, cy - sr2 + 0.8f, sr2 * 2.0f, sr2 * 2.0f),
                          shadow_inner, sr2, 0.0f);
        }

        ctx.draw_rect(thumb_rect, ts.thumb_fill, cur_r, 0.0f);
        if (ts.border_width > 0.0f && ts.thumb_border.a > 0.001f) {
            ctx.draw_rect(thumb_rect, ts.thumb_border, cur_r, ts.border_width);
        }
        if (ts.core_radius > 0.1f) {
            Rect core_rect = Rect::from_xywh(cx - ts.core_radius, cy - ts.core_radius,
                                             ts.core_radius * 2.0f, ts.core_radius * 2.0f);
            ctx.draw_rect(core_rect, ts.thumb_core, ts.core_radius, 0.0f);
        }
    };

    // 计算刻度步长
    float tick_step = 0.0f;
    if (m_data.tick_frequency > 0.0f) {
        tick_step = m_data.tick_frequency;
    } else if (m_data.show_ticks && m_data.step > 0.0f) {
        tick_step = m_data.step;
    } else if (m_data.step > 0.0f) {
        int sc = static_cast<int>(std::round(span / m_data.step));
        if (sc >= 2 && sc <= 24) tick_step = m_data.step;
    }

    if (!vertical) {
        const float track_x = thumb_r;
        const float track_w = std::max(0.0f, size().x - thumb_r * 2.0f);
        const float thumb_cy = (tick_step > 0.0f) ? std::max(thumb_r + 1.0f, size().y * 0.5f - 3.0f) : (size().y * 0.5f);
        const float track_y = thumb_cy - style.track_height * 0.5f;

        // 1. 未激活底槽 (可选凹槽解析高斯内阴影)
        const Rect track_rect = Rect::from_xywh(track_x, track_y, track_w, style.track_height);
        ctx.draw_rect(track_rect, style.track_inactive, style.track_height * 0.5f, 0.0f);
        if (m_inset_shadow) {
            const Color sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.45f} : Color{0.0f, 0.04f, 0.12f, 0.22f};
            ctx.draw_inset_shadow(track_rect, sh, style.track_height * 0.5f, 2.5f, 0.3f, Vec2{0.0f, 1.0f});
        }

        // 2. 激活高亮轨
        if (m_data.range_mode) {
            float ns = (smooth_drag && m_active_thumb == 0) ? m_drag_norm : normalize_val(m_data.range_start);
            float ne = (smooth_drag && m_active_thumb == 1) ? m_drag_norm : normalize_val(m_data.range_end);
            if (ns > ne) std::swap(ns, ne);
            float ax = track_x + track_w * ns;
            float aw = std::max(0.0f, track_w * (ne - ns));
            if (aw > 0.5f) {
                ctx.draw_rect(Rect::from_xywh(ax, track_y, aw, style.track_height),
                              style.track_active, style.track_height * 0.5f, 0.0f);
            }

            // 3. 刻度线
            if (tick_step > 0.0f && span > 0.0f) {
                int tc = static_cast<int>(std::round(span / tick_step));
                if (tc >= 2 && tc <= 40) {
                    float ty = track_y + style.track_height + 6.0f;
                    for (int i = 0; i <= tc; ++i) {
                        float tx = track_x + track_w * (static_cast<float>(i) / static_cast<float>(tc));
                        ctx.draw_rect(Rect::from_xywh(tx - 0.5f, ty, 1.0f, 5.0f), style.tick_color, 0.5f, 0.0f);
                    }
                }
            }

            // 4. 双手柄
            float hp0 = (m_hovered_thumb == 0 || (m_state.is_dragging && m_active_thumb == 0)) ? m_hover_progress : 0.0f;
            float pp0 = (m_state.is_dragging && m_active_thumb == 0) ? m_press_progress : 0.0f;
            float hp1 = (m_hovered_thumb == 1 || (m_state.is_dragging && m_active_thumb == 1)) ? m_hover_progress : 0.0f;
            float pp1 = (m_state.is_dragging && m_active_thumb == 1) ? m_press_progress : 0.0f;
            draw_thumb(track_x + track_w * ns, thumb_cy, hp0, pp0);
            draw_thumb(track_x + track_w * ne, thumb_cy, hp1, pp1);
        } else {
            const float norm = smooth_drag ? m_drag_norm : normalized_value();
            if (norm > 0.001f) {
                ctx.draw_rect(Rect::from_xywh(track_x, track_y, track_w * norm, style.track_height),
                              style.track_active, style.track_height * 0.5f, 0.0f);
            }

            if (tick_step > 0.0f && span > 0.0f) {
                int tc = static_cast<int>(std::round(span / tick_step));
                if (tc >= 2 && tc <= 40) {
                    float ty = track_y + style.track_height + 6.0f;
                    for (int i = 0; i <= tc; ++i) {
                        float tx = track_x + track_w * (static_cast<float>(i) / static_cast<float>(tc));
                        ctx.draw_rect(Rect::from_xywh(tx - 0.5f, ty, 1.0f, 5.0f), style.tick_color, 0.5f, 0.0f);
                    }
                }
            }

            draw_thumb(track_x + track_w * norm, thumb_cy, m_hover_progress, m_press_progress);
        }
    } else {
        // 竖向滑块 (WinUI 3 Vertical Slider: 底部为 min_value，顶部为 max_value)
        const float track_y = thumb_r;
        const float track_h = std::max(0.0f, size().y - thumb_r * 2.0f);
        const float thumb_cx = (tick_step > 0.0f) ? std::max(thumb_r + 1.0f, size().x * 0.5f - 3.0f) : (size().x * 0.5f);
        const float track_x = thumb_cx - style.track_height * 0.5f;

        const Rect vtrack_rect = Rect::from_xywh(track_x, track_y, style.track_height, track_h);
        ctx.draw_rect(vtrack_rect, style.track_inactive, style.track_height * 0.5f, 0.0f);
        if (m_inset_shadow) {
            const Color sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.45f} : Color{0.0f, 0.04f, 0.12f, 0.22f};
            ctx.draw_inset_shadow(vtrack_rect, sh, style.track_height * 0.5f, 2.5f, 0.3f, Vec2{1.0f, 0.0f});
        }

        if (m_data.range_mode) {
            float ns = (smooth_drag && m_active_thumb == 0) ? m_drag_norm : normalize_val(m_data.range_start);
            float ne = (smooth_drag && m_active_thumb == 1) ? m_drag_norm : normalize_val(m_data.range_end);
            if (ns > ne) std::swap(ns, ne);
            float y_top = track_y + track_h * (1.0f - ne);
            float y_bot = track_y + track_h * (1.0f - ns);
            if (y_bot - y_top > 0.5f) {
                ctx.draw_rect(Rect::from_xywh(track_x, y_top, style.track_height, y_bot - y_top),
                              style.track_active, style.track_height * 0.5f, 0.0f);
            }

            if (tick_step > 0.0f && span > 0.0f) {
                int tc = static_cast<int>(std::round(span / tick_step));
                if (tc >= 2 && tc <= 40) {
                    float tx = track_x + style.track_height + 6.0f;
                    for (int i = 0; i <= tc; ++i) {
                        float ty = track_y + track_h * (static_cast<float>(i) / static_cast<float>(tc));
                        ctx.draw_rect(Rect::from_xywh(tx, ty - 0.5f, 5.0f, 1.0f), style.tick_color, 0.5f, 0.0f);
                    }
                }
            }

            float hp0 = (m_hovered_thumb == 0 || (m_state.is_dragging && m_active_thumb == 0)) ? m_hover_progress : 0.0f;
            float pp0 = (m_state.is_dragging && m_active_thumb == 0) ? m_press_progress : 0.0f;
            float hp1 = (m_hovered_thumb == 1 || (m_state.is_dragging && m_active_thumb == 1)) ? m_hover_progress : 0.0f;
            float pp1 = (m_state.is_dragging && m_active_thumb == 1) ? m_press_progress : 0.0f;
            draw_thumb(thumb_cx, y_bot, hp0, pp0);
            draw_thumb(thumb_cx, y_top, hp1, pp1);
        } else {
            const float norm = smooth_drag ? m_drag_norm : normalized_value();
            float active_h = track_h * norm;
            float thumb_cy = track_y + track_h * (1.0f - norm);
            if (active_h > 0.5f) {
                ctx.draw_rect(Rect::from_xywh(track_x, thumb_cy, style.track_height, active_h),
                              style.track_active, style.track_height * 0.5f, 0.0f);
            }

            if (tick_step > 0.0f && span > 0.0f) {
                int tc = static_cast<int>(std::round(span / tick_step));
                if (tc >= 2 && tc <= 40) {
                    float tx = track_x + style.track_height + 6.0f;
                    for (int i = 0; i <= tc; ++i) {
                        float ty = track_y + track_h * (static_cast<float>(i) / static_cast<float>(tc));
                        ctx.draw_rect(Rect::from_xywh(tx, ty - 0.5f, 5.0f, 1.0f), style.tick_color, 0.5f, 0.0f);
                    }
                }
            }

            draw_thumb(thumb_cx, thumb_cy, m_hover_progress, m_press_progress);
        }
    }
}

void RenderSlider::setup_behavior() {
    auto configure_drag = [this](DragGestureRecognizer& drag, bool is_vertical_drag) {
        drag.allow_pointer_predicate = [this, is_vertical_drag](const PointerEvent& ev) {
            if (m_state.is_disabled || ev.button != PointerButton::Primary) return false;
            const bool vertical = (m_data.orientation == SliderOrientation::Vertical);
            return vertical == is_vertical_drag;
        };
        // 桌面端与竖向滑块按下即抢占拖拽；水平滑块触控端采用更灵敏的水平阈值 (6px < ScrollView 10px)，
        // 水平拖动立即锁定滑块、纯竖直滑屏仍可流畅滚动父级 ScrollView
        drag.slop_override = 6.0f;
        drag.should_eager_accept_on_down = [this, is_vertical_drag](const PointerEvent& ev) {
            return !m_state.is_disabled && (!ev.is_touch() || is_vertical_drag);
        };
        drag.on_start = [this](const DragStartDetails& d) {
            if (m_state.is_disabled) return;
            m_state.is_pressed = true;
            m_state.is_dragging = true;
            m_last_anim_time = std::chrono::steady_clock::now();
            if (m_data.range_mode) {
                m_active_thumb = pick_closest_thumb(pos_to_norm(d.local_position));
                m_hovered_thumb = m_active_thumb;
            }
            update_value_from_pos(d.local_position);
            mark_needs_paint();
        };
        drag.on_update = [this](const DragUpdateDetails& d) {
            if (m_state.is_disabled || !m_state.is_dragging) return;
            update_value_from_pos(d.local_position);
            mark_needs_paint();
        };
        drag.on_end = [this](const DragEndDetails& d) {
            if (!m_state.is_dragging && !m_state.is_pressed) return;
            m_state.is_pressed = false;
            m_state.is_dragging = false;
            if (d.device_kind == PointerDeviceKind::Touch) {
                m_state.is_hovered = false;
                m_hovered_thumb = -1;
            }
            m_last_anim_time = std::chrono::steady_clock::now();
            if (!m_data.range_mode && m_data.on_change_end) {
                m_data.on_change_end(m_data.value);
            }
            mark_needs_paint();
        };
        drag.on_cancel = [this]() {
            m_state.is_pressed = false;
            m_state.is_dragging = false;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        };
        add_recognizer(&drag);
    };
    configure_drag(m_h_drag, false);
    configure_drag(m_v_drag, true);

    // 触控轻点轨道直接定位数值（由 GestureArena 保护，上下滑屏时自动取消）
    m_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && ev.is_touch() && ev.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_state.is_pressed = true;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& ev) {
        m_state.is_pressed = false;
        m_state.is_hovered = false;
        m_hovered_thumb = -1;
        m_last_anim_time = std::chrono::steady_clock::now();
        if (!m_state.is_disabled) {
            if (ev.is_touch()) Window::trigger_haptic_global(HapticFeedbackKind::SelectionClick);
            if (m_data.range_mode) {
                m_active_thumb = pick_closest_thumb(pos_to_norm(ev.local_position));
            }
            update_value_from_pos(ev.local_position);
            if (!m_data.range_mode && m_data.on_change_end) {
                m_data.on_change_end(m_data.value);
            }
        }
        mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_state.is_pressed = false;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent& e) {
        if (m_state.is_disabled) return;
        m_state.is_hovered = true;
        if (m_data.range_mode) m_hovered_thumb = pick_closest_thumb(pos_to_norm(e.local_position));
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };

    on_pointer_hover = [this](PointerEvent& e) {
        if (m_state.is_disabled) return;
        if (m_data.range_mode) {
            int ht = pick_closest_thumb(pos_to_norm(e.local_position));
            if (ht != m_hovered_thumb) {
                m_hovered_thumb = ht;
                mark_needs_paint();
            }
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        m_state.is_hovered = false;
        m_hovered_thumb = -1;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_state.is_pressed = false;
        m_state.is_dragging = false;
        m_state.is_hovered = false;
        m_hovered_thumb = -1;
        m_last_anim_time = std::chrono::steady_clock::now();
        mark_needs_paint();
    };

    on_focus = [this](FocusEvent& e) {
        m_state.is_focused = e.gained_focus;
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (!e.is_down_or_repeat() || m_state.is_disabled) return KeyEventResult::Ignored;
        float step_amt = m_data.step > 0.0f ? m_data.step : (m_data.max_value - m_data.min_value) * 0.02f;
        auto adjust_target = [&](float target) {
            if (m_data.range_mode) {
                if (m_active_thumb == 0) {
                    set_range_values(std::min(target, m_data.range_end), m_data.range_end, true);
                } else {
                    set_range_values(m_data.range_start, std::max(target, m_data.range_start), true);
                }
            } else {
                set_value(target, true);
                if (m_data.on_change_end) m_data.on_change_end(m_data.value);
            }
        };
        const float cur = m_data.range_mode
            ? ((m_active_thumb == 0) ? m_data.range_start : m_data.range_end)
            : m_data.value;
        if (e.logical_key == LogicalKey::arrow_left || e.logical_key == LogicalKey::arrow_down) {
            adjust_target(cur - step_amt);
            return KeyEventResult::Handled;
        }
        if (e.logical_key == LogicalKey::arrow_right || e.logical_key == LogicalKey::arrow_up) {
            adjust_target(cur + step_amt);
            return KeyEventResult::Handled;
        }
        if (e.logical_key == LogicalKey::home) {
            adjust_target(m_data.min_value);
            return KeyEventResult::Handled;
        }
        if (e.logical_key == LogicalKey::end) {
            adjust_target(m_data.max_value);
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };
}

void RenderSlider::update_value_from_pos(Vec2 local_pos) {
    float norm = pos_to_norm(local_pos);
    m_drag_norm = norm;
    float new_val = m_data.min_value + norm * (m_data.max_value - m_data.min_value);
    if (m_data.range_mode) {
        float q = quantize_val(new_val);
        if (m_active_thumb == 0) {
            if (q > m_data.range_end) q = m_data.range_end;
            m_drag_norm = std::min(norm, normalize_val(m_data.range_end));
            set_range_values(q, m_data.range_end, true);
        } else {
            if (q < m_data.range_start) q = m_data.range_start;
            m_drag_norm = std::max(norm, normalize_val(m_data.range_start));
            set_range_values(m_data.range_start, q, true);
        }
    } else {
        set_value(new_val, true);
    }
}

void RenderSlider::update_animations() {
    auto now = std::chrono::steady_clock::now();
    const float target_hover = (m_state.is_hovered || m_state.is_dragging) ? 1.0f : 0.0f;
    const float target_press = (m_state.is_pressed || m_state.is_dragging) ? 1.0f : 0.0f;

    if (m_last_anim_time.time_since_epoch().count() == 0) {
        m_last_anim_time = now;
        if (std::abs(m_hover_progress - target_hover) > 0.005f ||
            std::abs(m_press_progress - target_press) > 0.005f) {
            mark_needs_paint();
        }
        return;
    }
    float dt = std::chrono::duration<float>(now - m_last_anim_time).count();
    m_last_anim_time = now;
    dt = std::clamp(dt, 0.0f, 0.05f);

    bool animating = false;
    if (std::abs(m_hover_progress - target_hover) > 0.005f) {
        m_hover_progress += (target_hover - m_hover_progress) * std::min(1.0f, dt * 18.0f);
        animating = true;
    } else {
        m_hover_progress = target_hover;
    }

    if (std::abs(m_press_progress - target_press) > 0.005f) {
        m_press_progress += (target_press - m_press_progress) * std::min(1.0f, dt * 22.0f);
        animating = true;
    } else {
        m_press_progress = target_press;
    }

    if (animating) {
        mark_needs_paint();
    }
}

} // namespace ktui
