#include "../gallery_pages.hpp"
#include <memory>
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

// ==================== Tooltip ====================
WidgetPtr build_tooltip_page(GalleryApp& app) {
    auto dynamic_tip = std::make_shared<Property<std::string>>("动态提示内容：正在悬停响应式按钮");
    auto tip_status  = std::make_shared<Property<std::string>>(
        "输出：将鼠标悬停于任意控件上方触发悬浮提示；在下方修改文本即可实时更新第 4 个按钮的提示内容");

    return app.make_scroll_page(VStack {
        page_header(app, "悬浮提示 (Tooltip)",
                    "WinUI 3 悬浮提示浮层，支持自定义弹出延迟 (delay_sec)、自动边界防溢出翻转、响应式动态内容绑定且鼠标事件完全穿透不阻断交互。"),

        ControlExample {
            .title = "不同悬停延迟与响应式动态提示绑定 (delay_sec & set_text)",
            .content = Wrap {
                Tooltip {
                    Button("标准提示 (400ms)").variant(ButtonVariant::Accent)
                }.text("标准 WinUI 3 ToolTip (默认 400ms 延迟)"),
                Tooltip {
                    Button("快速提示 (120ms)").variant(ButtonVariant::Standard)
                }.text("极速触发提示 (120ms 延迟)").delay_sec(0.12f),
                Tooltip {
                    Button("慢速提示 (800ms)").variant(ButtonVariant::Standard)
                }.text("慢速长悬停提示 (800ms 延迟)").delay_sec(0.80f),
                Tooltip {
                    Button("响应式动态提示").variant(ButtonVariant::Subtle)
                }
                .text(dynamic_tip->get())
                .delay_sec(0.15f)
                .bind(&RenderTooltipArea::set_text, dynamic_tip)
            }
            .spacing(12.0f)
            .run_spacing(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, tip_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                TextBlock("动态提示文案").font_size(12.0f).bind(&RenderTextBlock::set_color, app.muted_text),
                Box(
                    TextBox()
                        .placeholder("输入自定义 Tooltip 文案...")
                        .on_change([tip_status](const std::string& txt) {
                            tip_status->set("输出：第 4 个按钮的 Tooltip 文案已同步更新为「" +
                                            (txt.empty() ? std::string("(空 - 不弹出)") : txt) + "」");
                        })
                        .bind_two_way(dynamic_tip)
                ).width(260.0f)
            }
            .align_items(AlignItems::Center)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Wrap {
    Tooltip {
        Button("标准提示 (400ms)").variant(ButtonVariant::Accent)
    }.text("标准 WinUI 3 ToolTip (默认 400ms 延迟)"),
    Tooltip {
        Button("快速提示 (120ms)").variant(ButtonVariant::Standard)
    }.text("极速触发提示 (120ms 延迟)").delay_sec(0.12f),
    Tooltip {
        Button("慢速提示 (800ms)").variant(ButtonVariant::Standard)
    }.text("慢速长悬停提示 (800ms 延迟)").delay_sec(0.80f),
    Tooltip {
        Button("响应式动态提示").variant(ButtonVariant::Subtle)
    }
    .text(dynamic_tip->get())
    .delay_sec(0.15f)
    .bind(&RenderTooltipArea::set_text, dynamic_tip)
}
.spacing(12.0f)
.run_spacing(8.0f))ktui"
        },

        ControlExample {
            .title = "为标签、开关按钮与弹出层模式挂载 Tooltip",
            .content = Wrap {
                Tooltip {
                    Label("渲染状态: 正常").variant(LabelVariant::Success).pill(true)
                }.text("当前 GPU 渲染管线已开启 16x16 瓦片脏区剔除").delay_sec(0.20f),
                Tooltip {
                    ToggleButton("B 粗体").bind_two_way(app.tb_bold)
                }.text("快捷键 Ctrl+B 切换粗体格式").delay_sec(0.20f),
                Tooltip {
                    Button("窗口外系统浮窗提示 (OsWindow)").variant(ButtonVariant::Standard)
                }
                .text("即使控件靠近宿主窗口边缘，也可突破主窗口绘制完整 ToolTip")
                .delay_sec(0.15f)
                .popup_mode(PopupPresentationMode::OsWindow)
            }
            .spacing(12.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Wrap {
    Tooltip {
        Label("渲染状态: 正常").variant(LabelVariant::Success).pill(true)
    }.text("当前 GPU 渲染管线已开启 16x16 瓦片脏区剔除").delay_sec(0.20f),
    Tooltip {
        ToggleButton("B 粗体").bind_two_way(app.tb_bold)
    }.text("快捷键 Ctrl+B 切换粗体格式").delay_sec(0.20f),
    Tooltip {
        Button("窗口外系统浮窗提示 (OsWindow)").variant(ButtonVariant::Standard)
    }
    .text("即使控件靠近宿主窗口边缘，也可突破主窗口绘制完整 ToolTip")
    .delay_sec(0.15f)
    .popup_mode(PopupPresentationMode::OsWindow)
}
.spacing(12.0f)
.run_spacing(8.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
