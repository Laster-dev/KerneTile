#include <ktui/widgets/command_bar/command_bar_logic.hpp>
#include <ktui/app/window.hpp>

namespace ktui {

InputMessageResult RenderCommandBar::handle_input_message(const InputMessage& msg) {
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

void RenderCommandBar::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const float w = size().x;
    const float h = size().y;

    // 1. WinUI 3 CommandBar 无边框柔和浅层底板
    Color bar_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.032f}
        : Color{1.0f, 1.0f, 1.0f, 0.55f};
    ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, w, h), bar_bg, 6.0f, 0.0f);

    Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.94f} : Color{0.0f, 0.0f, 0.0f, 0.90f};
    Color muted_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.62f} : Color{0.0f, 0.0f, 0.0f, 0.58f};
    Color dis_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.34f} : Color{0.0f, 0.0f, 0.0f, 0.34f};
    Color sep_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.10f};
    Color hov_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.065f} : Color{0.0f, 0.0f, 0.0f, 0.042f};
    Color prs_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.04f} : Color{0.0f, 0.0f, 0.0f, 0.028f};
    Color accent = theme.is_dark
        ? Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f}
        : Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f};
    Color accent_fg = theme.is_dark ? Color{0.05f, 0.08f, 0.12f, 1.0f} : Color{1.0f, 1.0f, 1.0f, 1.0f};

    // 2. 左侧可选内容标签 (如 "已选择 3 项")
    if (!m_content_text.empty() && m_content_max_x > 16.0f) {
        ctx.push_clip(Rect::from_xywh(12.0f, 0.0f, std::max(0.0f, m_content_max_x - 16.0f), h), 0.0f);
        Vec2 cs = TextMeasure::measure(m_content_text, 13.0f);
        ctx.draw_text(m_content_text, PointF{12.0f, std::round((h - cs.y) * 0.5f)}, 13.0f, muted_col);
        ctx.pop_clip();
    }

    // 3. 绘制可见主命令与分隔线
    for (const auto& slot : m_slots) {
        if (slot.is_more) {
            bool hov = (m_hovered_slot == slot.slot_idx);
            bool prs = (m_pressed_slot == slot.slot_idx || m_overflow_open);
            if (prs) ctx.draw_rect(slot.rect, prs_bg, 4.0f, 0.0f);
            else if (hov) ctx.draw_rect(slot.rect, hov_bg, 4.0f, 0.0f);
            if (hov && theme.resolve_pointer_reveal(m_enable_pointer_reveal) && m_reveal_active) {
                const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
                const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
                ctx.draw_pointer_reveal(slot.rect, m_reveal_pos, 48.0f, surf, edge, 4.0f, 1.0f);
            }

            fluent_icons::draw_centered(ctx, fluent_icons::kMoreHorizontal, slot.rect, 16.0f, text_col);
            continue;
        }

        if (slot.primary_idx >= m_primary.size()) continue;
        const auto& item = m_primary[slot.primary_idx];
        if (item.is_separator()) {
            float sx = std::round(slot.rect.min_x + slot.rect.width() * 0.5f);
            ctx.draw_rect(Rect::from_xywh(sx, 8.0f, 1.0f, std::max(8.0f, h - 16.0f)), sep_col, 0.0f, 0.0f);
            continue;
        }

        bool hov = (!item.disabled() && m_hovered_slot == slot.slot_idx);
        bool prs = (!item.disabled() && m_pressed_slot == slot.slot_idx);
        bool checked = (item.is_toggle() && item.checked());

        if (checked) {
            Color cbg = accent;
            if (prs) cbg.a *= 0.80f;
            else if (hov) cbg.a *= 0.90f;
            ctx.draw_rect(slot.rect, cbg, 4.0f, 0.0f);
        } else if (prs) {
            ctx.draw_rect(slot.rect, prs_bg, 4.0f, 0.0f);
        } else if (hov) {
            ctx.draw_rect(slot.rect, hov_bg, 4.0f, 0.0f);
        }
        if (hov && theme.resolve_pointer_reveal(m_enable_pointer_reveal) && m_reveal_active) {
            const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
            const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
            ctx.draw_pointer_reveal(slot.rect, m_reveal_pos, 54.0f, surf, edge, 4.0f, 1.0f);
        }

        Color fg = item.disabled() ? dis_col : (checked ? accent_fg : text_col);

        if (m_label_position == CommandBarDefaultLabelPosition::Bottom) {
            // 上图标 + 下文字 (56px)
            if (!item.svg_path().empty()) {
                float isz = 16.0f;
                Rect ir = Rect::from_xywh(
                    std::round(slot.rect.min_x + (slot.rect.width() - isz) * 0.5f),
                    std::round(slot.rect.min_y + 8.0f), isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
            }
            if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 11.5f);
                ctx.draw_text(item.label(),
                              PointF{std::round(slot.rect.min_x + (slot.rect.width() - ls.x) * 0.5f),
                                     std::round(slot.rect.max_y - ls.y - 6.0f)},
                              11.5f, fg);
            }
        } else if (m_label_position == CommandBarDefaultLabelPosition::Collapsed) {
            // 仅图标
            if (!item.svg_path().empty()) {
                float isz = 16.0f;
                Rect ir = Rect::from_xywh(
                    std::round(slot.rect.min_x + (slot.rect.width() - isz) * 0.5f),
                    std::round(slot.rect.min_y + (slot.rect.height() - isz) * 0.5f), isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
            } else if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 12.5f);
                ctx.draw_text(item.label(),
                              PointF{std::round(slot.rect.min_x + (slot.rect.width() - ls.x) * 0.5f),
                                     std::round(slot.rect.min_y + (slot.rect.height() - ls.y) * 0.5f)},
                              12.5f, fg);
            }
        } else {
            // Right 模式：左图标 + 右文字
            float x = slot.rect.min_x + 10.0f;
            if (!item.svg_path().empty()) {
                float isz = 15.0f;
                Rect ir = Rect::from_xywh(std::round(x),
                                          std::round(slot.rect.min_y + (slot.rect.height() - isz) * 0.5f),
                                          isz, isz);
                SvgEngine::draw_svg_path(ctx, item.svg_path(), 24.0f, 24.0f, ir, fg);
                x += isz + 7.0f;
            }
            if (!item.label().empty()) {
                Vec2 ls = TextMeasure::measure(item.label(), 13.0f);
                ctx.draw_text(item.label(),
                              PointF{std::round(x), std::round(slot.rect.min_y + (slot.rect.height() - ls.y) * 0.5f)},
                              13.0f, fg);
            }
        }
    }
}

float RenderCommandBar::measure_primary_item(const CommandBarItem& item) const {
    if (item.is_separator()) return 11.0f;
    if (m_label_position == CommandBarDefaultLabelPosition::Collapsed) {
        return 36.0f;
    }
    if (m_label_position == CommandBarDefaultLabelPosition::Bottom) {
        float lw = item.label().empty() ? 0.0f : std::ceil(TextMeasure::measure(item.label(), 11.5f).x);
        return std::max(54.0f, lw + 18.0f);
    }
    // Right
    float w = 20.0f;
    if (!item.svg_path().empty()) w += 15.0f;
    if (!item.svg_path().empty() && !item.label().empty()) w += 7.0f;
    if (!item.label().empty()) w += std::ceil(TextMeasure::measure(item.label(), 13.0f).x);
    return std::max(36.0f, w);
}

void RenderCommandBar::rebuild_layout() {
    m_slots.clear();
    const float w = size().x;
    const float h = size().y;
    const float pad_y = 4.0f;
    const float btn_h = std::max(24.0f, h - pad_y * 2.0f);
    const float gap = 2.0f;
    const float more_w = 34.0f;

    float left_min = m_content_text.empty()
        ? 6.0f
        : std::min(w * 0.45f, std::ceil(TextMeasure::measure(m_content_text, 13.0f).x) + 28.0f);

    // 先测算全部主命令总宽，判断是否需要溢出到 "..." 菜单
    std::vector<float> widths(m_primary.size(), 0.0f);
    float total_primary_w = 0.0f;
    for (size_t i = 0; i < m_primary.size(); ++i) {
        widths[i] = measure_primary_item(m_primary[i]);
        total_primary_w += widths[i] + (i > 0 ? gap : 0.0f);
    }

    bool has_secondary = !m_secondary.empty();
    float avail_no_more = std::max(0.0f, w - left_min - 6.0f);
    bool need_more = has_secondary || (total_primary_w > avail_no_more);
    float avail = std::max(0.0f, avail_no_more - (need_more ? (more_w + gap) : 0.0f));

    size_t fit_count = 0;
    float used_w = 0.0f;
    for (size_t i = 0; i < m_primary.size(); ++i) {
        float add = widths[i] + (fit_count > 0 ? gap : 0.0f);
        if (used_w + add <= avail) {
            used_w += add;
            ++fit_count;
        } else {
            break;
        }
    }
    // 不让分隔线孤零零停在末尾
    while (fit_count > 0 && m_primary[fit_count - 1].is_separator()) {
        used_w -= widths[fit_count - 1] + (fit_count > 1 ? gap : 0.0f);
        --fit_count;
    }
    m_visible_primary_count = fit_count;

    float right_block_w = used_w + (need_more ? ((fit_count > 0 ? gap : 0.0f) + more_w) : 0.0f);
    float cur_x = std::max(left_min, w - 6.0f - right_block_w);
    m_content_max_x = cur_x;

    int slot_idx = 0;
    for (size_t i = 0; i < fit_count; ++i) {
        m_slots.push_back(LayoutSlot{slot_idx++, i, false, Rect::from_xywh(cur_x, pad_y, widths[i], btn_h)});
        cur_x += widths[i] + gap;
    }
    if (need_more) {
        m_slots.push_back(LayoutSlot{slot_idx++, 0, true, Rect::from_xywh(cur_x, pad_y, more_w, btn_h)});
    }
}

void RenderCommandBar::open_overflow_menu(const Rect& more_rect) {
    Window* win = Window::active_window();
    if (!win) return;

    auto alive = alive_token();
    std::vector<MenuFlyoutItem> items;
    // 1. 溢出的主命令
    for (size_t i = m_visible_primary_count; i < m_primary.size(); ++i) {
        const auto& p = m_primary[i];
        if (p.is_separator()) {
            items.push_back(MenuFlyoutItem::separator());
        } else {
            size_t idx = i;
            items.push_back(MenuFlyoutItem(p.label())
                .shortcut(p.shortcut())
                .svg_path(p.svg_path())
                .disabled(p.disabled())
                .is_checkable(p.is_toggle())
                .checked(p.checked())
                .on_click([this, alive, idx]() {
                    if (alive.expired()) return;
                    if (idx < m_primary.size()) trigger_primary_item(idx);
                }));
        }
    }
    if (!items.empty() && !m_secondary.empty()) {
        items.push_back(MenuFlyoutItem::separator());
    }
    // 2. 二级命令
    for (size_t i = 0; i < m_secondary.size(); ++i) {
        const auto& s = m_secondary[i];
        if (s.is_separator()) {
            items.push_back(MenuFlyoutItem::separator());
        } else {
            size_t si = i;
            items.push_back(MenuFlyoutItem(s.label())
                .shortcut(s.shortcut())
                .svg_path(s.svg_path())
                .disabled(s.disabled())
                .is_checkable(s.is_toggle())
                .checked(s.checked())
                .on_click([this, alive, si]() {
                    if (alive.expired() || si >= m_secondary.size()) return;
                    auto& sec = m_secondary[si];
                    if (sec.disabled() || sec.is_separator()) return;
                    if (sec.is_toggle()) {
                        sec.checked(!sec.checked());
                        mark_needs_paint();
                        if (sec.on_toggle()) sec.on_toggle()(sec.checked());
                    }
                    if (sec.on_click()) sec.on_click()();
                }));
        }
    }
    if (items.empty()) return;

    Vec2 g = global_offset();
    g.y += win->titlebar_height();
    Vec2 anchor{g.x + more_rect.max_x - 190.0f, g.y + size().y + 4.0f};
    m_popup.close();
    m_overflow_open = true;
    mark_needs_paint();
    uint64_t overlay_id = MenuFlyout::show_at(items, anchor, [this, alive]() {
        if (alive.expired()) return;
        m_popup.reset_tracking();
        m_overflow_open = false;
        mark_needs_paint();
    });
    if (overlay_id != 0) {
        m_popup.attach_external(win, overlay_id);
    } else {
        m_overflow_open = false;
    }
}

void RenderCommandBar::trigger_primary_item(size_t idx) {
    if (idx >= m_primary.size()) return;
    auto& item = m_primary[idx];
    if (item.disabled() || item.is_separator()) return;
    if (item.is_toggle()) {
        item.checked(!item.checked());
        mark_needs_paint();
        if (item.on_toggle()) item.on_toggle()(item.checked());
    }
    if (item.on_click()) item.on_click()();
}

void RenderCommandBar::setup_behavior() {
    m_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
        return e.button == PointerButton::Primary && hit_test_slot(e.local_position) >= 0;
    };
    m_tap.on_tap_down = [this](const PointerEvent& e) {
        m_arena_tap_active = true;
        m_pressed_slot = hit_test_slot(e.local_position);
        mark_needs_paint();
    };
    m_tap.on_tap = [this](const PointerEvent& e) {
        m_arena_tap_active = false;
        int ps = m_pressed_slot;
        m_pressed_slot = -1;
        if (e.is_touch()) {
            m_hovered_slot = -1;
            m_reveal_active = false;
        }
        if (ps >= 0 && hit_test_slot(e.local_position) == ps && ps < static_cast<int>(m_slots.size())) {
            const auto& slot = m_slots[static_cast<size_t>(ps)];
            if (slot.is_more) {
                open_overflow_menu(slot.rect);
            } else {
                trigger_primary_item(slot.primary_idx);
            }
        }
        mark_needs_paint();
    };
    m_tap.on_tap_cancel = [this]() {
        m_arena_tap_active = false;
        if (m_pressed_slot != -1) {
            m_pressed_slot = -1;
            mark_needs_paint();
        }
    };
    add_recognizer(&m_tap);

    on_pointer_hover = [this](PointerEvent& e) {
        int hs = hit_test_slot(e.local_position);
        bool need_paint = false;
        if (hs >= 0 &&
            e.device_kind != PointerDeviceKind::Touch &&
            ThemeContext::current().resolve_pointer_reveal(m_enable_pointer_reveal)) {
            m_reveal_pos = e.local_position;
            m_reveal_active = true;
            need_paint = true;
        } else if (m_reveal_active) {
            m_reveal_active = false;
            need_paint = true;
        }
        if (hs != m_hovered_slot) {
            m_hovered_slot = hs;
            cursor_shape = (hs >= 0) ? CursorShape::PointingHand : CursorShape::Defer;
            need_paint = true;
        }
        if (need_paint) mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        if (m_hovered_slot != -1 || m_pressed_slot != -1 || m_reveal_active) {
            m_hovered_slot = -1;
            m_pressed_slot = -1;
            m_reveal_active = false;
            mark_needs_paint();
        }
    };
    on_pointer_down = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        if (e.button != PointerButton::Primary) return;
        int hs = hit_test_slot(e.local_position);
        if (hs >= 0) {
            m_pressed_slot = hs;
            mark_needs_paint();
        }
    };
    on_pointer_up = [this](PointerEvent& e) {
        if (m_arena_tap_active) return;
        int ps = m_pressed_slot;
        m_pressed_slot = -1;
        if (ps >= 0 && hit_test_slot(e.local_position) == ps && ps < static_cast<int>(m_slots.size())) {
            const auto& slot = m_slots[static_cast<size_t>(ps)];
            if (slot.is_more) {
                open_overflow_menu(slot.rect);
            } else {
                trigger_primary_item(slot.primary_idx);
            }
        }
        mark_needs_paint();
    };
    on_pointer_cancel = [this](PointerEvent&) {
        m_arena_tap_active = false;
        if (m_hovered_slot != -1 || m_pressed_slot != -1 || m_reveal_active) {
            m_hovered_slot = -1;
            m_pressed_slot = -1;
            m_reveal_active = false;
            cursor_shape = CursorShape::Arrow;
            mark_needs_paint();
        }
    };
}

} // namespace ktui
