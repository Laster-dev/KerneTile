#include "control_example.hpp"
#include <ktui/widgets/common/text_context_menu.hpp>
#include <ktui/widgets/common/text_edit_core.hpp>
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace ktui;

namespace gallery {

namespace {

constexpr const char* kCopyIconPath =
    "M5.5 4.625V16.5a2.5 2.5 0 0 0 2.5 2.5h7.375a2.25 2.25 0 0 1-2.125 1.5H8a4 4 0 0 1-4-4V6.75A2.25 2.25 0 0 1 5.5 4.625ZM9.25 2A2.25 2.25 0 0 0 7 4.25v11.5A2.25 2.25 0 0 0 9.25 18h7.5A2.25 2.25 0 0 0 19 15.75V4.25A2.25 2.25 0 0 0 16.75 2h-7.5ZM8.5 4.25a.75.75 0 0 1 .75-.75h7.5a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75h-7.5a.75.75 0 0 1-.75-.75V4.25Z";

constexpr const char* kCheckIconPath =
    "M4.53 12.97a.75.75 0 0 0-1.06 1.06l4.5 4.5a.75.75 0 0 0 1.06 0l11-11a.75.75 0 0 0-1.06-1.06L8.5 16.94l-3.97-3.97Z";

enum class CppTokenKind : uint8_t {
    Plain,
    Keyword,
    Type,
    Field,
    Function,
    String,
    Number,
    Comment,
    Punctuation
};

struct CppToken {
    std::string text;
    CppTokenKind kind{CppTokenKind::Plain};
};

bool is_ident_start(unsigned char c) noexcept {
    return std::isalpha(c) || c == '_';
}

bool is_ident_char(unsigned char c) noexcept {
    return std::isalnum(c) || c == '_';
}

bool is_cpp_keyword(std::string_view w) noexcept {
    static constexpr std::string_view kKeywords[] = {
        "auto", "bool", "break", "case", "catch", "char", "class", "const",
        "constexpr", "continue", "default", "delete", "do", "double", "else",
        "enum", "explicit", "false", "float", "for", "if", "inline", "int",
        "long", "mutable", "namespace", "new", "noexcept", "nullptr", "operator",
        "override", "private", "protected", "public", "return", "short", "sizeof",
        "static", "struct", "switch", "template", "this", "throw", "true", "try",
        "typename", "unsigned", "using", "virtual", "void", "while"
    };
    for (auto kw : kKeywords) {
        if (w == kw) return true;
    }
    return false;
}

struct CppCodeLine {
    size_t start_byte{0};
    size_t end_byte{0};
    std::vector<CppToken> tokens;
};

std::vector<CppCodeLine> tokenize_cpp_code(std::string_view code) {
    std::vector<CppCodeLine> lines;
    bool in_block_comment = false;

    size_t pos = 0;
    while (pos <= code.size()) {
        size_t nl = code.find_first_of("\r\n", pos);
        size_t end = (nl == std::string_view::npos) ? code.size() : nl;
        std::string_view line = code.substr(pos, end - pos);

        std::vector<CppToken> tokens;
        size_t i = 0;
        bool prev_was_dot = false;
        while (i < line.size()) {
            if (in_block_comment) {
                size_t close = line.find("*/", i);
                if (close == std::string_view::npos) {
                    tokens.push_back(CppToken{std::string(line.substr(i)), CppTokenKind::Comment});
                    i = line.size();
                } else {
                    tokens.push_back(CppToken{std::string(line.substr(i, close + 2 - i)), CppTokenKind::Comment});
                    i = close + 2;
                    in_block_comment = false;
                }
                prev_was_dot = false;
                continue;
            }

            const unsigned char ch = static_cast<unsigned char>(line[i]);

            // 空白字符（保留缩进）
            if (ch == ' ' || ch == '\t') {
                size_t s = i;
                while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
                tokens.push_back(CppToken{std::string(line.substr(s, i - s)), CppTokenKind::Plain});
                continue;
            }

            // 单行注释 //
            if (ch == '/' && i + 1 < line.size() && line[i + 1] == '/') {
                tokens.push_back(CppToken{std::string(line.substr(i)), CppTokenKind::Comment});
                break;
            }

            // 块注释 /* ... */
            if (ch == '/' && i + 1 < line.size() && line[i + 1] == '*') {
                size_t close = line.find("*/", i + 2);
                if (close == std::string_view::npos) {
                    tokens.push_back(CppToken{std::string(line.substr(i)), CppTokenKind::Comment});
                    in_block_comment = true;
                    break;
                } else {
                    tokens.push_back(CppToken{std::string(line.substr(i, close + 2 - i)), CppTokenKind::Comment});
                    i = close + 2;
                    prev_was_dot = false;
                    continue;
                }
            }

            // 字符串或字符字面量
            if (ch == '"' || ch == '\'') {
                const char quote = static_cast<char>(ch);
                size_t s = i++;
                while (i < line.size()) {
                    if (line[i] == '\\' && i + 1 < line.size()) {
                        i += 2;
                    } else if (line[i] == quote) {
                        ++i;
                        break;
                    } else {
                        ++i;
                    }
                }
                tokens.push_back(CppToken{std::string(line.substr(s, i - s)), CppTokenKind::String});
                prev_was_dot = false;
                continue;
            }

            // 数字字面量
            if (std::isdigit(ch)) {
                size_t s = i++;
                while (i < line.size()) {
                    const unsigned char c = static_cast<unsigned char>(line[i]);
                    if (std::isalnum(c) || c == '.' || c == '_') ++i;
                    else break;
                }
                tokens.push_back(CppToken{std::string(line.substr(s, i - s)), CppTokenKind::Number});
                prev_was_dot = false;
                continue;
            }

            // 标识符 / 关键字 / 类型 / 函数调用 / C++20 指定初始化字段名
            if (is_ident_start(ch)) {
                size_t s = i++;
                while (i < line.size() && is_ident_char(static_cast<unsigned char>(line[i]))) ++i;
                std::string_view word = line.substr(s, i - s);
                size_t look = i;
                while (look < line.size() && (line[look] == ' ' || line[look] == '\t')) ++look;
                const bool followed_by_paren = (look < line.size() && line[look] == '(');
                CppTokenKind kind = CppTokenKind::Plain;
                if (is_cpp_keyword(word)) {
                    kind = CppTokenKind::Keyword;
                } else if (followed_by_paren && !std::isupper(static_cast<unsigned char>(word[0]))) {
                    kind = CppTokenKind::Function;
                } else if (prev_was_dot) {
                    kind = CppTokenKind::Field;
                } else if (std::isupper(static_cast<unsigned char>(word[0])) ||
                           word == "std" || word == "ktui" || word == "string") {
                    kind = CppTokenKind::Type;
                }
                tokens.push_back(CppToken{std::string(word), kind});
                prev_was_dot = false;
                continue;
            }

            // 标点 / 运算符
            tokens.push_back(CppToken{std::string(1, static_cast<char>(ch)), CppTokenKind::Punctuation});
            prev_was_dot = (ch == '.');
            ++i;
        }

        lines.push_back(CppCodeLine{pos, end, std::move(tokens)});

        if (nl == std::string_view::npos) break;
        pos = nl + 1;
        if (code[nl] == '\r' && pos < code.size() && code[pos] == '\n') ++pos;
        if (pos == code.size()) break;
    }

    return lines;
}

Color resolve_cpp_token_color(CppTokenKind kind, bool is_dark) noexcept {
    if (is_dark) {
        // 深色模式：VS Code Dark+ 高对比配色
        switch (kind) {
            case CppTokenKind::Keyword:     return Color{86.0f / 255.0f, 156.0f / 255.0f, 214.0f / 255.0f, 1.0f};  // #569CD6
            case CppTokenKind::Type:        return Color{78.0f / 255.0f, 201.0f / 255.0f, 176.0f / 255.0f, 1.0f};  // #4EC9B0
            case CppTokenKind::Field:       return Color{156.0f / 255.0f, 220.0f / 255.0f, 254.0f / 255.0f, 1.0f}; // #9CDCFE
            case CppTokenKind::Function:    return Color{220.0f / 255.0f, 220.0f / 255.0f, 170.0f / 255.0f, 1.0f}; // #DCDCAA
            case CppTokenKind::String:      return Color{206.0f / 255.0f, 145.0f / 255.0f, 120.0f / 255.0f, 1.0f}; // #CE9178
            case CppTokenKind::Number:      return Color{181.0f / 255.0f, 206.0f / 255.0f, 168.0f / 255.0f, 1.0f}; // #B5CEA8
            case CppTokenKind::Comment:     return Color{106.0f / 255.0f, 153.0f / 255.0f, 85.0f / 255.0f, 1.0f};  // #6A9955
            case CppTokenKind::Punctuation: return Color{212.0f / 255.0f, 212.0f / 255.0f, 212.0f / 255.0f, 0.85f};
            case CppTokenKind::Plain:
            default:                        return Color{226.0f / 255.0f, 232.0f / 255.0f, 240.0f / 255.0f, 1.0f};
        }
    } else {
        // 浅色模式：Fluent / GitHub Light 现代清晰高辨识度配色
        switch (kind) {
            case CppTokenKind::Keyword:     return Color{0.0f / 255.0f, 92.0f / 255.0f, 197.0f / 255.0f, 1.0f};    // #005CC5 现代蓝
            case CppTokenKind::Type:        return Color{14.0f / 255.0f, 116.0f / 255.0f, 144.0f / 255.0f, 1.0f};  // #0E7490 深青色
            case CppTokenKind::Field:       return Color{124.0f / 255.0f, 58.0f / 255.0f, 237.0f / 255.0f, 1.0f};  // #7C3AED 紫罗兰（与正文清晰区分）
            case CppTokenKind::Function:    return Color{180.0f / 255.0f, 83.0f / 255.0f, 9.0f / 255.0f, 1.0f};    // #B45309 琥珀棕
            case CppTokenKind::String:      return Color{194.0f / 255.0f, 65.0f / 255.0f, 12.0f / 255.0f, 1.0f};   // #C2410C 暖陶橙红
            case CppTokenKind::Number:      return Color{4.0f / 255.0f, 120.0f / 255.0f, 87.0f / 255.0f, 1.0f};    // #047857 祖母绿
            case CppTokenKind::Comment:     return Color{100.0f / 255.0f, 116.0f / 255.0f, 139.0f / 255.0f, 1.0f}; // #64748B 柔和石板灰
            case CppTokenKind::Punctuation: return Color{82.0f / 255.0f, 82.0f / 255.0f, 91.0f / 255.0f, 0.90f};   // #52525B
            case CppTokenKind::Plain:
            default:                        return Color{24.0f / 255.0f, 24.0f / 255.0f, 27.0f / 255.0f, 1.0f};    // #18181B
        }
    }
}

bool is_code_word_char(unsigned char c) noexcept {
    return std::isalnum(c) || c == '_' || c >= 0x80;
}

class RenderCppCodeBlock : public RenderBox {
public:
    RenderCppCodeBlock(std::string code, float font_size)
        : m_code(std::move(code)), m_font_size(font_size) {
        is_focusable = true;
        cursor_shape = CursorShape::IBeam;
        m_lines = tokenize_cpp_code(m_code);
        setup_selection();
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer: {
                if (msg.pointer && msg.pointer->kind_tag == PointerEventKind::Scroll) {
                    const float max_sx = max_scroll_x();
                    const float h_delta = (std::abs(msg.pointer->delta.x) > 0.01f)
                        ? msg.pointer->delta.x
                        : (msg.pointer->modifiers.shift ? msg.pointer->delta.y : 0.0f);
                    if (max_sx > 0.5f && std::abs(h_delta) > 0.01f) {
                        auto handle_h_scroll = [this, h_delta]() {
                            const float next = std::clamp(m_scroll_x - h_delta, 0.0f, max_scroll_x());
                            if (std::abs(next - m_scroll_x) > 0.05f) {
                                m_scroll_x = next;
                                mark_needs_paint();
                            }
                        };
                        if (msg.signal_resolver) {
                            msg.signal_resolver->register_signal(
                                static_cast<const PointerSignalEvent&>(*msg.pointer),
                                [handle_h_scroll](const PointerSignalEvent&) { handle_h_scroll(); });
                        } else {
                            handle_h_scroll();
                            msg.pointer->stop_propagation();
                        }
                        return InputMessageResult::Handled;
                    }
                    // 普通纵向滚轮直接忽略，让外层 ScrollView 正常注册并滚动页面
                    return InputMessageResult::Ignored;
                }
                return route_pointer_input(msg);
            }
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    void set_code(const std::string& code, float font_size) {
        if (m_code != code || std::abs(m_font_size - font_size) > 0.01f) {
            m_code = code;
            m_font_size = font_size;
            m_lines = tokenize_cpp_code(m_code);
            m_caret = std::min(m_caret, m_code.size());
            m_sel_anchor = std::min(m_sel_anchor, m_code.size());
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    [[nodiscard]] bool has_selection() const noexcept { return m_sel_anchor != m_caret; }
    [[nodiscard]] size_t sel_start() const noexcept { return std::min(m_sel_anchor, m_caret); }
    [[nodiscard]] size_t sel_end() const noexcept { return std::max(m_sel_anchor, m_caret); }
    [[nodiscard]] std::string selected_text() const {
        if (!has_selection()) return {};
        const size_t s = sel_start();
        const size_t e = std::min(sel_end(), m_code.size());
        return (s < e) ? m_code.substr(s, e - s) : std::string{};
    }

    void perform_layout() override {
        const float base_h = TextMeasure::measure("Ag", m_font_size, FontWeight::Regular, false, "Consolas").y;
        m_line_height = std::round(std::max(base_h * 1.35f, m_font_size * 1.55f));

        float max_w = 0.0f;
        for (const auto& line : m_lines) {
            float lw = 0.0f;
            for (const auto& tok : line.tokens) {
                lw += TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
            }
            max_w = std::max(max_w, lw);
        }
        m_content_width = max_w;

        const float desired_w = m_constraints.has_bounded_width() ? m_constraints.max_width : max_w;
        const bool has_h_overflow = (m_content_width > desired_w + 1.0f);
        const float total_h = m_line_height * static_cast<float>(std::max<size_t>(1, m_lines.size()))
            + (has_h_overflow ? 10.0f : 0.0f);
        m_size = m_constraints.constrain(Vec2{desired_w, total_h});
        m_scroll_x = std::clamp(m_scroll_x, 0.0f, max_scroll_x());
    }

    void paint(PaintContext& ctx) override {
        const Theme& theme = ThemeContext::current();
        const bool is_dark = theme.is_dark;
        Color sel_bg = theme.colors.primary;
        sel_bg.a = is_dark ? 0.36f : 0.26f;

        const bool draw_sel = has_selection();
        const size_t ss = draw_sel ? sel_start() : 0;
        const size_t se = draw_sel ? sel_end() : 0;
        const float sx_off = std::round(m_scroll_x);

        ctx.push_clip(bounds(), 0.0f);
        float y = 0.0f;
        for (size_t li = 0; li < m_lines.size(); ++li) {
            const auto& line = m_lines[li];
            if (draw_sel) {
                const bool overlaps = (ss < line.end_byte && se > line.start_byte) ||
                                      (se > line.end_byte && ss <= line.end_byte && (li + 1 < m_lines.size()));
                if (overlaps) {
                    const size_t cs = std::clamp(ss, line.start_byte, line.end_byte);
                    const size_t ce = std::clamp(se, line.start_byte, line.end_byte);
                    const float hx1 = x_at_byte(li, cs) - sx_off;
                    float hx2 = x_at_byte(li, ce) - sx_off;
                    if (se > line.end_byte && (li + 1 < m_lines.size())) {
                        hx2 += 6.0f;
                    }
                    const float hw = std::max(0.0f, hx2 - hx1);
                    if (hw > 0.5f) {
                        ctx.draw_rect(Rect::from_xywh(hx1, std::round(y), hw, m_line_height),
                                      sel_bg, 2.0f, 0.0f);
                    }
                }
            }

            float x = -sx_off;
            for (const auto& tok : line.tokens) {
                if (!tok.text.empty()) {
                    const float tw = TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
                    if (x + tw >= -2.0f && x <= m_size.x + 2.0f) {
                        const Color col = resolve_cpp_token_color(tok.kind, is_dark);
                        ctx.draw_text(tok.text, PointF{std::round(x), std::round(y)},
                                      m_font_size, col, FontWeight::Regular, false, "Consolas");
                    }
                    x += tw;
                }
            }
            y += m_line_height;
        }

        const float max_sx = max_scroll_x();
        if (max_sx > 0.5f && m_size.x > 24.0f) {
            const float track_y = m_size.y - 4.0f;
            const float ratio = std::clamp(m_size.x / std::max(1.0f, m_content_width), 0.12f, 1.0f);
            const float thumb_w = std::max(28.0f, m_size.x * ratio);
            const float thumb_x = (m_size.x - thumb_w) * (m_scroll_x / max_sx);
            const Color track_c = is_dark ? Color{1.0f, 1.0f, 1.0f, 0.06f} : Color{0.0f, 0.0f, 0.0f, 0.06f};
            const Color thumb_c = is_dark ? Color{1.0f, 1.0f, 1.0f, 0.28f} : Color{0.0f, 0.0f, 0.0f, 0.26f};
            ctx.draw_rect(Rect::from_xywh(0.0f, track_y, m_size.x, 3.0f), track_c, 1.5f, 0.0f);
            ctx.draw_rect(Rect::from_xywh(std::round(thumb_x), track_y, std::round(thumb_w), 3.0f), thumb_c, 1.5f, 0.0f);
        }
        ctx.pop_clip();
    }

private:
    [[nodiscard]] float max_scroll_x() const noexcept {
        return std::max(0.0f, m_content_width - m_size.x + 8.0f);
    }
    [[nodiscard]] float x_at_byte(size_t line_idx, size_t byte_pos) const {
        if (line_idx >= m_lines.size()) return 0.0f;
        const auto& line = m_lines[line_idx];
        float x = 0.0f;
        size_t cur_byte = line.start_byte;
        for (const auto& tok : line.tokens) {
            const size_t tok_end = cur_byte + tok.text.size();
            if (byte_pos <= cur_byte) break;
            if (byte_pos >= tok_end) {
                x += TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
                cur_byte = tok_end;
            } else {
                x += TextMeasure::cursor_x(tok.text, m_font_size, byte_pos - cur_byte,
                                           FontWeight::Regular, false, "Consolas");
                break;
            }
        }
        return x;
    }

    [[nodiscard]] size_t byte_at_point(PointF local) const {
        if (m_lines.empty()) return 0;
        int li = static_cast<int>(std::floor(local.y / std::max(1.0f, m_line_height)));
        li = std::clamp(li, 0, static_cast<int>(m_lines.size()) - 1);
        const auto& line = m_lines[static_cast<size_t>(li)];
        const float target_x = std::max(0.0f, local.x + m_scroll_x);

        float x = 0.0f;
        size_t cur_byte = line.start_byte;
        for (const auto& tok : line.tokens) {
            const float tw = TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
            if (target_x <= x + tw) {
                const size_t rel = TextMeasure::hit_test_cursor(
                    tok.text, m_font_size, target_x - x, FontWeight::Regular, false, "Consolas");
                return std::min(cur_byte + rel, m_code.size());
            }
            x += tw;
            cur_byte += tok.text.size();
        }
        return std::min(line.end_byte, m_code.size());
    }

    void select_word_at(size_t idx) {
        if (m_code.empty()) return;
        idx = std::min(idx, m_code.size());
        if (idx == m_code.size() && idx > 0) idx = SingleLineTextEditCore::prev_utf8(m_code, idx);
        if (m_code[idx] == '\n' || m_code[idx] == '\r') {
            m_sel_anchor = m_caret = idx;
            return;
        }
        size_t s = idx;
        size_t e = idx;
        if (is_code_word_char(static_cast<unsigned char>(m_code[idx]))) {
            while (s > 0 && is_code_word_char(static_cast<unsigned char>(m_code[s - 1]))) {
                s = SingleLineTextEditCore::prev_utf8(m_code, s);
            }
            while (e < m_code.size() && is_code_word_char(static_cast<unsigned char>(m_code[e]))) {
                e = SingleLineTextEditCore::next_utf8(m_code, e);
            }
        } else {
            e = SingleLineTextEditCore::next_utf8(m_code, idx);
        }
        m_sel_anchor = s;
        m_caret = e;
    }

    void select_line_at(size_t idx) {
        for (const auto& line : m_lines) {
            if (idx >= line.start_byte && idx <= line.end_byte) {
                m_sel_anchor = std::min(line.start_byte, m_code.size());
                m_caret = std::min(line.end_byte, m_code.size());
                return;
            }
        }
    }

    void open_context_menu(Vec2 client_pos) {
        m_click_count = 0;
        m_last_click_time = {};
        const std::string copy_snapshot = selected_text();

        TextContextMenuActions actions;
        actions.read_only = true;
        actions.can_copy = !copy_snapshot.empty();
        actions.can_select_all = !m_code.empty();
        actions.on_copy = [copy_snapshot]() {
            if (!copy_snapshot.empty()) Clipboard::set_text(copy_snapshot);
        };
        actions.on_select_all = [this]() {
            if (Window* win = Window::active_window()) {
                win->focus_manager().request_focus(this);
            }
            m_sel_anchor = 0;
            m_caret = m_code.size();
            mark_needs_paint();
        };
        show_winui_text_context_menu(client_pos, actions);
    }

    void setup_selection() {
        on_pointer_down = [this](PointerEvent& e) {
            if (e.button == PointerButton::Secondary) {
                m_dragging = false;
                const size_t idx = byte_at_point(e.local_position);
                if (!has_selection() || idx < sel_start() || idx > sel_end()) {
                    m_caret = idx;
                    m_sel_anchor = idx;
                    mark_needs_paint();
                }
                if (Window* win = Window::active_window()) {
                    win->focus_manager().request_focus(this);
                }
                open_context_menu(e.position);
                e.stop_propagation();
                return;
            }
            if (e.button != PointerButton::Primary || e.device_kind == PointerDeviceKind::Touch) return;
            if (Window* win = Window::active_window()) {
                win->focus_manager().request_focus(this);
            }

            const auto now = std::chrono::steady_clock::now();
            const bool has_prev = (m_last_click_time.time_since_epoch().count() != 0);
            const float dt_ms = has_prev
                ? std::chrono::duration<float, std::milli>(now - m_last_click_time).count()
                : 1e6f;
            const float dist = std::hypot(e.local_position.x - m_last_click_pos.x,
                                          e.local_position.y - m_last_click_pos.y);
            if (has_prev && dt_ms < 400.0f && dist <= 6.0f) {
                m_click_count = (m_click_count % 3) + 1;
            } else {
                m_click_count = 1;
            }
            m_last_click_time = now;
            m_last_click_pos = e.local_position;

            const size_t idx = byte_at_point(e.local_position);
            if (m_click_count == 2) {
                m_dragging = false;
                select_word_at(idx);
            } else if (m_click_count == 3) {
                m_dragging = false;
                select_line_at(idx);
            } else {
                m_caret = idx;
                if (!e.modifiers.shift) m_sel_anchor = m_caret;
                m_dragging = true;
            }
            mark_needs_paint();
            e.stop_propagation();
        };

        on_pointer_move = [this](PointerEvent& e) {
            if (!m_dragging) return;
            const size_t idx = byte_at_point(e.local_position);
            if (m_caret != idx) {
                m_caret = idx;
                mark_needs_paint();
            }
            e.stop_propagation();
        };

        on_pointer_up = [this](PointerEvent& e) {
            if (m_dragging) {
                m_dragging = false;
                e.stop_propagation();
            }
        };

        on_pointer_cancel = [this](PointerEvent&) {
            m_dragging = false;
        };

        on_focus = [this](FocusEvent& e) {
            if (!e.gained_focus) {
                m_dragging = false;
                m_click_count = 0;
                m_last_click_time = {};
                if (m_sel_anchor != m_caret) {
                    m_sel_anchor = m_caret;
                    mark_needs_paint();
                }
            }
        };

        m_h_scroll_drag.touch_only = true;
        m_h_scroll_drag.slop_override = 6.0f;
        m_h_scroll_drag.allow_pointer_predicate = [this](const PointerEvent& e) {
            return e.is_touch() && e.button == PointerButton::Primary && max_scroll_x() > 0.5f;
        };
        m_h_scroll_drag.on_start = [](const DragStartDetails&) {};
        m_h_scroll_drag.on_update = [this](const DragUpdateDetails& d) {
            const float max_sx = max_scroll_x();
            if (max_sx <= 0.5f) return;
            const float next = std::clamp(m_scroll_x - d.delta.x, 0.0f, max_sx);
            if (std::abs(next - m_scroll_x) > 0.05f) {
                m_scroll_x = next;
                mark_needs_paint();
            }
        };
        add_recognizer(&m_h_scroll_drag);

        on_key_event = [this](const KeyEvent& e) -> KeyEventResult {
            if (!e.is_down_or_repeat()) return KeyEventResult::Ignored;
            if (e.modifiers.primary_shortcut()) {
                if (e.logical_key == LogicalKey::key_c && has_selection()) {
                    Clipboard::set_text(selected_text());
                    return KeyEventResult::Handled;
                }
                if (e.logical_key == LogicalKey::key_a) {
                    m_sel_anchor = 0;
                    m_caret = m_code.size();
                    mark_needs_paint();
                    return KeyEventResult::Handled;
                }
            }
            if (e.logical_key == LogicalKey::escape && has_selection()) {
                m_sel_anchor = m_caret;
                mark_needs_paint();
                return KeyEventResult::Handled;
            }
            return KeyEventResult::Ignored;
        };
    }

    std::string m_code;
    float m_font_size{12.5f};
    float m_line_height{19.0f};
    float m_content_width{0.0f};
    float m_scroll_x{0.0f};
    std::vector<CppCodeLine> m_lines;
    size_t m_caret{0};
    size_t m_sel_anchor{0};
    bool m_dragging{false};
    int m_click_count{0};
    PointF m_last_click_pos{0.0f, 0.0f};
    std::chrono::steady_clock::time_point m_last_click_time{};
    HorizontalDragGestureRecognizer m_h_scroll_drag;
};

class CppCodeBlockWidget : public Widget {
public:
    CppCodeBlockWidget(std::string code, float font_size)
        : m_code(std::move(code)), m_font_size(font_size) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        return make_render_node<RenderCppCodeBlock>(m_code, m_font_size);
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderCppCodeBlock>(node)) {
            n->set_code(m_code, m_font_size);
        }
    }

private:
    std::string m_code;
    float m_font_size{12.5f};
};

class RenderCopyIconButton final : public RenderButton {
public:
    explicit RenderCopyIconButton(std::string source_code)
        : m_source_code(std::move(source_code)) {
        set_variant(ButtonVariant::Subtle);
        set_size_mode(ButtonSize::Compact);
        set_svg_path(kCopyIconPath);
        set_image_size(14.0f);
        set_click_handler([this]() {
            Clipboard::set_text(m_source_code);
            m_copied = true;
            m_copied_at = std::chrono::steady_clock::now();
            set_svg_path(kCheckIconPath);
            mark_needs_paint();
        });
    }

    void set_source_code(std::string code) {
        m_source_code = std::move(code);
    }

    void paint(PaintContext& context) override {
        if (m_copied) {
            if (std::chrono::steady_clock::now() - m_copied_at >= std::chrono::seconds(1)) {
                m_copied = false;
                set_svg_path(kCopyIconPath);
            } else {
                mark_needs_paint();
            }
        }
        RenderButton::paint(context);
    }

private:
    std::string m_source_code;
    bool m_copied{false};
    std::chrono::steady_clock::time_point m_copied_at{};
};

class CopyIconButtonWidget final : public Widget {
public:
    explicit CopyIconButtonWidget(std::string source_code)
        : m_source_code(std::move(source_code)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        return make_render_node<RenderCopyIconButton>(m_source_code);
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderCopyIconButton>(node)) {
            n->set_source_code(m_source_code);
        }
    }

private:
    std::string m_source_code;
};

WidgetPtr make_cpp_code_view(const std::string& source_code) {
    return VStack {
        HStack {
            Text("C++20")
                .font_size(11.0f)
                .role(TextRole::Muted),
            Spacer(),
            make_widget<CopyIconButtonWidget>(source_code)
        }
        .align_items(AlignItems::Center)
        .spacing(8.0f),
        make_widget<CppCodeBlockWidget>(source_code, 12.5f)
    }
    .align_items(AlignItems::Stretch)
    .spacing(8.0f);
}

WidgetPtr build_control_example_widget(const ControlExample& desc) {
    const float r = desc.corner_radius;
    const bool has_source = !desc.source_code.empty();

    // 1. 组装上方展示区内部（左侧主控件 + 可选中间输出 + 可选右侧选项栏）
    WidgetPtr stage_inner;
    if (desc.stacked_layout) {
        std::vector<WidgetPtr> col_children;
        if (desc.content) {
            col_children.push_back(desc.content);
        }
        if (desc.output || desc.options) {
            std::vector<WidgetPtr> footer_children;
            if (desc.output) {
                footer_children.push_back(Expanded { desc.output }.flex(1.0f));
            } else {
                footer_children.push_back(Expanded { Box() }.flex(1.0f));
            }
            if (desc.options) {
                footer_children.push_back(desc.options);
            }
            col_children.push_back(HStack(std::move(footer_children))
                .align_items(AlignItems::Center)
                .spacing(16.0f));
        }
        stage_inner = VStack(std::move(col_children))
            .align_items(AlignItems::Stretch)
            .spacing(14.0f);
    } else if (desc.output || desc.options) {
        std::vector<WidgetPtr> row_children;
        if (desc.content) {
            row_children.push_back(desc.content);
        }
        if (desc.output) {
            row_children.push_back(
                Expanded {
                    Box { desc.output }.alignment(Alignment::center_right())
                }.flex(1.0f));
        } else if (desc.options) {
            row_children.push_back(Expanded { Box() }.flex(1.0f));
        }
        if (desc.options) {
            row_children.push_back(desc.options);
        }
        stage_inner = HStack(std::move(row_children))
            .align_items(AlignItems::Center)
            .spacing(20.0f);
    } else {
        stage_inner = desc.content ? desc.content : WidgetPtr(Box());
    }

    // 2. 上方展示区矩形（有源码区时：左上右上圆角、下方直角、不绘制底边线）
    WidgetPtr stage_box = Box { std::move(stage_inner) }
        .border_width(1.0f)
        .padding(desc.content_padding)
        .theme_card(true)
        .corner_radii(has_source
            ? std::array<float, 4>{r, r, 0.0f, 0.0f}
            : std::array<float, 4>{r, r, r, r})
        .draw_bottom_border(!has_source);

    // 3. 无缝拼接上方展示区与下方 Expander 源码区（spacing = 0，默认高度）
    std::vector<WidgetPtr> card_parts;
    card_parts.push_back(std::move(stage_box));
    if (has_source) {
        card_parts.push_back(Expander(desc.source_header)
            .is_expanded(desc.source_expanded)
            .content_padding(EdgeInsets(14.0f, 18.0f))
            .child(make_cpp_code_view(desc.source_code))
            .corner_radii(std::array<float, 4>{0.0f, 0.0f, r, r}));
    }

    WidgetPtr body = VStack(std::move(card_parts))
        .align_items(AlignItems::Stretch)
        .spacing(0.0f);

    if (desc.title.empty()) {
        return body;
    }

    return VStack {
        TextBlock(desc.title)
            .font_size(14.0f)
            .font_weight(FontWeight::SemiBold)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true),
        std::move(body)
    }
    .align_items(AlignItems::Stretch)
    .spacing(8.0f);
}

} // namespace

ControlExample::operator WidgetPtr() const& {
    return build_control_example_widget(*this);
}

ControlExample::operator WidgetPtr() && {
    return build_control_example_widget(*this);
}

} // namespace gallery
