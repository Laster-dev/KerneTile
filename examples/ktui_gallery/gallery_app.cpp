#include "gallery_app.hpp"
#include "pages/gallery_pages.hpp"

using namespace ktui;

namespace gallery {

void GalleryApp::refresh_count() {
    int step = step_ten.get() ? 10 : 1;
    count_text.set("当前计数: " + std::to_string(count) + "   (步长: " + std::to_string(step) + ")" +
                   (locked.get() ? "  [已锁定]" : ""));
}

namespace {

// 响应式内边距包装器：宽屏保持桌面留白，窄屏 (< breakpoint) 自动收缩为紧凑移动端边距
class RenderResponsivePadding : public RenderBox {
public:
    RenderResponsivePadding(EdgeInsets wide_pad, EdgeInsets narrow_pad, float breakpoint) noexcept
        : m_wide(wide_pad), m_narrow(narrow_pad), m_breakpoint(breakpoint) {}

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    void set_child_box(std::shared_ptr<RenderBox> child) {
        if (m_child == child) return;
        if (m_child) remove_child(m_child.get());
        m_child = std::move(child);
        if (m_child) append_child(m_child.get());
        mark_needs_layout();
    }

    void perform_layout() override {
        const bool is_narrow = m_constraints.has_bounded_width() && (m_constraints.max_width < m_breakpoint);
        const EdgeInsets pad = is_narrow ? m_narrow : m_wide;
        if (!m_child) {
            m_size = m_constraints.constrain(Vec2{pad.horizontal(), pad.vertical()});
            return;
        }
        BoxConstraints inner = m_constraints.deflate(pad);
        m_child->layout(inner, true);
        m_child->set_offset(Vec2{pad.left, pad.top});
        m_size = m_constraints.constrain(Vec2{
            m_child->size().x + pad.horizontal(),
            m_child->size().y + pad.vertical()
        });
    }

private:
    EdgeInsets m_wide;
    EdgeInsets m_narrow;
    float m_breakpoint{540.0f};
    std::shared_ptr<RenderBox> m_child;
};

class ResponsivePaddingWidget : public Widget {
public:
    ResponsivePaddingWidget(EdgeInsets wide_pad, EdgeInsets narrow_pad, float breakpoint, WidgetPtr child)
        : m_wide(wide_pad), m_narrow(narrow_pad), m_breakpoint(breakpoint), m_child(std::move(child)) {}

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderResponsivePadding>(m_wide, m_narrow, m_breakpoint);
        m_child_box = m_child ? m_child->create_render_node() : nullptr;
        if (m_child && m_child_box) m_child->set_render_node(m_child_box);
        node->set_child_box(m_child_box);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto rp = std::static_pointer_cast<RenderResponsivePadding>(node)) {
            if (m_child) {
                if (!m_child_box) {
                    m_child_box = m_child->create_render_node();
                    m_child->set_render_node(m_child_box);
                    rp->set_child_box(m_child_box);
                } else {
                    m_child->update_render_node(m_child_box);
                }
            } else if (m_child_box) {
                m_child_box = nullptr;
                rp->set_child_box(nullptr);
            }
        }
    }

private:
    EdgeInsets m_wide;
    EdgeInsets m_narrow;
    float m_breakpoint;
    WidgetPtr m_child;
    std::shared_ptr<RenderBox> m_child_box;
};

} // namespace

WidgetPtr GalleryApp::make_card(WidgetPtr child) {
    return Box {
        make_widget<ResponsivePaddingWidget>(
            EdgeInsets(12.0f, 14.0f), EdgeInsets(10.0f, 10.0f), 540.0f, std::move(child))
    }
    .border_width(1.0f)
    .corner_radius(6.0f)
    .padding(EdgeInsets::zero())
    .theme_card(true);
}

namespace {

// Fluent 2 极简图标复制按钮（双叠纸矢量图标，点击复制到剪贴板并切换为绿色 ✓ 反馈 1.5s）
class RenderCopyIconButton : public RenderBox {
public:
    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:  return route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack: return route_system_back_input(msg);
            case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }
    explicit RenderCopyIconButton(std::string copy_text) : m_copy_text(std::move(copy_text)) {
        cursor_shape = CursorShape::PointingHand;
        on_pointer_enter = [this](PointerEvent&) { m_hovered = true; mark_needs_paint(); };
        on_pointer_exit = [this](PointerEvent&) { m_hovered = false; m_pressed = false; mark_needs_paint(); };
        on_pointer_down = [this](PointerEvent& ev) {
            if (ev.button == PointerButton::Primary) {
                m_pressed = true;
                mark_needs_paint();
                ev.stop_propagation();
            }
        };
        on_pointer_up = [this](PointerEvent& ev) {
            if (m_pressed) {
                m_pressed = false;
                if (bounds().contains(ev.local_position)) {
                    Clipboard::set_text(m_copy_text);
                    m_copied_until = std::chrono::steady_clock::now() + std::chrono::milliseconds(1500);
                    Toast(m_copy_text).title("已复制到剪贴板").severity(ToastSeverity::Success).show();
                }
                mark_needs_paint();
                ev.stop_propagation();
            }
        };
    }

    void on_unmounted() override {
        m_hovered = false;
        m_pressed = false;
        m_copied_until = {};
        RenderBox::on_unmounted();
    }

    void perform_layout() override {
        m_size = m_constraints.constrain(Vec2{26.0f, 26.0f});
    }

    void paint(PaintContext& context) override {
        auto now = std::chrono::steady_clock::now();
        bool copied = (m_copied_until.time_since_epoch().count() != 0 && now < m_copied_until);
        if (copied) {
            mark_needs_paint();
        } else {
            m_copied_until = {};
        }

        const Theme& t = ThemeContext::current();
        const bool is_dark = t.is_dark;
        if (m_hovered || m_pressed || copied) {
            Color bg = copied
                ? Color{0x10 / 255.0f, 0x89 / 255.0f, 0x3E / 255.0f, is_dark ? 0.22f : 0.14f}
                : (is_dark ? Color{1, 1, 1, m_pressed ? 0.05f : 0.09f}
                           : Color{0, 0, 0, m_pressed ? 0.04f : 0.06f});
            context.draw_rect(bounds(), bg, 4.0f, 0.0f);
        }

        const float cx = m_size.x * 0.5f;
        const float cy = m_size.y * 0.5f;
        if (copied) {
            Color ok{0x10 / 255.0f, 0x89 / 255.0f, 0x3E / 255.0f, 1.0f};
            context.draw_line(PointF{cx - 4.5f, cy + 0.5f}, PointF{cx - 1.2f, cy + 3.8f}, ok, 1.6f);
            context.draw_line(PointF{cx - 1.2f, cy + 3.8f}, PointF{cx + 5.0f, cy - 3.5f}, ok, 1.6f);
        } else {
            Color ic = m_hovered ? t.colors.primary : t.colors.text_secondary;
            static constexpr const char* kCopyIconPath =
                "M3.5 5H9.5C10.33 5 11 5.67 11 6.5V13.5C11 14.33 10.33 15 9.5 15H3.5C2.67 15 2 14.33 2 13.5V6.5C2 5.67 2.67 5 3.5 5Z"
                "M3.5 6C3.22 6 3 6.22 3 6.5V13.5C3 13.78 3.22 14 3.5 14H9.5C9.78 14 10 13.78 10 13.5V6.5C10 6.22 9.78 6 9.5 6H3.5Z"
                "M5 4V3.5C5 2.67 5.67 2 6.5 2H12.5C13.33 2 14 2.67 14 3.5V10.5C14 11.33 13.33 12 12.5 12H12V11H12.5C12.78 11 13 10.78 13 10.5V3.5C13 3.22 12.78 3 12.5 3H6.5C6.22 3 6 3.22 6 3.5V4H5Z";
            const float rscale = (context.render_scale() > 0.01f) ? context.render_scale() : 1.0f;
            const float inv_r = 1.0f / rscale;
            const float x0 = std::round((cx - 8.0f) * rscale) * inv_r;
            const float y0 = std::round((cy - 8.0f) * rscale) * inv_r;
            SvgEngine::draw_svg_path(context, kCopyIconPath, 16.0f, 16.0f,
                                     Rect::from_xywh(x0, y0, 16.0f, 16.0f), ic);
        }
    }

private:
    std::string m_copy_text;
    bool m_hovered{false};
    bool m_pressed{false};
    std::chrono::steady_clock::time_point m_copied_until{};
};

class CopyIconButtonWidget : public Widget {
public:
    explicit CopyIconButtonWidget(std::string text) : m_text(std::move(text)) {}
    std::shared_ptr<RenderBox> create_render_node() override {
        return make_render_node<RenderCopyIconButton>(m_text);
    }
    void update_render_node(std::shared_ptr<RenderBox>) override {}
private:
    std::string m_text;
};

} // namespace

WidgetPtr GalleryApp::make_page_title(const std::string& title, float font_size) {
    if (Window* win = Window::active_window(); win && win->size().x < 680.0f) {
        font_size = std::min(font_size, 19.0f);
    }
    return HStack {
        Flexible {
            Text(title)
                .font_size(font_size)
                .font_weight(FontWeight::SemiBold)
                .overflow(TextOverflow::Wrap)
        },
        make_widget<CopyIconButtonWidget>(title)
    }
    .align_items(AlignItems::Center)
    .spacing(8.0f);
}

WidgetPtr GalleryApp::make_scroll_page(WidgetPtr body) {
    return ScrollView {
        make_widget<ResponsivePaddingWidget>(
            EdgeInsets(16.0f, 22.0f), EdgeInsets(12.0f, 12.0f), 540.0f, std::move(body))
    };
}

WidgetPtr GalleryApp::make_full_page(WidgetPtr body) {
    return make_widget<ResponsivePaddingWidget>(
        EdgeInsets(16.0f, 22.0f), EdgeInsets(12.0f, 12.0f), 540.0f, std::move(body));
}

WidgetPtr GalleryApp::make_muted(const char* text, float font_size) {
    return Text(text)
        .font_size(font_size)
        .overflow(TextOverflow::Wrap)
        .bind(&RenderText::set_color, muted_text);
}

WidgetPtr GalleryApp::make_accent(Property<std::string>& prop, float font_size, FontWeight weight) {
    return Text()
        .font_size(font_size)
        .font_weight(weight)
        .overflow(TextOverflow::Wrap)
        .bind(&RenderText::set_text, prop)
        .bind(&RenderText::set_color, accent_text);
}

void GalleryApp::spawn_child_window() {
    int idx = child_window_seq++;
    WindowDesc child_desc;
    child_desc.title = "工具窗口 #" + std::to_string(idx);
    child_desc.size = Vec2{360.0f, 240.0f};
    child_desc.min_size = Vec2{260.0f, 180.0f};
    child_desc.resizable = true;

    auto child_win = app->create_window(child_desc);
    if (!child_win) {
        Toast("Web 端已禁用额外桌面浮窗，所有绘制均在当前画板内完成。")
            .title("当前为全屏单画板模式")
            .severity(ToastSeverity::Informational)
            .show();
        return;
    }

    std::weak_ptr<Window> weak_child = child_win;
    const std::string note_text = "独立渲染与事件循环窗口 #" + std::to_string(idx);

    child_win->set_content(Box {
        VStack {
            make_card(VStack {
                Text(note_text).font_size(13.5f),
                Text("主窗口与子窗口独立合成、共享主题与响应式状态。")
                    .font_size(12.0f)
                    .bind(&RenderText::set_color, muted_text),
                HStack {
                    Button("主计数 +1")
                        .variant(ButtonVariant::Accent)
                        .on_click([this]() {
                            if (!locked.get()) {
                                count += 1;
                                refresh_count();
                            }
                        }),
                    Button("关闭此窗口")
                        .variant(ButtonVariant::Danger)
                        .on_click([weak_child]() {
                            if (auto w = weak_child.lock()) w->close();
                        })
                }
                .align_items(AlignItems::Center)
                .spacing(8.0f)
            }.spacing(8.0f))
        }
        .align_items(AlignItems::Stretch)
        .spacing(10.0f)
    }
    .padding(14.0f, 16.0f)
    .bind(&RenderDecoratedBox::set_background_color, window_bg));
    child_win->show();
}

GalleryApp::~GalleryApp() {
    if (app && theme_sub_id != 0) {
        app->theme.unsubscribe(theme_sub_id);
        theme_sub_id = 0;
    }
}

void GalleryApp::setup(Application& application, std::shared_ptr<Window> win) {
    app = &application;
    window = std::move(win);

    theme_sub_id = app->theme.subscribe([this](const Theme& t) {
        if (t.is_dark) {
            window_bg.set(Color::transparent());
            card_bg.set(Color{1.0f, 1.0f, 1.0f, 0.045f});
            card_border.set(Color{1.0f, 1.0f, 1.0f, 0.07f});
            muted_text.set(Color{0xC5 / 255.0f, 0xC5 / 255.0f, 0xC5 / 255.0f, 1.0f});
            accent_text.set(Color{96.0f / 255.0f, 205.0f / 255.0f, 255.0f / 255.0f, 1.0f});
            theme_btn_text.set("切换浅色主题");
        } else {
            window_bg.set(Color::transparent());
            card_bg.set(t.colors.card_surface);
            card_border.set(Color{0.0f, 0.0f, 0.0f, 0.07f});
            muted_text.set(Color{0x59 / 255.0f, 0x60 / 255.0f, 0x6A / 255.0f, 1.0f});
            accent_text.set(Color{0.0f, 95.0f / 255.0f, 184.0f / 255.0f, 1.0f});
            theme_btn_text.set("切换深色主题");
        }
    });

#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    window->titlebar().set_pin_button_visible(true);
    window->titlebar().set_theme_button_visible(true);
    window->titlebar().add_action("+", "新建工具窗口", [this]() { spawn_child_window(); });
#endif

    // 监听操作系统级文件拖放事件 (WM_DROPFILES / HTML5 Drop)
    window->on_files_dropped([this](const std::vector<std::string>& files, PointF pos) {
        if (files.empty()) return;
        std::string list;
        bool loaded_img = false;
        for (size_t i = 0; i < files.size(); ++i) {
            if (i > 0) list += "\n";
            list += std::to_string(i + 1) + ". " + files[i];
            if (!loaded_img) {
                size_t dot = files[i].find_last_of('.');
                if (dot != std::string::npos) {
                    std::string ext = files[i].substr(dot);
                    for (char& c : ext) {
                        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
                    }
                    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".gif" || ext == ".bmp") {
                        if (auto img = ImageBuffer::load_file(files[i]); img && img->valid()) {
                            demo_img_custom = img;
                            image_active_src.set(img);
                            std::string anim = img->is_animated()
                                ? (" 动图 " + std::to_string(img->frame_count()) + " 帧")
                                : "";
                            image_status.set("已通过拖放加载图像 (" + std::to_string(img->width) + "x" +
                                             std::to_string(img->height) + anim + "): " + files[i]);
                            loaded_img = true;
                        }
                    }
                }
            }
        }
        os_drop_files.set(list);
        os_drop_status.set("窗口级 on_files_dropped 收到 " + std::to_string(files.size()) +
                           " 个文件 @(" + std::to_string(static_cast<int>(pos.x)) + ", " +
                           std::to_string(static_cast<int>(pos.y)) + ")" +
                           (loaded_img ? " — 已自动解码首个图片到 Image 预览与壁纸演示" : ""));
        Toast("共 " + std::to_string(files.size()) + " 个文件" +
              (loaded_img ? "（已自动加载图片预览）" : ""))
            .title("收到操作系统文件拖放")
            .severity(ToastSeverity::Informational)
            .show();
    });

    auto build_page_by_id = [this](const std::string& page_id) -> WidgetPtr {
        struct Route { const char* id; WidgetPtr(*fn)(GalleryApp&); };
        static constexpr Route kRoutes[] = {
            {"pro_ghost_text",       pages::build_ghost_text_box_page},
            {"layout_flex",          pages::build_layout_flex_page},
            {"layout_wrap",          pages::build_layout_wrap_page},
            {"layout_grid",            pages::build_layout_grid_page},
            {"layout_responsive_grid", pages::build_layout_responsive_grid_page},
            {"layout_zstack",        pages::build_layout_zstack_page},
            {"layout_align",         pages::build_layout_align_page},
            {"layout_split_view",    pages::build_layout_split_view_page},
            {"scroll_view",          pages::build_scroll_view_page},
            {"layout_visibility",    pages::build_layout_visibility_page},
            {"button",               pages::build_button_page},
            {"hyperlink_button",     pages::build_hyperlink_button_page},
            {"toggle_button",        pages::build_toggle_button_page},
            {"segmented_control",    pages::build_segmented_control_page},
            {"dropdown_button",      pages::build_dropdown_button_page},
            {"checkbox",             pages::build_checkbox_page},
            {"toggle_switch",        pages::build_toggle_switch_page},
            {"radio_button",         pages::build_radio_button_page},
            {"radio_card",           pages::build_radio_card_page},
            {"combobox",             pages::build_combobox_page},
            {"slider",               pages::build_slider_page},
            {"text_block",           pages::build_text_block_page},
            {"label",                pages::build_label_page},
            {"textbox",              pages::build_textbox_page},
            {"text_area",            pages::build_text_area_page},
            {"auto_suggest_box",     pages::build_auto_suggest_box_page},
            {"password_box",         pages::build_password_box_page},
            {"number_box",           pages::build_number_box_page},
            {"navigation_view",      pages::build_navigation_view_page},
            {"tab_view",             pages::build_tab_view_page},
            {"pivot",                pages::build_pivot_page},
            {"breadcrumb_bar",       pages::build_breadcrumb_bar_page},
            {"expander",             pages::build_expander_page},
            {"settings_card",        pages::build_settings_card_page},
            {"tree_view",            pages::build_tree_view_page},
            {"virtual_list",         pages::build_virtual_list_page},
            {"data_grid",            pages::build_data_grid_page},
            {"command_bar",          pages::build_command_bar_page},
            {"menu_bar",             pages::build_menu_bar_page},
            {"menu_flyout",          pages::build_menu_flyout_page},
            {"content_dialog",       pages::build_content_dialog_page},
            {"tooltip",              pages::build_tooltip_page},
            {"info_bar",             pages::build_info_bar_page},
            {"info_badge",           pages::build_info_badge_page},
            {"person_picture",       pages::build_person_picture_page},
            {"toast",                pages::build_toast_page},
            {"progress_bar",         pages::build_progress_bar_page},
            {"progress_ring",        pages::build_progress_ring_page},
            {"image",                pages::build_image_page},
            {"file_dialog",          pages::build_file_dialog_page},
            {"drag_drop",            pages::build_drag_drop_page},
            {"svg",                  pages::build_svg_page},
            {"canvas",               pages::build_canvas_page},
            {"chart",                pages::build_chart_page},
            {"__settings__",         pages::build_settings_page},
            {"about",                pages::build_about_page}
        };
        for (const auto& r : kRoutes) {
            if (page_id == r.id) return r.fn(*this);
        }
        return pages::build_home_page(*this);
    };

    struct NavEntry { const char* id; const char* label; const char* badge; };
    auto make_cat = [](const char* id, const char* label, NavigationIcon icon, bool expanded, std::initializer_list<NavEntry> list) {
        std::vector<NavigationViewItem> children;
        children.reserve(list.size());
        for (const auto& e : list) {
            NavigationViewItem child(e.id, e.label);
            if (e.badge) child.badge(e.badge);
            children.push_back(std::move(child));
        }
        return NavigationViewItem(id, label, icon)
            .expanded(expanded)
            .children(std::move(children));
    };

    window->set_content(NavigationView()
        .menu_items({
            NavigationViewItem("home", "主页", NavigationIcon::Home),
            NavigationViewItem::header("控件"),
            make_cat("cat_basic_input", "基本输入", NavigationIcon::BasicInput, true, {
                {"button",               "Button",                nullptr},
                {"hyperlink_button",     "HyperlinkButton",       nullptr},
                {"toggle_button",        "ToggleButton",          nullptr},
                {"dropdown_button",      "DropDownButton",        nullptr},
                {"segmented_control",    "SegmentedControl",      nullptr},
                {"checkbox",             "CheckBox",              nullptr},
                {"toggle_switch",        "ToggleSwitch",          nullptr},
                {"radio_button",         "RadioButton",           nullptr},
                {"radio_card",           "RadioCard",             nullptr},
                {"combobox",             "ComboBox",              nullptr},
                {"slider",               "Slider",                nullptr}
            }),
            make_cat("cat_collections", "集合", NavigationIcon::Collections, false, {
                {"tree_view",           "TreeView",      nullptr},
                {"virtual_list",        "VirtualList",   nullptr},
                {"data_grid",           "DataGrid",      nullptr}
            }),
            make_cat("cat_dialogs", "对话框和浮出控件", NavigationIcon::Dialogs, false, {
                {"content_dialog",     "ContentDialog",     nullptr}
            }),
            make_cat("cat_layout", "布局", NavigationIcon::LayoutPanel, false, {
                {"layout_flex",       "Flex (HStack/VStack)", nullptr},
                {"layout_wrap",       "Wrap 流式换行",        nullptr},
                {"layout_grid",            "Grid 二维网格",        nullptr},
                {"layout_responsive_grid", "ResponsiveGrid 自适应", "New"},
                {"layout_zstack",     "ZStack & Positioned",  nullptr},
                {"layout_align",      "Align & AspectRatio",  nullptr},
                {"layout_split_view", "SplitView 可拖拽分隔", nullptr},
                {"scroll_view",       "ScrollView 滚动视图",  nullptr},
                {"layout_visibility", "Visibility 显隐控制",  nullptr},
                {"expander",          "Expander",             nullptr},
                {"settings_card",     "SettingsCard",         "New"}
            }),
            make_cat("cat_media", "媒体", NavigationIcon::Media, false, {
                {"canvas",                "Canvas 自由绘图",   "New"},
                {"chart",                 "Chart 数据图表",    "New"},
                {"image",                 "Image 位图与动图",  "New"},
                {"svg",                   "NanoSVG 矢量",      nullptr},
                {"person_picture",        "PersonPicture",     nullptr}
            }),
            make_cat("cat_menus", "菜单和工具栏", NavigationIcon::MenusToolbars, false, {
                {"command_bar",     "CommandBar", nullptr},
                {"menu_bar",        "MenuBar",    nullptr},
                {"menu_flyout",     "MenuFlyout", nullptr}
            }),
            make_cat("cat_nav", "导航", NavigationIcon::Navigation, false, {
                {"navigation_view", "NavigationView", nullptr},
                {"tab_view",        "TabView",        nullptr},
                {"pivot",           "Pivot",          nullptr},
                {"breadcrumb_bar",  "BreadcrumbBar",  nullptr}
            }),
            make_cat("cat_status", "状态和信息", NavigationIcon::Info, false, {
                {"info_bar",      "InfoBar",      nullptr},
                {"info_badge",    "InfoBadge",    nullptr},
                {"progress_bar",  "ProgressBar",  nullptr},
                {"progress_ring", "ProgressRing", nullptr},
                {"toast",         "Toast",        nullptr},
                {"tooltip",       "Tooltip",      nullptr}
            }),
            make_cat("cat_system", "系统", NavigationIcon::System, false, {
                {"file_dialog",   "FileDialog 文件框", "New"},
                {"drag_drop",     "Drag & Drop 拖放", "New"}
            }),
            make_cat("cat_text", "文本", NavigationIcon::Text, false, {
                {"text_block",         "TextBlock",          "New"},
                {"label",              "Label",              nullptr},
                {"textbox",            "TextBox",            nullptr},
                {"text_area",          "TextArea",           nullptr},
                {"auto_suggest_box",   "AutoSuggestBox",     nullptr},
                {"pro_ghost_text",     "GhostTextBox",       "New"},
                {"password_box",       "PasswordBox",        nullptr},
                {"number_box",         "NumberBox",          nullptr}
            })
        })
        .footer_items({
            NavigationViewItem("about", "关于 KerneTile", NavigationIcon::Info)
        })
        .pane_title("KTUI Gallery")
        .is_pane_open(true)
        .is_pane_toggle_button_visible(true)
        .is_back_button_visible(true)
        .is_settings_visible(true)
        .is_search_box_visible(true)
        .search_placeholder("搜索控件")
        .open_pane_length(236.0f)
        .page_builder(std::move(build_page_by_id))
        .bind_two_way(nav_selected)
        .bind(&RenderNavigationView::set_pane_display_mode, nav_mode));
}

} // namespace gallery
