#include "../gallery_pages.hpp"

using namespace ktui;

namespace gallery::pages {

namespace {

// Fluent 2 常用设置图标 (24x24 viewBox)
static constexpr const char* kIconPalette =
    "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10c1.1 0 2-.9 2-2 0-.52-.2-.99-.52-1.35-.31-.35-.5-.81-.5-1.31 0-1.1.9-2 2-2h2.36c3.13 0 5.66-2.54 5.66-5.67C23 5.5 18.08 2 12 2Zm-5.5 9a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm3-4a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm5 0a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Zm3 4a1.5 1.5 0 1 1 0-3 1.5 1.5 0 0 1 0 3Z";

static constexpr const char* kIconLayers =
    "M12 2.5 2.5 7.5 12 12.5 21.5 7.5 12 2.5Zm-9.5 9.5L12 17l9.5-5M2.5 16.5 12 21.5l9.5-5";

#if defined(_WIN32)
WidgetPtr hardware_acceleration_card() {
    SettingsCard card("硬件加速");
    card.header_icon_svg("M3 4h18a1 1 0 0 1 1 1v12a1 1 0 0 1-1 1h-8v2h4v1H7v-1h4v-2H3a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1Zm.5 1.5v11h17v-11Z");
#if defined(KERNETILE_PURE_GDI)
    card.description("此版本仅支持 CPU 渲染").child(ToggleSwitch().disabled(true));
#else
    const bool active = Application::hardware_acceleration_enabled();
    State<bool> preference{load_hardware_acceleration()};
    card.description("优先使用 GPU 渲染界面。更改后需重启 KTUI Gallery。")
        .child(ToggleSwitch()
            .on_content(active ? "开" : "重启后开启")
            .off_content(active ? "重启后关闭" : "关")
            .bind_two_way(preference)
            .on_change([preference, active](bool enabled) {
                if (!save_hardware_acceleration(enabled)) {
                    preference.set(!enabled);
                    Toast("未能保存硬件加速设置，请重试。").severity(ToastSeverity::Error).show();
                    return;
                }
                if (enabled == active) {
                    Toast("已恢复当前设置，无需重启。").show();
                    return;
                }
                Toast(enabled ? "重启 KTUI Gallery 后将开启硬件加速。" : "重启 KTUI Gallery 后将关闭硬件加速。")
                    .title("需要重启").duration_sec(5.0f).show();
            }));
#endif
    return std::move(card);
}
#endif

static constexpr const char* kIconNav =
    "M4 5.5A1.5 1.5 0 0 1 5.5 4h13A1.5 1.5 0 0 1 20 5.5v13a1.5 1.5 0 0 1-1.5 1.5h-13A1.5 1.5 0 0 1 4 18.5v-13ZM9 5.5v13h9.5v-13H9Z";

static constexpr const char* kIconWindow =
    "M4.5 4h15A1.5 1.5 0 0 1 21 5.5v13a1.5 1.5 0 0 1-1.5 1.5h-15A1.5 1.5 0 0 1 3 18.5v-13A1.5 1.5 0 0 1 4.5 4Zm0 4v10.5h15V8h-15Z";

static constexpr const char* kIconInfo =
    "M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20Zm0 5a1.25 1.25 0 1 1 0 2.5A1.25 1.25 0 0 1 12 7Zm-1 4.5h2v6h-2v-6Z";

static constexpr const char* kIconSparkle =
    "M12 2l2.2 6.2L20.5 10l-6.3 1.8L12 18l-2.2-6.2L3.5 10l6.3-1.8L12 2Z";

static constexpr const char* kIconZoom =
    "M10.5 3a7.5 7.5 0 1 0 4.65 13.38l4.23 4.24 1.42-1.42-4.24-4.23A7.5 7.5 0 0 0 10.5 3Zm0 2a5.5 5.5 0 1 1 0 11 5.5 5.5 0 0 1 0-11Zm-.75 2.5v2.25H7.5v1.5h2.25v2.25h1.5v-2.25h2.25v-1.5h-2.25V7.5h-1.5Z";

} // namespace

WidgetPtr build_settings_page(GalleryApp& app) {
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    auto always_on_top = std::make_shared<Property<bool>>(app.window ? app.window->is_always_on_top() : false);
#endif
    auto dither_enabled = std::make_shared<Property<bool>>(app.window ? app.window->dithering_enabled() : false);
    auto snap_enabled = std::make_shared<Property<bool>>(app.window ? app.window->pixel_snapping_enabled() : false);
    int cur_backdrop_idx = 1;
    if (app.window) {
        if (app.window->backdrop() == WindowBackdrop::None) cur_backdrop_idx = 0;
        else if (app.window->backdrop() == WindowBackdrop::MicaAlt) cur_backdrop_idx = 2;
        else if (app.window->backdrop() == WindowBackdrop::Acrylic) cur_backdrop_idx = 3;
    }

    static constexpr float kUiScales[] = {0.75f, 0.90f, 1.00f, 1.10f, 1.25f, 1.50f, 1.75f, 2.00f};
    const float cur_ui_scale = app.window ? app.window->ui_scale() : Window::global_ui_scale();
    int cur_scale_idx = 2;
    float best_diff = 1e9f;
    for (int i = 0; i < 8; ++i) {
        const float d = std::abs(cur_ui_scale - kUiScales[i]);
        if (d < best_diff) {
            best_diff = d;
            cur_scale_idx = i;
        }
    }

    return app.make_scroll_page(VStack {
        Text("设置").font_size(24.0f).font_weight(FontWeight::SemiBold),
        Box().height(8.0f),

        // 分组一：外观与个性化
        Text("外观与个性化").font_size(13.5f).font_weight(FontWeight::SemiBold),
        Box().height(4.0f),
        SettingsCard("应用主题")
            .description("选择深色或浅色 Fluent 2 主题，切换时触发物理径向波纹过渡")
            .header_icon_svg(kIconPalette)
            .child(ComboBox { "深色 (Dark)", "浅色 (Light)" }
                .selected_index(app.app->current_theme().is_dark ? 0 : 1)
                .width(160.0f)
                .on_change([&app](int idx, const std::string&) {
                    app.app->set_theme(idx == 0 ? Theme::dark() : Theme::light());
                })
                .bind(app.app->theme, [](RenderComboBox& cb, const Theme& t) {
                    cb.set_selected_index(t.is_dark ? 0 : 1, false);
                })),
        SettingsCard("APP 缩放")
            .description("独立控制当前应用的整体界面缩放比例（与系统 DPI 叠加生效）")
            .header_icon_svg(kIconZoom)
            .child(ComboBox { "75%", "90%", "100% (默认)", "110%", "125%", "150%", "175%", "200%" }
                .selected_index(cur_scale_idx)
                .width(160.0f)
                .on_change([](int idx, const std::string&) {
                    if (idx >= 0 && idx < 8) {
                        Window::set_global_ui_scale(kUiScales[idx]);
                    }
                })),
        SettingsCard("窗口背景材质 (Backdrop)")
            .description("实时切换 Windows 11 原生/回退背景材质 (Mica / Mica Alt / Acrylic) 或无材质纯底")
            .header_icon_svg(kIconLayers)
            .child(ComboBox { "无材质 (None)", "云母 (Mica)", "深层云母 (Mica Alt)", "亚克力 (Acrylic)" }
                .selected_index(cur_backdrop_idx)
                .width(180.0f)
                .on_change([&app](int idx, const std::string&) {
                    if (!app.window) return;
                    if (idx == 0) app.window->set_backdrop(WindowBackdrop::None);
                    else if (idx == 1) app.window->set_backdrop(WindowBackdrop::Mica);
                    else if (idx == 2) app.window->set_backdrop(WindowBackdrop::MicaAlt);
                    else app.window->set_backdrop(WindowBackdrop::Acrylic);
                })),
#if defined(_WIN32)
        hardware_acceleration_card(),
#endif
        SettingsCard("8-bit IGN 抖动去色带")
            .description("为云母背景与柔和渐变叠加 ±0.5 LSB 无纹理噪声抖动，消除暗色阶梯色带")
            .header_icon_svg(kIconSparkle)
            .child(ToggleSwitch()
                .checked(dither_enabled->get())
                .on_change([&app, dither_enabled](bool on) {
                    dither_enabled->set(on);
                    if (app.window) app.window->set_dithering_enabled(on);
                }))
            .pointer_reveal(true),
        SettingsCard("分数 DPI 物理像素吸附")
            .description("在 125% / 150% 缩放屏下对 1px 轴对齐边框与分割线对齐物理像素网格")
            .header_icon_svg(kIconWindow)
            .child(ToggleSwitch()
                .checked(snap_enabled->get())
                .on_change([&app, snap_enabled](bool on) {
                    snap_enabled->set(on);
                    if (app.window) app.window->set_pixel_snapping_enabled(on);
                }))
            .pointer_reveal(true),

        Box().height(14.0f),

        // 分组二：导航与窗口
        Text("导航与窗口").font_size(13.5f).font_weight(FontWeight::SemiBold),
        Box().height(4.0f),
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
        SettingsCard("NavigationView 导航栏布局")
            .description("调整侧边栏展开模式、紧凑态或顶部水平导航")
            .header_icon_svg(kIconNav)
            .child(ComboBox {
                "Auto (响应式自动)",
                "Left (左侧固定)",
                "LeftCompact (左侧紧凑 48px)",
                "LeftMinimal (极简浮层)",
                "Top (顶部水平导航)"
            }
            .width(210.0f)
            .on_change([&app](int idx, const std::string&) {
                app.nav_mode.set(static_cast<NavigationPaneDisplayMode>(idx));
            })
            .bind_two_way(app.nav_mode_idx)),
#else
        SettingsExpander("NavigationView 导航栏布局")
            .description("调整侧边栏展开模式、紧凑态或顶部水平导航")
            .header_icon_svg(kIconNav)
            .expanded(true)
            .header_content(ComboBox {
                "Auto (响应式自动)",
                "Left (左侧固定)",
                "LeftCompact (左侧紧凑 48px)",
                "LeftMinimal (极简浮层)",
                "Top (顶部水平导航)"
            }
            .width(210.0f)
            .on_change([&app](int idx, const std::string&) {
                app.nav_mode.set(static_cast<NavigationPaneDisplayMode>(idx));
            })
            .bind_two_way(app.nav_mode_idx))
            .items({
                SettingsCard("窗口始终置顶 (Always on Top)")
                    .description("将 KTUI Gallery 主窗口固定在所有其他桌面窗口上方")
                    .is_nested(true)
                    .child(ToggleSwitch()
                        .checked(always_on_top->get())
                        .on_change([&app, always_on_top](bool on) {
                            always_on_top->set(on);
                            if (app.window) app.window->set_always_on_top(on);
                        })),
                SettingsCard("新建独立工具窗口")
                    .description("打开一个共享全局主题与响应式状态的多窗口实例")
                    .is_click_enabled(true)
                    .is_nested(true)
                    .on_click([&app]() { app.spawn_child_window(); })
            }),
#endif

        Box().height(14.0f),

        // 分组三：关于
        Text("关于").font_size(13.5f).font_weight(FontWeight::SemiBold),
        Box().height(4.0f),
        SettingsExpander("KerneTile KTUI Gallery")
            .description("2D 瓦片计算着色器渲染引擎 + C++20 声明式跨平台 UI 框架")
            .header_icon_svg(kIconInfo)
            .expanded(false)
            .header_content(Text(KTUI_GALLERY_VERSION).font_size(12.5f).bind(&RenderText::set_color, app.muted_text))
            .items({
                SettingsCard("渲染管线")
#if defined(__ANDROID__)
                    .description("Vulkan Compute 16x16 瓦片分箱 + Android Canvas 文本图集 + NanoSVG 矢量光栅化")
#elif defined(__EMSCRIPTEN__)
                    .description("WebGPU Compute 16x16 瓦片分箱 + 浏览器 Canvas 文本图集 + NanoSVG 矢量光栅化")
#elif defined(_WIN32)
                    .description(app.window && app.window->is_hardware_accelerated()
                        ? "当前使用 GPU 硬件加速渲染" : "当前使用 CPU 软件渲染")
#else
                    .description("KerneTile 2D 瓦片渲染引擎")
#endif
                    .is_nested(true),
                SettingsCard("复制仓库地址")
                    .description("https://github.com/Laster-dev/KerneTile")
                    .is_click_enabled(true)
                    .is_nested(true)
                    .on_click([]() {
                        Clipboard::set_text("https://github.com/Laster-dev/KerneTile");
                        Toast("https://github.com/Laster-dev/KerneTile")
                            .title("已复制仓库链接")
                            .severity(ToastSeverity::Success)
                            .show();
                    })
            })
    }
    .align_items(AlignItems::Stretch)
    .spacing(4.0f));
}

} // namespace gallery::pages
