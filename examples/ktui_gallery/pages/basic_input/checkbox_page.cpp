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

std::string check_state_name(CheckState st) {
    switch (st) {
        case CheckState::Checked:       return "已选中";
        case CheckState::Indeterminate: return "半选（不确定）";
        case CheckState::Unchecked:
        default:                        return "未选中";
    }
}

} // namespace

// ==================== CheckBox ====================
WidgetPtr build_checkbox_page(GalleryApp& app) {
    // 1. 两态复选框
    auto two_checked = std::make_shared<Property<bool>>(false);
    auto two_disabled = std::make_shared<Property<bool>>(false);
    auto two_status = std::make_shared<Property<std::string>>("输出：当前未选中");

    // 2. 三态复选框
    auto three_state = std::make_shared<Property<CheckState>>(CheckState::Indeterminate);
    auto three_status = std::make_shared<Property<std::string>>("输出：当前为半选（不确定）状态");

    // 3. 全选联动组（三态父项 + 三个子选项）
    auto parent_state = std::make_shared<Property<CheckState>>(CheckState::Indeterminate);
    auto opt1 = std::make_shared<Property<bool>>(true);
    auto opt2 = std::make_shared<Property<bool>>(false);
    auto opt3 = std::make_shared<Property<bool>>(false);
    auto syncing = std::make_shared<bool>(false);
    auto group_status = std::make_shared<Property<std::string>>("输出：已选 1 / 3 项");

    auto sync_parent_from_children = [parent_state, opt1, opt2, opt3, syncing, group_status]() {
        if (*syncing) return;
        *syncing = true;
        int count = (opt1->get() ? 1 : 0) + (opt2->get() ? 1 : 0) + (opt3->get() ? 1 : 0);
        if (count == 0) {
            parent_state->set(CheckState::Unchecked);
        } else if (count == 3) {
            parent_state->set(CheckState::Checked);
        } else {
            parent_state->set(CheckState::Indeterminate);
        }
        group_status->set("输出：已选 " + std::to_string(count) + " / 3 项");
        *syncing = false;
    };

    return app.make_scroll_page(VStack {
        page_header(app, "复选框 (CheckBox)",
                    "WinUI 3 复选框，支持两态与三态（含半选 Indeterminate）、对勾平滑生长动效、长文本折行与禁用态。"),

        ControlExample {
            .title = "两态复选框",
            .content = Checkbox("标准复选框")
                .on_change([two_status](bool checked) {
                    two_status->set(checked ? "输出：当前已选中" : "输出：当前未选中");
                })
                .bind_two_way(two_checked)
                .bind(&RenderCheckbox::set_disabled, two_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, two_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = Checkbox("禁用复选框").bind_two_way(two_disabled),
            .source_code = R"(Checkbox("标准复选框")
    .on_change([two_status](bool checked) {
        two_status->set(checked ? "输出：当前已选中" : "输出：当前未选中");
    })
    .bind_two_way(two_checked)
    .bind(&RenderCheckbox::set_disabled, two_disabled))"
        },

        ControlExample {
            .title = "三态复选框",
            .content = Checkbox("三态复选框")
                .state(CheckState::Indeterminate)
                .is_three_state(true)
                .on_state_change([three_status](CheckState st) {
                    three_status->set("输出：状态 = " + check_state_name(st));
                })
                .bind_two_way(three_state),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, three_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(Checkbox("三态复选框")
    .state(CheckState::Indeterminate)
    .is_three_state(true)
    .on_state_change([three_status](CheckState st) {
        three_status->set("输出：状态 = " + check_state_name(st));
    })
    .bind_two_way(three_state))"
        },

        ControlExample {
            .title = "三态复选框应用（全选联动组）",
            .content = VStack {
                Checkbox("全选")
                    .state(CheckState::Indeterminate)
                    .is_three_state(false)
                    .on_state_change([opt1, opt2, opt3, syncing, group_status](CheckState st) {
                        if (*syncing) return;
                        *syncing = true;
                        bool all_on = (st == CheckState::Checked);
                        opt1->set(all_on);
                        opt2->set(all_on);
                        opt3->set(all_on);
                        group_status->set(all_on ? "输出：已选 3 / 3 项" : "输出：已选 0 / 3 项");
                        *syncing = false;
                    })
                    .bind_two_way(parent_state),
                Box {
                    VStack {
                        Checkbox("选项 1")
                            .on_change([sync_parent_from_children](bool) { sync_parent_from_children(); })
                            .bind_two_way(opt1),
                        Checkbox("选项 2")
                            .on_change([sync_parent_from_children](bool) { sync_parent_from_children(); })
                            .bind_two_way(opt2),
                        Checkbox("选项 3")
                            .on_change([sync_parent_from_children](bool) { sync_parent_from_children(); })
                            .bind_two_way(opt3)
                    }
                    .align_items(AlignItems::FlexStart)
                    .spacing(6.0f)
                }
                .padding(0.0f, 0.0f, 0.0f, 24.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(8.0f),
            .output = TextBlock()
                .font_size(12.5f)
                .bind(&RenderTextBlock::set_text, group_status)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .source_code = R"(VStack {
    Checkbox("全选")
        .state(CheckState::Indeterminate)
        .is_three_state(false)
        .on_state_change([opt1, opt2, opt3, syncing, group_status](CheckState st) {
            if (*syncing) return;
            *syncing = true;
            bool all_on = (st == CheckState::Checked);
            opt1->set(all_on);
            opt2->set(all_on);
            opt3->set(all_on);
            group_status->set(all_on ? "输出：已选 3 / 3 项" : "输出：已选 0 / 3 项");
            *syncing = false;
        })
        .bind_two_way(parent_state),
    Box {
        VStack {
            Checkbox("选项 1").on_change([sync_parent_from_children](bool) { sync_parent_from_children(); }).bind_two_way(opt1),
            Checkbox("选项 2").on_change([sync_parent_from_children](bool) { sync_parent_from_children(); }).bind_two_way(opt2),
            Checkbox("选项 3").on_change([sync_parent_from_children](bool) { sync_parent_from_children(); }).bind_two_way(opt3)
        }
        .align_items(AlignItems::FlexStart)
        .spacing(6.0f)
    }
    .padding(0.0f, 0.0f, 0.0f, 24.0f)
}
.align_items(AlignItems::FlexStart)
.spacing(8.0f))"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
