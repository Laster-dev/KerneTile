#include "../gallery_pages.hpp"

using namespace ktui;

namespace gallery::pages {

namespace {

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 4.0f,
        .children = {
            app.make_page_title(title, 22.0f),
            Text { .text = subtitle, .font_size = 12.5f }.bind(&RenderText::set_color, app.muted_text)
        }
    };
}

} // namespace

// ==================== Toast ====================
WidgetPtr build_toast_page(GalleryApp& app) {
    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 12.0f,
        .children = {
            page_header(app, "Toast", "Windows 11 悬浮通知吐司，支持高斯软阴影、滑入/滑出动效、底部倒计时进度条（悬停自动暂停）与多条自动堆叠。"),
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 12.0f,
                .children = {
                    Text { .text = "窗口内部绘制 Toast (默认模式，限定在当前应用窗口内)", .font_size = 14.0f, .font_weight = FontWeight::SemiBold },
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 8.0f,
                        .children = {
                            Button {
                                .text = "信息通知 (右下角)",
                                .variant = ButtonVariant::Accent,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "系统消息",
                                        .message = "KerneTile 云母与触控手势已启用。",
                                        .severity = ToastSeverity::Informational,
                                        .placement = ToastPlacement::BottomRight,
                                        .duration_sec = 4.0f,
                                        .action_text = "查看",
                                        .on_action = [&app]() { app.toast_status.set("已点击 Toast 操作按钮: 查看"); }
                                    });
                                    app.toast_status.set("已弹出默认窗口内 Informational Toast (右下角)");
                                }
                            },
                            Button {
                                .text = "成功通知",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "保存成功",
                                        .message = "KTUI Gallery 配置已写入本地缓存。",
                                        .severity = ToastSeverity::Success,
                                        .placement = ToastPlacement::BottomRight,
                                        .duration_sec = 3.5f
                                    });
                                    app.toast_status.set("已弹出默认窗口内 Success Toast");
                                }
                            },
                            Button {
                                .text = "警告通知 (右上角)",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "性能提示",
                                        .message = "当前窗口正在以 120 FPS 高刷运行。",
                                        .severity = ToastSeverity::Warning,
                                        .placement = ToastPlacement::TopRight,
                                        .duration_sec = 4.0f
                                    });
                                    app.toast_status.set("已弹出默认窗口内 Warning Toast (右上角)");
                                }
                            },
                            Button {
                                .text = "错误通知 (底部居中)",
                                .variant = ButtonVariant::Danger,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "连接超时",
                                        .message = "远端同步服务未响应，请稍后重试。",
                                        .severity = ToastSeverity::Error,
                                        .placement = ToastPlacement::BottomCenter,
                                        .duration_sec = 4.5f,
                                        .action_text = "重试",
                                        .on_action = [&app]() { app.toast_status.set("已点击 Toast 操作按钮: 重试"); }
                                    });
                                    app.toast_status.set("已弹出默认窗口内 Error Toast (底部居中)");
                                }
                            }
                        }
                    },
                    app.make_accent(app.toast_status, 12.0f)
                }
            }),
            app.make_card(VStack {
                .align_items = AlignItems::Stretch,
                .spacing = 12.0f,
                .children = {
                    Text { .text = "系统级桌面角落 Toast (显式指定 PopupPresentationMode::OsWindow)", .font_size = 14.0f, .font_weight = FontWeight::SemiBold },
                    HStack {
                        .align_items = AlignItems::Center,
                        .spacing = 8.0f,
                        .children = {
                            Button {
                                .text = "桌面右下角 (信息)",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "系统桌面通知",
                                        .message = "此 Toast 显式指定 OsWindow，直接弹在桌面右下角。",
                                        .severity = ToastSeverity::Informational,
                                        .placement = ToastPlacement::BottomRight,
                                        .duration_sec = 4.0f,
                                        .action_text = "查看",
                                        .on_action = [&app]() { app.toast_status.set("已点击桌面级 Toast 操作按钮: 查看"); },
                                        .popup_mode = PopupPresentationMode::OsWindow
                                    });
                                    app.toast_status.set("已弹出系统级 Toast (桌面右下角)");
                                }
                            },
                            Button {
                                .text = "桌面右上角 (警告)",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "桌面右上角通知",
                                        .message = "独立 OS 浮窗，可突破主窗口边界并多条堆叠。",
                                        .severity = ToastSeverity::Warning,
                                        .placement = ToastPlacement::TopRight,
                                        .duration_sec = 4.0f,
                                        .popup_mode = PopupPresentationMode::OsWindow
                                    });
                                    app.toast_status.set("已弹出系统级 Toast (桌面右上角)");
                                }
                            },
                            Button {
                                .text = "桌面底部居中 (成功)",
                                .variant = ButtonVariant::Standard,
                                .on_click = [&app]() {
                                    Toast::show(ToastDesc{
                                        .title = "桌面底部居中",
                                        .message = "多条通知自动堆叠，底层消失后上层平滑回落。",
                                        .severity = ToastSeverity::Success,
                                        .placement = ToastPlacement::BottomCenter,
                                        .duration_sec = 4.0f,
                                        .popup_mode = PopupPresentationMode::OsWindow
                                    });
                                    app.toast_status.set("已弹出系统级 Toast (桌面底部居中)");
                                }
                            }
                        }
                    }
                }
            })
        }
    });
}

} // namespace gallery::pages
