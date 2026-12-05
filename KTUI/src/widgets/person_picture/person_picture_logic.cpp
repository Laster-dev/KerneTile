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
    // 跳过前导空格
    size_t start = 0;
    while (start < display_name.size() && display_name[start] == ' ') ++start;
    if (start >= display_name.size()) return "?";

    unsigned char c0 = static_cast<unsigned char>(display_name[start]);
    // 多字节 UTF-8 (如中文姓名)：取第一个完整字符
    if (c0 >= 0x80) {
        size_t len = 1;
        if ((c0 & 0xE0) == 0xC0) len = 2;
        else if ((c0 & 0xF0) == 0xE0) len = 3;
        else if ((c0 & 0xF8) == 0xF0) len = 4;
        return display_name.substr(start, std::min(len, display_name.size() - start));
    }

    // ASCII 英文名：取首个单词与最后一个非空单词的首字母大写 (如 "Jane Doe " -> "JD")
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
    m_display_name = std::move(display_name);
    m_has_custom_initials = !initials.empty();
    m_initials = m_has_custom_initials ? std::move(initials) : extract_initials(m_display_name);
    m_diameter = std::clamp(diameter, 24.0f, 128.0f);
    m_presence = presence;
    m_custom_bg = custom_bg;
    if (image && image->valid()) {
        m_image = std::move(image);
        m_image_path.clear();
    } else if (image_path.empty()) {
        m_image.reset();
        m_image_path.clear();
    } else if (m_image_path != image_path) {
        m_image_path = image_path;
        m_image = ImageBuffer::load_file(image_path, 256);
    }
    mark_needs_layout();
}

void RenderPersonPicture::paint(PaintContext& ctx) {
    const Theme& theme = ThemeContext::current();
    const float d = std::min(size().x, size().y);
    const float r = d * 0.5f;
    const Rect avatar_rect = Rect::from_xywh(0.0f, 0.0f, d, d);

    if (m_image && m_image->valid()) {
        // 居中正方形等比裁剪 (UniformToFill)，保证任意宽高比图片在圆形头像内不变形
        const float iw = static_cast<float>(m_image->width);
        const float ih = static_cast<float>(m_image->height);
        Rect uv{0.0f, 0.0f, 1.0f, 1.0f};
        if (iw > ih && iw > 0.0f) {
            const float ratio = ih / iw;
            uv.min_x = (1.0f - ratio) * 0.5f;
            uv.max_x = 1.0f - uv.min_x;
        } else if (ih > iw && ih > 0.0f) {
            const float ratio = iw / ih;
            uv.min_y = (1.0f - ratio) * 0.5f;
            uv.max_y = 1.0f - uv.min_y;
        }
        ctx.draw_image(m_image->cache_key, avatar_rect,
                       m_image->width, m_image->height, m_image->pixels.data(),
                       r, Color::white(), uv);
        Color rim = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.12f} : Color{0.0f, 0.0f, 0.0f, 0.08f};
        ctx.draw_rect(avatar_rect, rim, r, 1.0f);
    } else {
        Color bg = (m_custom_bg.a > 0.001f) ? m_custom_bg : pick_palette_color(m_display_name);
        ctx.draw_rect(avatar_rect, bg, r, 0.0f);

        float font_sz = std::clamp(d * 0.38f, 11.0f, 34.0f);
        Vec2 ts = TextMeasure::measure(m_initials, font_sz);
        ctx.draw_text(m_initials,
                      PointF{std::round((d - ts.x) * 0.5f), std::round((d - ts.y) * 0.5f)},
                      font_sz, Color{1.0f, 1.0f, 1.0f, 0.96f});
    }

    // 右下角在线状态指示点 (带主题底色外环描边)
    if (m_presence != PersonPresence::None) {
        float dot = std::clamp(d * 0.28f, 9.0f, 18.0f);
        float dx = d - dot;
        float dy = d - dot;
        Color ring = theme.is_dark
            ? Color{32.0f / 255.0f, 32.0f / 255.0f, 32.0f / 255.0f, 1.0f}
            : Color{248.0f / 255.0f, 248.0f / 255.0f, 248.0f / 255.0f, 1.0f};
        ctx.draw_rect(Rect::from_xywh(dx - 1.5f, dy - 1.5f, dot + 3.0f, dot + 3.0f),
                      ring, (dot + 3.0f) * 0.5f, 0.0f);
        ctx.draw_rect(Rect::from_xywh(dx, dy, dot, dot), presence_color(theme), dot * 0.5f, 0.0f);
    }
}

Color RenderPersonPicture::pick_palette_color(const std::string& seed) noexcept {
    static constexpr Color kPalette[6] = {
        Color{0.00f, 0.47f, 0.84f, 1.0f}, // Fluent Blue
        Color{0.06f, 0.56f, 0.45f, 1.0f}, // Teal
        Color{0.46f, 0.32f, 0.78f, 1.0f}, // Iris Purple
        Color{0.80f, 0.28f, 0.42f, 1.0f}, // Berry Rose
        Color{0.84f, 0.45f, 0.14f, 1.0f}, // Copper Orange
        Color{0.24f, 0.52f, 0.32f, 1.0f}  // Forest Green
    };
    size_t h = 2166136261u;
    for (unsigned char c : seed) { h ^= c; h *= 16777619u; }
    return kPalette[h % 6];
}

} // namespace ktui
