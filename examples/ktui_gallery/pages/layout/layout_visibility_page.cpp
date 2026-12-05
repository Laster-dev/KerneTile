#include "../gallery_pages.hpp"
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

WidgetPtr make_stage_box(WidgetPtr child, float height = -1.0f) {
    return Box(std::move(child))
        .height(height)
        .background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
        .border(Color{1.0f, 1.0f, 1.0f, 0.09f}, 1.0f)
        .corner_radius(6.0f)
        .padding(10.0f, 10.0f);
}

const Color kBlue   {0.00f, 0.47f, 0.84f, 0.88f};
const Color kPurple {0.48f, 0.36f, 0.86f, 0.88f};
const Color kAmber  {0.82f, 0.52f, 0.10f, 0.88f};
const Color kCoral  {0.84f, 0.30f, 0.36f, 0.88f};
const Color kGreen  {0.16f, 0.62f, 0.34f, 0.88f};

} // namespace

// ==================== Visibility 响应式显隐控制 ====================
WidgetPtr build_layout_visibility_page(GalleryApp& app) {
    auto vis_status = std::make_shared<Property<std::string>>();
    auto sync_vis_status = [&app, vis_status]() {
        vis_status->set(
            std::string("输出：Collapse = ") + (app.layout_vis_collapse.get() ? "可见" : "已折叠不占位") +
            " | Hidden = " + (app.layout_vis_hidden.get() ? "可见" : "已隐藏保留占位"));
    };
    sync_vis_status();

    auto dyn_vis    = std::make_shared<Property<bool>>(true);
    auto dyn_keep   = std::make_shared<Property<bool>>(false);
    auto dyn_status = std::make_shared<Property<std::string>>("输出：可见 (maintain_size = false)");
    auto sync_dyn = [dyn_vis, dyn_keep, dyn_status]() {
        dyn_status->set(
            std::string("输出：") + (dyn_vis->get() ? "可见" : (dyn_keep->get() ? "隐藏保留占位" : "折叠不占空间")) +
            " (maintain_size = " + (dyn_keep->get() ? "true" : "false") + ")");
    };

    return app.make_scroll_page(VStack {
        page_header(app, "响应式显隐控制 (Visibility)",
                    "无需重建控件树，通过绑定 Property<bool> 即可动态切换 Collapse（折叠不占空间）或 Hidden（隐藏绘制与命中但保留原布局占位）。"),

        ControlExample {
            .title = "Collapse 折叠 vs Hidden 保留占位对比",
            .content = make_stage_box(HStack {
                make_demo_tile("固定项 1", kBlue, 96.0f, 40.0f),
                Visibility(make_demo_tile("Collapse 折叠", kCoral, 132.0f, 40.0f))
                    .visible(app.layout_vis_collapse.get())
                    .maintain_size(false)
                    .bind(&RenderVisibility::set_visible, app.layout_vis_collapse),
                Visibility(make_demo_tile("Hidden 占位", kAmber, 128.0f, 40.0f))
                    .visible(app.layout_vis_hidden.get())
                    .maintain_size(true)
                    .bind(&RenderVisibility::set_visible, app.layout_vis_hidden),
                make_demo_tile("固定项 2", kGreen, 96.0f, 40.0f)
            }
            .spacing(8.0f)),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, vis_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Wrap {
                ToggleSwitch("显示 Collapse 项")
                    .on_change([sync_vis_status](bool) { sync_vis_status(); })
                    .bind_two_way(app.layout_vis_collapse),
                ToggleSwitch("显示 Hidden 项")
                    .on_change([sync_vis_status](bool) { sync_vis_status(); })
                    .bind_two_way(app.layout_vis_hidden)
            }
            .spacing(16.0f)
            .run_spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(Box(HStack {
    Box(Text("固定项 1").color(Color::white())).size(96.0f, 40.0f).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()),
    Visibility(
        Box(Text("Collapse 折叠").color(Color::white())).size(132.0f, 40.0f).background_color(kCoral).corner_radius(6.0f).alignment(Alignment::center())
    )
    .visible(app.layout_vis_collapse.get())
    .maintain_size(false)
    .bind(&RenderVisibility::set_visible, app.layout_vis_collapse),
    Visibility(
        Box(Text("Hidden 占位").color(Color::white())).size(128.0f, 40.0f).background_color(kAmber).corner_radius(6.0f).alignment(Alignment::center())
    )
    .visible(app.layout_vis_hidden.get())
    .maintain_size(true)
    .bind(&RenderVisibility::set_visible, app.layout_vis_hidden),
    Box(Text("固定项 2").color(Color::white())).size(96.0f, 40.0f).background_color(kGreen).corner_radius(6.0f).alignment(Alignment::center())
}.spacing(8.0f))
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(10.0f))"
        },

        ControlExample {
            .title = "运行时切换 maintain_size 占位行为",
            .content = make_stage_box(HStack {
                make_demo_tile("前置项", kBlue, 88.0f, 38.0f),
                Visibility(make_demo_tile("受控目标", kPurple, 118.0f, 38.0f))
                    .visible(true)
                    .maintain_size(false)
                    .bind(&RenderVisibility::set_visible, dyn_vis)
                    .bind(&RenderVisibility::set_maintain_size, dyn_keep),
                make_demo_tile("后置项", kGreen, 88.0f, 38.0f)
            }
            .spacing(8.0f)),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, dyn_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = VStack {
                Checkbox("可见 (visible)")
                    .on_change([sync_dyn](bool) { sync_dyn(); })
                    .bind_two_way(dyn_vis),
                Checkbox("隐藏时保留占位 (maintain_size)")
                    .on_change([sync_dyn](bool) { sync_dyn(); })
                    .bind_two_way(dyn_keep)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .stacked_layout = true,
            .source_code = R"(Box(HStack {
    Box(Text("前置项").color(Color::white())).size(88.0f, 38.0f).background_color(kBlue).corner_radius(6.0f).alignment(Alignment::center()),
    Visibility(
        Box(Text("受控目标").color(Color::white())).size(118.0f, 38.0f).background_color(kPurple).corner_radius(6.0f).alignment(Alignment::center())
    )
    .visible(true)
    .maintain_size(false)
    .bind(&RenderVisibility::set_visible, dyn_vis)
    .bind(&RenderVisibility::set_maintain_size, dyn_keep),
    Box(Text("后置项").color(Color::white())).size(88.0f, 38.0f).background_color(kGreen).corner_radius(6.0f).alignment(Alignment::center())
}.spacing(8.0f))
.background_color(Color{0.0f, 0.0f, 0.0f, 0.14f})
.corner_radius(6.0f)
.padding(10.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
