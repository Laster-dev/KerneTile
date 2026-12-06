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
    auto is_space = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    auto utf8_char_len = [](unsigned char c) -> size_t {
        if (c < 0x80) return 1;
        if ((c & 0xE0) == 0xC0) return 2;
        if ((c & 0xF0) == 0xE0) return 3;
        if ((c & 0xF8) == 0xF0) return 4;
        return 1;
    };

    size_t start = 0;
    while (start < display_name.size() && is_space(static_cast<unsigned char>(display_name[start]))) ++start;
    if (start >= display_name.size()) return "?";

    size_t end = display_name.size();
    while (end > start && is_space(static_cast<unsigned char>(display_name[end - 1]))) --end;

    // 找最后一个空白分隔符后的词首（支持带重音符号的拉丁语/西里尔语/中文姓名）
    size_t last_word_start = start;
    for (size_t i = end; i > start; --i) {
        if (is_space(static_cast<unsigned char>(display_name[i - 1]))) {
            last_word_start = i;
            break;
        }
    }

    unsigned char c0 = static_cast<unsigned char>(display_name[start]);
    // 纯 CJK 姓名（3+ 字节且无空格）只取首字；有空格分隔时取首尾两词的首字符
    std::string out;
    if (c0 < 0x80) {
        out.push_back(static_cast<char>(std::toupper(c0)));
    } else {
        size_t len0 = std::min(utf8_char_len(c0), end - start);
        out.append(display_name, start, len0);
    }

    if (last_word_start > start && last_word_start < end) {
        unsigned char c1 = static_cast<unsigned char>(display_name[last_word_start]);
        if (c1 < 0x80) {
            out.push_back(static_cast<char>(std::toupper(c1)));
        } else {
            size_t len1 = std::min(utf8_char_len(c1), end - last_word_start);
            out.append(display_name, last_word_start, len1);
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
    const float clamped_d = std::clamp(diameter, 16.0f, 256.0f);
    const bool size_changed = std::abs(m_data.diameter - clamped_d) > 0.001f;
    m_data.display_name = std::move(display_name);
    m_has_custom_initials = !initials.empty();
    m_data.initials = m_has_custom_initials ? std::move(initials) : extract_initials(m_data.display_name);
    m_data.diameter = clamped_d;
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
    if (size_changed) {
        mark_needs_layout();
    } else {
        mark_needs_paint();
    }
}

void RenderPersonPicture::paint(PaintContext& ctx) {
    if (!m_style) {
        return;
    }
    const Theme& theme = ThemeContext::current();
    m_style->paint(ctx, size(), m_data, theme);
}

} // namespace ktui
