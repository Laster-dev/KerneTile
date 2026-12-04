#include "control_example.hpp"
#include <algorithm>
#include <array>
#include <cctype>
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

std::vector<std::vector<CppToken>> tokenize_cpp_code(std::string_view code) {
    std::vector<std::vector<CppToken>> lines;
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

        lines.push_back(std::move(tokens));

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

class RenderCppCodeBlock : public RenderBox {
public:
    RenderCppCodeBlock(std::string code, float font_size)
        : m_code(std::move(code)), m_font_size(font_size) {
        m_lines = tokenize_cpp_code(m_code);
    }

    InputMessageResult handle_input_message(const InputMessage&) override {
        return InputMessageResult::Ignored;
    }

    void set_code(const std::string& code, float font_size) {
        if (m_code != code || std::abs(m_font_size - font_size) > 0.01f) {
            m_code = code;
            m_font_size = font_size;
            m_lines = tokenize_cpp_code(m_code);
            mark_needs_layout();
            mark_needs_paint();
        }
    }

    void perform_layout() override {
        const float base_h = TextMeasure::measure("Ag", m_font_size, FontWeight::Regular, false, "Consolas").y;
        m_line_height = std::round(std::max(base_h * 1.35f, m_font_size * 1.55f));

        float max_w = 0.0f;
        for (const auto& tokens : m_lines) {
            float lw = 0.0f;
            for (const auto& tok : tokens) {
                lw += TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
            }
            max_w = std::max(max_w, lw);
        }

        const float total_h = m_line_height * static_cast<float>(std::max<size_t>(1, m_lines.size()));
        m_size = m_constraints.constrain(Vec2{max_w, total_h});
    }

    void paint(PaintContext& ctx) override {
        const bool is_dark = ThemeContext::current().is_dark;
        ctx.push_clip(bounds(), 0.0f);
        float y = 0.0f;
        for (const auto& tokens : m_lines) {
            float x = 0.0f;
            for (const auto& tok : tokens) {
                if (!tok.text.empty()) {
                    const Color col = resolve_cpp_token_color(tok.kind, is_dark);
                    ctx.draw_text(tok.text, PointF{std::round(x), std::round(y)},
                                  m_font_size, col, FontWeight::Regular, false, "Consolas");
                    x += TextMeasure::measure_width(tok.text, m_font_size, FontWeight::Regular, false, "Consolas");
                }
            }
            y += m_line_height;
        }
        ctx.pop_clip();
    }

private:
    std::string m_code;
    float m_font_size{12.5f};
    float m_line_height{19.0f};
    std::vector<std::vector<CppToken>> m_lines;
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

WidgetPtr make_cpp_code_view(const std::string& source_code) {
    auto copy_label = std::make_shared<Property<std::string>>("复制");
    return HStack {
        .align_items = AlignItems::FlexStart,
        .spacing = 12.0f,
        .children = {
            Expanded {
                .flex = 1.0f,
                .child = make_widget<CppCodeBlockWidget>(source_code, 12.5f)
            },
            Button {
                .variant = ButtonVariant::Subtle,
                .size = ButtonSize::Compact,
                .on_click = [source_code, copy_label]() {
                    Clipboard::set_text(source_code);
                    copy_label->set("已复制");
                },
                .svg_path = kCopyIconPath,
                .image_size = 13.0f
            }.bind(&RenderButton::set_text, copy_label)
        }
    };
}

WidgetPtr build_control_example_widget(const ControlExample& desc) {
    const float r = desc.corner_radius;
    const bool has_source = !desc.source_code.empty();

    // 1. 组装上方展示区内部（左侧主控件 + 可选中间输出 + 可选右侧选项栏）
    WidgetPtr stage_inner;
    if (desc.output || desc.options) {
        std::vector<WidgetPtr> row_children;
        if (desc.content) {
            row_children.push_back(desc.content);
        }
        if (desc.output) {
            row_children.push_back(Expanded {
                .flex = 1.0f,
                .child = Box {
                    .alignment = Alignment::center_right(),
                    .child = desc.output
                }
            });
        } else if (desc.options) {
            row_children.push_back(Expanded {
                .flex = 1.0f,
                .child = Box {}
            });
        }
        if (desc.options) {
            row_children.push_back(desc.options);
        }
        stage_inner = HStack {
            .align_items = AlignItems::Center,
            .spacing = 20.0f,
            .children = std::move(row_children)
        };
    } else {
        stage_inner = desc.content ? desc.content : WidgetPtr(Box {});
    }

    // 2. 上方展示区矩形（有源码区时：左上右上圆角、下方直角、不绘制底边线）
    WidgetPtr stage_box = Box {
        .border_width = 1.0f,
        .padding = desc.content_padding,
        .theme_card = true,
        .child = std::move(stage_inner),
        .corner_radii = has_source
            ? std::array<float, 4>{r, r, 0.0f, 0.0f}
            : std::array<float, 4>{r, r, r, r},
        .draw_bottom_border = !has_source
    };

    // 3. 无缝拼接上方展示区与下方 Expander 源码区（spacing = 0，默认高度）
    std::vector<WidgetPtr> card_parts;
    card_parts.push_back(std::move(stage_box));
    if (has_source) {
        card_parts.push_back(Expander {
            .header = desc.source_header,
            .is_expanded = desc.source_expanded,
            .content_padding = EdgeInsets(14.0f, 18.0f),
            .child = make_cpp_code_view(desc.source_code),
            .corner_radii = std::array<float, 4>{0.0f, 0.0f, r, r}
        });
    }

    WidgetPtr body = VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 0.0f,
        .children = std::move(card_parts)
    };

    if (desc.title.empty()) {
        return body;
    }

    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 8.0f,
        .children = {
            Text {
                .text = desc.title,
                .font_size = 14.0f,
                .font_weight = FontWeight::SemiBold
            },
            std::move(body)
        }
    };
}

} // namespace

ControlExample::operator WidgetPtr() const& {
    return build_control_example_widget(*this);
}

ControlExample::operator WidgetPtr() && {
    return build_control_example_widget(*this);
}

} // namespace gallery
