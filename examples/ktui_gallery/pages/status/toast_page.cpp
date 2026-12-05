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

// ==================== Toast ====================
WidgetPtr build_toast_page(GalleryApp& app) {
    auto use_rim   = std::make_shared<Property<bool>>(false);
    auto use_grain = std::make_shared<Property<bool>>(false);
    app.toast_status.set("输出：点击下方任意按钮弹出 Windows 11 风格 Toast 悬浮通知（支持悬停暂停倒计时与堆叠）");

    return app.make_scroll_page(VStack {
        page_header(app, "悬浮通知 (Toast)",
                    "Windows 11 风格悬浮吐司通知：支持高斯软阴影、滑入/滑出动效、底部倒计时进度条（悬停自动暂停）、操作按钮以及多条通知平滑自动堆叠。"),

        ControlExample {
            .title = "窗口内部悬浮通知 (PopupPresentationMode::Auto / 窗口角落多向堆叠)",
            .content = Wrap {
                Button("信息通知 (右下角)")
                    .variant(ButtonVariant::Accent)
                    .on_click([&app]() {
                        Toast("KerneTile 云母与触控手势已启用。")
                            .title("系统消息")
                            .severity(ToastSeverity::Informational)
                            .placement(ToastPlacement::BottomRight)
                            .duration_sec(4.0f)
                            .action_text("查看")
                            .on_action([&app]() { app.toast_status.set("输出：已点击 Toast 操作按钮「查看」"); })
                            .show();
                        app.toast_status.set("输出：已弹出窗口内 Informational Toast (右下角)");
                    }),
                Button("成功通知")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app]() {
                        Toast("KTUI Gallery 配置已写入本地缓存。")
                            .title("保存成功")
                            .severity(ToastSeverity::Success)
                            .placement(ToastPlacement::BottomRight)
                            .duration_sec(3.5f)
                            .show();
                        app.toast_status.set("输出：已弹出窗口内 Success Toast");
                    }),
                Button("警告通知 (右上角)")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app]() {
                        Toast("当前窗口正在以 120 FPS 高刷运行。")
                            .title("性能提示")
                            .severity(ToastSeverity::Warning)
                            .placement(ToastPlacement::TopRight)
                            .duration_sec(4.0f)
                            .show();
                        app.toast_status.set("输出：已弹出窗口内 Warning Toast (右上角)");
                    }),
                Button("错误通知 (底部居中)")
                    .variant(ButtonVariant::Danger)
                    .on_click([&app]() {
                        Toast("远端同步服务未响应，请稍后重试。")
                            .title("连接超时")
                            .severity(ToastSeverity::Error)
                            .placement(ToastPlacement::BottomCenter)
                            .duration_sec(4.5f)
                            .action_text("重试")
                            .on_action([&app]() { app.toast_status.set("输出：已点击 Toast 操作按钮「重试」"); })
                            .show();
                        app.toast_status.set("输出：已弹出窗口内 Error Toast (底部居中)");
                    })
            }
            .spacing(10.0f)
            .run_spacing(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.toast_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .stacked_layout = true,
            .source_code = R"ktui(Wrap {
    Button("信息通知 (右下角)")
        .variant(ButtonVariant::Accent)
        .on_click([&app]() {
            Toast("KerneTile 云母与触控手势已启用。")
                .title("系统消息")
                .severity(ToastSeverity::Informational)
                .placement(ToastPlacement::BottomRight)
                .duration_sec(4.0f)
                .action_text("查看")
                .on_action([&app]() { app.toast_status.set("输出：已点击 Toast 操作按钮「查看」"); })
                .show();
            app.toast_status.set("输出：已弹出窗口内 Informational Toast (右下角)");
        }),
    Button("成功通知")
        .variant(ButtonVariant::Standard)
        .on_click([&app]() {
            Toast("KTUI Gallery 配置已写入本地缓存。")
                .title("保存成功")
                .severity(ToastSeverity::Success)
                .placement(ToastPlacement::BottomRight)
                .duration_sec(3.5f)
                .show();
            app.toast_status.set("输出：已弹出窗口内 Success Toast");
        }),
    Button("警告通知 (右上角)")
        .variant(ButtonVariant::Standard)
        .on_click([&app]() {
            Toast("当前窗口正在以 120 FPS 高刷运行。")
                .title("性能提示")
                .severity(ToastSeverity::Warning)
                .placement(ToastPlacement::TopRight)
                .duration_sec(4.0f)
                .show();
            app.toast_status.set("输出：已弹出窗口内 Warning Toast (右上角)");
        }),
    Button("错误通知 (底部居中)")
        .variant(ButtonVariant::Danger)
        .on_click([&app]() {
            Toast("远端同步服务未响应，请稍后重试。")
                .title("连接超时")
                .severity(ToastSeverity::Error)
                .placement(ToastPlacement::BottomCenter)
                .duration_sec(4.5f)
                .action_text("重试")
                .on_action([&app]() { app.toast_status.set("输出：已点击 Toast 操作按钮「重试」"); })
                .show();
            app.toast_status.set("输出：已弹出窗口内 Error Toast (底部居中)");
        })
}
.spacing(10.0f)
.run_spacing(8.0f))ktui"
        },

        ControlExample {
            .title = "系统级桌面独立浮窗 (PopupPresentationMode::OsWindow + 材质装饰)",
            .content = Wrap {
                Button("桌面右下角 (信息)")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app, use_rim, use_grain]() {
                        Toast("此 Toast 显式指定 OsWindow，直接弹在桌面右下角。")
                            .title("系统桌面通知")
                            .severity(ToastSeverity::Informational)
                            .placement(ToastPlacement::BottomRight)
                            .duration_sec(4.0f)
                            .directional_rim(use_rim->get())
                            .acrylic_grain(use_grain->get())
                            .action_text("查看")
                            .on_action([&app]() { app.toast_status.set("输出：已点击桌面级 Toast 操作按钮「查看」"); })
                            .popup_mode(PopupPresentationMode::OsWindow)
                            .show();
                        app.toast_status.set("输出：已弹出系统级 Toast (桌面右下角)");
                    }),
                Button("桌面右上角 (警告)")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app, use_rim, use_grain]() {
                        Toast("独立 OS 浮窗，可突破主窗口边界并多条堆叠。")
                            .title("桌面右上角通知")
                            .severity(ToastSeverity::Warning)
                            .placement(ToastPlacement::TopRight)
                            .duration_sec(4.0f)
                            .directional_rim(use_rim->get())
                            .acrylic_grain(use_grain->get())
                            .popup_mode(PopupPresentationMode::OsWindow)
                            .show();
                        app.toast_status.set("输出：已弹出系统级 Toast (桌面右上角)");
                    }),
                Button("桌面底部居中 (成功)")
                    .variant(ButtonVariant::Standard)
                    .on_click([&app, use_rim, use_grain]() {
                        Toast("多条通知自动堆叠，底层消失后上层平滑回落。")
                            .title("桌面底部居中")
                            .severity(ToastSeverity::Success)
                            .placement(ToastPlacement::BottomCenter)
                            .duration_sec(4.0f)
                            .directional_rim(use_rim->get())
                            .acrylic_grain(use_grain->get())
                            .popup_mode(PopupPresentationMode::OsWindow)
                            .show();
                        app.toast_status.set("输出：已弹出系统级 Toast (桌面底部居中)");
                    })
            }
            .spacing(10.0f)
            .run_spacing(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, app.toast_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                ToggleSwitch()
                    .label("定向高光描边 (directional_rim)")
                    .checked(false)
                    .bind_two_way(use_rim),
                ToggleSwitch()
                    .label("亚克力细颗粒质感 (acrylic_grain)")
                    .checked(false)
                    .bind_two_way(use_grain)
            }
            .align_items(AlignItems::Center)
            .spacing(14.0f),
            .stacked_layout = true,
            .source_code = R"ktui(Wrap {
    Button("桌面右下角 (信息)")
        .variant(ButtonVariant::Standard)
        .on_click([&app, use_rim, use_grain]() {
            Toast("此 Toast 显式指定 OsWindow，直接弹在桌面右下角。")
                .title("系统桌面通知")
                .severity(ToastSeverity::Informational)
                .placement(ToastPlacement::BottomRight)
                .duration_sec(4.0f)
                .directional_rim(use_rim->get())
                .acrylic_grain(use_grain->get())
                .action_text("查看")
                .on_action([&app]() { app.toast_status.set("输出：已点击桌面级 Toast 操作按钮「查看」"); })
                .popup_mode(PopupPresentationMode::OsWindow)
                .show();
            app.toast_status.set("输出：已弹出系统级 Toast (桌面右下角)");
        }),
    Button("桌面右上角 (警告)")
        .variant(ButtonVariant::Standard)
        .on_click([&app, use_rim, use_grain]() {
            Toast("独立 OS 浮窗，可突破主窗口边界并多条堆叠。")
                .title("桌面右上角通知")
                .severity(ToastSeverity::Warning)
                .placement(ToastPlacement::TopRight)
                .duration_sec(4.0f)
                .directional_rim(use_rim->get())
                .acrylic_grain(use_grain->get())
                .popup_mode(PopupPresentationMode::OsWindow)
                .show();
            app.toast_status.set("输出：已弹出系统级 Toast (桌面右上角)");
        }),
    Button("桌面底部居中 (成功)")
        .variant(ButtonVariant::Standard)
        .on_click([&app, use_rim, use_grain]() {
            Toast("多条通知自动堆叠，底层消失后上层平滑回落。")
                .title("桌面底部居中")
                .severity(ToastSeverity::Success)
                .placement(ToastPlacement::BottomCenter)
                .duration_sec(4.0f)
                .directional_rim(use_rim->get())
                .acrylic_grain(use_grain->get())
                .popup_mode(PopupPresentationMode::OsWindow)
                .show();
            app.toast_status.set("输出：已弹出系统级 Toast (桌面底部居中)");
        })
}
.spacing(10.0f)
.run_spacing(8.0f))ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(12.0f));
}

} // namespace gallery::pages
