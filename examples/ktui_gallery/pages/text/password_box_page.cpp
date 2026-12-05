#include "../gallery_pages.hpp"
#include <algorithm>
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

// ==================== PasswordBox ====================
WidgetPtr build_password_box_page(GalleryApp& app) {
    State<int> reveal_idx{0};
    State<PasswordRevealMode> reveal_mode{PasswordRevealMode::Peek};
    State<bool> is_disabled{false};

    return app.make_scroll_page(VStack {
        page_header(app, "PasswordBox",
                    "WinUI 3 密码输入框：支持 Peek 按住窥视、Hidden 严格掩码与 Visible 明文模式，并在掩码态下自动禁用剪贴板复制以保障凭据安全。"),

        // 1. 交互式显隐模式切换与 Enter 提交
        ControlExample {
            .title = "交互式显隐模式 (PasswordRevealMode) 与安全提交",
            .content = PasswordBox()
                .placeholder("输入访问密码...")
                .header("访问令牌")
                .reveal_mode(PasswordRevealMode::Peek)
                .width(260.0f)
                .on_change([&app](const std::string& v) {
                    app.password_status.set(
                        "输出：密码长度 " + std::to_string(v.size()) + " 字符（按住右侧眼睛图标可临时窥视）");
                })
                .on_submit([&app](const std::string& v) {
                    app.password_status.set(
                        "输出：已按 Enter 提交校验（共 " + std::to_string(v.size()) + " 字符）");
                })
                .bind_two_way(app.password_val)
                .bind(&RenderPasswordBox::set_reveal_mode, reveal_mode)
                .bind(&RenderPasswordBox::set_disabled, is_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.password_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    Text("显隐模式").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"Peek", "Hidden", "Visible"}
                        .bind_two_way(reveal_idx)
                        .on_change([reveal_mode, &app](int idx) {
                            static constexpr PasswordRevealMode kModes[3] = {
                                PasswordRevealMode::Peek,
                                PasswordRevealMode::Hidden,
                                PasswordRevealMode::Visible
                            };
                            static constexpr const char* kNames[3] = {"Peek (按住窥视)", "Hidden (严格隐藏)", "Visible (明文可见)"};
                            const int c = std::clamp(idx, 0, 2);
                            reveal_mode.set(kModes[c]);
                            app.password_status.set(std::string("输出：切换至 ") + kNames[c]);
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                ToggleSwitch().label("禁用输入 (disabled)").bind_two_way(is_disabled)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .source_code = R"ktui(State<PasswordRevealMode> reveal_mode{PasswordRevealMode::Peek};
State<bool> is_disabled{false};

PasswordBox()
    .placeholder("输入访问密码...")
    .header("访问令牌")
    .reveal_mode(PasswordRevealMode::Peek)
    .width(260.0f)
    .on_change([&](const std::string& v) {
        status.set("密码长度: " + std::to_string(v.size()));
    })
    .on_submit([&](const std::string& v) {
        status.set("已提交校验 (" + std::to_string(v.size()) + " 字符)");
    })
    .bind_two_way(password_val)
    .bind(&RenderPasswordBox::set_reveal_mode, reveal_mode)
    .bind(&RenderPasswordBox::set_disabled, is_disabled);)ktui"
        },

        // 2. 三种模式与最大长度对比
        ControlExample {
            .title = "模式与长度限制对比 (Hidden / Visible / MaxLength=8)",
            .content = Wrap {
                PasswordBox("Secret123")
                    .header("严格隐藏 (Hidden)")
                    .reveal_mode(PasswordRevealMode::Hidden)
                    .width(210.0f),
                PasswordBox("VisibleKey")
                    .header("明文可见 (Visible)")
                    .reveal_mode(PasswordRevealMode::Visible)
                    .width(210.0f),
                PasswordBox("20261205")
                    .header("8 位 PIN 限长 (max_length=8)")
                    .reveal_mode(PasswordRevealMode::Peek)
                    .max_length(8)
                    .width(210.0f)
            }
            .spacing(14.0f)
            .run_spacing(12.0f),
            .source_code = R"ktui(Wrap {
    PasswordBox("Secret123")
        .header("严格隐藏 (Hidden)")
        .reveal_mode(PasswordRevealMode::Hidden)
        .width(210.0f),
    PasswordBox("VisibleKey")
        .header("明文可见 (Visible)")
        .reveal_mode(PasswordRevealMode::Visible)
        .width(210.0f),
    PasswordBox("20261205")
        .header("8 位 PIN 限长 (max_length=8)")
        .reveal_mode(PasswordRevealMode::Peek)
        .max_length(8)
        .width(210.0f)
}
.spacing(14.0f)
.run_spacing(12.0f);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
