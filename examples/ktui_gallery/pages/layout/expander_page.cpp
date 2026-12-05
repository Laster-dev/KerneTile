#include "../gallery_pages.hpp"
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kCopySvg =
    "M5.5 4.625V16.5a2.5 2.5 0 0 0 2.5 2.5h7.375a2.25 2.25 0 0 1-2.125 1.5H8a4 4 0 0 1-4-4V6.75A2.25 2.25 0 0 1 5.5 4.625ZM9.25 2A2.25 2.25 0 0 0 7 4.25v11.5A2.25 2.25 0 0 0 9.25 18h7.5A2.25 2.25 0 0 0 19 15.75V4.25A2.25 2.25 0 0 0 16.75 2h-7.5ZM8.5 4.25a.75.75 0 0 1 .75-.75h7.5a.75.75 0 0 1 .75.75v11.5a.75.75 0 0 1-.75.75h-7.5a.75.75 0 0 1-.75-.75V4.25Z";

constexpr const char* kSaveSvg =
    "M5.25 3A2.25 2.25 0 0 0 3 5.25v13.5A2.25 2.25 0 0 0 5.25 21h13.5A2.25 2.25 0 0 0 21 18.75V7.96a2.25 2.25 0 0 0-.659-1.591l-2.71-2.71A2.25 2.25 0 0 0 16.04 3H5.25ZM4.5 5.25a.75.75 0 0 1 .75-.75H7v4.25A1.75 1.75 0 0 0 8.75 10.5h5.5A1.75 1.75 0 0 0 16 8.75V4.5h.04a.75.75 0 0 1 .53.22l2.71 2.71a.75.75 0 0 1 .22.53v10.79a.75.75 0 0 1-.75.75H17v-5.25A1.75 1.75 0 0 0 15.25 12.5h-6.5A1.75 1.75 0 0 0 7 14.25v5.25H5.25a.75.75 0 0 1-.75-.75V5.25Zm4 9a.25.25 0 0 1 .25-.25h6.5a.25.25 0 0 1 .25.25v5.25h-7v-5.25ZM8.5 4.5h6v4.25a.25.25 0 0 1-.25.25h-5.5a.25.25 0 0 1-.25-.25V4.5Z";

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        app.make_page_title(title, 22.0f),
        Text(subtitle)
            .font_size(12.5f)
            .overflow(TextOverflow::Wrap)
            .bind(&RenderText::set_color, app.muted_text)
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f);
}

} // namespace

// ==================== Expander 可折叠面板 ====================
WidgetPtr build_expander_page(GalleryApp& app) {
    auto exp1_status = std::make_shared<Property<std::string>>(
        app.expander_open_1.get() ? "输出：面板当前已展开" : "输出：面板当前已折叠");
    auto exp1_reveal = std::make_shared<Property<bool>>(true);

    auto exp2_status = std::make_shared<Property<std::string>>(
        app.expander_open_2.get() ? "输出：诊断分组已展开" : "输出：诊断分组默认折叠");

    return app.make_scroll_page(VStack {
        page_header(app, "可折叠面板 (Expander)",
                    "WinUI 3 折叠展开卡片：标题栏支持矢量图标、副标题、180 度平滑旋转指示箭头与弹性高度过渡动效，支持内置任意表单与双向展开绑定。"),

        ControlExample {
            .title = "内嵌表单与交互控件的 Expander",
            .content = Expander("渲染管线与帧率策略", VStack {
                app.make_muted("展开后支持内嵌任意交互控件（开关、标签、按钮等）：", 12.5f),
                ToggleSwitch().label("启用 120 FPS 高精度等待定时器").bind_two_way(app.step_ten),
                HStack {
                    Label("D3D12 Compute").variant(LabelVariant::Accent).pill(true),
                    Label("16x16 Tile Binning").variant(LabelVariant::Success).pill(true)
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f))
            .subtitle("配置 GPU 计算着色器、高刷定时器与脏瓦片合批选项")
            .svg_path(kSaveSvg)
            .on_expanded_changed([exp1_status](bool open) {
                exp1_status->set(open ? "输出：面板当前已展开" : "输出：面板当前已折叠");
            })
            .bind_two_way(app.expander_open_1)
            .bind(exp1_reveal, [](RenderExpander& n, bool on) {
                n.set_pointer_reveal_enabled(on);
            }),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, exp1_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("展开面板").bind_two_way(app.expander_open_1),
                Checkbox("指针跟随 Reveal").bind_two_way(exp1_reveal)
            }
            .align_items(AlignItems::Center)
            .spacing(14.0f),
            .stacked_layout = true,
            .source_code = R"(Expander("渲染管线与帧率策略", VStack {
    app.make_muted("展开后支持内嵌任意交互控件（开关、标签、按钮等）：", 12.5f),
    ToggleSwitch().label("启用 120 FPS 高精度等待定时器").bind_two_way(app.step_ten),
    HStack {
        Label("D3D12 Compute").variant(LabelVariant::Accent).pill(true),
        Label("16x16 Tile Binning").variant(LabelVariant::Success).pill(true)
    }
    .align_items(AlignItems::Center)
    .spacing(8.0f)
}
.align_items(AlignItems::Stretch)
.spacing(10.0f))
.subtitle("配置 GPU 计算着色器、高刷定时器与脏瓦片合批选项")
.svg_path(kSaveSvg)
.on_expanded_changed([exp1_status](bool open) {
    exp1_status->set(open ? "输出：面板当前已展开" : "输出：面板当前已折叠");
})
.bind_two_way(app.expander_open_1)
.bind(exp1_reveal, [](RenderExpander& n, bool on) {
    n.set_pointer_reveal_enabled(on);
}))"
        },

        ControlExample {
            .title = "带副标题与动作按钮的折叠分组",
            .content = Expander("高级开发者诊断选项", VStack {
                app.make_muted("这里可以放置低频诊断参数、日志级别或实验性功能开关。", 12.5f),
                Button("触发一条诊断 Toast")
                    .variant(ButtonVariant::Standard)
                    .on_click([exp2_status]() {
                        exp2_status->set("输出：已触发内部 Toast 操作");
                        Toast("Expander 内部按钮交互响应正常。")
                            .title("诊断就绪")
                            .severity(ToastSeverity::Success)
                            .duration_sec(3.0f)
                            .show();
                    })
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f))
            .subtitle("默认折叠状态，点击整行标题栏即可平滑展开")
            .svg_path(kCopySvg)
            .on_expanded_changed([exp2_status](bool open) {
                exp2_status->set(open ? "输出：诊断分组已展开" : "输出：诊断分组已折叠");
            })
            .bind_two_way(app.expander_open_2),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, exp2_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("展开诊断分组").bind_two_way(app.expander_open_2),
            .stacked_layout = true,
            .source_code = R"(Expander("高级开发者诊断选项", VStack {
    app.make_muted("这里可以放置低频诊断参数、日志级别或实验性功能开关。", 12.5f),
    Button("触发一条诊断 Toast")
        .variant(ButtonVariant::Standard)
        .on_click([exp2_status]() {
            exp2_status->set("输出：已触发内部 Toast 操作");
            Toast("Expander 内部按钮交互响应正常。")
                .title("诊断就绪")
                .severity(ToastSeverity::Success)
                .duration_sec(3.0f)
                .show();
        })
}
.align_items(AlignItems::Stretch)
.spacing(8.0f))
.subtitle("默认折叠状态，点击整行标题栏即可平滑展开")
.svg_path(kCopySvg)
.on_expanded_changed([exp2_status](bool open) {
    exp2_status->set(open ? "输出：诊断分组已展开" : "输出：诊断分组已折叠");
})
.bind_two_way(app.expander_open_2))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
