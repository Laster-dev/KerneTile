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
    if (m_source != src) {
        m_source = std::move(src);
        m_source_path.clear();
        m_frame_index = 0;
        m_last_frame_time = std::chrono::steady_clock::now();
        mark_needs_layout();
        mark_needs_paint();
    }
}

void RenderImage::set_source_file(const std::string& path, uint32_t max_dim) {
    if (m_source_path == path && m_source_max_dim == max_dim) return;
    m_source_path = path;
    m_source_max_dim = max_dim;
    m_frame_index = 0;
    m_last_frame_time = std::chrono::steady_clock::now();
    m_source = path.empty() ? nullptr : ImageBuffer::load_file(path, max_dim);
    mark_needs_layout();
    mark_needs_paint();
}

void RenderImage::perform_layout() {
    float w = m_width;
    float h = m_height;
    if (w <= 0.0f && m_source && m_source->valid()) {
        w = static_cast<float>(m_source->width);
    }
    if (h <= 0.0f && m_source && m_source->valid()) {
        h = static_cast<float>(m_source->height);
    }
    if (w <= 0.0f) w = 64.0f;
    if (h <= 0.0f) h = 64.0f;
    m_size = m_constraints.constrain(Vec2{w, h});
}

void RenderImage::paint(PaintContext& ctx) {
    Rect box = bounds();
    if (box.width() <= 0.5f || box.height() <= 0.5f) return;

    if (!m_source || !m_source->valid()) {
        const auto& colors = ThemeContext::current().colors;
        ctx.draw_rect(box, colors.surface_variant, m_corner_radius, 0.0f);
        if (m_border_width > 0.0f && m_border_color.a > 0.001f) {
            ctx.draw_rect(box, m_border_color, m_corner_radius, m_border_width);
        }
        return;
    }

    const float img_w = static_cast<float>(m_source->width);
    const float img_h = static_cast<float>(m_source->height);
    const float box_w = box.width();
    const float box_h = box.height();

    Rect dst = box;
    Rect uv{0.0f, 0.0f, 1.0f, 1.0f};

    switch (m_stretch) {
        case ImageStretch::Fill:
            break;
        case ImageStretch::Uniform: {
            float scale = std::min(box_w / img_w, box_h / img_h);
            float dw = img_w * scale;
            float dh = img_h * scale;
            dst = Rect::from_xywh(box.min_x + (box_w - dw) * 0.5f,
                                  box.min_y + (box_h - dh) * 0.5f, dw, dh);
            break;
        }
        case ImageStretch::UniformToFill: {
            float img_aspect = img_w / img_h;
            float box_aspect = box_w / box_h;
            if (img_aspect > box_aspect) {
                float vis_u = box_aspect / img_aspect;
                float pad_u = (1.0f - vis_u) * 0.5f;
                uv = Rect{pad_u, 0.0f, 1.0f - pad_u, 1.0f};
            } else if (img_aspect < box_aspect) {
                float vis_v = img_aspect / box_aspect;
                float pad_v = (1.0f - vis_v) * 0.5f;
                uv = Rect{0.0f, pad_v, 1.0f, 1.0f - pad_v};
            }
            break;
        }
        case ImageStretch::None: {
            float dw = std::min(img_w, box_w);
            float dh = std::min(img_h, box_h);
            dst = Rect::from_xywh(box.min_x + (box_w - dw) * 0.5f,
                                  box.min_y + (box_h - dh) * 0.5f, dw, dh);
            if (img_w > box_w) {
                float vis_u = box_w / img_w;
                float pad_u = (1.0f - vis_u) * 0.5f;
                uv.min_x = pad_u;
                uv.max_x = 1.0f - pad_u;
            }
            if (img_h > box_h) {
                float vis_v = box_h / img_h;
                float pad_v = (1.0f - vis_v) * 0.5f;
                uv.min_y = pad_v;
                uv.max_y = 1.0f - pad_v;
            }
            break;
        }
    }

    Color effective_tint = m_tint;
    effective_tint.a *= m_opacity;
    if (effective_tint.a > 0.001f) {
        const uint64_t draw_key = m_source->cache_key;
        const uint8_t* draw_pixels = m_source->pixels.data();
        uint32_t frame_rev = 0;
        if (!m_source->frames.empty()) {
            if (m_source->is_animated() && m_auto_play) {
                m_frame_index = m_source->sample_frame_index(std::chrono::steady_clock::now());
                mark_needs_paint();
            } else if (m_frame_index >= m_source->frames.size()) {
                m_frame_index = 0;
            }
            const auto& f = m_source->frames[m_frame_index];
            draw_pixels = f.pixels.data();
            frame_rev = static_cast<uint32_t>(m_frame_index);
        }
        if (draw_pixels) {
            ctx.draw_image(draw_key, dst, m_source->width, m_source->height,
                           draw_pixels, m_corner_radius, effective_tint, uv, frame_rev);
        }
    }

    if (m_border_width > 0.0f && m_border_color.a > 0.001f) {
        ctx.draw_rect(dst, m_border_color, m_corner_radius, m_border_width);
    }
}

} // namespace ktui
