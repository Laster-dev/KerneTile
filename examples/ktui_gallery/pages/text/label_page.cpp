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

// ==================== Label ====================
WidgetPtr build_label_page(GalleryApp& app) {
    static constexpr const char* kTagSvg =
        "M12 2.25c.3 0 .59.07.86.2l6.5 3.1c.54.26.89.8.89 1.4v4.73c0 4.65-3.07 8.79-7.53 10.12a2.5 2.5 0 0 1-1.44 0C6.82 20.47 3.75 16.33 3.75 11.68V6.95c0-.6.35-1.14.89-1.4l6.5-3.1c.27-.13.56-.2.86-.2Z";

    // 1. 交互式语义变体、胶囊与修饰属性状态
    State<int> variant_idx{0};
    State<LabelVariant> variant_val{LabelVariant::Body};
    State<bool> is_pill{false};
    State<bool> is_required{true};
    State<bool> is_bold{false};
    State<bool> is_italic{false};
    State<bool> is_underline{false};
    State<bool> is_strike{false};
    State<bool> is_disabled{false};
    State<std::string> preview_output{"输出：Variant=Body | Required=开启 | Pill=关闭"};

    auto refresh_preview = [=]() {
        static constexpr const char* kVarNames[6] = {"Body", "Caption", "Subtitle", "Title", "Accent", "Success/Warn/Err"};
        const int idx = std::clamp(variant_idx.get(), 0, 5);
        std::string out = std::string("输出：Variant=") + kVarNames[idx];
        out += is_pill.get() ? " | Pill=开启" : " | Pill=关闭";
        if (is_required.get()) out += " | Required(*)";
        if (is_bold.get()) out += " | Bold";
        if (is_italic.get()) out += " | Italic";
        if (is_underline.get()) out += " | Underline";
        if (is_strike.get()) out += " | Strike";
        if (is_disabled.get()) out += " | Disabled";
        preview_output.set(std::move(out));
    };

    return app.make_scroll_page(VStack {
        page_header(app, "Label",
                    "WinUI 3 / Fluent 2 语义表单标签与状态徽标控件：支持字重、斜体、下划线、删除线、必填星号 (*)、前置 SVG 图标、语义颜色以及 Pill 胶囊形态。"),

        // 1. 交互式语义与修饰控制
        ControlExample {
            .title = "交互式语义变体、必填标记与文本装饰",
            .content = Label("KerneTile Fluent 2 表单字段标签")
                .variant(LabelVariant::Body)
                .required(true)
                .svg_path(kTagSvg)
                .bind(&RenderLabel::set_variant, variant_val)
                .bind(&RenderLabel::set_pill, is_pill)
                .bind(&RenderLabel::set_required, is_required)
                .bind(&RenderLabel::set_bold, is_bold)
                .bind(&RenderLabel::set_italic, is_italic)
                .bind(&RenderLabel::set_underline, is_underline)
                .bind(&RenderLabel::set_strikethrough, is_strike)
                .bind(&RenderLabel::set_disabled, is_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, preview_output)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    Text("语义变体").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"Body", "Accent", "Success", "Warning", "Error"}
                        .bind_two_way(variant_idx)
                        .on_change([variant_val, refresh_preview](int idx) {
                            static constexpr LabelVariant kVars[5] = {
                                LabelVariant::Body, LabelVariant::Accent,
                                LabelVariant::Success, LabelVariant::Warning, LabelVariant::Error
                            };
                            variant_val.set(kVars[std::clamp(idx, 0, 4)]);
                            refresh_preview();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                Wrap {
                    ToggleSwitch().label("胶囊 (pill)").bind_two_way(is_pill)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("必填 (*)").bind_two_way(is_required)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("粗体").bind_two_way(is_bold)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("斜体").bind_two_way(is_italic)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("下划线").bind_two_way(is_underline)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("删除线").bind_two_way(is_strike)
                        .on_change([refresh_preview](bool) { refresh_preview(); }),
                    ToggleSwitch().label("禁用").bind_two_way(is_disabled)
                        .on_change([refresh_preview](bool) { refresh_preview(); })
                }
                .spacing(12.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .stacked_layout = true,
            .source_code = R"ktui(State<LabelVariant> variant{LabelVariant::Body};
State<bool> pill{false};
State<bool> required{true};

Label("KerneTile Fluent 2 表单字段标签")
    .variant(LabelVariant::Body)
    .required(true)
    .svg_path(kTagSvg)
    .bind(&RenderLabel::set_variant, variant)
    .bind(&RenderLabel::set_pill, pill)
    .bind(&RenderLabel::set_required, required);)ktui"
        },

        // 2. 字重与文本装饰组合
        ControlExample {
            .title = "字重阶梯、价格对比与复合装饰 (Light / Bold / Italic / Underline / Strike)",
            .content = VStack {
                Wrap {
                    Label("细体 Light (300)").font_weight(FontWeight::Light),
                    Label("常规 Regular (400)").font_weight(FontWeight::Regular),
                    Label("半粗 SemiBold (600)").font_weight(FontWeight::SemiBold),
                    Label("粗体 Bold (700)").bold(true)
                }
                .spacing(16.0f)
                .run_spacing(8.0f),
                Wrap {
                    Label("斜体 Italic 文本").italic(true),
                    Label("粗斜体 Bold + Italic").bold(true).italic(true),
                    Label("下划线 Accent Underline").variant(LabelVariant::Accent).underline(true),
                    Label("删除线 Caption Strikethrough").variant(LabelVariant::Caption).strikethrough(true)
                }
                .spacing(16.0f)
                .run_spacing(8.0f),
                Wrap {
                    Label("原价 ¥299.00").variant(LabelVariant::Caption).strikethrough(true),
                    Label("限时特惠 ¥149.00").variant(LabelVariant::Error).bold(true),
                    Label("组合装饰 (粗体+斜体+下划线)").variant(LabelVariant::Success).bold(true).italic(true).underline(true)
                }
                .spacing(16.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(10.0f),
            .source_code = R"ktui(VStack {
    Wrap {
        Label("细体 Light (300)").font_weight(FontWeight::Light),
        Label("常规 Regular (400)").font_weight(FontWeight::Regular),
        Label("半粗 SemiBold (600)").font_weight(FontWeight::SemiBold),
        Label("粗体 Bold (700)").bold(true)
    }
    .spacing(16.0f)
    .run_spacing(8.0f),
    Wrap {
        Label("斜体 Italic 文本").italic(true),
        Label("粗斜体 Bold + Italic").bold(true).italic(true),
        Label("下划线 Accent Underline").variant(LabelVariant::Accent).underline(true),
        Label("删除线 Caption Strikethrough").variant(LabelVariant::Caption).strikethrough(true)
    }
    .spacing(16.0f)
    .run_spacing(8.0f),
    Wrap {
        Label("原价 ¥299.00").variant(LabelVariant::Caption).strikethrough(true),
        Label("限时特惠 ¥149.00").variant(LabelVariant::Error).bold(true),
        Label("组合装饰 (粗体+斜体+下划线)").variant(LabelVariant::Success).bold(true).italic(true).underline(true)
    }
    .spacing(16.0f)
    .run_spacing(8.0f)
}
.spacing(10.0f);)ktui"
        },

        // 3. WinUI 3 字阶与 Pill 胶囊标签
        ControlExample {
            .title = "WinUI 3 语义字阶与 Pill 状态胶囊",
            .content = VStack {
                Label("Display 展示大标题 (26px Bold)").variant(LabelVariant::Title).font_size(26.0f).bold(true),
                Label("Title 标题标签 (20px SemiBold)").variant(LabelVariant::Title),
                Label("Subtitle 副标题标签 (16px SemiBold)").variant(LabelVariant::Subtitle),
                Label("Body 正文标签 (13.5px Regular)").variant(LabelVariant::Body),
                Label("Caption 辅助说明标签 (12px)").variant(LabelVariant::Caption),
                Wrap {
                    Label("默认胶囊").variant(LabelVariant::Body).pill(true),
                    Label("强调 Accent").variant(LabelVariant::Accent).pill(true).svg_path(kTagSvg),
                    Label("已就绪 Success").variant(LabelVariant::Success).pill(true),
                    Label("高刷新 Warning").variant(LabelVariant::Warning).pill(true),
                    Label("异常 Error").variant(LabelVariant::Error).pill(true),
                    Label("只读禁用").variant(LabelVariant::Body).disabled(true)
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .source_code = R"ktui(VStack {
    Label("Display 展示大标题 (26px Bold)").variant(LabelVariant::Title).font_size(26.0f).bold(true),
    Label("Title 标题标签 (20px SemiBold)").variant(LabelVariant::Title),
    Label("Subtitle 副标题标签 (16px SemiBold)").variant(LabelVariant::Subtitle),
    Label("Body 正文标签 (13.5px Regular)").variant(LabelVariant::Body),
    Label("Caption 辅助说明标签 (12px)").variant(LabelVariant::Caption),
    Wrap {
        Label("默认胶囊").variant(LabelVariant::Body).pill(true),
        Label("强调 Accent").variant(LabelVariant::Accent).pill(true).svg_path(kTagSvg),
        Label("已就绪 Success").variant(LabelVariant::Success).pill(true),
        Label("高刷新 Warning").variant(LabelVariant::Warning).pill(true),
        Label("异常 Error").variant(LabelVariant::Error).pill(true),
        Label("只读禁用").variant(LabelVariant::Body).disabled(true)
    }
    .spacing(8.0f)
    .run_spacing(8.0f)
}
.spacing(8.0f);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
