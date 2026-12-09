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

// ==================== Pivot ====================
WidgetPtr build_pivot_page(GalleryApp& app) {
    auto pivot_idx = std::make_shared<Property<int>>(0);
    auto pivot_status = std::make_shared<Property<std::string>>(
        "输出：当前选中页签 #0（全部邮件）");

    auto compact_idx = std::make_shared<Property<int>>(0);
    auto compact_status = std::make_shared<Property<std::string>>(
        "输出：等宽模式当前页 #0（概览）");

    return app.make_scroll_page(VStack {
        page_header(app, "枢轴页签 (Pivot)",
                    "WinUI 3 原生 Pivot 导航控件：无底块透明页签标题、明暗对比与字重区分、底部 3px 圆角主题色滑动指示条，支持方向键切换与横向滑动手势。"),

        ControlExample {
            .title = "标准 WinUI 3 Pivot（带动态内容区与底部分割线）",
            .content = Pivot {
                PivotItem("全部邮件"),
                PivotItem("未读"),
                PivotItem("已标记"),
                PivotItem("草稿箱"),
                PivotItem("已禁用").disabled(true)
            }
            .selected_index(0)
            .show_divider(true)
            .height(200.0f)
            .bind_two_way(*pivot_idx)
            .on_change([pivot_status](int idx) {
                static constexpr const char* kNames[] = {"全部邮件", "未读", "已标记", "草稿箱", "已禁用"};
                const char* name = (idx >= 0 && idx < 5) ? kNames[idx] : "";
                pivot_status->set("输出：当前选中页签 #" + std::to_string(idx) + "（" + name + "）");
            })
            .content_builder([&app](int idx) -> WidgetPtr {
                static constexpr const char* kTitles[] = {
                    "全部邮件 (24)", "未读邮件 (5)", "已标记的重要邮件 (2)", "草稿箱 (1)"
                };
                static constexpr const char* kDescs[] = {
                    "显示收件箱中的所有往来消息，可按时间、发件人或附件快速筛选。",
                    "仅展示尚未阅读的新邮件，点击顶部页签可体验 WinUI 3 指示条平滑滑动。",
                    "集中查看已加星标或待跟进的关键事项。",
                    "自动保存的未发送草稿将保留在此列表中。"
                };
                int safe = (idx >= 0 && idx < 4) ? idx : 0;
                return Box {
                    VStack {
                        Label(kTitles[safe]).variant(LabelVariant::Subtitle),
                        TextBlock(kDescs[safe])
                            .font_size(13.0f)
                            .overflow(TextOverflow::Wrap)
                            .bind(&RenderTextBlock::set_color, app.muted_text)
                    }
                    .align_items(AlignItems::Stretch)
                    .spacing(8.0f)
                }.padding(16.0f, 12.0f);
            }),
            .output = TextBlock(pivot_status->get())
                .font_size(12.0f)
                .bind(&RenderTextBlock::set_text, *pivot_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code =
                "Pivot {\n"
                "    PivotItem(\"全部邮件\"), PivotItem(\"未读\"),\n"
                "    PivotItem(\"已标记\"), PivotItem(\"草稿箱\")\n"
                "}\n"
                ".show_divider(true)\n"
                ".content_builder([](int idx) { return build_tab(idx); });"
        },

        ControlExample {
            .title = "等宽紧凑 Pivot（适合面板 / 侧边栏分栏）",
            .content = Pivot {
                PivotItem("概览"),
                PivotItem("性能"),
                PivotItem("历史")
            }
            .font_size(15.0f)
            .equal_width(true)
            .show_divider(true)
            .width(360.0f)
            .bind_two_way(*compact_idx)
            .on_change([compact_status](int idx) {
                static constexpr const char* kNames[] = {"概览", "性能", "历史"};
                const char* name = (idx >= 0 && idx < 3) ? kNames[idx] : "";
                compact_status->set("输出：等宽模式当前页 #" + std::to_string(idx) + "（" + name + "）");
            }),
            .output = TextBlock(compact_status->get())
                .font_size(12.0f)
                .bind(&RenderTextBlock::set_text, *compact_status)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code =
                "Pivot { PivotItem(\"概览\"), PivotItem(\"性能\"), PivotItem(\"历史\") }\n"
                "    .font_size(15.0f)\n"
                "    .equal_width(true)\n"
                "    .show_divider(true);"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(16.0f));
}

} // namespace gallery::pages
