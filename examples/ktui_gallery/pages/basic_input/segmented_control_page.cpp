#include "../gallery_pages.hpp"
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

constexpr const char* kListSvg =
    "M4.75 6a.75.75 0 0 0 0 1.5h14.5a.75.75 0 0 0 0-1.5H4.75Zm0 5.25a.75.75 0 0 0 0 1.5h14.5a.75.75 0 0 0 0-1.5H4.75Zm0 5.25a.75.75 0 0 0 0 1.5h14.5a.75.75 0 0 0 0-1.5H4.75Z";

constexpr const char* kGridSvg =
    "M4.75 3A1.75 1.75 0 0 0 3 4.75v4.5C3 10.22 3.78 11 4.75 11h4.5C10.22 11 11 10.22 11 9.25v-4.5C11 3.78 10.22 3 9.25 3h-4.5Zm10 0A1.75 1.75 0 0 0 13 4.75v4.5c0 .97.78 1.75 1.75 1.75h4.5c.97 0 1.75-.78 1.75-1.75v-4.5C21 3.78 20.22 3 19.25 3h-4.5Zm-10 10A1.75 1.75 0 0 0 3 14.75v4.5C3 20.22 3.78 21 4.75 21h4.5c.97 0 1.75-.78 1.75-1.75v-4.5C11 13.78 10.22 13 9.25 13h-4.5Zm10 0A1.75 1.75 0 0 0 13 14.75v4.5c0 .97.78 1.75 1.75 1.75h4.5c.97 0 1.75-.78 1.75-1.75v-4.5c0-.97-.78-1.75-1.75-1.75h-4.5Z";

constexpr const char* kDetailsSvg =
    "M4.75 4A1.75 1.75 0 0 0 3 5.75v12.5C3 19.22 3.78 20 4.75 20h14.5c.97 0 1.75-.78 1.75-1.75V5.75C21 4.78 20.22 4 19.25 4H4.75ZM4.5 5.75a.25.25 0 0 1 .25-.25h14.5a.25.25 0 0 1 .25.25v2.75h-15V5.75Zm0 4.25h4.5v8.5H4.75a.25.25 0 0 1-.25-.25V10Zm6 0h9v8.25a.25.25 0 0 1-.25.25h-8.75V10Z";

constexpr const char* kAlignLeftSvg =
    "M3.75 5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm0 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H3.75Zm0 4.5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm0 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H3.75Z";

constexpr const char* kAlignCenterSvg =
    "M3.75 5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm3 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H6.75Zm-3 4.5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm3 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H6.75Z";

constexpr const char* kAlignRightSvg =
    "M3.75 5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm6 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H9.75Zm-6 4.5a.75.75 0 0 0 0 1.5h16.5a.75.75 0 0 0 0-1.5H3.75Zm6 4.5a.75.75 0 0 0 0 1.5h10.5a.75.75 0 0 0 0-1.5H9.75Z";

WidgetPtr page_header(GalleryApp& app, const std::string& title, const std::string& subtitle) {
    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 4.0f,
        .children = {
            app.make_page_title(title, 22.0f),
            Text { .text = subtitle, .font_size = 12.5f, .overflow = TextOverflow::Wrap }
                .bind(&RenderText::set_color, app.muted_text)
        }
    };
}

} // namespace

// ==================== SegmentedControl ====================
WidgetPtr build_segmented_control_page(GalleryApp& app) {
    static const char* kModes[] = {"列表", "网格", "详情"};
    static const char* kAligns[] = {"左对齐", "居中对齐", "右对齐"};
    static const char* kRanges[] = {"按日", "按周", "按月", "按年"};

    auto simple_disabled = std::make_shared<Property<bool>>(false);
    auto icon_text_idx = std::make_shared<Property<int>>(0);
    auto icon_text_status = std::make_shared<Property<std::string>>("输出：列表");

    auto align_idx = std::make_shared<Property<int>>(0);
    auto align_status = std::make_shared<Property<std::string>>("输出：左对齐");

    auto fx_idx = std::make_shared<Property<int>>(1);
    auto fx_inset = std::make_shared<Property<bool>>(true);
    auto fx_status = std::make_shared<Property<std::string>>("输出：按周");

    app.seg_status.set(std::string("输出：") + kModes[std::clamp(app.seg_idx.get(), 0, 2)]);

    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 20.0f,
        .children = {
            page_header(app, "分段选择器 (SegmentedControl)",
                        "Fluent 2 分段选择器，内置指数阻尼平滑滑动胶囊、键盘左右切换、图标/纯图标分段、单项与整体禁用态，以及可选凹槽内阴影。"),

            ControlExample {
                .title = "基础文本分段选择器",
                .content = SegmentedControl {
                    .items = {
                        SegmentedItem{ .label = "列表" },
                        SegmentedItem{ .label = "网格" },
                        SegmentedItem{ .label = "详情" }
                    },
                    .width = 270.0f,
                    .on_change = [&app](int idx) {
                        if (idx >= 0 && idx < 3) {
                            app.seg_status.set(std::string("输出：") + kModes[idx]);
                        }
                    }
                }.bind_two_way(app.seg_idx)
                 .bind(&RenderSegmentedControl::set_disabled, simple_disabled),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, app.seg_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .options = Checkbox { .label = "禁用控件" }.bind_two_way(simple_disabled),
                .source_code = R"(SegmentedControl {
    .items = {
        SegmentedItem{ .label = "列表" },
        SegmentedItem{ .label = "网格" },
        SegmentedItem{ .label = "详情" }
    },
    .width = 270.0f,
    .on_change = [](int idx) { /* 切换视图 */ }
}
.bind_two_way(selected_idx)                                // 双向绑定默认主值：selected_index
.bind(&RenderSegmentedControl::set_disabled, is_disabled)  // 显式绑定可用性)"
            },

            ControlExample {
                .title = "图标与文字分段选择器",
                .content = SegmentedControl {
                    .items = {
                        SegmentedItem{ .label = "列表", .svg_path = kListSvg },
                        SegmentedItem{ .label = "网格", .svg_path = kGridSvg },
                        SegmentedItem{ .label = "详情", .svg_path = kDetailsSvg }
                    },
                    .on_change = [icon_text_status](int idx) {
                        if (idx >= 0 && idx < 3) {
                            icon_text_status->set(std::string("输出：") + kModes[idx]);
                        }
                    }
                }.bind_two_way(icon_text_idx),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, icon_text_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(SegmentedControl {
    .items = {
        SegmentedItem{ .label = "列表", .svg_path = kListSvg },
        SegmentedItem{ .label = "网格", .svg_path = kGridSvg },
        SegmentedItem{ .label = "详情", .svg_path = kDetailsSvg }
    },
    .on_change = [](int idx) { /* 切换视图 */ }
})"
            },

            ControlExample {
                .title = "纯图标分段选择器",
                .content = SegmentedControl {
                    .items = {
                        SegmentedItem{ .label = "", .svg_path = kAlignLeftSvg },
                        SegmentedItem{ .label = "", .svg_path = kAlignCenterSvg },
                        SegmentedItem{ .label = "", .svg_path = kAlignRightSvg }
                    },
                    .on_change = [align_status](int idx) {
                        if (idx >= 0 && idx < 3) {
                            align_status->set(std::string("输出：") + kAligns[idx]);
                        }
                    }
                }.bind_two_way(align_idx),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, align_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(SegmentedControl {
    .items = {
        SegmentedItem{ .label = "", .svg_path = kAlignLeftSvg },
        SegmentedItem{ .label = "", .svg_path = kAlignCenterSvg },
        SegmentedItem{ .label = "", .svg_path = kAlignRightSvg }
    }
})"
            },

            ControlExample {
                .title = "凹槽内阴影样式",
                .content = SegmentedControl {
                    .items = {
                        SegmentedItem{ .label = "按日" },
                        SegmentedItem{ .label = "按周" },
                        SegmentedItem{ .label = "按月" },
                        SegmentedItem{ .label = "按年" }
                    },
                    .selected_index = 1,
                    .width = 300.0f,
                    .inset_shadow = true,
                    .on_change = [fx_status](int idx) {
                        if (idx >= 0 && idx < 4) {
                            fx_status->set(std::string("输出：") + kRanges[idx]);
                        }
                    }
                }.bind_two_way(fx_idx)
                 .bind(&RenderSegmentedControl::set_inset_shadow, fx_inset),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, fx_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .options = Checkbox { .label = "启用凹槽内阴影" }.bind_two_way(fx_inset),
                .source_code = R"(SegmentedControl {
    .items = {
        SegmentedItem{ .label = "按日" },
        SegmentedItem{ .label = "按周" },
        SegmentedItem{ .label = "按月" },
        SegmentedItem{ .label = "按年" }
    },
    .inset_shadow = true
}
.bind(&RenderSegmentedControl::set_inset_shadow, enable_inset) // 显式绑定凹槽内阴影)"
            }
        }
    });
}

} // namespace gallery::pages
