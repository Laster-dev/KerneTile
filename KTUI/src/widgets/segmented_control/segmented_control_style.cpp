#include <ktui/widgets/segmented_control/segmented_control_style.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace ktui {

ResolvedSegmentedControlStyle SegmentedControlStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedSegmentedControlStyle style;
    style.background = theme.colors.background;
    style.surface = theme.colors.surface;
    style.border = theme.colors.border;
    style.text_primary = theme.colors.text_primary;
    style.text_secondary = theme.colors.text_secondary;
    style.accent = theme.colors.primary;
    style.hover_overlay = theme.colors.hover_overlay;
    style.active_overlay = theme.colors.active_overlay;
    style.focus_ring = theme.colors.focus_ring;
    style.corner_radius = theme.radii.md;
    style.font_size = theme.typography.base;
    style.padding = EdgeInsets(theme.spacing.xs, theme.spacing.md);
    return style;
}

Rect FluentSegmentedControlStyle::segment_rect(int idx, Vec2 bounds_size, const SegmentedControlData& data) const noexcept {
    if (idx >= 0 && idx < static_cast<int>(m_item_rects.size())) {
        return m_item_rects[static_cast<size_t>(idx)];
    }
    if (data.items.empty()) return Rect{};
    const float inner_w = std::max(1.0f, bounds_size.x - 4.0f);
    const float seg_w = inner_w / static_cast<float>(data.items.size());
    return Rect::from_xywh(2.0f + static_cast<float>(idx) * seg_w, 2.0f, seg_w, std::max(24.0f, bounds_size.y - 4.0f));
}

int FluentSegmentedControlStyle::hit_test_segment(Vec2 local_pos, Vec2, const SegmentedControlData&) const noexcept {
    for (size_t i = 0; i < m_item_rects.size(); ++i) {
        if (m_item_rects[i].contains(local_pos)) return static_cast<int>(i);
    }
    return -1;
}

void FluentSegmentedControlStyle::on_event(const SegmentedControlStyleEvent& ev,
                                           const SegmentedControlData&,
                                           const SegmentedControlInteractiveState& state,
                                           const SegmentedControlStyleConfig& cfg,
                                           const Theme& theme,
                                           StyleHost& host) {
    switch (ev.kind) {
        case SegmentedControlStyleEvent::Kind::PointerHover:
            if (!state.is_disabled && !ev.is_touch && theme.resolve_pointer_reveal(cfg.enable_pointer_reveal)) {
                m_reveal_pos = ev.local_pos;
                m_reveal_active = true;
                host.request_paint();
            }
            break;
        case SegmentedControlStyleEvent::Kind::PointerExit:
        case SegmentedControlStyleEvent::Kind::PointerCancel:
        case SegmentedControlStyleEvent::Kind::StateReset:
            if (m_reveal_active) {
                m_reveal_active = false;
                host.request_paint();
            }
            break;
        case SegmentedControlStyleEvent::Kind::SelectionChanged:
            host.request_paint();
            break;
    }
}

Vec2 FluentSegmentedControlStyle::measure(const SegmentedControlData& data,
                                          const SegmentedControlInteractiveState&,
                                          const SegmentedControlStyleConfig& cfg,
                                          const BoxConstraints& constraints,
                                          const Theme&) {
    m_item_rects.clear();
    if (data.items.empty()) {
        return constraints.constrain(Vec2{120.0f, 32.0f});
    }

    std::vector<float> item_widths;
    item_widths.reserve(data.items.size());
    float ideal_w = 4.0f;
    for (const auto& it : data.items) {
        const bool has_label = !it.label().empty();
        const bool has_icon = !it.svg_path().empty();
        float w_item = 40.0f;
        if (has_label) {
            float iw = 28.0f + TextMeasure::measure_width(it.label(), 13.0f);
            if (has_icon) iw += 20.0f;
            w_item = std::max(64.0f, std::ceil(iw));
        } else if (has_icon) {
            w_item = 40.0f;
        }
        item_widths.push_back(w_item);
        ideal_w += w_item;
    }

    const float max_avail = std::isfinite(constraints.max_width)
        ? constraints.constrain_width(constraints.max_width)
        : std::max(120.0f, std::ceil(ideal_w));
    const float target_w = (cfg.width > 0.0f)
        ? constraints.constrain_width(cfg.width)
        : max_avail;

    Vec2 final_sz{};
    if (data.items.size() <= 1 || ideal_w <= target_w + 1.0f) {
        const float w = (cfg.width > 0.0f) ? target_w : std::max(120.0f, std::ceil(ideal_w));
        final_sz = constraints.constrain(Vec2{w, 32.0f});
        const float inner_w = std::max(1.0f, final_sz.x - 4.0f);
        const float seg_w = inner_w / static_cast<float>(data.items.size());
        for (size_t i = 0; i < data.items.size(); ++i) {
            m_item_rects.push_back(Rect::from_xywh(
                2.0f + static_cast<float>(i) * seg_w, 2.0f,
                seg_w, std::max(24.0f, final_sz.y - 4.0f)));
        }
    } else {
        constexpr float kRowH = 28.0f;
        constexpr float kRowGap = 2.0f;
        const float container_w = std::max(88.0f, target_w);
        const float inner_w = std::max(60.0f, container_w - 4.0f);

        std::vector<std::pair<size_t, size_t>> rows;
        size_t row_start = 0;
        float cur_w = 0.0f;
        for (size_t i = 0; i < data.items.size(); ++i) {
            const float iw = std::min(item_widths[i], inner_w);
            if (i > row_start && cur_w + iw > inner_w + 0.5f) {
                rows.emplace_back(row_start, i);
                row_start = i;
                cur_w = iw;
            } else {
                cur_w += iw;
            }
        }
        if (row_start < data.items.size()) {
            rows.emplace_back(row_start, data.items.size());
        }

        const float total_h = 4.0f + static_cast<float>(rows.size()) * kRowH +
                              static_cast<float>(rows.size() > 1 ? rows.size() - 1 : 0) * kRowGap;
        final_sz = constraints.constrain(Vec2{container_w, total_h});

        const float actual_inner_w = std::max(1.0f, final_sz.x - 4.0f);
        float y = 2.0f;
        for (const auto& [rs, re] : rows) {
            const size_t count = re - rs;
            const float seg_w = actual_inner_w / static_cast<float>(count);
            for (size_t i = rs; i < re; ++i) {
                m_item_rects.push_back(Rect::from_xywh(
                    2.0f + static_cast<float>(i - rs) * seg_w, y, seg_w, kRowH));
            }
            y += kRowH + kRowGap;
        }
    }

    if (!m_pill_init && !m_item_rects.empty()) {
        const Rect sr = segment_rect(data.selected_index, final_sz, data);
        m_pill_x = sr.min_x;
        m_pill_y = sr.min_y;
        m_pill_w = sr.width();
        m_pill_h = sr.height();
        m_pill_init = true;
    }
    return final_sz;
}

void FluentSegmentedControlStyle::paint(PaintContext& ctx,
                                        const Rect& bounds,
                                        const SegmentedControlData& data,
                                        const SegmentedControlInteractiveState& state,
                                        const SegmentedControlStyleConfig& cfg,
                                        const Theme& theme,
                                        StyleHost& host) {
    if (data.items.empty()) return;
    const Vec2 sz{bounds.width(), bounds.height()};

    const Color track_bg = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.24f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
    const Color track_border = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.065f};
    const Rect track_r = Rect::from_xywh(0.0f, 0.0f, sz.x, sz.y);
    ctx.draw_box(track_r, track_bg, track_border, 6.0f, 1.0f);
    if (cfg.inset_shadow) {
        const Color sh = theme.is_dark ? Color{0.0f, 0.0f, 0.0f, 0.40f} : Color{0.0f, 0.04f, 0.12f, 0.18f};
        ctx.draw_inset_shadow(track_r, sh, 6.0f, 4.0f, 0.3f, Vec2{0.0f, 1.4f});
    }
    if (!state.is_disabled && theme.resolve_pointer_reveal(cfg.enable_pointer_reveal) && m_reveal_active) {
        const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
        const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.26f} : Color{0.0f, 0.0f, 0.0f, 0.18f};
        ctx.draw_pointer_reveal(track_r, m_reveal_pos, 72.0f, surf, edge, 6.0f, 1.0f);
    }

    const auto now = std::chrono::steady_clock::now();
    float dt = 1.0f / 60.0f;
    if (m_has_last_frame) {
        dt = std::clamp(std::chrono::duration<float>(now - m_last_frame).count(), 0.001f, 0.05f);
    }
    m_last_frame = now;
    m_has_last_frame = true;

    const Rect target = segment_rect(data.selected_index, sz, data);
    if (!m_pill_init || !MotionSettings::animations_enabled()) {
        m_pill_x = target.min_x;
        m_pill_y = target.min_y;
        m_pill_w = target.width();
        m_pill_h = target.height();
        m_pill_init = true;
        if (!MotionSettings::animations_enabled()) m_has_last_frame = false;
    } else if (std::abs(m_pill_x - target.min_x) > 0.15f || std::abs(m_pill_y - target.min_y) > 0.15f ||
               std::abs(m_pill_w - target.width()) > 0.15f || std::abs(m_pill_h - target.height()) > 0.15f) {
        const float k = 1.0f - std::exp(-dt * 24.0f);
        m_pill_x += (target.min_x - m_pill_x) * k;
        m_pill_y += (target.min_y - m_pill_y) * k;
        m_pill_w += (target.width() - m_pill_w) * k;
        m_pill_h += (target.height() - m_pill_h) * k;
        host.request_paint();
    } else {
        m_pill_x = target.min_x;
        m_pill_y = target.min_y;
        m_pill_w = target.width();
        m_pill_h = target.height();
        m_has_last_frame = false;
    }

    const Color sep_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
    for (int i = 1; i < static_cast<int>(data.items.size()); ++i) {
        if (i == data.selected_index || i - 1 == data.selected_index ||
            i == state.hovered_index || i - 1 == state.hovered_index) continue;
        const Rect prev_sr = segment_rect(i - 1, sz, data);
        const Rect sr = segment_rect(i, sz, data);
        if (std::abs(sr.min_y - prev_sr.min_y) > 1.0f) continue;
        ctx.draw_rect(Rect::from_xywh(std::round(sr.min_x), std::round(sr.min_y + (sr.height() - 14.0f) * 0.5f), 1.0f, 14.0f),
                      sep_col, 0.0f, 0.0f);
    }

    if (!state.is_disabled && state.hovered_index >= 0 && state.hovered_index != data.selected_index &&
        state.hovered_index < static_cast<int>(data.items.size()) &&
        !data.items[static_cast<size_t>(state.hovered_index)].disabled()) {
        const Color hbg = (state.pressed_index == state.hovered_index)
            ? theme.colors.subtle_fill_tertiary
            : theme.colors.subtle_fill_secondary;
        ctx.draw_rect(segment_rect(state.hovered_index, sz, data), hbg, 4.0f, 0.0f);
    }

    const Color pill_bg = theme.is_dark
        ? (state.is_disabled ? Color{1.0f, 1.0f, 1.0f, 0.06f}
                             : (state.pressed_index == data.selected_index ? Color{1.0f, 1.0f, 1.0f, 0.095f} : Color{1.0f, 1.0f, 1.0f, 0.125f}))
        : (state.is_disabled ? Color{1.0f, 1.0f, 1.0f, 0.55f}
                             : (state.pressed_index == data.selected_index ? Color{1.0f, 1.0f, 1.0f, 0.90f} : Color{1.0f, 1.0f, 1.0f, 0.99f}));
    const Color pill_border = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, state.is_disabled ? 0.04f : 0.08f}
        : Color{0.0f, 0.0f, 0.0f, state.is_disabled ? 0.04f : 0.06f};

    constexpr float kRestRadius = 4.5f;
    const Rect pill = Rect::from_xywh(m_pill_x, m_pill_y, m_pill_w, std::max(8.0f, m_pill_h));
    if (!theme.is_dark && !state.is_disabled) {
        ctx.draw_rect(Rect::from_xywh(pill.min_x, pill.min_y + 1.0f, pill.width(), pill.height()),
                      Color{0.0f, 0.0f, 0.0f, 0.06f}, kRestRadius, 0.0f);
    }
    ctx.draw_box(pill, pill_bg, pill_border, kRestRadius, 1.0f);
    if (theme.is_dark && !state.is_disabled) {
        ctx.draw_rect(Rect::from_xywh(pill.min_x + 4.0f, pill.min_y + 0.5f,
                                      std::max(0.0f, pill.width() - 8.0f), 1.0f),
                      Color{1.0f, 1.0f, 1.0f, 0.10f}, 0.0f, 0.0f);
    }

    const Color active_c   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{0.0f, 0.0f, 0.0f, 0.92f};
    const Color hover_c    = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.84f} : Color{0.0f, 0.0f, 0.0f, 0.80f};
    const Color idle_c     = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.64f} : Color{0.0f, 0.0f, 0.0f, 0.60f};
    const Color disabled_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.34f} : Color{0.0f, 0.0f, 0.0f, 0.34f};

    for (size_t i = 0; i < data.items.size(); ++i) {
        const int idx = static_cast<int>(i);
        const Rect sr = segment_rect(idx, sz, data);
        const auto& it = data.items[i];
        const bool is_sel = (idx == data.selected_index);
        const bool item_dis = state.is_disabled || it.disabled();
        const Color tc = item_dis ? disabled_c : (is_sel ? active_c : (idx == state.hovered_index ? hover_c : idle_c));
        const bool has_icon = !it.svg_path().empty();
        const bool has_label = !it.label().empty();
        const Vec2 ts = has_label ? TextMeasure::measure(it.label(), 13.0f) : Vec2{0.0f, 0.0f};
        const float content_w = ts.x + (has_icon ? (has_label ? 20.0f : 14.0f) : 0.0f);
        float sx = std::round(sr.min_x + std::max(4.0f, (sr.width() - content_w) * 0.5f));
        ctx.push_clip(sr, 4.0f);
        if (has_icon) {
            const Rect ir = Rect::from_xywh(sx, std::round(sr.min_y + (sr.height() - 14.0f) * 0.5f), 14.0f, 14.0f);
            SvgEngine::draw_svg_path(ctx, it.svg_path(), 24.0f, 24.0f, ir, tc);
            sx += 20.0f;
        }
        if (has_label) {
            ctx.draw_text(it.label(), PointF{sx, std::round(sr.min_y + (sr.height() - ts.y) * 0.5f)}, 13.0f, tc,
                          is_sel ? FontWeight::SemiBold : FontWeight::Regular);
        }
        ctx.pop_clip();
    }
}

} // namespace ktui
