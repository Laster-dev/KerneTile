#include "../gallery_pages.hpp"
#include <algorithm>
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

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

// ==================== RadioButton ====================
WidgetPtr build_radio_button_page(GalleryApp& app) {
    static const char* kRenderModes[] = {"推荐默认配置", "高刷新率优先 (120 FPS)", "极简省电模式", "已禁用项"};
    static const char* kDensities[]   = {"标准间距", "紧凑间距", "宽松间距"};

    auto v_status = std::make_shared<Property<std::string>>(
        std::string("输出：") + kRenderModes[std::clamp(app.radio_btn_val.get(), 0, 3)]);

    auto h_val = std::make_shared<Property<int>>(0);
    auto h_status = std::make_shared<Property<std::string>>("输出：标准间距");

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 20.0f,
        .children = {
            page_header(app, "单选按钮 (RadioButton)",
                        "经典 WinUI 3 圆形单选按钮组，支持像素对齐同心圆点动效、纵向/横向排布、单项禁用与双向绑定。"),

            ControlExample {
                .title = "纵向单选按钮组（含禁用项）",
                .content = RadioGroup {
                    .options = {
                        RadioOption { .label = "选项 A — 推荐默认配置", .value = 0 },
                        RadioOption { .label = "选项 B — 高刷新率优先 (120 FPS)", .value = 1 },
                        RadioOption { .label = "选项 C — 极简省电模式", .value = 2 },
                        RadioOption { .label = "选项 D — 已禁用项", .value = 3, .disabled = true }
                    },
                    .spacing = 8.0f,
                    .on_change = [v_status](int v) {
                        if (v >= 0 && v < 4) {
                            v_status->set(std::string("输出：") + kRenderModes[v]);
                        }
                    }
                }.bind_two_way(app.radio_btn_val),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, v_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"cpp(RadioGroup {
    .options = {
        RadioOption { .label = "选项 A — 推荐默认配置", .value = 0 },
        RadioOption { .label = "选项 B — 高刷新率优先 (120 FPS)", .value = 1 },
        RadioOption { .label = "选项 C — 极简省电模式", .value = 2 },
        RadioOption { .label = "选项 D — 已禁用项", .value = 3, .disabled = true }
    },
    .spacing = 8.0f,
    .on_change = [](int value) { /* 处理选中变更 */ }
}.bind_two_way(selected_val) // 双向绑定当前选中的 value)cpp"
            },

            ControlExample {
                .title = "横向单选按钮组",
                .content = RadioGroup {
                    .options = {
                        RadioOption { .label = "标准", .value = 0 },
                        RadioOption { .label = "紧凑", .value = 1 },
                        RadioOption { .label = "宽松", .value = 2 }
                    },
                    .horizontal = true,
                    .spacing = 20.0f,
                    .on_change = [h_status](int v) {
                        if (v >= 0 && v < 3) {
                            h_status->set(std::string("输出：") + kDensities[v]);
                        }
                    }
                }.bind_two_way(h_val),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, h_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(RadioGroup {
    .options = {
        RadioOption { .label = "标准", .value = 0 },
        RadioOption { .label = "紧凑", .value = 1 },
        RadioOption { .label = "宽松", .value = 2 }
    },
    .horizontal = true,
    .spacing = 20.0f
}.bind_two_way(density_val))"
            }
        }
    });
}

} // namespace gallery::pages
