#include "../gallery_pages.hpp"
#include <algorithm>
#include <cstdio>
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

// ==================== NumberBox ====================
WidgetPtr build_number_box_page(GalleryApp& app) {
    State<int> spin_idx{0};
    State<NumberBoxSpinButtonPlacementMode> spin_mode{NumberBoxSpinButtonPlacementMode::Inline};
    State<bool> accepts_expr{true};
    State<bool> is_disabled{false};

    auto update_status = [&app](double int_v, double float_v) {
        char buf[160];
        std::snprintf(buf, sizeof(buf),
                      "输出：整数 = %.0f | 浮点 = %.2f（支持方向键、PageUp/Down、滚轮及 12+8*2 表达式）",
                      int_v, float_v);
        app.number_status.set(buf);
    };

    return app.make_scroll_page(VStack {
        page_header(app, "NumberBox",
                    "WinUI 3 数值输入框：支持 Inline / Compact / Hidden 三种步进按钮布局、方向键与滚轮微调、边界钳制及四则运算表达式自动求值。"),

        // 1. 交互式步进模式切换与表达式求值
        ControlExample {
            .title = "交互式步进模式、表达式求值与双向绑定",
            .content = NumberBox()
                .range(0.0, 500.0)
                .small_change(1.0)
                .large_change(10.0)
                .precision(0)
                .accepts_expression(true)
                .spin_button_placement(NumberBoxSpinButtonPlacementMode::Inline)
                .header("整数 [0..500] (可输入 12+8*2 按 Enter 求值)")
                .width(260.0f)
                .on_change([&app, update_status](double v) {
                    update_status(v, app.number_float_val.get());
                })
                .bind_two_way(app.number_int_val)
                .bind(&RenderNumberBox::set_spin_button_placement, spin_mode)
                .bind(&RenderNumberBox::set_accepts_expression, accepts_expr)
                .bind(&RenderNumberBox::set_disabled, is_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.number_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    Text("步进按钮").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"Inline", "Compact", "Hidden"}
                        .bind_two_way(spin_idx)
                        .on_change([spin_mode](int idx) {
                            static constexpr NumberBoxSpinButtonPlacementMode kModes[3] = {
                                NumberBoxSpinButtonPlacementMode::Inline,
                                NumberBoxSpinButtonPlacementMode::Compact,
                                NumberBoxSpinButtonPlacementMode::Hidden
                            };
                            spin_mode.set(kModes[std::clamp(idx, 0, 2)]);
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                ToggleSwitch().label("支持表达式求值 (accepts_expression)").bind_two_way(accepts_expr),
                ToggleSwitch().label("禁用输入 (disabled)").bind_two_way(is_disabled),
                Wrap {
                    Button("+10")
                        .on_click([&app, update_status]() {
                            double next = std::min(500.0, app.number_int_val.get() + 10.0);
                            app.number_int_val.set(next);
                            update_status(next, app.number_float_val.get());
                        }),
                    Button("重置为 42")
                        .on_click([&app, update_status]() {
                            app.number_int_val.set(42.0);
                            update_status(42.0, app.number_float_val.get());
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .source_code = R"ktui(State<NumberBoxSpinButtonPlacementMode> spin_mode{NumberBoxSpinButtonPlacementMode::Inline};
State<bool> accepts_expr{true};

NumberBox()
    .range(0.0, 500.0)
    .small_change(1.0)
    .large_change(10.0)
    .precision(0)
    .accepts_expression(true)
    .spin_button_placement(NumberBoxSpinButtonPlacementMode::Inline)
    .header("整数 [0..500] (可输入 12+8*2 按 Enter 求值)")
    .width(260.0f)
    .bind_two_way(number_int_val)
    .bind(&RenderNumberBox::set_spin_button_placement, spin_mode)
    .bind(&RenderNumberBox::set_accepts_expression, accepts_expr);)ktui"
        },

        // 2. 浮点高精度与 Compact/Hidden 对比
        ControlExample {
            .title = "浮点步进 (Compact 悬停显示) 与纯数值框 (Hidden)",
            .content = Wrap {
                NumberBox()
                    .range(-100.0, 100.0)
                    .small_change(0.25)
                    .large_change(2.0)
                    .precision(2)
                    .accepts_expression(true)
                    .spin_button_placement(NumberBoxSpinButtonPlacementMode::Compact)
                    .header("浮点步进 (Compact 悬停展开)")
                    .width(230.0f)
                    .on_change([&app, update_status](double v) {
                        update_status(app.number_int_val.get(), v);
                    })
                    .bind_two_way(app.number_float_val),
                NumberBox(1024.0)
                    .range(0.0, 65535.0)
                    .precision(0)
                    .spin_button_placement(NumberBoxSpinButtonPlacementMode::Hidden)
                    .header("无步进按钮 (Hidden)")
                    .width(200.0f)
            }
            .spacing(16.0f)
            .run_spacing(12.0f),
            .source_code = R"ktui(Wrap {
    NumberBox()
        .range(-100.0, 100.0)
        .small_change(0.25)
        .large_change(2.0)
        .precision(2)
        .accepts_expression(true)
        .spin_button_placement(NumberBoxSpinButtonPlacementMode::Compact)
        .header("浮点步进 (Compact 悬停展开)")
        .width(230.0f)
        .bind_two_way(number_float_val),
    NumberBox(1024.0)
        .range(0.0, 65535.0)
        .precision(0)
        .spin_button_placement(NumberBoxSpinButtonPlacementMode::Hidden)
        .header("无步进按钮 (Hidden)")
        .width(200.0f)
}
.spacing(16.0f)
.run_spacing(12.0f);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
