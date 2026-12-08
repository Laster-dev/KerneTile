#include <ktui/widgets/chart/chart_logic.hpp>

namespace ktui {

RenderChart::RenderChart() noexcept
    : m_style(StyleRegistry::create<IChartStyle, FluentChartStyle>()) {
    set_repaint_boundary(true); // 独立重绘边界：实时图表刷新不污染祖先 m_needs_paint，支持路线 1-A 直通刷新
    on_pointer_enter = [this](PointerEvent& ev) {
        m_hovered = true;
        m_hover_pos = ev.local_position;
        mark_needs_paint();
    };
    on_pointer_hover = [this](PointerEvent& ev) {
        m_hovered = true;
        m_hover_pos = ev.local_position;
        mark_needs_paint();
    };
    on_pointer_exit = [this](PointerEvent&) {
        m_hovered = false;
        m_panning = false;
        if (m_style) {
            m_style->on_hover_exit(*this);
        }
        mark_needs_paint();
    };
    on_pointer_scroll = [this](PointerEvent& ev) {
        if (!m_data.interactive_zoom || size().x <= 1.0f) return;
        const float span = m_view_x_max - m_view_x_min;
        const float factor = (ev.delta.y > 0.0f) ? 0.82f : 1.22f;
        const float new_span = std::clamp(span * factor, 0.002f, 1.0f);
        const float anchor = std::clamp(ev.local_position.x / size().x, 0.0f, 1.0f);
        const float center = m_view_x_min + anchor * span;
        float nmin = center - anchor * new_span;
        float nmax = nmin + new_span;
        if (nmin < 0.0f) { nmax -= nmin; nmin = 0.0f; }
        if (nmax > 1.0f) { nmin -= (nmax - 1.0f); nmax = 1.0f; }
        m_view_x_min = std::clamp(nmin, 0.0f, 1.0f);
        m_view_x_max = std::clamp(nmax, m_view_x_min + 0.002f, 1.0f);
        if (m_style) m_style->on_plot_invalidated();
        mark_needs_paint();
        ev.stop_propagation();
    };
    on_pointer_down = [this](PointerEvent& ev) {
        if (!m_data.interactive_zoom) return;
        if (ev.button == PointerButton::Secondary) {
            reset_zoom();
            ev.stop_propagation();
            return;
        }
        if (ev.button == PointerButton::Primary && (m_view_x_max - m_view_x_min) < 0.999f) {
            m_panning = true;
            m_pan_start_x = ev.local_position.x;
            m_pan_start_vmin = m_view_x_min;
            m_pan_start_vmax = m_view_x_max;
            ev.stop_propagation();
        }
    };
    on_pointer_move = [this](PointerEvent& ev) {
        if (!m_panning || size().x <= 1.0f) return;
        const float span = m_pan_start_vmax - m_pan_start_vmin;
        const float dx_norm = (ev.local_position.x - m_pan_start_x) / size().x;
        float nmin = m_pan_start_vmin - dx_norm * span;
        float nmax = nmin + span;
        if (nmin < 0.0f) { nmax -= nmin; nmin = 0.0f; }
        if (nmax > 1.0f) { nmin -= (nmax - 1.0f); nmax = 1.0f; }
        m_view_x_min = std::clamp(nmin, 0.0f, 1.0f);
        m_view_x_max = std::clamp(nmax, m_view_x_min + 0.002f, 1.0f);
        if (m_style) m_style->on_plot_invalidated();
        mark_needs_paint();
        ev.stop_propagation();
    };
    on_pointer_up = [this](PointerEvent&) {
        m_panning = false;
    };
}

InputMessageResult RenderChart::handle_input_message(const InputMessage& msg) {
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

void RenderChart::set_type(ChartType type) {
    if (m_data.type != type) {
        m_data.type = type;
        if (m_style) {
            m_style->on_type_or_ratio_changed(m_data.type, m_data.donut_ratio);
        }
        mark_needs_paint();
    }
}

void RenderChart::set_series(std::vector<ChartSeries> series) {
    if (m_data.series == series) return;
    if (m_style) {
        m_style->on_series_will_change(m_data, m_has_initialized && !m_data.series.empty());
    }
    m_data.series = std::move(series);
    m_has_initialized = true;
    mark_needs_paint();
}

void RenderChart::set_series_immediate(std::vector<ChartSeries> series) {
    if (m_style) {
        m_style->on_series_will_change(m_data, false);
    }
    m_data.series = std::move(series);
    m_has_initialized = true;
    mark_needs_paint();
}

void RenderChart::set_slices(std::vector<ChartSlice> slices) {
    if (m_data.slices == slices) return;
    if (m_style) {
        m_style->on_slices_will_change(m_data, slices.size(), m_has_initialized && !m_data.slices.empty());
    }
    m_data.slices = std::move(slices);
    m_has_initialized = true;
    mark_needs_paint();
}

void RenderChart::set_data(const ChartData& data) {
    const bool size_changed = (m_data.width != data.width || m_data.height != data.height);
    if (m_style) {
        m_style->on_data_will_change(m_data, data, m_has_initialized);
    }
    m_data = data;
    m_data.donut_ratio = std::clamp(m_data.donut_ratio, 0.25f, 0.80f);
    m_has_initialized = true;
    if (size_changed) {
        mark_needs_layout();
    } else {
        mark_needs_paint();
    }
}

void RenderChart::perform_layout() {
    const Theme& theme = ThemeContext::current();
    if (m_style) {
        set_size(m_style->measure(m_data, m_constraints, theme));
    } else {
        float desired_w = (m_data.width >= 0.0f)
            ? m_data.width
            : (m_constraints.has_bounded_width() ? m_constraints.max_width : 480.0f);
        float desired_h = (m_data.height >= 0.0f)
            ? m_data.height
            : (m_constraints.has_bounded_height() ? m_constraints.max_height : 240.0f);
        set_size(m_constraints.constrain(Vec2{desired_w, desired_h}));
    }
}

void RenderChart::push_stream_sample(size_t series_idx, float value, size_t max_points) {
    if (series_idx >= m_data.series.size()) return;
    auto& vals = m_data.series[series_idx].values();
    if (max_points >= 2 && vals.size() >= max_points) {
        const size_t shift = vals.size() - max_points + 1u;
        if (shift < vals.size()) {
            std::memmove(vals.data(), vals.data() + shift, (vals.size() - shift) * sizeof(float));
        }
        vals.resize(max_points);
        vals.back() = value;
    } else {
        vals.push_back(value);
    }
    if (series_idx == 0u) {
        ++m_stream_seq;
    }
    if (m_style) {
        m_style->on_series_will_change(m_data, false);
    }
    mark_needs_paint();
}

void RenderChart::paint(PaintContext& ctx) {
    if (m_data.live && m_data.on_tick && !ctx.is_invisible()) {
        const auto now = std::chrono::steady_clock::now();
        // 若本帧已先由 try_direct_cpu_repaint 推进过 on_tick（例如文本读数标脏回退全帧），跳过重复推进避免双 tick 抖动
        const float elapsed = m_has_live_tick
            ? std::chrono::duration<float>(now - m_last_live_tick).count()
            : (1.0f / 60.0f);
        if (!m_has_live_tick || elapsed >= 0.0005f) {
            const float dt = std::clamp(elapsed, 0.0005f, 0.25f);
            m_last_live_tick = now;
            m_has_live_tick = true;
            m_data.on_tick(*this, dt);
        }
        mark_needs_paint();
    } else {
        m_has_live_tick = false;
    }

    if (!m_style) {
        return;
    }

    ChartInteractiveState st{};
    st.is_hovered = m_hovered;
    st.hover_pos = m_hover_pos;
    st.stream_scroll_active = m_stream_scroll_active;
    st.stream_scroll_phase = m_stream_scroll_phase;
    st.stream_seq = m_stream_seq;
    st.view_x_min = m_view_x_min;
    st.view_x_max = m_view_x_max;

    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_data, st, theme, *this);

    Rect direct_rect{};
    const bool direct_streaming = (m_data.live && m_data.on_tick) || m_stream_scroll_active;
    if (direct_streaming && !m_hovered && m_style->direct_plot_rect(direct_rect)) {
        ctx.register_direct_repaint_candidate(this, direct_rect);
    }
}

bool RenderChart::try_direct_cpu_repaint(
    uint8_t* dst_bgra, uint32_t fb_w, uint32_t fb_h,
    float render_scale,
    const Rect& screen_plot_px,
    const Rect& clip_px,
    uint32_t& out_dirty_x, uint32_t& out_dirty_y,
    uint32_t& out_dirty_w, uint32_t& out_dirty_h)
{
    const bool live_tick = (m_data.live && m_data.on_tick);
    const bool external_stream = m_stream_scroll_active;
    if (!m_style || (!live_tick && !external_stream) || m_hovered) return false;
    if (live_tick) {
        const auto now = std::chrono::steady_clock::now();
        float dt = 1.0f / 60.0f;
        if (m_has_live_tick) {
            dt = std::clamp(std::chrono::duration<float>(now - m_last_live_tick).count(), 0.0005f, 0.25f);
        }
        m_last_live_tick = now;
        m_has_live_tick = true;
        m_data.on_tick(*this, dt);
    }

    ChartInteractiveState st{};
    st.is_hovered = m_hovered;
    st.hover_pos = m_hover_pos;
    st.stream_scroll_active = m_stream_scroll_active;
    st.stream_scroll_phase = m_stream_scroll_phase;
    st.stream_seq = m_stream_seq;
    st.view_x_min = m_view_x_min;
    st.view_x_max = m_view_x_max;

    const Theme& theme = ThemeContext::current();
    const bool ok = m_style->direct_repaint_plot_bgra8(
        dst_bgra, fb_w, fb_h, render_scale, screen_plot_px, clip_px,
        m_data, st, theme, out_dirty_x, out_dirty_y, out_dirty_w, out_dirty_h);
    if (ok) {
        if (live_tick) {
            mark_needs_paint(); // 预约下一帧继续直通推进
        } else {
            clear_needs_paint(); // 外部节拍驱动：消费本次脏标，等待下一次 phase 更新
        }
    }
    return ok;
}

} // namespace ktui
