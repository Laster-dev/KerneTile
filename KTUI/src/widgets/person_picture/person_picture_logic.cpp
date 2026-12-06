#include <ktui/widgets/person_picture/person_picture_logic.hpp>

namespace ktui {

InputMessageResult RenderPersonPicture::handle_input_message(const InputMessage& msg) {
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

std::string RenderPersonPicture::extract_initials(const std::string& display_name) {
    if (display_name.empty()) return "?";
    size_t start = 0;
    while (start < display_name.size() && display_name[start] == ' ') ++start;
    if (start >= display_name.size()) return "?";

    unsigned char c0 = static_cast<unsigned char>(display_name[start]);
    if (c0 >= 0x80) {
        size_t len = 1;
        if ((c0 & 0xE0) == 0xC0) len = 2;
        else if ((c0 & 0xF0) == 0xE0) len = 3;
        else if ((c0 & 0xF8) == 0xF0) len = 4;
        return display_name.substr(start, std::min(len, display_name.size() - start));
    }

    size_t end = display_name.size();
    while (end > start && display_name[end - 1] == ' ') --end;
    std::string out;
    out.push_back(static_cast<char>(std::toupper(c0)));
    size_t last_space = display_name.rfind(' ', end - 1);
    if (last_space != std::string::npos && last_space + 1 < end && last_space > start) {
        unsigned char c1 = static_cast<unsigned char>(display_name[last_space + 1]);
        if (c1 < 0x80 && c1 != ' ') {
            out.push_back(static_cast<char>(std::toupper(c1)));
        }
    }
    return out;
}

void RenderPersonPicture::set_properties(std::string display_name,
                        std::string initials,
                        float diameter,
                        PersonPresence presence,
                        Color custom_bg,
                        std::shared_ptr<ImageBuffer> image,
                        const std::string& image_path) {
    m_data.display_name = std::move(display_name);
    m_has_custom_initials = !initials.empty();
    m_data.initials = m_has_custom_initials ? std::move(initials) : extract_initials(m_data.display_name);
    m_data.diameter = std::clamp(diameter, 24.0f, 128.0f);
    m_data.presence = presence;
    m_data.custom_bg = custom_bg;
    if (image && image->valid()) {
        m_data.image = std::move(image);
        m_image_path.clear();
    } else if (image_path.empty()) {
        m_data.image.reset();
        m_image_path.clear();
    } else if (m_image_path != image_path) {
        m_image_path = image_path;
        m_data.image = ImageBuffer::load_file(image_path, 256);
    }
    mark_needs_layout();
}

void RenderPersonPicture::paint(PaintContext& ctx) {
    if (!m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_data, theme);
}

} // namespace ktui
