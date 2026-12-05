#include "../gallery_pages.hpp"
#include <cstdio>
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

// ==================== TextBlock ====================
WidgetPtr build_text_block_page(GalleryApp& app) {
    // 1. 可选中复制与右键菜单
    auto selectable = std::make_shared<Property<bool>>(true);
    auto sel_output = std::make_shared<Property<std::string>>(
        "输出：拖选下方文本、双击选词或三击选行；按 Ctrl+C / 右键菜单即可复制");

    // 2. 字体排印与装饰属性
    auto font_sz      = std::make_shared<Property<float>>(14.5f);
    auto is_bold      = std::make_shared<Property<bool>>(false);
    auto is_italic    = std::make_shared<Property<bool>>(false);
    auto is_underline = std::make_shared<Property<bool>>(false);
    auto is_strike    = std::make_shared<Property<bool>>(false);
    auto use_accent   = std::make_shared<Property<bool>>(false);
    auto typo_output  = std::make_shared<Property<std::string>>("输出：14.5 px | Regular | 主题主色");

    auto refresh_typo_output = [=]() {
        char buf[160];
        std::snprintf(buf, sizeof(buf), "输出：%.1f px | %s%s%s%s",
                      font_sz->get(),
                      is_bold->get() ? "Bold " : "Regular ",
                      is_italic->get() ? "Italic " : "",
                      is_underline->get() ? "Underline " : "",
                      is_strike->get() ? "Strike" : "");
        typo_output->set(buf);
    };

    // 3. 溢出策略与最大行数 / 水平对齐
    auto overflow_idx = std::make_shared<Property<int>>(0);
    auto overflow_val = std::make_shared<Property<TextOverflow>>(TextOverflow::Wrap);
    auto max_lines_idx = std::make_shared<Property<int>>(0);
    auto max_lines_val = std::make_shared<Property<uint32_t>>(0);
    auto align_idx    = std::make_shared<Property<int>>(0);
    auto align_val    = std::make_shared<Property<TextAlignment>>(TextAlignment::Left);
    auto wrap_output  = std::make_shared<Property<std::string>>("输出：Wrap 自动折行 | MaxLines=0 (不限) | Left");

    auto refresh_wrap_output = [=]() {
        static constexpr const char* kOvNames[3] = {"Wrap 自动折行", "Ellipsis 省略号", "Clip 裁剪"};
        static constexpr const char* kAlNames[3] = {"Left", "Center", "Right"};
        const uint32_t ml = max_lines_val->get();
        wrap_output->set(
            std::string("输出：") + kOvNames[overflow_idx->get()] +
            " | MaxLines=" + std::to_string(ml) + (ml == 0 ? " (不限)" : "") +
            " | " + kAlNames[align_idx->get()]);
    };

    return app.make_scroll_page(VStack {
        page_header(app, "TextBlock",
                    "WinUI 3 标准轻量化文本显示与选区复制控件（无富文本开销）：支持字体、字号、字重、斜体、下划线、删除线、语义配色、多行折行、省略号截断，以及鼠标拖拽/双击/三击选区、Ctrl+C 与右键复制菜单。"),

        // 1. 可选中复制与事件响应
        ControlExample {
            .title = "可选中复制的 TextBlock (IsTextSelectionEnabled / Ctrl+C / 右键菜单)",
            .content = Box(
                TextBlock("KerneTile TextBlock 示例：鼠标左键拖拽可精确划选任意 UTF-8 中英文字符，双击选中单词或标识符，三击选中整行；按 Ctrl+A 全选、Ctrl+C 或右键菜单一键复制到系统剪贴板。")
                    .font_size(13.5f)
                    .line_height(21.0f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_is_text_selection_enabled, selectable)
                    .on_selection_changed([sel_output](const std::string& s) {
                        if (s.empty()) {
                            sel_output->set("输出：已清除选区");
                        } else {
                            sel_output->set("输出：当前已选中 (" + std::to_string(s.size()) + " bytes): " + s);
                        }
                    })
            )
            .padding(12.0f, 14.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.10f}, 1.0f)
            .corner_radius(6.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, sel_output)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("启用文本选中与复制 (is_text_selection_enabled)").bind_two_way(selectable),
            .stacked_layout = true,
            .source_code = R"ktui(TextBlock("鼠标左键拖拽可划选文本，双击选词，三击选行，按 Ctrl+C 或右键复制。")
    .font_size(13.5f)
    .line_height(21.0f)
    .overflow(TextOverflow::Wrap)
    .is_text_selection_enabled(true)
    .on_selection_changed([](const std::string& selected) {
        // 响应选区文本变化
    });)ktui"
        },

        // 2. 字体样式与文本装饰
        ControlExample {
            .title = "字体排印与文本装饰 (FontSize / Bold / Italic / Underline / Strikethrough / Color)",
            .content = TextBlock("Fluent 2 Typography — C++20 声明式桌面界面与跨平台渲染文本。")
                .font_size(14.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_font_size, font_sz)
                .bind(&RenderTextBlock::set_bold, is_bold)
                .bind(&RenderTextBlock::set_italic, is_italic)
                .bind(&RenderTextBlock::set_underline, is_underline)
                .bind(&RenderTextBlock::set_strikethrough, is_strike)
                .bind(use_accent, [](RenderTextBlock& tb, bool accent) {
                    tb.set_role(accent ? TextRole::Accent : TextRole::Primary);
                }),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, typo_output)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    Text("字号").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    Slider(14.5f)
                        .min_value(11.0f)
                        .max_value(22.0f)
                        .width(120.0f)
                        .step(0.5f)
                        .bind_two_way(font_sz)
                        .on_change([refresh_typo_output](float) { refresh_typo_output(); })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                Wrap {
                    Checkbox("粗体 Bold")
                        .bind_two_way(is_bold)
                        .on_change([refresh_typo_output](bool) { refresh_typo_output(); }),
                    Checkbox("斜体 Italic")
                        .bind_two_way(is_italic)
                        .on_change([refresh_typo_output](bool) { refresh_typo_output(); }),
                    Checkbox("下划线 Underline")
                        .bind_two_way(is_underline)
                        .on_change([refresh_typo_output](bool) { refresh_typo_output(); }),
                    Checkbox("删除线 Strikethrough")
                        .bind_two_way(is_strike)
                        .on_change([refresh_typo_output](bool) { refresh_typo_output(); }),
                    Checkbox("强调色 Accent")
                        .bind_two_way(use_accent)
                        .on_change([refresh_typo_output](bool) { refresh_typo_output(); })
                }
                .spacing(12.0f)
                .run_spacing(6.0f)
            }
            .align_items(AlignItems::Stretch)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"ktui(TextBlock("Fluent 2 Typography — C++20 声明式桌面界面文本。")
    .font_size(14.5f)
    .bold(true)
    .italic(false)
    .underline(true)
    .strikethrough(false)
    .role(TextRole::Accent)
    .overflow(TextOverflow::Wrap)
    .is_text_selection_enabled(true);)ktui"
        },

        // 3. 溢出截断、最大行数与对齐
        ControlExample {
            .title = "溢出策略 (TextOverflow)、MaxLines 与水平对齐 (TextAlignment)",
            .content = Box(
                TextBlock("第一行：KerneTile 支持单行或多行文本在有界容器内自动折行（UAX #14 英文按词与中文标点避头尾）、单行或限制 MaxLines 末尾追加 UTF-8 安全省略号 (...)，以及直接硬裁剪。\n第二行：即使存在换行符与长段落，依然保持精准选区命中测试。")
                    .font_size(13.0f)
                    .overflow(TextOverflow::Wrap)
                    .is_text_selection_enabled(true)
                    .bind(&RenderTextBlock::set_overflow, overflow_val)
                    .bind(&RenderTextBlock::set_max_lines, max_lines_val)
                    .bind(&RenderTextBlock::set_text_alignment, align_val)
            )
            .width(340.0f)
            .padding(10.0f, 12.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.10f}, 1.0f)
            .corner_radius(6.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, wrap_output)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                HStack {
                    Text("溢出").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"Wrap", "Ellipsis", "Clip"}
                        .bind_two_way(overflow_idx)
                        .on_change([overflow_val, refresh_wrap_output](int idx) {
                            static constexpr TextOverflow kOvs[3] = {
                                TextOverflow::Wrap, TextOverflow::Ellipsis, TextOverflow::Clip
                            };
                            overflow_val->set(kOvs[std::clamp(idx, 0, 2)]);
                            refresh_wrap_output();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                HStack {
                    Text("行数").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"不限", "1 行", "2 行"}
                        .bind_two_way(max_lines_idx)
                        .on_change([max_lines_val, refresh_wrap_output](int idx) {
                            static constexpr uint32_t kMls[3] = {0, 1, 2};
                            max_lines_val->set(kMls[std::clamp(idx, 0, 2)]);
                            refresh_wrap_output();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f),
                HStack {
                    Text("对齐").font_size(12.0f).bind(&RenderText::set_color, app.muted_text),
                    SegmentedControl {"左对齐", "居中", "右对齐"}
                        .bind_two_way(align_idx)
                        .on_change([align_val, refresh_wrap_output](int idx) {
                            static constexpr TextAlignment kAls[3] = {
                                TextAlignment::Left, TextAlignment::Center, TextAlignment::Right
                            };
                            align_val->set(kAls[std::clamp(idx, 0, 2)]);
                            refresh_wrap_output();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .source_code = R"ktui(Box(
    TextBlock("第一行文本内容...\n第二行文本内容...")
        .font_size(13.0f)
        .overflow(TextOverflow::Wrap)
        .max_lines(2)
        .text_alignment(TextAlignment::Left)
        .is_text_selection_enabled(true)
)
.width(340.0f)
.padding(10.0f, 12.0f);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
