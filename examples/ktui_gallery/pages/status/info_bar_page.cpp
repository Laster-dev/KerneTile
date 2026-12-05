#include "../gallery_pages.hpp"
#include <algorithm>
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

// ==================== InfoBar ====================
WidgetPtr build_info_bar_page(GalleryApp& app) {
    auto sev_name = [](InfoBarSeverity s) -> const char* {
        switch (s) {
            case InfoBarSeverity::Success:       return "Success (成功)";
            case InfoBarSeverity::Warning:       return "Warning (警告)";
            case InfoBarSeverity::Error:         return "Error (错误)";
            default:                             return "Informational (信息)";
        }
    };

    auto sev_idx     = std::make_shared<Property<int>>(static_cast<int>(app.infobar_severity.get()));
    auto bar_status  = std::make_shared<Property<std::string>>(
        std::string("输出：当前语义级别 ") + sev_name(app.infobar_severity.get()) +
        " | 状态 " + (app.infobar_open.get() ? "打开" : "已关闭"));

    return app.make_scroll_page(VStack {
        page_header(app, "状态栏通知 (InfoBar)",
                    "WinUI 3 内联状态通知条，支持 4 种语义级别、内置操作按钮、可配置关闭按钮以及与 Property<bool> 双向绑定。"),

        ControlExample {
            .title = "可交互 InfoBar（动态切换语义级别、关闭控制与操作按钮）",
            .content = InfoBar("此 InfoBar 支持关闭按钮与自定义操作按钮，可在下方实时切换 4 种语义级别。")
                .title("系统通知")
                .severity(app.infobar_severity.get())
                .is_open(app.infobar_open.get())
                .is_closable(app.infobar_closable.get())
                .action_text("查看详情")
                .on_action([&app, bar_status, sev_name]() {
                    bar_status->set(std::string("输出：已点击「查看详情」按钮 | 当前级别 ") +
                                    sev_name(app.infobar_severity.get()));
                })
                .on_close([&app, bar_status]() {
                    app.infobar_open.set(false);
                    bar_status->set("输出：InfoBar 已关闭 (is_open = false)，点击「重新显示」恢复");
                })
                .bind(&RenderInfoBar::set_severity, app.infobar_severity)
                .bind(&RenderInfoBar::set_is_closable, app.infobar_closable)
                .bind_two_way(app.infobar_open),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, bar_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                SegmentedControl {
                    SegmentedItem("信息"),
                    SegmentedItem("成功"),
                    SegmentedItem("警告"),
                    SegmentedItem("错误")
                }
                .selected_index(sev_idx->get())
                .on_change([&app, bar_status, sev_name](int idx) {
                    static constexpr InfoBarSeverity kMap[] = {
                        InfoBarSeverity::Informational,
                        InfoBarSeverity::Success,
                        InfoBarSeverity::Warning,
                        InfoBarSeverity::Error
                    };
                    if (idx >= 0 && idx < 4) {
                        app.infobar_severity.set(kMap[idx]);
                        app.infobar_open.set(true);
                        bar_status->set(std::string("输出：已切换级别为 ") + sev_name(kMap[idx]));
                    }
                })
                .bind_two_way(sev_idx),
                ToggleSwitch()
                    .label("允许关闭 (is_closable)")
                    .checked(app.infobar_closable.get())
                    .bind_two_way(app.infobar_closable),
                Button("重新显示")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app, bar_status, sev_name]() {
                        app.infobar_open.set(true);
                        bar_status->set(std::string("输出：已重新显示 InfoBar | 级别 ") +
                                        sev_name(app.infobar_severity.get()));
                    })
            }
            .spacing(12.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(InfoBar("此 InfoBar 支持关闭按钮与自定义操作按钮，可在下方实时切换 4 种语义级别。")
    .title("系统通知")
    .is_closable(true)
    .action_text("查看详情")
    .on_action([&app, bar_status, sev_name]() {
        bar_status->set(std::string("输出：已点击「查看详情」按钮 | 当前级别 ") +
                        sev_name(app.infobar_severity.get()));
    })
    .on_close([&app, bar_status]() {
        app.infobar_open.set(false);
        bar_status->set("输出：InfoBar 已关闭 (is_open = false)，点击「重新显示」恢复");
    })
    .bind(&RenderInfoBar::set_severity, app.infobar_severity)
    .bind(&RenderInfoBar::set_is_closable, is_closable)
    .bind_two_way(app.infobar_open))ktui"
        },

        ControlExample {
            .title = "四种标准语义样式预览 (Informational / Success / Warning / Error)",
            .content = VStack {
                InfoBar("系统正在后台准备增量图集缓存。")
                    .title("提示")
                    .severity(InfoBarSeverity::Informational)
                    .is_closable(false),
                InfoBar("NanoSVG 矢量图集、平滑滚动与跨平台触控手势已就绪。")
                    .title("成功")
                    .severity(InfoBarSeverity::Success)
                    .is_closable(false),
                InfoBar("检测到高刷新率显示器，已自动启用 120 FPS 高精度定时器。")
                    .title("警告")
                    .severity(InfoBarSeverity::Warning)
                    .is_closable(false),
                InfoBar("连接远程渲染节点超时，已自动回退至本地 GPU 计算后端。")
                    .title("错误")
                    .severity(InfoBarSeverity::Error)
                    .is_closable(false)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(VStack {
    InfoBar("系统正在后台准备增量图集缓存。")
        .title("提示")
        .severity(InfoBarSeverity::Informational)
        .is_closable(false),
    InfoBar("NanoSVG 矢量图集、平滑滚动与跨平台触控手势已就绪。")
        .title("成功")
        .severity(InfoBarSeverity::Success)
        .is_closable(false),
    InfoBar("检测到高刷新率显示器，已自动启用 120 FPS 高精度定时器。")
        .title("警告")
        .severity(InfoBarSeverity::Warning)
        .is_closable(false),
    InfoBar("连接远程渲染节点超时，已自动回退至本地 GPU 计算后端。")
        .title("错误")
        .severity(InfoBarSeverity::Error)
        .is_closable(false)
}
.align_items(AlignItems::Stretch)
.spacing(10.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
