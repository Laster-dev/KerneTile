#include <ktui/widgets/box/box_logic.hpp>

namespace ktui {

InputMessageResult RenderDecoratedBox::handle_input_message(const InputMessage& msg) {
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

void RenderDecoratedBox::set_properties(float w, float h, Color bg, Color border, float border_w, float radius, EdgeInsets pad, bool clip) {
    bool needs_relayout = (m_width != w || m_height != h || !(m_padding == pad));
    bool needs_repainting = (m_background_color != bg || m_border_color != border ||
                             m_border_width != border_w || m_corner_radius != radius ||
                             m_clip_content != clip);

    m_width = w;
    m_height = h;
    m_background_color = bg;
    m_border_color = border;
    m_border_width = border_w;
    m_corner_radius = radius;
    m_padding = pad;
    m_clip_content = clip;

    if (needs_relayout) {
        mark_needs_layout();
    } else if (needs_repainting) {
        mark_needs_paint();
    }
}

void RenderDecoratedBox::set_layout_bounds(float min_w, float max_w, float min_h, float max_h,
                           std::optional<Alignment> alignment) {
    bool changed = (m_min_width != min_w || m_max_width != max_w ||
                    m_min_height != min_h || m_max_height != max_h ||
                    m_alignment != alignment);
    m_min_width = min_w;
    m_max_width = max_w;
    m_min_height = min_h;
    m_max_height = max_h;
    m_alignment = alignment;
    if (changed) mark_needs_layout();
}

void RenderDecoratedBox::set_child_box(std::shared_ptr<RenderBox> child) {
    if (m_child_box == child) return;
    if (m_child_box) {
        remove_child(m_child_box.get());
    }
    m_child_box = child;
    if (m_child_box) {
        append_child(m_child_box.get());
    }
    mark_needs_layout();
}

void RenderDecoratedBox::perform_layout() {
    BoxConstraints effective = m_constraints;
    if (m_min_width >= 0.0f) {
        effective.min_width = std::clamp(m_min_width, effective.min_width, effective.max_width);
    }
    if (m_max_width >= 0.0f) {
        effective.max_width = std::max(effective.min_width, std::min(effective.max_width, m_max_width));
    }
    if (m_min_height >= 0.0f) {
        effective.min_height = std::clamp(m_min_height, effective.min_height, effective.max_height);
    }
    if (m_max_height >= 0.0f) {
        effective.max_height = std::max(effective.min_height, std::min(effective.max_height, m_max_height));
    }

    Vec2 pad_size{m_padding.horizontal(), m_padding.vertical()};
    Vec2 child_size{0.0f, 0.0f};

    if (m_child_box) {
        BoxConstraints child_constraints = effective.deflate(m_padding);
        if (m_alignment.has_value()) {
            child_constraints = child_constraints.loosen();
        }
        if (m_width >= 0.0f) {
            float inner_w = std::max(0.0f, m_width - pad_size.x);
            child_constraints.min_width = std::min(child_constraints.min_width, inner_w);
            child_constraints.max_width = inner_w;
        }
        if (m_height >= 0.0f) {
            float inner_h = std::max(0.0f, m_height - pad_size.y);
            child_constraints.min_height = std::min(child_constraints.min_height, inner_h);
            child_constraints.max_height = inner_h;
        }
        m_child_box->layout(child_constraints, true);
        child_size = m_child_box->size();
    }

    float desired_w = (m_width >= 0.0f) ? m_width : (child_size.x + pad_size.x);
    float desired_h = (m_height >= 0.0f) ? m_height : (child_size.y + pad_size.y);

    m_size = effective.constrain(Vec2{desired_w, desired_h});

    if (m_child_box) {
        if (m_alignment.has_value()) {
            Vec2 inner_sz{
                std::max(0.0f, m_size.x - pad_size.x),
                std::max(0.0f, m_size.y - pad_size.y)
            };
            Vec2 aligned = m_alignment->compute_offset(inner_sz, child_size);
            m_child_box->set_offset(Vec2{m_padding.left + aligned.x, m_padding.top + aligned.y});
        } else {
            m_child_box->set_offset(Vec2{m_padding.left, m_padding.top});
        }
    }
}

void RenderDecoratedBox::set_tactile_press(bool enabled, float press_scale, float tilt_shift) {
    m_tactile_press.set_tuning(press_scale, tilt_shift);
    if (enabled && !m_tactile_handlers_ready) {
        setup_tactile_handlers();
    }
    if (m_tactile_press.enabled() != enabled) {
        m_tactile_press.set_enabled(enabled);
        mark_needs_paint();
    }
}

float RenderDecoratedBox::resolve_effective_corner_radius() const noexcept {
    if (!m_concentric_inner) return m_corner_radius;
    Vec2 rel = m_offset;
    const RenderNode* cur = parent();
    while (cur) {
        if (auto* rb = cur->as_render_box()) {
            const float parent_r = rb->surface_corner_radius();
            if (parent_r > 0.0f) {
                const float right_gap = rb->size().x - (rel.x + m_size.x);
                const float bot_gap = rb->size().y - (rel.y + m_size.y);
                const float inset = std::max(0.0f, std::min({rel.x, rel.y, right_gap, bot_gap}));
                return concentric_radius(parent_r, inset, m_concentric_min_radius);
            }
            rel = rel + rb->offset();
        }
        cur = cur->parent();
    }
    return m_corner_radius;
}

void RenderDecoratedBox::paint(PaintContext& context) {
    const Theme& theme = ThemeContext::current();
    if (m_tactile_press.update()) {
        mark_needs_paint();
    }
    const bool tactile_active = m_tactile_press.is_active();
    const Rect base_rect = bounds();
    if (!tactile_active && context.has_clip() &&
        m_size.x > 0.0f && m_size.y > 0.0f &&
        !context.is_rect_visible(base_rect, 64.0f)) {
        return;
    }
    const Rect paint_rect = tactile_active ? m_tactile_press.transform_rect(base_rect) : base_rect;
    const float eff_radius = resolve_effective_corner_radius() * (tactile_active ? m_tactile_press.current_scale() : 1.0f);

    Color bg = m_background_color;
    Color bd = m_border_color;
    if (m_theme_card) {
        const bool is_dark = theme.is_dark;
        bg = is_dark ? Color{1.0f, 1.0f, 1.0f, 0.045f} : Color{1.0f, 1.0f, 1.0f, 0.65f};
        bd = is_dark ? Color{1.0f, 1.0f, 1.0f, 0.07f}  : Color{0.0f, 0.0f, 0.0f, 0.07f};
    }
    if (m_acrylic_grain) {
        Color grain_bg = (bg.a > 0.001f) ? bg : (theme.is_dark ? Color{0.12f, 0.14f, 0.18f, 0.56f} : Color{0.96f, 0.97f, 0.99f, 0.64f});
        context.draw_acrylic_panel(paint_rect, grain_bg, eff_radius, m_grain_amount, m_grain_scale);
    } else if (bg.a > 0.001f) {
        context.draw_rect(paint_rect, bg, eff_radius, 0.0f);
    }
    if (m_inset_shadow) {
        Color scol = (m_inset_color.a > 0.001f)
            ? m_inset_color
            : (theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.45f} : Color{0.0f, 0.02f, 0.08f, 0.16f});
        context.draw_inset_shadow(paint_rect, scol, eff_radius, m_inset_blur, m_inset_spread, m_inset_offset);
    }
    if (m_directional_rim) {
        const float bw = (m_border_width > 0.0f) ? m_border_width : 1.0f;
        const float k = std::clamp(m_rim_intensity, 0.0f, 2.0f);
        if (k > 0.001f) {
            Color top_rim = theme.is_dark
                ? Color{1.0f, 1.0f, 1.0f, std::clamp(0.32f * k, 0.0f, 1.0f)}
                : Color{1.0f, 1.0f, 1.0f, std::clamp(0.85f * k, 0.0f, 1.0f)};
            Color bot_rim = theme.is_dark
                ? Color{0.0f, 0.0f, 0.0f, std::clamp(0.34f * k, 0.0f, 1.0f)}
                : Color{0.0f, 0.04f, 0.12f, std::clamp(0.14f * k, 0.0f, 1.0f)};
            const Vec2 light_dir = tactile_active ? m_tactile_press.tilted_light_dir() : m_rim_light_dir;
            context.draw_directional_rim(paint_rect, top_rim, bot_rim, eff_radius, bw, light_dir, m_rim_inner_glow);
        }
    } else if (m_border_width > 0.0f && bd.a > 0.001f) {
        context.draw_rect(paint_rect, bd, eff_radius, m_border_width);
    }
    if (m_clip_content) {
        context.push_clip(paint_rect, eff_radius);
    }
    if (tactile_active) {
        const float rs = std::max(1.0f, context.render_scale());
        const float dx = (paint_rect.min_x + paint_rect.max_x) * 0.5f - (base_rect.min_x + base_rect.max_x) * 0.5f;
        const float dy = (paint_rect.min_y + paint_rect.max_y) * 0.5f - (base_rect.min_y + base_rect.max_y) * 0.5f;
        const Vec2 shift{std::round(dx * rs) / rs, std::round(dy * rs) / rs};
        if (std::abs(shift.x) > 0.001f || std::abs(shift.y) > 0.001f) {
            PaintContext::OffsetScope tactile_offset(context, shift);
            RenderBox::paint(context);
        } else {
            RenderBox::paint(context);
        }
    } else {
        RenderBox::paint(context);
    }
    if (m_clip_content) {
        context.pop_clip();
    }
}

void RenderDecoratedBox::setup_tactile_handlers() {
    m_tactile_handlers_ready = true;
    m_tactile_tap.allow_pointer_predicate = [this](const PointerEvent& ev) {
        return m_tactile_press.enabled() && ev.button == PointerButton::Primary;
    };
    m_tactile_tap.on_tap_down = [this](const PointerEvent& ev) {
        m_arena_tap_active = true;
        m_tactile_press.on_down(ev.local_position, m_size);
        mark_needs_paint();
    };
    m_tactile_tap.on_tap = [this](const PointerEvent&) {
        m_arena_tap_active = false;
        m_tactile_press.on_up();
        mark_needs_paint();
    };
    m_tactile_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        m_tactile_press.on_exit();
        mark_needs_paint();
    };
    add_recognizer(&m_tactile_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (m_tactile_press.enabled()) {
            m_tactile_press.on_enter();
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        if (m_tactile_press.enabled() && ev.device_kind != PointerDeviceKind::Touch) {
            m_tactile_press.on_move(ev.local_position, m_size);
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (m_tactile_press.enabled() && ev.button == PointerButton::Primary) {
            m_tactile_press.on_down(ev.local_position, m_size);
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& ev) {
        if (m_arena_tap_active) return;
        if (m_tactile_press.enabled() && ev.button == PointerButton::Primary) {
            m_tactile_press.on_up();
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_tactile_press.enabled()) {
            m_tactile_press.on_exit();
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_tactile_press.enabled()) {
            m_tactile_press.on_exit();
            mark_needs_paint();
        }
    };
}

} // namespace ktui
