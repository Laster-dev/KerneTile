#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

// 多色矢量 SVG 图形（用于「图形按钮」代表示例）
inline constexpr const char* kSliceIconSvg =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 32 32'>"
    "<circle cx='16' cy='16' r='13' fill='#10B981'/>"
    "<path fill='#F59E0B' d='M16 16V3a13 13 0 0 1 11.26 6.5z'/>"
    "<path fill='#EC4899' d='M16 16l11.26-6.5A13 13 0 0 1 25.19 25.19z'/>"
    "<circle cx='16' cy='16' r='5' fill='#FFFFFF'/>"
    "</svg>";

// 程序化生成 RGBA8 彩色位图图标（用于「图像 + 文字按钮」代表示例）
std::shared_ptr<ImageBuffer> make_orb_bitmap(uint32_t sz = 64) {
    static std::shared_ptr<ImageBuffer> s_cached;
    if (s_cached) return s_cached;
    std::vector<uint8_t> px(static_cast<size_t>(sz) * sz * 4u, 0u);
    for (uint32_t y = 0; y < sz; ++y) {
        const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(sz) * 2.0f - 1.0f;
        for (uint32_t x = 0; x < sz; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(sz) * 2.0f - 1.0f;
            const float dist = std::sqrt(u * u + v * v);
            const size_t idx = (static_cast<size_t>(y) * sz + x) * 4u;
            if (dist > 0.96f) continue;
            const float aa = std::clamp((0.96f - dist) * 16.0f, 0.0f, 1.0f);
            const float z = std::sqrt(std::max(0.0f, 0.94f - dist * dist));
            const float spec = std::pow(std::max(0.0f, (u + 0.34f) * (-0.34f) + (v + 0.36f) * (-0.36f) + z * 0.86f), 14.0f);
            const float r = 0.16f + 0.62f * (0.5f + 0.5f * u) + spec * 0.85f;
            const float g = 0.42f + 0.48f * (0.5f - 0.5f * v) + spec * 0.85f;
            const float b = 0.88f + spec * 0.65f;
            px[idx + 0] = static_cast<uint8_t>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
            px[idx + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
            px[idx + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
            px[idx + 3] = static_cast<uint8_t>(aa * 255.0f + 0.5f);
        }
    }
    s_cached = ImageBuffer::from_rgba8(sz, sz, std::move(px));
    return s_cached;
}

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 4.0f,
        .children = {
            app.make_page_title(title, 22.0f),
            Text { .text = subtitle, .font_size = 12.5f, .overflow = TextOverflow::Wrap }
                .bind(&RenderText::set_color, app.muted_text)
        }
    };
}

} // namespace

// ==================== Button ====================
WidgetPtr build_button_page(GalleryApp& app) {
    auto orb_img = make_orb_bitmap();

    auto std_disabled = std::make_shared<Property<bool>>(false);
    auto std_clicks = std::make_shared<int>(0);
    auto std_status = std::make_shared<Property<std::string>>("输出：等待点击");

    auto accent_status = std::make_shared<Property<std::string>>("输出：等待点击");
    auto graphic_status = std::make_shared<Property<std::string>>("输出：等待点击");
    auto img_text_status = std::make_shared<Property<std::string>>("输出：等待点击");
    auto wrap_status = std::make_shared<Property<std::string>>("输出：等待点击");

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 20.0f,
        .children = {
            page_header(app, "按钮 (Button)",
                        "点击即可触发即时操作的标准控件，支持文本、多格式图形（PNG/JPG/BMP/GIF动图/ICO/单色与多色SVG）、图文混排与长内容自动换行。"),

            ControlExample {
                .title = "标准文本按钮",
                .content = Button {
                    .text = "标准按钮",
                    .variant = ButtonVariant::Standard,
                    .on_click = [std_clicks, std_status]() {
                        ++(*std_clicks);
                        std_status->set("输出：已点击标准按钮（第 " + std::to_string(*std_clicks) + " 次）");
                    }
                }.bind(&RenderButton::set_disabled, std_disabled),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, std_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .options = Checkbox { .label = "禁用按钮" }.bind_two_way(std_disabled),
                .source_code = R"(Button {
    .text = "标准按钮",
    .variant = ButtonVariant::Standard,
    .on_click = []() { /* 处理点击事件 */ }
}
// 显式单向绑定任意属性（如可用性、按钮名称等）
.bind(&RenderButton::set_disabled, is_disabled))"
            },

            ControlExample {
                .title = "主题强调色按钮 (Accent)",
                .content = Button {
                    .text = "强调按钮",
                    .variant = ButtonVariant::Accent,
                    .on_click = [accent_status]() {
                        accent_status->set("输出：已点击强调按钮");
                    }
                },
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, accent_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(Button {
    .text = "强调按钮",
    .variant = ButtonVariant::Accent,
    .on_click = []() { /* 主操作 */ }
})"
            },

            ControlExample {
                .title = "纯图形按钮",
                .content = Button {
                    .on_click = [graphic_status]() {
                        graphic_status->set("输出：已点击图形按钮");
                    },
                    .svg_xml = kSliceIconSvg,
                    .svg_preserve_color = true,
                    .image_size = 28.0f
                },
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, graphic_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(// 支持 SVG（文件/XML/Path，单色随主题或保留原色）及 PNG/JPG/BMP/GIF/ICO 位图
Button {
    .svg_xml = kSliceIconSvg,
    .svg_preserve_color = true,
    .image_size = 28.0f,
    .on_click = []() { /* 处理点击事件 */ }
})"
            },

            ControlExample {
                .title = "图像与文字按钮",
                .content = Button {
                    .text = "图像与文字",
                    .on_click = [img_text_status]() {
                        img_text_status->set("输出：已点击图文按钮");
                    },
                    .image = orb_img,
                    .image_size = 18.0f,
                    .icon_placement = ButtonIconPlacement::Leading
                },
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, img_text_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(// icon_placement 支持 Leading / Trailing / Top / Bottom 四方向排布
Button {
    .text = "图像与文字",
    .image_src = "assets/icon.png", // 或传入 .image = ImageBuffer
    .image_size = 18.0f,
    .icon_placement = ButtonIconPlacement::Leading,
    .on_click = []() { /* 处理点击事件 */ }
})"
            },

            ControlExample {
                .title = "长文本自动换行按钮",
                .content = Button {
                    .text = "这是一段较长的按钮文本内容，当超出最大宽度限制时将自动换行显示为多行。",
                    .padding = EdgeInsets(8.0f, 14.0f),
                    .on_click = [wrap_status]() {
                        wrap_status->set("输出：已点击自动换行按钮");
                    },
                    .text_wrap = true,
                    .max_width = 210.0f
                },
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, wrap_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(Button {
    .text = "这是一段较长的按钮文本内容，当超出最大宽度限制时将自动换行显示为多行。",
    .padding = EdgeInsets(8.0f, 14.0f),
    .text_wrap = true,
    .max_width = 210.0f,
    .on_click = []() { /* 处理点击事件 */ }
})"
            }
        }
    });
}

} // namespace gallery::pages
