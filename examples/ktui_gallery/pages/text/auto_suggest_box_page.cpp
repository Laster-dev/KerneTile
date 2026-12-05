#include "../gallery_pages.hpp"
#include <algorithm>
#include <string>
#include <vector>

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

// ==================== AutoSuggestBox ====================
WidgetPtr build_auto_suggest_box_page(GalleryApp& app) {
    static const std::vector<std::string> kAllControls = {
        "AutoSuggestBox", "BreadcrumbBar", "Button", "CalendarDatePicker",
        "CheckBox", "ComboBox", "CommandBar", "ContentDialog",
        "DropDownButton", "Expander", "InfoBar", "Label",
        "MenuFlyout", "NavigationView", "NumberBox", "PasswordBox",
        "ProgressBar", "ProgressRing", "RadioButton", "RadioCard",
        "Slider", "TabView", "TextArea", "TextBlock", "TextBox",
        "Toast", "ToggleSwitch", "TreeView"
    };

    static const std::vector<std::string> kCliCommands = {
        "cmake --build build --config Release -j 8",
        "ctest --test-dir build -C Release --output-on-failure",
        "git status --short",
        "git log --oneline -n 10",
        "rg -n \"ControlExample\" examples/ktui_gallery",
        "ninja -C build ktui_gallery"
    };

    State<bool> is_disabled{false};
    State<int> source_idx{0};
    State<std::vector<std::string>> active_items{kAllControls};
    State<std::string> cmd_query{""};
    State<std::string> cmd_output{"输出：当前数据源 KTUI 控件 (28 项)，点击输入框或键入关键词过滤"};

    return app.make_scroll_page(VStack {
        page_header(app, "AutoSuggestBox",
                    "WinUI 3 自动补全搜索框：内置清除与搜索操作按钮、高斯阴影悬浮候选弹窗，支持实时关键字过滤与方向键/Enter/Esc 键盘导航。"),

        // 1. 快速检索 KTUI 控件
        ControlExample {
            .title = "实时过滤控件列表与双向绑定搜索",
            .content = AutoSuggestBox()
                .placeholder("输入控件名 (如 Tab, Box, Bar, Tree)...")
                .header("控件搜索")
                .items(kAllControls)
                .width(280.0f)
                .on_change([&app](const std::string& q) {
                    app.suggest_status.set(q.empty()
                        ? "输出：已清空搜索词，点击输入框可浏览全部候选"
                        : ("输出：正在过滤关键字 \"" + q + "\""));
                })
                .on_suggestion_chosen([&app](const std::string& chosen) {
                    app.suggest_status.set("输出：已选择建议项 \"" + chosen + "\"");
                })
                .on_query_submitted([&app](const std::string& q) {
                    app.suggest_status.set("输出：已提交搜索查询 \"" + (q.empty() ? "(空)" : q) + "\"");
                })
                .bind_two_way(app.suggest_query)
                .bind(&RenderAutoSuggestBox::set_disabled, is_disabled),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, app.suggest_status)
                .bind(&RenderTextBlock::set_color, app.accent_text),
            .options = VStack {
                ToggleSwitch().label("禁用搜索框 (disabled)").bind_two_way(is_disabled),
                Wrap {
                    Button("筛选 \"Box\"")
                        .on_click([&app]() {
                            app.suggest_query.set("Box");
                            app.suggest_status.set("输出：预设关键词 \"Box\"");
                        }),
                    Button("筛选 \"Text\"")
                        .on_click([&app]() {
                            app.suggest_query.set("Text");
                            app.suggest_status.set("输出：预设关键词 \"Text\"");
                        }),
                    Button("清空")
                        .on_click([&app]() {
                            app.suggest_query.set("");
                            app.suggest_status.set("输出：已清空搜索词");
                        })
                }
                .spacing(8.0f)
                .run_spacing(8.0f)
            }
            .align_items(AlignItems::FlexStart)
            .spacing(10.0f),
            .source_code = R"ktui(AutoSuggestBox()
    .placeholder("输入控件名 (如 Tab, Box, Bar, Tree)...")
    .header("控件搜索")
    .items(kAllControls)
    .width(280.0f)
    .on_change([&](const std::string& q) {
        status.set("正在过滤: " + q);
    })
    .on_suggestion_chosen([&](const std::string& chosen) {
        status.set("已选择建议: " + chosen);
    })
    .on_query_submitted([&](const std::string& q) {
        status.set("已提交查询: " + q);
    })
    .bind_two_way(suggest_query);)ktui"
        },

        // 2. 动态切换候选项数据源
        ControlExample {
            .title = "动态切换候选数据源 (.bind(&RenderAutoSuggestBox::set_items, ...))",
            .content = AutoSuggestBox()
                .placeholder("点击输入框浏览当前数据源候选...")
                .header("动态命令/控件词库")
                .items(kAllControls)
                .width(320.0f)
                .on_suggestion_chosen([cmd_output](const std::string& chosen) {
                    cmd_output.set("输出：选中候选项 -> " + chosen);
                })
                .on_query_submitted([cmd_output](const std::string& q) {
                    cmd_output.set("输出：执行查询 -> " + (q.empty() ? "(空)" : q));
                })
                .bind(&RenderAutoSuggestBox::set_items, active_items)
                .bind_two_way(cmd_query),
            .output = TextBlock()
                .font_size(12.5f)
                .overflow(TextOverflow::Wrap)
                .is_text_selection_enabled(true)
                .bind(&RenderTextBlock::set_text, cmd_output)
                .bind(&RenderTextBlock::set_color, app.muted_text),
            .options = SegmentedControl {"KTUI 控件 (28 项)", "常用 CLI 命令 (6 项)"}
                .bind_two_way(source_idx)
                .on_change([active_items, cmd_query, cmd_output](int idx) {
                    if (idx == 0) {
                        active_items.set(kAllControls);
                        cmd_output.set("输出：已切换数据源至 KTUI 控件 (28 项)");
                    } else {
                        active_items.set(kCliCommands);
                        cmd_output.set("输出：已切换数据源至常用 CLI 命令 (6 项)");
                    }
                    cmd_query.set("");
                }),
            .source_code = R"ktui(State<std::vector<std::string>> active_items{kAllControls};

AutoSuggestBox()
    .placeholder("点击输入框浏览当前数据源候选...")
    .header("动态命令/控件词库")
    .items(kAllControls)
    .width(320.0f)
    .bind(&RenderAutoSuggestBox::set_items, active_items)
    .bind_two_way(query);)ktui"
        }
    }
    .align_items(AlignItems::Stretch)
    .spacing(20.0f));
}

} // namespace gallery::pages
