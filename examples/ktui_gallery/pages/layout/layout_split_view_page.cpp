#include "../gallery_pages.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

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

WidgetPtr make_demo_tile(const std::string& label, Color bg, float w = -1.0f, float h = 42.0f) {
    return Box(
        Text(label)
            .font_size(12.5f)
            .color(Color::white())
            .font_weight(FontWeight::Medium)
    )
    .size(w, h)
    .background_color(bg)
    .border(Color{1.0f, 1.0f, 1.0f, 0.16f}, 1.0f)
    .corner_radius(6.0f)
    .padding(6.0f, 12.0f)
    .alignment(Alignment::center());
}

const Color kBlue   {0.00f, 0.47f, 0.84f, 0.88f};
const Color kTeal   {0.06f, 0.60f, 0.56f, 0.88f};
const Color kPurple {0.48f, 0.36f, 0.86f, 0.88f};
const Color kAmber  {0.82f, 0.52f, 0.10f, 0.88f};

} // namespace

// ==================== SplitView 可拖拽分隔面板 ====================
WidgetPtr build_layout_split_view_page(GalleryApp& app) {
    auto outer_vertical = std::make_shared<Property<bool>>(false);
    auto split_output   = std::make_shared<Property<std::string>>(
        app.layout_split_label.get().empty()
            ? "输出：拖拽分割条调整比例，双击把手快速恢复默认比例"
            : "输出：" + app.layout_split_label.get());

    auto vert_ratio  = std::make_shared<Property<float>>(0.50f);
    auto vert_status = std::make_shared<Property<std::string>>("输出：上下分栏比例 50% / 50%");

    return app.make_scroll_page(VStack {
        page_header(app, "可拖拽分隔面板 (SplitView)",
                    "支持水平与垂直双栏自由嵌套、悬停高亮 Fluent 把手、ResizeEW / ResizeNS 光标自动切换、最小尺寸保护与双击重置。"),

        ControlExample {
            .title = "嵌套三区工作台（左栏 + 右侧上下嵌套）",
            .content = Box(
                SplitView(
                    make_demo_tile("左侧导航 / 文件树", kPurple, -1.0f, -1.0f),
                    SplitView(
                        make_demo_tile("主视图 / 代码编辑器", kBlue, -1.0f, -1.0f),
                        make_demo_tile("底部控制台 / 调试输出", kTeal, -1.0f, -1.0f)
                    )
                    .vertical(true)
                    .ratio(0.62f)
                    .min_first(72.0f)
                    .min_second(64.0f)
                )
                .vertical(false)
                .ratio(app.layout_split_ratio.get())
                .min_first(110.0f)
                .min_second(180.0f)
                .on_ratio_changed([&app, split_output](float r) {
                    const int p1 = static_cast<int>(std::lround(r * 100.0f));
                    const std::string msg = "当前分割比例: " + std::to_string(p1) + "% / " + std::to_string(100 - p1) + "%";
                    app.layout_split_label.set(msg);
                    split_output->set("输出：" + msg);
                })
                .bind_two_way(app.layout_split_ratio)
                .bind(&RenderSplitView::set_vertical, outer_vertical)
            )
            .height(320.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.10f}, 1.0f)
            .corner_radius(6.0f)
            .padding(6.0f, 6.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, split_output)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Checkbox("外层改为上下分栏").bind_two_way(outer_vertical),
                Button("重置 30%")
                    .size(ButtonSize::Compact)
                    .on_click([&app, split_output]() {
                        app.layout_split_ratio.set(0.30f);
                        app.layout_split_label.set("当前分割比例: 30% / 70%");
                        split_output->set("输出：已重置为 30% / 70%");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(12.0f),
            .stacked_layout = true,
            .source_code = R"(Box(
    SplitView(
        Box(Text("左侧导航 / 文件树").color(Color::white())).background_color(kPurple).corner_radius(6.0f).alignment(Alignment::center()),
        SplitView(
            Box(Text("主视图 / 代码编辑器").color(Color::white())).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()),
            Box(Text("底部控制台 / 调试输出").color(Color::white())).background_color(kTeal).corner_radius(6.0f).alignment(Alignment::center())
        )
        .vertical(true)
        .ratio(0.62f)
        .min_first(72.0f)
        .min_second(64.0f)
    )
    .vertical(false)
    .ratio(app.layout_split_ratio.get())
    .min_first(110.0f)
    .min_second(180.0f)
    .on_ratio_changed([&app, split_output](float r) {
        const int p1 = static_cast<int>(std::lround(r * 100.0f));
        const std::string msg = "当前分割比例: " + std::to_string(p1) + "% / " + std::to_string(100 - p1) + "%";
        app.layout_split_label.set(msg);
        split_output->set("输出：" + msg);
    })
    .bind_two_way(app.layout_split_ratio)
    .bind(&RenderSplitView::set_vertical, outer_vertical)
)
.height(320.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(6.0f))"
        },

        ControlExample {
            .title = "垂直双栏对比（带最小保护与比例快捷预设）",
            .content = Box(
                SplitView(
                    make_demo_tile("上方编辑区", kBlue, -1.0f, -1.0f),
                    make_demo_tile("下方预览区", kAmber, -1.0f, -1.0f)
                )
                .vertical(true)
                .ratio(0.50f)
                .min_first(56.0f)
                .min_second(56.0f)
                .on_ratio_changed([vert_status](float r) {
                    const int p1 = static_cast<int>(std::lround(r * 100.0f));
                    vert_status->set("输出：上下分栏比例 " + std::to_string(p1) + "% / " + std::to_string(100 - p1) + "%");
                })
                .bind_two_way(vert_ratio)
            )
            .height(210.0f)
            .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
            .border(Color{1.0f, 1.0f, 1.0f, 0.10f}, 1.0f)
            .corner_radius(6.0f)
            .padding(6.0f, 6.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, vert_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = HStack {
                Button("35%")
                    .size(ButtonSize::Compact)
                    .on_click([vert_ratio, vert_status]() {
                        vert_ratio->set(0.35f);
                        vert_status->set("输出：上下分栏比例 35% / 65%");
                    }),
                Button("50%")
                    .size(ButtonSize::Compact)
                    .on_click([vert_ratio, vert_status]() {
                        vert_ratio->set(0.50f);
                        vert_status->set("输出：上下分栏比例 50% / 50%");
                    }),
                Button("70%")
                    .size(ButtonSize::Compact)
                    .on_click([vert_ratio, vert_status]() {
                        vert_ratio->set(0.70f);
                        vert_status->set("输出：上下分栏比例 70% / 30%");
                    })
            }
            .align_items(AlignItems::Center)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(Box(
    SplitView(
        Box(Text("上方编辑区").color(Color::white())).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()),
        Box(Text("下方预览区").color(Color::white())).background_color(kAmber).corner_radius(6.0f).alignment(Alignment::center())
    )
    .vertical(true)
    .ratio(0.50f)
    .min_first(56.0f)
    .min_second(56.0f)
    .on_ratio_changed([vert_status](float r) {
        const int p1 = static_cast<int>(std::lround(r * 100.0f));
        vert_status->set("输出：上下分栏比例 " + std::to_string(p1) + "% / " + std::to_string(100 - p1) + "%");
    })
    .bind_two_way(vert_ratio)
)
.height(210.0f)
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(6.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
