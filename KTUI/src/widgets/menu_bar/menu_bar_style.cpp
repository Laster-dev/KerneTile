#include <ktui/widgets/menu_bar/menu_bar_style.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedMenuBarStyle MenuBarStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedMenuBarStyle style;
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

MenuBarLayoutResult FluentMenuBarStyle::layout(
    const std::vector<MenuBarItem>& items,
    const BoxConstraints& constraints) const {
    MenuBarLayoutResult out;
    float w = std::isfinite(constraints.max_width) ? constraints.max_width : 480.0f;
    const float max_inner_w = std::max(44.0f, w - 4.0f);
    const float row_h = kBarH - 4.0f;
    float x = 2.0f;
    float y = 2.0f;
    float max_right = 4.0f;

    for (const auto& it : items) {
        float tw = std::ceil(TextMeasure::measure_width(it.title(), 13.5f)) + 24.0f;
        float iw = std::min(std::max(44.0f, tw), max_inner_w);
        if (x > 2.0f && x + iw > w - 2.0f + 0.5f) {
            x = 2.0f;
            y += kBarH;
        }
        out.item_rects.push_back(Rect::from_xywh(x, y, iw, row_h));
        x += iw + 2.0f;
        max_right = std::max(max_right, x);
    }

    float desired_w = (y > 2.0f) ? w : std::max(max_right + 2.0f, w);
    float desired_h = y + row_h + 2.0f;
    out.size = constraints.constrain(Vec2{desired_w, desired_h});
    return out;
}

void FluentMenuBarStyle::on_active_changed(StyleHost& host) {
    m_last_anim_time = std::chrono::steady_clock::now();
    m_has_anim_time = true;
    host.request_paint();
}

void FluentMenuBarStyle::paint(PaintContext& ctx,
                               Vec2,
                               const std::vector<MenuBarItem>& items,
                               const std::vector<Rect>& item_rects,
                               const MenuBarInteractiveState& state,
                               const Theme& theme,
                               StyleHost& host) {
    int active_idx = (state.open_index >= 0) ? state.open_index : state.hovered_index;
    bool animating = false;
    if (active_idx >= 0 && active_idx < static_cast<int>(item_rects.size())) {
        const Rect& tr = item_rects[static_cast<size_t>(active_idx)];
        auto now = std::chrono::steady_clock::now();
        float dt = m_has_anim_time
            ? std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.001f, 0.05f)
            : (1.0f / 60.0f);
        m_last_anim_time = now;
        m_has_anim_time = true;

        if (!m_pill_init || !MotionSettings::animations_enabled()) {
            m_pill_x = tr.min_x;
            m_pill_y = tr.min_y;
            m_pill_w = tr.width();
            m_pill_h = tr.height();
            m_pill_alpha = 1.0f;
            m_pill_init = true;
            if (!MotionSettings::animations_enabled()) m_has_anim_time = false;
        } else {
            float k = 1.0f - std::exp(-dt * 26.0f);
            if (std::abs(m_pill_x - tr.min_x) > 0.15f || std::abs(m_pill_y - tr.min_y) > 0.15f ||
                std::abs(m_pill_w - tr.width()) > 0.15f || std::abs(m_pill_h - tr.height()) > 0.15f) {
                m_pill_x += (tr.min_x - m_pill_x) * k;
                m_pill_y += (tr.min_y - m_pill_y) * k;
                m_pill_w += (tr.width() - m_pill_w) * k;
                m_pill_h += (tr.height() - m_pill_h) * k;
                animating = true;
            } else {
                m_pill_x = tr.min_x;
                m_pill_y = tr.min_y;
                m_pill_w = tr.width();
                m_pill_h = tr.height();
            }
            if (m_pill_alpha < 0.99f) {
                m_pill_alpha += (1.0f - m_pill_alpha) * k;
                animating = true;
            } else {
                m_pill_alpha = 1.0f;
            }
        }
    } else if (m_pill_alpha > 0.01f) {
        if (!MotionSettings::animations_enabled()) {
            m_pill_alpha = 0.0f;
            m_pill_init = false;
            m_has_anim_time = false;
        } else {
            auto now = std::chrono::steady_clock::now();
            float dt = m_has_anim_time
                ? std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.001f, 0.05f)
                : (1.0f / 60.0f);
            m_last_anim_time = now;
            m_has_anim_time = true;
            m_pill_alpha *= std::exp(-dt * 22.0f);
            if (m_pill_alpha < 0.01f) {
                m_pill_alpha = 0.0f;
                m_pill_init = false;
            } else {
                animating = true;
            }
        }
    } else {
        m_has_anim_time = false;
    }

    if (animating) host.request_paint();

    if (m_pill_alpha > 0.01f && m_pill_w > 1.0f) {
        Color pill_bg = (state.open_index >= 0) ? theme.colors.subtle_fill_tertiary : theme.colors.subtle_fill_secondary;
        pill_bg.a *= m_pill_alpha;
        ctx.draw_rect(Rect::from_xywh(m_pill_x, m_pill_y, m_pill_w, std::max(8.0f, m_pill_h)), pill_bg, 4.0f, 0.0f);
    }

    Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.94f} : Color{0.0f, 0.0f, 0.0f, 0.90f};
    Color dis_c  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.36f} : Color{0.0f, 0.0f, 0.0f, 0.36f};

    for (size_t i = 0; i < items.size() && i < item_rects.size(); ++i) {
        const Rect& r = item_rects[i];
        Vec2 ts = TextMeasure::measure(items[i].title(), 13.5f);
        ctx.draw_text(items[i].title(),
                      PointF{std::round(r.min_x + (r.width() - ts.x) * 0.5f),
                             std::round(r.min_y + (r.height() - ts.y) * 0.5f)},
                      13.5f, items[i].disabled() ? dis_c : text_c);
    }
}

} // namespace ktui
