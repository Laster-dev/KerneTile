#include <ktui/widgets/image/image_logic.hpp>

namespace ktui {

InputMessageResult RenderImage::handle_input_message(const InputMessage& msg) {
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

void RenderImage::set_source(std::shared_ptr<ImageBuffer> src) {
    if (m_data.source != src) {
        m_data.source = std::move(src);
        m_source_path.clear();
        m_data.frame_index = 0;
        m_last_frame_time = std::chrono::steady_clock::now();
        mark_needs_layout();
        mark_needs_paint();
    }
}

void RenderImage::set_source_file(const std::string& path, uint32_t max_dim) {
    if (m_source_path == path && m_source_max_dim == max_dim) return;
    m_source_path = path;
    m_source_max_dim = max_dim;
    m_data.frame_index = 0;
    m_last_frame_time = std::chrono::steady_clock::now();
    m_data.source = path.empty() ? nullptr : ImageBuffer::load_file(path, max_dim);
    mark_needs_layout();
    mark_needs_paint();
}

void RenderImage::perform_layout() {
    if (!m_style) {
        m_size = m_constraints.constrain(Vec2{64.0f, 64.0f});
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_size = m_style->measure(m_data, m_constraints, theme);
}

void RenderImage::paint(PaintContext& ctx) {
    if (!m_style) {
        return;
    }
    if (m_data.source && m_data.source->valid() && !m_data.source->frames.empty()) {
        if (m_data.source->is_animated() && m_data.auto_play) {
            m_data.frame_index = m_data.source->sample_frame_index(std::chrono::steady_clock::now());
            mark_needs_paint();
        } else if (m_data.frame_index >= m_data.source->frames.size()) {
            m_data.frame_index = 0;
        }
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, m_size, m_data, theme);
}

} // namespace ktui
