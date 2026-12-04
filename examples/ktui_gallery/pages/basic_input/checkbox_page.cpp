#include "../gallery_pages.hpp"
#include <memory>
#include <string>

using namespace ktui;

namespace gallery::pages {

namespace {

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
        .align_items = AlignItems::Stretch,
        .spacing = 20.0f,
        .children = {
            page_header(app, "复选框 (CheckBox)",
                        "WinUI 3 复选框，支持两态与三态（含半选 Indeterminate）、对勾平滑生长动效、长文本折行与禁用态。"),

            ControlExample {
                .title = "两态复选框",
                .content = Checkbox {
                    .label = "标准复选框",
                    .on_change = [two_status](bool checked) {
                        two_status->set(checked ? "输出：当前已选中" : "输出：当前未选中");
                    }
                }.bind_two_way(two_checked)
                 .bind(&RenderCheckbox::set_disabled, two_disabled),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, two_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .options = Checkbox { .label = "禁用复选框" }.bind_two_way(two_disabled),
                .source_code = R"(Checkbox {
    .label = "标准复选框",
    .on_change = [](bool checked) {
        /* 处理勾选状态 */
    }
}
.bind_two_way(is_checked)                          // 双向绑定默认主值：checked (bool)
.bind(&RenderCheckbox::set_disabled, is_disabled)  // 显式绑定可用性)"
            },

            ControlExample {
                .title = "三态复选框",
                .content = Checkbox {
                    .state = CheckState::Indeterminate,
                    .is_three_state = true,
                    .label = "三态复选框",
                    .on_state_change = [three_status](CheckState st) {
                        three_status->set("输出：状态 = " + check_state_name(st));
                    }
                }.bind_two_way(three_state),
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, three_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(Checkbox {
    .state = CheckState::Indeterminate,
    .is_three_state = true,
    .label = "三态复选框",
    .on_state_change = [](CheckState st) {
        /* Unchecked -> Checked -> Indeterminate */
    }
}
// 传入 Property<CheckState> 时自动重载绑定三态 state
.bind_two_way(check_state))"
            },

            ControlExample {
                .title = "三态复选框应用（全选联动组）",
                .content = VStack {
                    .align_items = AlignItems::FlexStart,
                    .spacing = 8.0f,
                    .children = {
                        Checkbox {
                            .state = CheckState::Indeterminate,
                            .is_three_state = false,
                            .label = "全选",
                            .on_state_change = [opt1, opt2, opt3, syncing, group_status](CheckState st) {
                                if (*syncing) return;
                                *syncing = true;
                                bool all_on = (st == CheckState::Checked);
                                opt1->set(all_on);
                                opt2->set(all_on);
                                opt3->set(all_on);
                                group_status->set(all_on ? "输出：已选 3 / 3 项" : "输出：已选 0 / 3 项");
                                *syncing = false;
                            }
                        }.bind_two_way(parent_state),
                        Box {
                            .padding = EdgeInsets{0.0f, 0.0f, 0.0f, 24.0f},
                            .child = VStack {
                                .align_items = AlignItems::FlexStart,
                                .spacing = 6.0f,
                                .children = {
                                    Checkbox {
                                        .label = "选项 1",
                                        .on_change = [sync_parent_from_children](bool) { sync_parent_from_children(); }
                                    }.bind_two_way(opt1),
                                    Checkbox {
                                        .label = "选项 2",
                                        .on_change = [sync_parent_from_children](bool) { sync_parent_from_children(); }
                                    }.bind_two_way(opt2),
                                    Checkbox {
                                        .label = "选项 3",
                                        .on_change = [sync_parent_from_children](bool) { sync_parent_from_children(); }
                                    }.bind_two_way(opt3)
                                }
                            }
                        }
                    }
                },
                .output = Text { .font_size = 12.5f }
                    .bind(&RenderText::set_text, group_status)
                    .bind(&RenderText::set_color, app.muted_text),
                .source_code = R"(// 父项 CheckBox 绑定 Property<CheckState>，子项变更时自动同步全选/半选/全不选
Checkbox { .label = "全选", .on_state_change = on_select_all }
    .bind_two_way(parent_state);
Checkbox { .label = "选项 1", .on_change = sync_parent }.bind_two_way(opt1);)"
            }
        }
    });
}

} // namespace gallery::pages
