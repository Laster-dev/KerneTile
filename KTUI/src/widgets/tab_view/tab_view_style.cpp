#include <ktui/widgets/tab_view/tab_view_style.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/svg_engine.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {

ResolvedTabViewStyle TabViewStyleResolver::resolve(const Theme& theme) noexcept {
    ResolvedTabViewStyle style;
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

TabViewStripLayout FluentTabViewStyle::layout_strip(
    float width,
    const std::vector<TabViewItem>& tabs,
    const TabViewStyleConfig& config) const {
    TabViewStripLayout out;
    float add_reserve = config.show_add_button ? 38.0f : 8.0f;
    float avail = std::max(60.0f, width - 12.0f - add_reserve);
    size_t n = tabs.size();

    if (n == 0 || static_cast<float>(n) * 92.0f <= avail + 1.0f) {
        out.strip_height = kStripH;
        float tab_w = (n > 0) ? std::clamp(avail / static_cast<float>(n), 92.0f, 200.0f) : 160.0f;
        float x = 6.0f;
        for (size_t i = 0; i < n; ++i) {
            float tw = std::min(tab_w, std::max(64.0f, avail - (x - 6.0f)));
            out.tab_rects.push_back(Rect::from_xywh(std::round(x), 4.0f, std::round(tw), kStripH - 4.0f));
            x += std::round(tw);
        }
        if (config.show_add_button) {
            out.add_btn_rect = Rect::from_xywh(std::min(x + 4.0f, width - 34.0f), 6.0f, 28.0f, 26.0f);
        } else {
            out.add_btn_rect = Rect::from_xywh(0, 0, 0, 0);
        }
        return out;
    }

    // 窄屏多标签时自动折行
    constexpr float kRowH = 34.0f;
    float max_row_x = std::max(84.0f, width - 6.0f);
    float x = 6.0f;
    float y = 4.0f;
    for (size_t i = 0; i < n; ++i) {
        const auto& tab = tabs[i];
        float tw_nat = std::ceil(TextMeasure::measure_width(tab.header(), 12.5f)) +
                       (tab.svg_path().empty() ? 0.0f : 21.0f) +
                       (tab.is_closable() ? 44.0f : 26.0f);
        float tw = std::min(std::clamp(tw_nat, 92.0f, 180.0f), max_row_x - 6.0f);
        if (x > 6.0f && x + tw > max_row_x + 0.5f) {
            x = 6.0f;
            y += kRowH;
        }
        out.tab_rects.push_back(Rect::from_xywh(std::round(x), std::round(y), std::round(tw), kRowH));
        x += std::round(tw) + 2.0f;
    }
    if (config.show_add_button) {
        if (x + 30.0f > max_row_x + 0.5f) {
            x = 6.0f;
            y += kRowH;
        }
        out.add_btn_rect = Rect::from_xywh(std::min(x + 2.0f, width - 34.0f), std::round(y + 4.0f), 28.0f, 26.0f);
    } else {
        out.add_btn_rect = Rect::from_xywh(0, 0, 0, 0);
    }
    out.strip_height = y + kRowH;
    return out;
}

void FluentTabViewStyle::on_tab_switched(int old_idx, int new_idx, StyleHost& host) {
    if (old_idx >= 0 && new_idx >= 0 && old_idx != new_idx) {
        if (!MotionSettings::animations_enabled()) {
            m_content_slide_x = 0.0f;
            m_has_anim_time = false;
            host.request_paint();
            return;
        }
        m_content_slide_x = (new_idx > old_idx ? 1.0f : -1.0f) * 18.0f;
        m_last_anim_time = std::chrono::steady_clock::now();
        m_has_anim_time = true;
        host.request_paint();
    }
}

void FluentTabViewStyle::paint(PaintContext& ctx,
                               Vec2 size,
                               const std::vector<TabViewItem>& tabs,
                               int selected_index,
                               const TabViewStripLayout& strip,
                               const TabViewInteractiveState& state,
                               const TabViewStyleConfig& config,
                               RenderBox* active_content_box,
                               const Theme& theme,
                               StyleHost& host) {
    const float w = size.x;
    const float h = size.y;

    // 推进标签滑块与内容方向滑入动效
    auto now = std::chrono::steady_clock::now();
    float dt = m_has_anim_time
        ? std::clamp(std::chrono::duration<float>(now - m_last_anim_time).count(), 0.001f, 0.05f)
        : (1.0f / 60.0f);
    m_last_anim_time = now;
    m_has_anim_time = true;

    bool animating = false;
    if (selected_index >= 0 && selected_index < static_cast<int>(strip.tab_rects.size())) {
        const Rect& target = strip.tab_rects[static_cast<size_t>(selected_index)];
        if (!m_ind_init || !MotionSettings::animations_enabled()) {
            m_ind_x = target.min_x;
            m_ind_y = target.min_y;
            m_ind_w = target.width();
            m_ind_h = target.height();
            m_ind_init = true;
        } else if (std::abs(m_ind_x - target.min_x) > 0.2f || std::abs(m_ind_y - target.min_y) > 0.2f ||
                   std::abs(m_ind_w - target.width()) > 0.2f || std::abs(m_ind_h - target.height()) > 0.2f) {
            float k = 1.0f - std::exp(-dt * 24.0f);
            m_ind_x += (target.min_x - m_ind_x) * k;
            m_ind_y += (target.min_y - m_ind_y) * k;
            m_ind_w += (target.width() - m_ind_w) * k;
            m_ind_h += (target.height() - m_ind_h) * k;
            animating = true;
        } else {
            m_ind_x = target.min_x;
            m_ind_y = target.min_y;
            m_ind_w = target.width();
            m_ind_h = target.height();
        }
    }
    if (!MotionSettings::animations_enabled()) {
        m_content_slide_x = 0.0f;
    } else if (std::abs(m_content_slide_x) > 0.2f) {
        m_content_slide_x *= std::exp(-dt * 20.0f);
        animating = true;
    } else {
        m_content_slide_x = 0.0f;
    }
    if (animating) host.request_paint();
    else m_has_anim_time = false;

    Color strip_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.022f}
        : Color{0.0f, 0.0f, 0.0f, 0.032f};
    Color active_bg = theme.is_dark
        ? Color{42.0f / 255.0f, 43.0f / 255.0f, 48.0f / 255.0f, 1.0f}
        : Color{1.0f, 1.0f, 1.0f, 0.92f};
    Color hov_bg = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.06f}
        : Color{0.0f, 0.0f, 0.0f, 0.045f};
    Color border = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.085f}
        : Color{0.0f, 0.0f, 0.0f, 0.09f};
    Color sep_col = theme.is_dark
        ? Color{1.0f, 1.0f, 1.0f, 0.10f}
        : Color{0.0f, 0.0f, 0.0f, 0.10f};
    Color text_active = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.96f} : Color{0.0f, 0.0f, 0.0f, 0.92f};
    Color text_idle   = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.66f} : Color{0.0f, 0.0f, 0.0f, 0.60f};

    // 1. 顶部标签栏条背景
    ctx.draw_rounded_rect(Rect::from_xywh(0.0f, 0.0f, w, strip.strip_height + 2.0f), strip_bg, 8.0f, 8.0f, 0.0f, 0.0f);

    // 2. 内容区底板与边框
    Rect body_rect = Rect::from_xywh(0.0f, strip.strip_height, w, std::max(0.0f, h - strip.strip_height));
    ctx.draw_rounded_rect(body_rect, active_bg, 0.0f, 0.0f, 8.0f, 8.0f);
    ctx.draw_rounded_rect(body_rect, border, 0.0f, 0.0f, 8.0f, 8.0f, 0.0f, Vec2{0.0f, 0.0f}, 1.0f);

    // 3. 平滑滑动的激活标签融底壳体
    if (m_ind_init && selected_index >= 0 && selected_index < static_cast<int>(strip.tab_rects.size())) {
        Rect glide_r = Rect::from_xywh(m_ind_x, m_ind_y, m_ind_w, std::max(24.0f, m_ind_h));
        Rect sel_fill = Rect::from_xywh(glide_r.min_x, glide_r.min_y, glide_r.width(), glide_r.height() + 2.0f);
        ctx.draw_rounded_rect(sel_fill, active_bg, 6.0f, 6.0f, 0.0f, 0.0f);
        ctx.push_clip(glide_r, 0.0f);
        ctx.draw_rounded_rect(Rect::from_xywh(glide_r.min_x, glide_r.min_y, glide_r.width(), glide_r.height() + 4.0f),
                              border, 6.0f, 6.0f, 0.0f, 0.0f, 0.0f, Vec2{0.0f, 0.0f}, 1.0f);
        ctx.pop_clip();
    }

    // 4. 绘制所有标签项
    for (size_t i = 0; i < tabs.size() && i < strip.tab_rects.size(); ++i) {
        const auto& tab = tabs[i];
        const Rect& tr = strip.tab_rects[i];
        bool is_sel = (static_cast<int>(i) == selected_index);
        bool is_hov = (static_cast<int>(i) == state.hovered_tab);

        if (i > 0 && std::abs(tr.min_y - strip.tab_rects[i - 1].min_y) < 1.0f &&
            !is_sel && !is_hov &&
            static_cast<int>(i - 1) != selected_index &&
            static_cast<int>(i - 1) != state.hovered_tab) {
            ctx.draw_rect(Rect::from_xywh(std::round(tr.min_x), std::round(tr.min_y + (tr.height() - 16.0f) * 0.5f), 1.0f, 16.0f),
                          sep_col, 0.0f, 0.0f);
        }

        if (!is_sel && is_hov) {
            Rect hov_r = Rect::from_xywh(tr.min_x + 2.0f, tr.min_y + 2.0f, tr.width() - 4.0f, tr.height() - 4.0f);
            ctx.draw_rect(hov_r, hov_bg, 5.0f, 0.0f);
            if (theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active) {
                const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.09f} : Color{0.0f, 0.0f, 0.0f, 0.045f};
                const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f} : Color{0.0f, 0.0f, 0.0f, 0.18f};
                ctx.draw_pointer_reveal(hov_r, state.pointer_local_pos, 58.0f, surf, edge, 5.0f, 1.0f);
            }
        } else if (is_sel && is_hov && theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active) {
            const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.04f};
            const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.24f} : Color{0.0f, 0.0f, 0.0f, 0.16f};
            ctx.draw_pointer_reveal_rounded(tr, state.pointer_local_pos, 58.0f, surf, edge, 6.0f, 6.0f, 0.0f, 0.0f, 1.0f);
        }

        Color fg = (is_sel || is_hov) ? text_active : text_idle;
        float cx = tr.min_x + 11.0f;
        if (!tab.svg_path().empty()) {
            float isz = 14.0f;
            Rect ir = Rect::from_xywh(std::round(cx), std::round(tr.min_y + (tr.height() - isz) * 0.5f), isz, isz);
            SvgEngine::draw_svg_path(ctx, tab.svg_path(), 24.0f, 24.0f, ir, fg);
            cx += isz + 7.0f;
        }

        float right_pad = tab.is_closable() ? 30.0f : 10.0f;
        float label_w = std::max(12.0f, tr.max_x - right_pad - cx);
        ctx.push_clip(Rect::from_xywh(cx, tr.min_y, label_w, tr.height()), 0.0f);
        Vec2 ls = TextMeasure::measure(tab.header(), 12.5f);
        ctx.draw_text(tab.header(), PointF{std::round(cx), std::round(tr.min_y + (tr.height() - ls.y) * 0.5f)}, 12.5f, fg);
        ctx.pop_clip();

        if (tab.is_closable() && (is_sel || is_hov || touch::InputModeTracker::is_touch_active())) {
            Rect cr = close_button_rect(tr);
            if (state.hovered_close == static_cast<int>(i)) {
                ctx.draw_rect(cr, hov_bg, 4.0f, 0.0f);
            }
            float xcx = cr.min_x + cr.width() * 0.5f;
            float xcy = cr.min_y + cr.height() * 0.5f;
            ctx.draw_line(PointF{xcx - 3.5f, xcy - 3.5f}, PointF{xcx + 3.5f, xcy + 3.5f}, fg, 1.3f);
            ctx.draw_line(PointF{xcx + 3.5f, xcy - 3.5f}, PointF{xcx - 3.5f, xcy + 3.5f}, fg, 1.3f);
        }
    }

    // 5. 尾部新建标签 (+) 按钮
    if (config.show_add_button && strip.add_btn_rect.width() > 0.0f) {
        if (state.add_hovered) {
            ctx.draw_rect(strip.add_btn_rect, hov_bg, 5.0f, 0.0f);
            if (theme.resolve_pointer_reveal(config.enable_pointer_reveal) && state.pointer_active) {
                const Color surf = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.10f} : Color{0.0f, 0.0f, 0.0f, 0.05f};
                const Color edge = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.30f} : Color{0.0f, 0.0f, 0.0f, 0.20f};
                ctx.draw_pointer_reveal(strip.add_btn_rect, state.pointer_local_pos, 42.0f, surf, edge, 5.0f, 1.0f);
            }
        }
        float px = strip.add_btn_rect.min_x + strip.add_btn_rect.width() * 0.5f;
        float py = strip.add_btn_rect.min_y + strip.add_btn_rect.height() * 0.5f;
        ctx.draw_line(PointF{px - 4.5f, py}, PointF{px + 4.5f, py}, text_active, 1.4f);
        ctx.draw_line(PointF{px, py - 4.5f}, PointF{px, py + 4.5f}, text_active, 1.4f);
    }

    // 6. 绘制当前激活标签的内容视图 (带方向微滑入过渡)
    if (active_content_box) {
        Rect content_clip = Rect::from_xywh(1.0f, strip.strip_height + 1.0f,
                                            std::max(0.0f, w - 2.0f),
                                            std::max(0.0f, h - strip.strip_height - 2.0f));
        ctx.push_clip(content_clip, 0.0f);
        {
            Vec2 off = active_content_box->offset();
            off.x += m_content_slide_x;
            PaintContext::OffsetScope scope(ctx, off);
            active_content_box->paint(ctx);
        }
        ctx.pop_clip();
    }
}

} // namespace ktui
