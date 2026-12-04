#include "../gallery_pages.hpp"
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

// ==================== ComboBox ====================
WidgetPtr build_combobox_page(GalleryApp& app) {
    auto color_idx = std::make_shared<Property<int>>(0);
    auto color_disabled = std::make_shared<Property<bool>>(false);
    auto color_status = std::make_shared<Property<std::string>>("输出：已选 蔚蓝");

    if (app.combo_preview.get().empty()) {
        app.combo_preview.set("输出：Direct3D 12 Compute");
    }

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 20.0f,
        .children = {
            page_header(app, "下拉选择框 (ComboBox)",
                        "WinUI 3 下拉选择框，内置超长列表裁剪、自动向上翻转、高斯软阴影、禁用项与平滑/触控滚动。"),

            ControlExample {
                .title = "基础下拉选择框",
                .content = ComboBox {
                    .items = {
                        ComboBoxItem("蔚蓝"),
                        ComboBoxItem("翠绿"),
                        ComboBoxItem("琥珀金"),
                        ComboBoxItem("绯红"),
                        ComboBoxItem("星紫")
                    },
                    .placeholder = "请选择主题色...",
                    .width = 200.0f,
                    .on_change = [color_status](int, const std::string& label) {
                        color_status->set("输出：已选 " + label);
                    }
                }.bind_two_way(color_idx)
                 .bind(&RenderComboBox::set_disabled, color_disabled),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, color_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .options = Checkbox { .label = "禁用下拉框" }.bind_two_way(color_disabled),
                .source_code = R"(ComboBox {
    .items = {
        ComboBoxItem("蔚蓝"),
        ComboBoxItem("翠绿"),
        ComboBoxItem("琥珀金")
    },
    .placeholder = "请选择主题色...",
    .width = 200.0f,
    .on_change = [](int idx, const std::string& label) { /* 处理选择 */ }
}
.bind_two_way(selected_idx)                       // 双向绑定默认主值：selected_index
.bind(&RenderComboBox::set_disabled, is_disabled) // 显式绑定可用性)"
            },

            ControlExample {
                .title = "超长可滚动列表（含禁用项）",
                .content = ComboBox {
                    .items = {
                        ComboBoxItem("Direct3D 12 Compute"),
                        ComboBoxItem("Vulkan 1.3 Compute"),
                        ComboBoxItem("WebGPU (WASM)"),
                        ComboBoxItem("CPU SIMD Tile Rasterizer"),
                        ComboBoxItem("Metal 3 Compute"),
                        ComboBoxItem("OpenGL ES 3.2（已禁用）", true),
                        ComboBoxItem("Software Fallback (AVX2)"),
                        ComboBoxItem("Headless Test Renderer"),
                        ComboBoxItem("Direct2D Interop"),
                        ComboBoxItem("Remote Tile Stream")
                    },
                    .placeholder = "选择渲染后端...",
                    .width = 250.0f,
                    .max_visible_items = 6,
                    .max_dropdown_height = 200.0f,
                    .on_change = [&app](int, const std::string& label) {
                        app.combo_preview.set("输出：" + label);
                    }
                }.bind_two_way(app.combo_idx),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, app.combo_preview)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(ComboBox {
    .items = {
        ComboBoxItem("Direct3D 12 Compute"),
        ComboBoxItem("Vulkan 1.3 Compute"),
        ComboBoxItem("OpenGL ES 3.2（已禁用）", true)
    },
    .width = 250.0f,
    .max_visible_items = 6,
    .max_dropdown_height = 200.0f
}.bind_two_way(backend_idx))"
            }
        }
    });
}

} // namespace gallery::pages
