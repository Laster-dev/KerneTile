#include "../gallery_pages.hpp"
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        TextBlock(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .is_text_selection_enabled(true)
            .bind(&RenderTextBlock::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

} // namespace

// ==================== TextBox / TextInput ====================
WidgetPtr build_textbox_page(GalleryApp& app) {
    State<bool> is_disabled{false};
    State<bool> is_read_only{false};
    State<int> submit_count{0};

    return app.make_scroll_page(VStack {
        page_header(app, "TextBox",
                    "WinUI 3 单行文本输入框：支持完整中文 IME 组合输入、春弹平滑光标、拖选/双击/三击选区、Ctrl+Z 撤销重做与双向绑定。"),

        // 1. 双向绑定、状态开关与提交响应
        ControlExample {
            .title = "交互式单行输入、只读/禁用控制与 Enter 提交",
            .content = TextBox()
                .placeholder("键入中文或英文后按 Enter 提交...")
                .on_change([&app](const std::string& val) {
                    app.input_preview.set(val.empty()
                        ? "输出：当前内容为空 (字节数=0)"
                        : ("输出：实时输入 \"" + val + "\" (" + std::to_string(val.size()) + " 字节)"));
                })
                .on_submit([&app, submit_count](const std::string& val) {
                    const int n = submit_count.get() + 1;
                    submit_count.set(n);
                    app.input_preview.set("输出：第 " + std::to_string(n) + " 次按 Enter 提交 -> \"" + val + "\"");
                })
                .bind_two_way(app.input_text)
                .bind(&RenderTextBox::set_disabled, is_disabled)
                .bind(&RenderTextBox::set_read_only, is_read_only),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.input_preview)
                .bind(&RenderTextBlock::set_color, app.accent_text),
            .options = VStack {
                ToggleSwitch().label("禁用输入 (disabled)").bind_two_way(is_disabled),
                ToggleSwitch().label("只读复制 (read_only)").bind_two_way(is_read_only),
                Wrap {
                    Button("设为示例文本")
                        .on_click([&app]() {
                            app.input_text.set("KerneTile Fluent 2 UI");
                            app.input_preview.set("输出：已填入示例 \"KerneTile Fluent 2 UI\"");
                        }),
                    Button("清空")
                        .on_click([&app]() {
                            app.input_text.set("");
                            app.input_preview.set("输出：已清空输入内容");
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .source_code = R"ktui(State<bool> is_disabled{false};
State<bool> is_read_only{false};

TextBox()
    .placeholder("键入中文或英文后按 Enter 提交...")
    .on_change([&](const std::string& val) {
        preview.set("实时输入: " + val);
    })
    .on_submit([&](const std::string& val) {
        preview.set("已提交: " + val);
    })
    .bind_two_way(input_text)
    .bind(&RenderTextBox::set_disabled, is_disabled)
    .bind(&RenderTextBox::set_read_only, is_read_only);)ktui"
        },

        // 2. 圆角与只读/禁用视觉对比
        ControlExample {
            .title = "外观定制：胶囊圆角搜索框、只读令牌与禁用态",
            .content = VStack {
                TextBox()
                    .placeholder("胶囊搜索框样式 (corner_radius = 16.0f)...")
                    .height(34.0f)
                    .corner_radius(16.0f),
                Wrap {
                    Box(
                        TextBox("KTUI-PRO-2026-WINUI3")
                            .read_only(true)
                    ).width(220.0f),
                    Box(
                        TextBox("已锁定只读字段")
                            .disabled(true)
                    ).width(200.0f)
                }
                .spacing(12.0f)
                .run_spacing(10.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(12.0f),
            .source_code = R"ktui(VStack {
    TextBox()
        .placeholder("胶囊搜索框样式 (corner_radius = 16.0f)...")
        .height(34.0f)
        .corner_radius(16.0f),
    Wrap {
        Box(TextBox("KTUI-PRO-2026-WINUI3").read_only(true)).width(220.0f),
        Box(TextBox("已锁定只读字段").disabled(true)).width(200.0f)
    }
    .spacing(12.0f)
    .run_spacing(10.0f)
}
.spacing(12.0f);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
