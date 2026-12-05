#include <ktui/widgets/settings_card/settings_card_logic.hpp>

namespace ktui {

InputMessageResult RenderSettingsCard::handle_input_message(const InputMessage& msg) {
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

void RenderSettingsCard::set_properties(std::string header,
                        std::string description,
                        std::string header_icon_svg,
                        std::string action_icon_svg,
                        bool is_click_enabled,
                        bool disabled,
                        bool is_nested,
                        Fn<void()> on_click) {
    m_header = std::move(header);
    m_description = std::move(description);
    m_header_icon_svg = std::move(header_icon_svg);
    m_action_icon_svg = std::move(action_icon_svg);
    m_is_click_enabled = is_click_enabled;
    m_disabled = disabled;
    m_is_nested = is_nested;
    m_on_click = std::move(on_click);
    if (m_disabled) {
        m_reveal_active = false;
        m_hovered = false;
        m_pressed = false;
    }
    cursor_shape = (m_is_click_enabled && !m_disabled) ? CursorShape::PointingHand : CursorShape::Arrow;
    mark_needs_layout();
}

void RenderSettingsCard::set_content_box(std::shared_ptr<RenderBox> content) {
    if (m_content_box == content) return;
    if (m_content_box && m_content_box->parent() == this) {
        remove_child(m_content_box.get());
    }
    m_content_box = std::move(content);
    if (m_content_box) {
        append_child(m_content_box.get());
    }
    mark_needs_layout();
}

void RenderSettingsCard::perform_layout() {
    float w = std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 520.0f;
    w = m_constraints.constrain_width(w);

    const float right_arrow_w = m_is_click_enabled ? 24.0f : 0.0f;
    float tx = m_is_nested ? (kPadX + kIconSize + kIconGap) : kPadX;
    if (!m_header_icon_svg.empty() && !m_is_nested) {
        tx += kIconSize + kIconGap;
    }

    float content_w = 0.0f;
    float content_h = 0.0f;
    if (m_content_box) {
        float max_cw = std::max(40.0f, w - tx - kPadX);
        m_content_box->layout(BoxConstraints::loose(Vec2{max_cw, 200.0f}), true);
        content_w = m_content_box->size().x;
        content_h = m_content_box->size().y;
    }

    const float inline_text_w = (m_content_box ? (w - kPadX - right_arrow_w - content_w - 12.0f)
                                               : (w - kPadX - right_arrow_w)) - tx;
    m_stacked = (m_content_box != nullptr) &&
                ((w < 480.0f && content_w > 84.0f) || inline_text_w < 140.0f);

    const float text_avail_w = std::max(
        60.0f,
        m_stacked ? (w - kPadX - right_arrow_w - tx) : inline_text_w);

    m_header_lines = detail::wrap_settings_text(m_header, 14.0f, FontWeight::Medium, text_avail_w);
    m_desc_lines = detail::wrap_settings_text(m_description, 12.0f, FontWeight::Regular, text_avail_w);

    const float h_line_h = TextMeasure::measure("A", 14.0f, FontWeight::Medium).y;
    const float d_line_h = TextMeasure::measure("A", 12.0f, FontWeight::Regular).y;
    m_header_line_h = h_line_h;
    m_desc_line_h = d_line_h;

    float text_h = h_line_h * static_cast<float>(std::max<size_t>(1, m_header_lines.size()));
    if (!m_desc_lines.empty()) {
        text_h += 3.0f + d_line_h * static_cast<float>(m_desc_lines.size());
    }
    m_text_block_h = text_h;

    float total_h = 0.0f;
    if (m_stacked) {
        float row1_h = std::max(kIconSize, text_h);
        m_row1_h = row1_h;
        total_h = kPadY + row1_h + 10.0f + content_h + kPadY;
    } else {
        float min_card_h = m_is_nested ? (m_description.empty() ? 48.0f : 56.0f)
                                       : (m_description.empty() ? 56.0f : 66.0f);
        total_h = std::max({min_card_h, text_h + kPadY * 2.0f, content_h + kPadY * 2.0f});
        m_row1_h = total_h;
    }

    set_size(m_constraints.constrain(Vec2{w, std::round(total_h)}));

    if (m_content_box) {
        if (m_stacked) {
            float cx = tx;
            if (cx + content_w > size().x - kPadX) {
                cx = std::max(kPadX, size().x - kPadX - content_w);
            }
            float cy = kPadY + m_row1_h + 10.0f;
            m_content_box->set_offset(Vec2{std::round(cx), std::round(cy)});
        } else {
            float cx = size().x - kPadX - right_arrow_w - content_w;
            float cy = (size().y - content_h) * 0.5f;
            m_content_box->set_offset(Vec2{std::round(cx), std::round(cy)});
        }
    }
}

bool RenderSettingsCard::hit_test(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_content_box) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderSettingsCard::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_content_box) {
        PointF cp = local_position - m_content_box->offset();
        if (m_content_box->hit_test_touch(result, cp)) {
            result.add(this, local_position);
            return true;
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderSettingsCard::paint(PaintContext& ctx) {
    const Theme& t = ThemeContext::current();
    const float w = size().x;
    const float h = size().y;

    Color bg, bd, title_col, desc_col, icon_col;
    if (t.is_dark) {
        if (m_is_nested) {
            bg = (m_is_click_enabled && !m_disabled)
                ? (m_pressed ? Color{1, 1, 1, 0.03f} : (m_hovered ? Color{1, 1, 1, 0.045f} : Color::transparent()))
                : Color::transparent();
            bd = Color::transparent();
        } else {
            bg = (m_is_click_enabled && !m_disabled)
                ? (m_pressed ? Color{1, 1, 1, 0.034f} : (m_hovered ? Color{1, 1, 1, 0.072f} : Color{1, 1, 1, 0.048f}))
                : Color{1, 1, 1, 0.048f};
            bd = Color{1, 1, 1, 0.075f};
        }
        title_col = Color{1, 1, 1, m_disabled ? 0.36f : 0.96f};
        desc_col  = Color{1, 1, 1, m_disabled ? 0.28f : 0.62f};
        icon_col  = Color{1, 1, 1, m_disabled ? 0.32f : 0.88f};
    } else {
        if (m_is_nested) {
            bg = (m_is_click_enabled && !m_disabled)
                ? (m_pressed ? Color{0, 0, 0, 0.04f} : (m_hovered ? Color{0, 0, 0, 0.028f} : Color::transparent()))
                : Color::transparent();
            bd = Color::transparent();
        } else {
            bg = (m_is_click_enabled && !m_disabled)
                ? (m_pressed ? Color{0.96f, 0.96f, 0.96f, 0.72f} : (m_hovered ? Color{252.0f / 255.0f, 252.0f / 255.0f, 252.0f / 255.0f, 0.90f} : Color{1, 1, 1, 0.72f}))
                : Color{1, 1, 1, 0.72f};
            bd = Color{0, 0, 0, 0.075f};
        }
        title_col = Color{0, 0, 0, m_disabled ? 0.36f : 0.90f};
        desc_col  = Color{0, 0, 0, m_disabled ? 0.28f : 0.56f};
        icon_col  = Color{0, 0, 0, m_disabled ? 0.32f : 0.78f};
    }

    if (bg.a > 0.001f) {
        ctx.draw_rect(bounds(), bg, m_is_nested ? 0.0f : 4.0f, 0.0f);
    }
    if (bd.a > 0.001f) {
        ctx.draw_rect(bounds(), bd, 4.0f, 1.0f);
    }
    if (m_directional_rim && !m_is_nested) {
        const Color top_hi = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.24f} : Color{1.0f, 1.0f, 1.0f, 0.72f};
        const Color bot_sh = t.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.32f} : Color{0.0f, 0.0f, 0.0f, 0.14f};
        ctx.draw_directional_rim(bounds(), top_hi, bot_sh, 4.0f, 1.0f, Vec2{-0.18f, -0.98f}, 0.25f);
    }

    if (ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal) && m_reveal_active && !m_disabled) {
        const Color surface = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f}
                                        : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f}
                                     : Color{0.0f, 0.0f, 0.0f, 0.20f};
        ctx.draw_pointer_reveal(bounds(), m_reveal_pos, 80.0f, surface, edge,
                                m_is_nested ? 0.0f : 4.0f, m_is_nested ? 0.0f : 1.0f);
    }

    // 左侧图标与标题/描述文本
    float tx = m_is_nested ? (kPadX + kIconSize + kIconGap) : kPadX;
    const float row1_center_y = m_stacked ? (kPadY + m_row1_h * 0.5f) : (h * 0.5f);
    if (!m_header_icon_svg.empty()) {
        float ix = m_is_nested ? (kPadX + 2.0f) : kPadX;
        Rect ir = Rect::from_xywh(ix, std::round(row1_center_y - kIconSize * 0.5f), kIconSize, kIconSize);
        SvgEngine::draw_svg_path(ctx, m_header_icon_svg, 24.0f, 24.0f, ir, icon_col);
        if (!m_is_nested) tx += kIconSize + kIconGap;
    }

    float ty = m_stacked
        ? std::round(kPadY + (m_row1_h - m_text_block_h) * 0.5f)
        : std::round((h - m_text_block_h) * 0.5f);

    float right_limit = (!m_stacked && m_content_box)
        ? (m_content_box->offset().x - 12.0f)
        : (w - kPadX - (m_is_click_enabled ? 24.0f : 0.0f));
    float text_clip_w = std::max(20.0f, right_limit - tx);
    ctx.push_clip(Rect::from_xywh(tx, 0.0f, text_clip_w, h), 0.0f);
    float cur_y = ty;
    if (m_header_lines.empty()) {
        ctx.draw_text(m_header, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
        cur_y += m_header_line_h;
    } else {
        for (const auto& line : m_header_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
            cur_y += m_header_line_h;
        }
    }
    if (!m_desc_lines.empty()) {
        cur_y += 3.0f;
        for (const auto& line : m_desc_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 12.0f, desc_col);
            cur_y += m_desc_line_h;
        }
    }
    ctx.pop_clip();

    // 右侧真实子控件
    if (m_content_box) {
        PaintContext::OffsetScope scope(ctx, m_content_box->offset());
        m_content_box->paint(ctx);
    }

    // 可点击卡片右侧跳转箭头
    if (m_is_click_enabled) {
        Rect ar = Rect::from_xywh(w - kPadX - 16.0f, 0.0f, 16.0f, h);
        if (!m_action_icon_svg.empty()) {
            Rect ir = Rect::from_xywh(w - kPadX - 16.0f, std::round((h - 14.0f) * 0.5f), 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, m_action_icon_svg, 24.0f, 24.0f, ir, desc_col);
        } else {
            fluent_icons::draw_centered(ctx, fluent_icons::kChevronRight, ar, 11.0f, desc_col);
        }
    }
}

void RenderSettingsCard::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return m_is_click_enabled && !m_disabled && e.button == PointerButton::Primary;
    };
    m_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_pressed = true;
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = false;
        if (e.is_touch()) {
            m_hovered = false;
            m_reveal_active = false;
        }
        mark_needs_paint();
        if (m_is_click_enabled && !m_disabled && bounds().contains(e.local_position) && m_on_click) {
            m_on_click();
        }
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed) {
            m_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_enter = [this](PointerEvent&) {
        if (m_is_click_enabled && !m_disabled) {
            m_hovered = true;
            mark_needs_paint();
        }
    };
    on_pointer_hover = [this](PointerEvent& e) {
        if (e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal) && !m_disabled) {
            if (!m_reveal_active ||
                std::abs(m_reveal_pos.x - e.local_position.x) > 0.01f ||
                std::abs(m_reveal_pos.y - e.local_position.y) > 0.01f) {
                m_reveal_active = true;
                m_reveal_pos = e.local_position;
                mark_needs_paint();
            }
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = m_reveal_active;
        m_reveal_active = false;
        if (m_hovered || m_pressed) {
            m_hovered = false;
            m_pressed = false;
            need_paint = true;
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_is_click_enabled || m_disabled || e.button != PointerButton::Primary) return;
        m_pressed = true;
        mark_needs_paint();
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_pressed) return;
        m_pressed = false;
        mark_needs_paint();
        if (m_is_click_enabled && !m_disabled && bounds().contains(e.local_position) && m_on_click) {
            m_on_click();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_hovered || m_pressed || m_reveal_active) {
            m_hovered = false;
            m_pressed = false;
            m_reveal_active = false;
            mark_needs_paint();
        }
    };
}

InputMessageResult RenderSettingsExpander::handle_input_message(const InputMessage& msg) {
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

void RenderSettingsExpander::set_properties(std::string header,
                        std::string description,
                        std::string header_icon_svg,
                        bool expanded,
                        bool disabled,
                        Fn<void(bool)> on_expanded_changed) {
    m_header = std::move(header);
    m_description = std::move(description);
    m_header_icon_svg = std::move(header_icon_svg);
    m_disabled = disabled;
    is_focusable = !m_disabled;
    if (m_disabled) {
        m_reveal_active = false;
        m_header_hovered = false;
        m_pressed = false;
    }
    m_on_expanded_changed = std::move(on_expanded_changed);
    if (!m_initialized) {
        m_initialized = true;
        m_expanded = expanded;
        m_expand_anim = expanded ? 1.0f : 0.0f;
    } else if (m_expanded != expanded) {
        m_expanded = expanded;
        m_anim_time = std::chrono::steady_clock::now();
    }
    mark_needs_layout();
}

void RenderSettingsExpander::set_item_boxes(std::vector<std::shared_ptr<RenderBox>> boxes) {
    for (auto& it : m_item_boxes) {
        if (it && it->parent() == this) remove_child(it.get());
    }
    m_item_boxes = std::move(boxes);
    for (auto& it : m_item_boxes) {
        if (it) append_child(it.get());
    }
    mark_needs_layout();
}

void RenderSettingsExpander::perform_layout() {
    float w = std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 520.0f;
    w = m_constraints.constrain_width(w);

    float tx = kPadX;
    if (!m_header_icon_svg.empty()) {
        tx += kIconSize + kIconGap;
    }

    float hc_w = 0.0f, hc_h = 0.0f;
    if (m_header_content_box) {
        float max_hcw = std::max(40.0f, w - tx - kPadX);
        m_header_content_box->layout(BoxConstraints::loose(Vec2{max_hcw, 120.0f}), true);
        hc_w = m_header_content_box->size().x;
        hc_h = m_header_content_box->size().y;
    }

    const float inline_text_w = (m_header_content_box ? (w - kPadX - 32.0f - hc_w - 12.0f)
                                                      : (w - kPadX - 32.0f)) - tx;
    m_header_stacked = (m_header_content_box != nullptr) &&
                       ((w < 480.0f && hc_w > 84.0f) || inline_text_w < 140.0f);

    const float text_avail_w = std::max(
        60.0f,
        m_header_stacked ? (w - kPadX - 32.0f - tx) : inline_text_w);

    m_header_lines = detail::wrap_settings_text(m_header, 14.0f, FontWeight::Medium, text_avail_w);
    m_desc_lines = detail::wrap_settings_text(m_description, 12.0f, FontWeight::Regular, text_avail_w);
    m_header_line_h = TextMeasure::measure("A", 14.0f, FontWeight::Medium).y;
    m_desc_line_h = TextMeasure::measure("A", 12.0f, FontWeight::Regular).y;

    float text_h = m_header_line_h * static_cast<float>(std::max<size_t>(1, m_header_lines.size()));
    if (!m_desc_lines.empty()) {
        text_h += 3.0f + m_desc_line_h * static_cast<float>(m_desc_lines.size());
    }
    m_text_block_h = text_h;

    if (m_header_stacked) {
        m_header_row1_h = std::max(kIconSize, text_h);
        m_header_h = std::round(kPadY + m_header_row1_h + 10.0f + hc_h + kPadY);
        if (m_header_content_box) {
            float hx = tx;
            if (hx + hc_w > w - kPadX) {
                hx = std::max(kPadX, w - kPadX - hc_w);
            }
            float hy = kPadY + m_header_row1_h + 10.0f;
            m_header_content_box->set_offset(Vec2{std::round(hx), std::round(hy)});
        }
    } else {
        m_header_h = std::round(std::max({m_description.empty() ? 56.0f : 66.0f, text_h + kPadY * 2.0f, hc_h + kPadY * 2.0f}));
        m_header_row1_h = m_header_h;
        if (m_header_content_box) {
            float hx = w - kPadX - 32.0f - hc_w;
            float hy = (m_header_h - hc_h) * 0.5f;
            m_header_content_box->set_offset(Vec2{std::round(hx), std::round(hy)});
        }
    }

    float y = m_header_h;
    for (size_t i = 0; i < m_item_boxes.size(); ++i) {
        if (!m_item_boxes[i]) continue;
        y += 1.0f; // 1px 顶部分割线
        BoxConstraints ic{w, w, 0.0f, std::numeric_limits<float>::infinity()};
        m_item_boxes[i]->layout(ic, true);
        m_item_boxes[i]->set_offset(Vec2{0.0f, y});
        y += m_item_boxes[i]->size().y;
    }
    m_full_body_h = std::max(0.0f, y - m_header_h);
    float total_h = m_header_h + std::round(m_full_body_h * m_expand_anim);
    set_size(m_constraints.constrain(Vec2{w, total_h}));
}

bool RenderSettingsExpander::hit_test(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_header_content_box && local_position.y < m_header_h) {
        PointF cp = local_position - m_header_content_box->offset();
        if (m_header_content_box->hit_test(result, cp)) {
            return true; // 头部右侧真实子控件独立消费点击，不触发展开/收起
        }
    }
    if (m_expand_anim > 0.5f && local_position.y >= m_header_h) {
        for (auto& it : m_item_boxes) {
            if (!it) continue;
            PointF cp = local_position - it->offset();
            if (it->hit_test(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

bool RenderSettingsExpander::hit_test_touch(HitTestResult& result, PointF local_position) {
    if (!bounds().contains(local_position)) return false;
    if (m_header_content_box && local_position.y < m_header_h) {
        PointF cp = local_position - m_header_content_box->offset();
        if (m_header_content_box->hit_test_touch(result, cp)) {
            return true;
        }
    }
    if (m_expand_anim > 0.5f && local_position.y >= m_header_h) {
        for (auto& it : m_item_boxes) {
            if (!it) continue;
            PointF cp = local_position - it->offset();
            if (it->hit_test_touch(result, cp)) {
                result.add(this, local_position);
                return true;
            }
        }
    }
    result.add(this, local_position);
    return true;
}

void RenderSettingsExpander::paint(PaintContext& ctx) {
    update_animation();

    const Theme& t = ThemeContext::current();
    const float w = size().x;
    const float h = size().y;
    const bool show_body = (m_expand_anim > 0.005f && m_full_body_h > 0.5f);

    Color hdr_bg, body_bg, bd, div_col, title_col, desc_col, icon_col;
    if (t.is_dark) {
        hdr_bg = m_pressed ? Color{1, 1, 1, 0.035f}
               : (m_header_hovered ? Color{1, 1, 1, 0.072f} : Color{1, 1, 1, 0.048f});
        body_bg = Color{1, 1, 1, 0.026f};
        bd = Color{1, 1, 1, 0.075f};
        div_col = Color{1, 1, 1, 0.065f};
        title_col = Color{1, 1, 1, m_disabled ? 0.36f : 0.96f};
        desc_col  = Color{1, 1, 1, m_disabled ? 0.28f : 0.62f};
        icon_col  = Color{1, 1, 1, m_disabled ? 0.32f : 0.88f};
    } else {
        hdr_bg = m_pressed ? Color{0.96f, 0.96f, 0.96f, 0.72f}
               : (m_header_hovered ? Color{252.0f / 255.0f, 252.0f / 255.0f, 252.0f / 255.0f, 0.90f} : Color{1, 1, 1, 0.72f});
        body_bg = Color{1, 1, 1, 0.44f};
        bd = Color{0, 0, 0, 0.075f};
        div_col = Color{0, 0, 0, 0.065f};
        title_col = Color{0, 0, 0, m_disabled ? 0.36f : 0.90f};
        desc_col  = Color{0, 0, 0, m_disabled ? 0.28f : 0.56f};
        icon_col  = Color{0, 0, 0, m_disabled ? 0.32f : 0.78f};
    }

    // 1. 头部底板 + 展开体底板
    ctx.push_clip(bounds(), 4.0f);
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, m_header_h), hdr_bg, 0.0f, 0.0f);
    if (show_body) {
        ctx.draw_rect(Rect::from_xywh(0.0f, m_header_h, w, std::max(0.0f, h - m_header_h)), body_bg, 0.0f, 0.0f);
    }

    if (ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal) && m_reveal_active && !m_disabled) {
        const Color surface = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f}
                                        : Color{0.0f, 0.0f, 0.0f, 0.05f};
        const Color edge = t.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f}
                                     : Color{0.0f, 0.0f, 0.0f, 0.20f};
        const float hdr_bot_r = show_body ? 0.0f : 4.0f;
        ctx.draw_pointer_reveal_rounded(Rect::from_xywh(0.0f, 0.0f, w, m_header_h), m_reveal_pos,
                                        80.0f, surface, edge, 4.0f, 4.0f, hdr_bot_r, hdr_bot_r, 1.0f);
    }

    // 2. 头部图标与标题/副标题
    float tx = kPadX;
    const float row1_center_y = m_header_stacked ? (kPadY + m_header_row1_h * 0.5f) : (m_header_h * 0.5f);
    if (!m_header_icon_svg.empty()) {
        Rect ir = Rect::from_xywh(kPadX, std::round(row1_center_y - kIconSize * 0.5f), kIconSize, kIconSize);
        SvgEngine::draw_svg_path(ctx, m_header_icon_svg, 24.0f, 24.0f, ir, icon_col);
        tx += kIconSize + kIconGap;
    }
    float ty = m_header_stacked
        ? std::round(kPadY + (m_header_row1_h - m_text_block_h) * 0.5f)
        : std::round((m_header_h - m_text_block_h) * 0.5f);
    float right_lim = (!m_header_stacked && m_header_content_box)
        ? (m_header_content_box->offset().x - 12.0f)
        : (w - kPadX - 32.0f);
    ctx.push_clip(Rect::from_xywh(tx, 0.0f, std::max(20.0f, right_lim - tx), m_header_h), 0.0f);
    float cur_y = ty;
    if (m_header_lines.empty()) {
        ctx.draw_text(m_header, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
        cur_y += m_header_line_h;
    } else {
        for (const auto& line : m_header_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 14.0f, title_col, FontWeight::Medium);
            cur_y += m_header_line_h;
        }
    }
    if (!m_desc_lines.empty()) {
        cur_y += 3.0f;
        for (const auto& line : m_desc_lines) {
            ctx.draw_text(line, PointF{tx, cur_y}, 12.0f, desc_col);
            cur_y += m_desc_line_h;
        }
    }
    ctx.pop_clip();

    // 3. 头部右侧可选真实控件
    if (m_header_content_box) {
        PaintContext::OffsetScope scope(ctx, m_header_content_box->offset());
        m_header_content_box->paint(ctx);
    }

    // 4. 右侧展开/收起箭头
    Rect chev_r = Rect::from_xywh(w - kPadX - 20.0f,
                                  m_header_stacked ? kPadY : 0.0f,
                                  20.0f,
                                  m_header_stacked ? m_header_row1_h : m_header_h);
    fluent_icons::draw_centered(ctx, m_expanded ? fluent_icons::kChevronUp : fluent_icons::kChevronDown,
                                chev_r, 11.0f, desc_col);

    // 5. 展开体内的所有子设置项（带 1px 精致分割线）
    if (show_body) {
        ctx.push_clip(Rect::from_xywh(0.0f, m_header_h, w, std::max(0.0f, h - m_header_h)), 0.0f);
        for (auto& it : m_item_boxes) {
            if (!it) continue;
            ctx.draw_rect(Rect::from_xywh(0.0f, it->offset().y - 1.0f, w, 1.0f), div_col, 0.0f, 0.0f);
            PaintContext::OffsetScope scope(ctx, it->offset());
            it->paint(ctx);
        }
        ctx.pop_clip();
    }
    ctx.pop_clip();

    // 6. 统一外框 1px 描边
    ctx.draw_rect(bounds(), bd, 4.0f, 1.0f);
}

void RenderSettingsExpander::update_animation() {
    float target = m_expanded ? 1.0f : 0.0f;
    if (std::abs(m_expand_anim - target) < 0.004f) {
        m_expand_anim = target;
        return;
    }
    auto now = std::chrono::steady_clock::now();
    float dt = std::clamp(std::chrono::duration<float>(now - m_anim_time).count(), 0.0f, 0.05f);
    m_anim_time = now;
    m_expand_anim += (target - m_expand_anim) * std::min(1.0f, dt * 16.0f);
    mark_needs_layout();
}

void RenderSettingsExpander::setup_behavior() {
    m_header_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return !m_disabled && e.button == PointerButton::Primary && e.local_position.y < m_header_h;
    };
    m_header_tap.on_tap_down = [this](const PointerEvent&) {
        m_arena_tap_active = true;
        m_pressed = true;
        mark_needs_paint();
    };
    m_header_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        m_pressed = false;
        if (e.is_touch()) {
            m_header_hovered = false;
            m_reveal_active = false;
        }
        if (!m_disabled && e.local_position.y < m_header_h && bounds().contains(e.local_position)) {
            toggle();
        } else {
            mark_needs_paint();
        }
    };
    m_header_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed) {
            m_pressed = false;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_header_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        bool over_hdr = (!m_disabled && e.local_position.y < m_header_h);
        cursor_shape = over_hdr ? CursorShape::PointingHand : CursorShape::Defer;
        bool need_paint = (over_hdr != m_header_hovered);
        m_header_hovered = over_hdr;
        if (ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal) &&
            e.device_kind != PointerDeviceKind::Touch) {
            if (over_hdr) {
                if (!m_reveal_active ||
                    std::abs(m_reveal_pos.x - e.local_position.x) > 0.01f ||
                    std::abs(m_reveal_pos.y - e.local_position.y) > 0.01f) {
                    m_reveal_active = true;
                    m_reveal_pos = e.local_position;
                    need_paint = true;
                }
            } else if (m_reveal_active) {
                m_reveal_active = false;
                need_paint = true;
            }
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_exit = [this](PointerEvent&) {
        bool need_paint = m_reveal_active;
        m_reveal_active = false;
        if (m_header_hovered || m_pressed) {
            m_header_hovered = false;
            m_pressed = false;
            need_paint = true;
        }
        if (need_paint) {
            mark_needs_paint();
        }
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_header_hovered || m_pressed || m_reveal_active) {
            m_header_hovered = false;
            m_pressed = false;
            m_reveal_active = false;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_disabled && e.button == PointerButton::Primary && e.local_position.y < m_header_h) {
            m_pressed = true;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (!m_pressed) return;
        m_pressed = false;
        if (!m_disabled && e.local_position.y < m_header_h && bounds().contains(e.local_position)) {
            toggle();
        } else {
            mark_needs_paint();
        }
    };
    on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
        if (m_disabled || !e.is_down_or_repeat()) return KeyEventResult::Ignored;
        if (e.logical_key == LogicalKey::space || e.logical_key == LogicalKey::enter) {
            toggle();
            return KeyEventResult::Handled;
        }
        return KeyEventResult::Ignored;
    };
}

} // namespace ktui
