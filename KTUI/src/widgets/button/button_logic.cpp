#include <ktui/widgets/button/button_logic.hpp>

namespace ktui {

void RenderButton::paint(PaintContext& context) {
    // 1. 如果水波纹或触感按压弹簧正处于运行中，通过 FrameClock 推进动效步进
    if (m_ripple_active) {
        const float dt = std::clamp(FrameClock::global().dt(), 1.0f / 240.0f, 0.1f);
        const bool r_active = m_ripple_radius_tween.tick(dt);
        const bool o_active = m_ripple_opacity_tween.tick(dt);
        m_ripple_radius = m_ripple_radius_tween.current_value();
        m_ripple_opacity = m_ripple_opacity_tween.current_value();
        m_ripple_active = r_active || o_active;
        if (m_ripple_active) {
            mark_needs_paint();
        }
    }
    if (m_tactile_press.update()) {
        mark_needs_paint();
    }
    const bool tactile_active = m_tactile_press.is_active();
    const Rect base_rect = bounds();
    const Rect paint_rect = tactile_active ? m_tactile_press.transform_rect(base_rect) : base_rect;
    const float tactile_scale = tactile_active ? m_tactile_press.current_scale() : 1.0f;

    auto style = resolve_current_style();
    const float r_tl = (m_custom_radii ? (*m_custom_radii)[0] : style.corner_radius) * tactile_scale;
    const float r_tr = (m_custom_radii ? (*m_custom_radii)[1] : style.corner_radius) * tactile_scale;
    const float r_br = (m_custom_radii ? (*m_custom_radii)[2] : style.corner_radius) * tactile_scale;
    const float r_bl = (m_custom_radii ? (*m_custom_radii)[3] : style.corner_radius) * tactile_scale;
    const float clip_r = std::max({r_tl, r_tr, r_br, r_bl});

    // 2. 构建按钮表面材质（支持 RenderBox::set_material 外部注入覆写）并委托 MaterialPainter 绘制
    SurfaceMaterial default_mat;
    default_mat.kind = SurfaceKind::Solid;
    default_mat.fill = style.background;
    default_mat.border = style.border;
    default_mat.border_width = style.border_width;
    default_mat.corner_radii = {r_tl, r_tr, r_br, r_bl};
    default_mat.elevation_edge = (style.border_width > 0.0f) ? style.elevation_edge : Color{0.0f, 0.0f, 0.0f, 0.0f};
    default_mat.elevation_on_top = style.elevation_on_top;
    default_mat.is_dark = ThemeContext::current().is_dark;

    const SurfaceMaterial mat = resolve_surface_material(default_mat);
    MaterialPainter::paint_surface(context, paint_rect, mat);

    // 3. 点击涟漪微动效 (裁剪于圆角边界内)
    if (m_ripple_active && m_ripple_opacity > 0.001f) {
        context.push_clip(paint_rect, clip_r);
        Color ripple_col = style.ripple;
        ripple_col.a = m_ripple_opacity;
        Rect ripple_rect = Rect::from_xywh(
            m_ripple_center.x - m_ripple_radius,
            m_ripple_center.y - m_ripple_radius,
            m_ripple_radius * 2.0f,
            m_ripple_radius * 2.0f
        );
        context.draw_rect(ripple_rect, ripple_col, m_ripple_radius, 0.0f);
        context.pop_clip();
    }

    // 4. 触感按压倾斜高光描边
    if (tactile_active && m_tactile_press.enabled() && !m_state.is_disabled) {
        const float bw = (style.border_width > 0.0f) ? style.border_width : 1.0f;
        const float press_w = std::clamp(0.35f + 0.65f * m_tactile_press.press_amount(), 0.25f, 1.0f);
        context.draw_directional_rim(
            paint_rect,
            Color{1.0f, 1.0f, 1.0f, 0.28f * press_w},
            Color{0.0f, 0.0f, 0.0f, 0.18f * press_w},
            clip_r, bw, m_tactile_press.tilted_light_dir(), 0.22f * press_w);
    }

    // 4.5 Fluent Pointer Reveal (控件级覆写最高优先级，未设置时继承全局 Theme::enable_pointer_reveal)
    if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) &&
        m_reveal_active && !m_state.is_disabled && !m_state.is_loading) {
        const bool is_dark = ThemeContext::current().is_dark;
        const bool use_light_sheen = is_dark ||
            m_data.variant == ButtonVariant::Accent ||
            m_data.variant == ButtonVariant::Danger;
        const Color surface = use_light_sheen
            ? Color{1.0f, 1.0f, 1.0f, 0.11f}
            : Color{0.0f, 0.0f, 0.0f, 0.06f};
        const Color edge = use_light_sheen
            ? Color{1.0f, 1.0f, 1.0f, 0.34f}
            : Color{0.0f, 0.0f, 0.0f, 0.24f};
        const float reveal_bw = (style.border_width > 0.0f) ? style.border_width : 1.0f;
        context.draw_pointer_reveal(paint_rect, m_reveal_pos, 64.0f, surface, edge, clip_r, reveal_bw);
    }

    // 5. 居中绘制 SVG/文本图标与文字 (在内容区 padding 内居中，支持外部预留右侧箭头区)
    if (!m_data.text.empty() || !m_data.icon.empty() || !m_svg_path.empty()) {
        context.push_clip(paint_rect, clip_r);
        const float rs = std::max(1.0f, context.render_scale());
        const float dx = tactile_active ? ((paint_rect.min_x + paint_rect.max_x) * 0.5f - (base_rect.min_x + base_rect.max_x) * 0.5f) : 0.0f;
        const float dy = tactile_active ? ((paint_rect.min_y + paint_rect.max_y) * 0.5f - (base_rect.min_y + base_rect.max_y) * 0.5f) : 0.0f;
        const Vec2 content_shift{std::round(dx * rs) / rs, std::round(dy * rs) / rs};
        std::optional<PaintContext::OffsetScope> content_offset;
        if (tactile_active && (std::abs(content_shift.x) > 0.001f || std::abs(content_shift.y) > 0.001f)) {
            content_offset.emplace(context, content_shift);
        }

        float icon_size = !m_svg_path.empty() ? 15.0f : (m_data.icon.empty() ? 0.0f : (style.font_size + 2.0f));
        float text_w = m_data.text.empty() ? 0.0f : TextMeasure::measure_width(m_data.text, style.font_size);
        float gap = ((!m_svg_path.empty() || !m_data.icon.empty()) && !m_data.text.empty()) ? style.icon_gap : 0.0f;
        float total_w = icon_size + gap + text_w;

        float avail_left = style.padding.left;
        float avail_w = std::max(0.0f, m_size.x - style.padding.horizontal());
        float start_x = (avail_w >= total_w)
            ? (avail_left + (avail_w - total_w) * 0.5f)
            : std::max(2.0f, (m_size.x - total_w) * 0.5f);

        if (!m_svg_path.empty()) {
            Rect ir = Rect::from_xywh(std::round(start_x), std::round((m_size.y - icon_size) * 0.5f), icon_size, icon_size);
            SvgEngine::draw_svg_path(context, m_svg_path, 24.0f, 24.0f, ir, style.text);
            start_x += icon_size + gap;
        } else if (!m_data.icon.empty()) {
            float icon_y = std::max(0.0f, (m_size.y - icon_size) * 0.5f);
            context.draw_text(m_data.icon, PointF{start_x, icon_y}, style.font_size, style.text);
            start_x += icon_size + gap;
        }

        if (!m_data.text.empty()) {
            Vec2 measured = TextMeasure::measure(m_data.text, style.font_size);
            float text_y = std::round((m_size.y - measured.y) * 0.5f);
            context.draw_text(m_data.text, PointF{std::round(start_x), text_y}, style.font_size, style.text);
        }

        context.pop_clip();
    }
}

} // namespace ktui

namespace ktui {

InputMessageResult RenderButton::handle_input_message(const InputMessage& msg) {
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

void RenderButton::set_properties(std::string text, float h, float radius, EdgeInsets pad,
                        Color bg, Color hover, Color active, Color txt_col,
                        Color border_col, float border_w, float font_sz,
                        Fn<void()> click_cb, bool is_disabled) {
    m_data.text = std::move(text);
    m_custom_height = (h > 0.0f) ? std::optional<float>(h) : std::nullopt;
    m_custom_radius = (radius > 0.0f) ? std::optional<float>(radius) : std::nullopt;
    m_custom_padding = (pad.left >= 0.0f) ? std::optional<EdgeInsets>(pad) : std::nullopt;
    m_custom_bg = (bg.r >= 0.0f) ? std::optional<Color>(bg) : std::nullopt;
    m_custom_hover = (hover.r >= 0.0f) ? std::optional<Color>(hover) : std::nullopt;
    m_custom_active = (active.r >= 0.0f) ? std::optional<Color>(active) : std::nullopt;
    m_custom_text = (txt_col.r >= 0.0f) ? std::optional<Color>(txt_col) : std::nullopt;
    m_custom_border = (border_col.r >= 0.0f) ? std::optional<Color>(border_col) : std::nullopt;
    m_border_width = border_w;
    m_border_width_explicit = (border_w >= 0.0f);
    m_custom_font_size = (font_sz > 0.0f) ? std::optional<float>(font_sz) : std::nullopt;
    m_data.on_click = std::move(click_cb);

    set_disabled(is_disabled);
    mark_needs_layout();
}

void RenderButton::set_disabled(bool disabled) {
    if (m_state.is_disabled != disabled) {
        m_state.is_disabled = disabled;
        cursor_shape = (m_state.is_disabled || m_state.is_loading) ? CursorShape::Forbidden : CursorShape::PointingHand;
        if (m_state.is_disabled) {
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            is_active = false;
            m_ripple_active = false;
            m_reveal_active = false;
            m_ripple_radius_tween.stop();
            m_ripple_opacity_tween.stop();
        }
        mark_needs_paint();
    }
}

void RenderButton::set_loading(bool loading) {
    if (m_state.is_loading != loading) {
        m_state.is_loading = loading;
        cursor_shape = (m_state.is_disabled || m_state.is_loading) ? CursorShape::Forbidden : CursorShape::PointingHand;
        if (m_state.is_loading) {
            m_reveal_active = false;
        }
        mark_needs_paint();
    }
}

void RenderButton::begin_ripple(Vec2 local_pt) {
    if (!m_data.enable_ripple || m_state.is_disabled || m_state.is_loading) {
        m_ripple_active = false;
        return;
    }
    m_ripple_center = local_pt;

    float corner_x = (local_pt.x > m_size.x * 0.5f) ? 0.0f : m_size.x;
    float corner_y = (local_pt.y > m_size.y * 0.5f) ? 0.0f : m_size.y;
    float dx = local_pt.x - corner_x;
    float dy = local_pt.y - corner_y;
    float max_radius = std::sqrt(dx * dx + dy * dy);

    auto style = resolve_current_style();
    float duration = style.ripple_duration > 0.0f ? style.ripple_duration : 0.65f;

    // 委托动效管理器：半径使用 EaseOutCubic 快速膨胀，透明度从 style.ripple.a 平滑淡出至 0.0 (绝对半透明，杜绝纯白)
    m_ripple_radius_tween.start(4.0f, max_radius, duration, Easing::EaseOutCubic);
    m_ripple_opacity_tween.start(style.ripple.a, 0.0f, duration, Easing::Linear);
    m_ripple_radius = 4.0f;
    m_ripple_opacity = style.ripple.a;
    m_ripple_active = true;
    m_last_tick_time = std::chrono::steady_clock::now();
    mark_needs_paint();
}

bool RenderButton::tick_ripple(float dt) {
    if (!m_ripple_active) return false;

    bool r_active = m_ripple_radius_tween.tick(dt);
    bool o_active = m_ripple_opacity_tween.tick(dt);

    m_ripple_radius = m_ripple_radius_tween.current_value();
    m_ripple_opacity = m_ripple_opacity_tween.current_value();
    m_ripple_active = r_active || o_active;

    mark_needs_paint();
    return m_ripple_active;
}

ResolvedButtonStyle RenderButton::resolve_current_style() const {
    const Theme& theme = ThemeContext::current();
    ButtonInteractiveState eff_state = m_state;
    if (m_forced_pressed) eff_state.is_pressed = true;
    auto resolved = ButtonStyleResolver::resolve(
        m_data, eff_state, theme,
        m_custom_bg, m_custom_hover, m_custom_active, m_custom_text, m_custom_border,
        m_custom_height, m_custom_radius, m_custom_padding, m_custom_font_size
    );
    if (m_border_width_explicit) {
        resolved.border_width = m_border_width;
    }
    return resolved;
}

void RenderButton::perform_layout() {
    auto style = resolve_current_style();

    float content_w = 0.0f;
    if (!m_svg_path.empty()) {
        content_w += 15.0f;
    } else if (!m_data.icon.empty()) {
        content_w += style.font_size + 2.0f;
    }
    if (!m_data.text.empty()) {
        float text_w = TextMeasure::measure_width(m_data.text, style.font_size);
        if (content_w > 0.0f) {
            content_w += style.icon_gap;
        }
        content_w += text_w;
    }

    float desired_w = content_w + style.padding.horizontal() + style.border_width * 2.0f;
    float desired_h = style.height;

    m_size = m_constraints.constrain(Vec2{desired_w, desired_h});
}

void RenderButton::apply_custom_overrides(std::optional<Color> bg,
                                std::optional<Color> hover,
                                std::optional<Color> active,
                                std::optional<Color> txt,
                                std::optional<Color> border,
                                std::optional<float> h,
                                std::optional<float> radius,
                                std::optional<EdgeInsets> pad,
                                std::optional<float> font_sz,
                                float border_w,
                                bool border_w_explicit) {
    m_custom_bg = bg;
    m_custom_hover = hover;
    m_custom_active = active;
    m_custom_text = txt;
    m_custom_border = border;
    m_custom_height = h;
    m_custom_radius = radius;
    m_custom_padding = pad;
    m_custom_font_size = font_sz;
    m_border_width = border_w;
    m_border_width_explicit = border_w_explicit;
}

void RenderButton::toggle() {
    if (m_state.is_disabled || m_state.is_loading) return;
    m_data.checked = !m_data.checked;
    if (m_data.toggleable) {
        m_data.variant = m_data.checked ? ButtonVariant::Accent : ButtonVariant::Standard;
    }
    mark_needs_paint();
    if (m_data.on_checked_change) {
        m_data.on_checked_change(m_data.checked);
    }
}

void RenderButton::setup_behavior() {
    m_tap_recognizer.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return !m_state.is_disabled && !m_state.is_loading && ev.button == PointerButton::Primary;
    };
    m_tap_recognizer.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_state.is_pressed = true;
        is_active = true;
        m_tactile_press.on_down(ev.local_position, m_size);
        if (m_data.enable_ripple) {
            begin_ripple(ev.local_position);
        }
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
        m_tactile_press.on_up();
        mark_needs_paint();
        if (inside && !m_state.is_disabled && !m_state.is_loading) {
            trigger_activate();
        }
    };
    m_tap_recognizer.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        bool need_paint = m_state.is_pressed || is_active || m_tactile_press.is_active();
        m_state.is_pressed = false;
        is_active = false;
        m_tactile_press.on_exit();
        if (need_paint) mark_needs_paint();
    };
    add_recognizer(&m_tap_recognizer);

    on_pointer_enter = [this](PointerEvent&) {
        if (!m_state.is_disabled && !m_state.is_loading) {
            m_state.is_hovered = true;
            is_hovered = true;
            m_tactile_press.on_enter();
            mark_needs_paint();
        }
    };

    on_pointer_hover = [this](PointerEvent& ev) {
        if (ev.device_kind != PointerDeviceKind::Touch &&
            !m_state.is_disabled && !m_state.is_loading) {
            bool need_paint = false;
            if (m_tactile_press.enabled()) {
                m_tactile_press.on_move(ev.local_position, m_size);
                need_paint = true;
            }
            if (ThemeContext::current().resolve_pointer_reveal(m_data.enable_pointer_reveal) &&
                (!m_reveal_active ||
                 std::abs(m_reveal_pos.x - ev.local_position.x) > 0.01f ||
                 std::abs(m_reveal_pos.y - ev.local_position.y) > 0.01f)) {
                m_reveal_active = true;
                m_reveal_pos = ev.local_position;
                need_paint = true;
            }
            if (need_paint) {
                mark_needs_paint();
            }
        }
    };

    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = m_reveal_active || m_tactile_press.is_active();
        m_reveal_active = false;
        m_tactile_press.on_exit();
        if (!m_state.is_disabled && !m_state.is_loading) {
            if (m_state.is_hovered || m_state.is_pressed || is_hovered || is_active) {
                need_paint = true;
            }
            m_state.is_hovered = false;
            m_state.is_pressed = false;
            is_hovered = false;
            is_active = false;
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };

    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        bool need_paint = m_state.is_pressed || m_state.is_hovered || m_reveal_active || m_tactile_press.is_active();
        m_state.is_pressed = false;
        m_state.is_hovered = false;
        is_hovered = false;
        is_active = false;
        m_reveal_active = false;
        m_tactile_press.on_exit();
        if (need_paint) mark_needs_paint();
    };

    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return; // 已由 TapGestureRecognizer + GestureArena 接管
        if (!m_state.is_disabled && !m_state.is_loading && ev.button == PointerButton::Primary) {
            m_state.is_pressed = true;
            is_active = true;
            m_tactile_press.on_down(ev.local_position, m_size);
            if (m_data.enable_ripple) {
                begin_ripple(ev.local_position);
            }
            mark_needs_paint();
        }
    };

    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return; // 交由 GestureArena::sweep() 裁决后在 on_tap 触发
        if (!m_state.is_disabled && !m_state.is_loading && ev.button == PointerButton::Primary) {
            bool inside = ev.is_touch()
                ? touch::expand_hit_rect_for_touch(bounds(), touch::kMinTargetSize).contains(ev.local_position)
                : m_state.is_hovered;
            bool should_click = (m_state.is_pressed && inside);
            m_state.is_pressed = false;
            is_active = false;
            m_tactile_press.on_up();
            mark_needs_paint();
            if (should_click && (m_data.toggleable || m_data.on_click)) {
                trigger_activate();
            }
        }
    };

    on_focus = [this](FocusEvent& ev) {
        m_state.is_focused = ev.gained_focus;
        mark_needs_paint();
    };

    on_key_event = [this](const KeyEvent& ev) -> KeyEventResult {
        if (!m_state.is_disabled && !m_state.is_loading && ev.is_down()) {
            if (ev.logical_key == LogicalKey::space ||
                ev.logical_key == LogicalKey::enter ||
                ev.logical_key == LogicalKey::numpad_enter) {
                if (m_data.enable_ripple) {
                    begin_ripple(Vec2{m_size.x * 0.5f, m_size.y * 0.5f});
                }
                mark_needs_paint();
                trigger_activate();
                return KeyEventResult::Handled;
            }
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
