#include <ktui/widgets/chart/chart_logic.hpp>

namespace ktui {

RenderChart::RenderChart() noexcept
    : m_style(StyleRegistry::create<IChartStyle, FluentChartStyle>()) {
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
        if (m_style) {
            m_style->on_hover_exit(*this);
        }
        mark_needs_paint();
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
    vals.push_back(value);
    if (max_points >= 2 && vals.size() > max_points) {
        vals.erase(vals.begin(), vals.begin() + static_cast<std::ptrdiff_t>(vals.size() - max_points));
    }
    if (m_style) {
        m_style->on_series_will_change(m_data, false);
    }
    mark_needs_paint();
}

void RenderChart::paint(PaintContext& ctx) {
    if (m_data.live && m_data.on_tick && !ctx.is_invisible()) {
        const auto now = std::chrono::steady_clock::now();
        float dt = 1.0f / 60.0f;
        if (m_has_live_tick) {
            dt = std::clamp(std::chrono::duration<float>(now - m_last_live_tick).count(), 0.0005f, 0.25f);
        }
        m_last_live_tick = now;
        m_has_live_tick = true;
        m_data.on_tick(*this, dt);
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

    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_data, st, theme, *this);
}

} // namespace ktui
