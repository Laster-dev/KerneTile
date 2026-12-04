#include "../gallery_pages.hpp"
#include <string>
#include <vector>

using namespace ktui;

namespace gallery::pages {

namespace {

enum class TileCategory : uint8_t {
    Input = 0,
    Layout,
    Text,
    Collections,
    Navigation,
    Dialogs,
    Status,
    Media,
    System
};

// 细粒度 Fluent 矢量图标（24x24 viewBox，避免同类控件全部重复同一图标）
enum class TileGlyph : uint8_t {
    Button = 0,
    Toggle,
    Dropdown,
    Segmented,
    CheckBox,
    Radio,
    Slider,
    Flex,
    Wrap,
    Grid,
    Layers,
    Split,
    Eye,
    Expander,
    SettingsCard,
    Text,
    TextInput,
    Search,
    Password,
    Number,
    Tree,
    List,
    Table,
    Nav,
    Tabs,
    Breadcrumb,
    Toolbar,
    Menu,
    Dialog,
    Folder,
    Info,
    Badge,
    Progress,
    Spinner,
    Toast,
    Tooltip,
    Image,
    Vector,
    Person,
    DragDrop
};

struct TileItem {
    const char* title;
    const char* desc;
    const char* route_id;
    TileCategory category;
    TileGlyph glyph;
    const char* badge{nullptr};
};

struct CategoryPalette {
    Color icon_tint;
    Color icon_bg;
    Color badge_bg;
    Color badge_text;
};

CategoryPalette category_palette(TileCategory cat) noexcept {
    Color c{0.18f, 0.62f, 0.98f, 1.0f};
    switch (cat) {
        case TileCategory::Input:       c = Color{0.16f, 0.60f, 0.98f, 1.0f}; break;
        case TileCategory::Layout:      c = Color{0.44f, 0.52f, 0.96f, 1.0f}; break;
        case TileCategory::Text:        c = Color{0.10f, 0.72f, 0.64f, 1.0f}; break;
        case TileCategory::Collections: c = Color{0.92f, 0.62f, 0.18f, 1.0f}; break;
        case TileCategory::Navigation:  c = Color{0.62f, 0.44f, 0.96f, 1.0f}; break;
        case TileCategory::Dialogs:     c = Color{0.92f, 0.36f, 0.54f, 1.0f}; break;
        case TileCategory::Status:      c = Color{0.20f, 0.74f, 0.40f, 1.0f}; break;
        case TileCategory::Media:       c = Color{0.94f, 0.52f, 0.24f, 1.0f}; break;
        case TileCategory::System:      c = Color{0.38f, 0.62f, 0.88f, 1.0f}; break;
    }
    return CategoryPalette{
        .icon_tint  = c,
        .icon_bg    = Color{c.r, c.g, c.b, 0.13f},
        .badge_bg   = Color{c.r, c.g, c.b, 0.15f},
        .badge_text = c
    };
}

const char* glyph_svg_path(TileGlyph g) noexcept {
    switch (g) {
        case TileGlyph::Button:
            return "M5 7h14a3 3 0 0 1 3 3v4a3 3 0 0 1-3 3H5a3 3 0 0 1-3-3v-4a3 3 0 0 1 3-3zm0 2a1 1 0 0 0-1 1v4a1 1 0 0 0 1 1h14a1 1 0 0 0 1-1v-4a1 1 0 0 0-1-1H5zm4 2h6v2H9v-2z";
        case TileGlyph::Toggle:
            return "M17 7H7a5 5 0 0 0 0 10h10a5 5 0 0 0 0-10zm0 8a3 3 0 1 1 0-6 3 3 0 0 1 0 6z";
        case TileGlyph::Dropdown:
            return "M4 6h16a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2zm0 2v8h16V8H4zm10.5 2.5L17 13l2.5-2.5h-5zM6 11h6v2H6v-2z";
        case TileGlyph::Segmented:
            return "M4 6h16a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2zm0 2v8h5V8H4zm7 0v8h9V8h-9z";
        case TileGlyph::CheckBox:
            return "M5 3h14a2 2 0 0 1 2 2v14a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2zm5.2 13.4l6.3-6.3-1.4-1.4-4.9 4.9-2.3-2.3-1.4 1.4 3.7 3.7z";
        case TileGlyph::Radio:
            return "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zm0 2a7 7 0 1 1 0 14 7 7 0 0 1 0-14zm0 3.5a3.5 3.5 0 1 0 0 7 3.5 3.5 0 0 0 0-7z";
        case TileGlyph::Slider:
            return "M3 11h6.2a3 3 0 0 1 5.6 0H21v2h-6.2a3 3 0 0 1-5.6 0H3v-2zm9-1a2 2 0 1 0 0 4 2 2 0 0 0 0-4z";
        case TileGlyph::Flex:
            return "M3 5h5v14H3V5zm6.5 0h5v14h-5V5zM16 5h5v14h-5V5z";
        case TileGlyph::Wrap:
            return "M3 5h8v5H3V5zm10 0h8v5h-8V5zM3 12h6v5H3v-5zm8 0h10v5H11v-5z";
        case TileGlyph::Grid:
            return "M3 3h8v8H3V3zm10 0h8v8h-8V3zM3 13h8v8H3v-8zm10 0h8v8h-8v-8z";
        case TileGlyph::Layers:
            return "M12 3l9 4.5-9 4.5-9-4.5L12 3zm0 11.2l7-3.5 2 1-9 4.5-9-4.5 2-1 7 3.5zm0 4l7-3.5 2 1-9 4.5-9-4.5 2-1 7 3.5z";
        case TileGlyph::Split:
            return "M3 4h18v16H3V4zm2 2v12h6V6H5zm8 0v12h6V6h-6z";
        case TileGlyph::Eye:
            return "M12 5C6.5 5 2.4 8.4 1 12c1.4 3.6 5.5 7 11 7s9.6-3.4 11-7c-1.4-3.6-5.5-7-11-7zm0 11a4 4 0 1 1 0-8 4 4 0 0 1 0 8zm0-6a2 2 0 1 0 0 4 2 2 0 0 0 0-4z";
        case TileGlyph::Expander:
            return "M4 5h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2zm0 2v3h16V7H4zm0 5v5h16v-5H4zm12.5-4.2L18 9.2l1.5-1.4h-3z";
        case TileGlyph::SettingsCard:
            return "M3 5h18a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H3a2 2 0 0 1-2-2V7a2 2 0 0 1 2-2zm2 4v6h4V9H5zm6 1v2h8v-2h-8zm0 3v2h5v-2h-5z";
        case TileGlyph::Text:
            return "M4 5h16v3h-6.5v11h-3V8H4V5z";
        case TileGlyph::TextInput:
            return "M3 6h18a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H3a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2zm0 2v8h18V8H3zm3 1.5h2v5H6v-5z";
        case TileGlyph::Search:
            return "M10.5 3a7.5 7.5 0 1 0 4.6 13.4l4.2 4.2 1.4-1.4-4.2-4.2A7.5 7.5 0 0 0 10.5 3zm0 2a5.5 5.5 0 1 1 0 11 5.5 5.5 0 0 1 0-11z";
        case TileGlyph::Password:
            return "M7 10V7a5 5 0 0 1 10 0v3h2a2 2 0 0 1 2 2v7a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-7a2 2 0 0 1 2-2h2zm2 0h6V7a3 3 0 0 0-6 0v3z";
        case TileGlyph::Number:
            return "M9 4l-1 4H4v2h3.5l-1 4H3v2h3l-1 4h2l1-4h4l-1 4h2l1-4h3v-2h-2.5l1-4H20V8h-3l1-4h-2l-1 4h-4l1-4H9zm1.5 6h4l-1 4h-4l1-4z";
        case TileGlyph::Tree:
            return "M4 4h6v4H4V4zm2 6v8h4v-2H8v-2h2v-2H8v-2H6zm6 1h8v3h-8v-3zm0 5h8v3h-8v-3z";
        case TileGlyph::List:
            return "M4 6h3v3H4V6zm5 0h11v3H9V6zm-5 5h3v3H4v-3zm5 0h11v3H9v-3zm-5 5h3v3H4v-3zm5 0h11v3H9v-3z";
        case TileGlyph::Table:
            return "M3 4h18a1 1 0 0 1 1 1v14a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V5a1 1 0 0 1 1-1zm1 5v4h7V9H4zm9 0v4h7V9h-7zm-9 6v3h7v-3H4zm9 0v3h7v-3h-7z";
        case TileGlyph::Nav:
            return "M3 4h18v16H3V4zm2 2v12h4V6H5zm6 0v12h8V6h-8z";
        case TileGlyph::Tabs:
            return "M3 5h6l2 2h10v12H3V5zm2 4v8h14V9H5z";
        case TileGlyph::Breadcrumb:
            return "M3 9h5v6H3V9zm7 1l2 2-2 2v-4zm4-1h7v6h-7V9z";
        case TileGlyph::Toolbar:
            return "M3 5h18v5H3V5zm0 7h18v7H3v-7zm2-5v1h3V7H5zm5 0v1h3V7h-3zm5 0v1h4V7h-4z";
        case TileGlyph::Menu:
            return "M5 4h14a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zm2 4v2h10V8H7zm0 4v2h10v-2H7zm0 4v2h7v-2H7z";
        case TileGlyph::Dialog:
            return "M4 4h16a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2h-6l-4 3v-3H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zm2 4v2h12V8H6zm0 4v2h8v-2H6z";
        case TileGlyph::Folder:
            return "M3 5h6l2 2h10a1 1 0 0 1 1 1v10a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a1 1 0 0 1 1-1z";
        case TileGlyph::Info:
            return "M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20zm1 15h-2v-6h2v6zm0-8h-2V7h2v2z";
        case TileGlyph::Badge:
            return "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zm1 13h-2V9.8l-1.6.9-.9-1.6L11.3 7H13v9z";
        case TileGlyph::Progress:
            return "M3 10h18a2 2 0 0 1 0 4H3a2 2 0 0 1 0-4zm0 1.5a.5.5 0 0 0 0 1h11v-1H3z";
        case TileGlyph::Spinner:
            return "M12 3a9 9 0 1 1-8.5 6h2.2A7 7 0 1 0 12 5V3z";
        case TileGlyph::Toast:
            return "M4 6h16a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2zm2 3v2h12V9H6zm0 4v2h8v-2H6z";
        case TileGlyph::Tooltip:
            return "M4 4h16a2 2 0 0 1 2 2v9a2 2 0 0 1-2 2h-5l-3 3-3-3H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2z";
        case TileGlyph::Image:
            return "M4 4h16a2 2 0 0 1 2 2v12a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zm4.5 4a1.5 1.5 0 1 0 0 3 1.5 1.5 0 0 0 0-3zM5 17h14l-4.5-6-3.5 4.5-2.5-3L5 17z";
        case TileGlyph::Vector:
            return "M4 18L12 4l8 14H4zm8-9.5L7.6 16h8.8L12 8.5z";
        case TileGlyph::Person:
            return "M12 4a4 4 0 1 1 0 8 4 4 0 0 1 0-8zm0 10c4.4 0 8 2.2 8 5v1H4v-1c0-2.8 3.6-5 8-5z";
        case TileGlyph::DragDrop:
            return "M4 4h11v11H4V4zm2 2v7h7V6H6zm11 3h3v11H9v-3h2v1h7v-7h-1V9z";
    }
    return "M12 2a10 10 0 1 0 0 20 10 10 0 0 0 0-20z";
}

// ============================================================================
// 自定义样式控件：GalleryTileCard（纯 Fluent 2 风格，100% 内置控件组合，零自绘）
// - 标准 Fluent 2 卡片表面亮度分层 + 1px 发丝边框（无黑底脏影）
// - 悬停原生 Pointer Reveal 径向柔光跟随 + 平滑表面提亮（零抖动）
// - 点击轻微触感缩放反馈
// ============================================================================
struct GalleryTileCard {
    std::string title;
    std::string description;
    TileCategory category{TileCategory::Input};
    TileGlyph glyph{TileGlyph::Button};
    std::string badge;
    std::function<void()> on_click;

    operator WidgetPtr() const {
        const CategoryPalette pal = category_palette(category);

        std::vector<WidgetPtr> title_row_children;
        title_row_children.push_back(Expanded {
            .child = Text {
                .text = title,
                .font_size = 13.5f,
                .font_weight = FontWeight::SemiBold,
                .overflow = TextOverflow::Ellipsis
            }
        });
        if (!badge.empty()) {
            title_row_children.push_back(Box {
                .background_color = pal.badge_bg,
                .corner_radius = 9.0f,
                .padding = EdgeInsets(2.0f, 7.0f),
                .child = Text {
                    .text = badge,
                    .font_size = 10.0f,
                    .color = pal.badge_text,
                    .font_weight = FontWeight::SemiBold
                }
            });
        }

        return Box {
            .border_width = 1.0f,
            .corner_radius = 8.0f,
            .padding = EdgeInsets(14.0f, 15.0f),
            .theme_card = true,
            .tactile_press = true,
            .tactile_press_scale = 0.988f,
            .tactile_tilt_shift = 0.0f,
            .child = HStack {
                .align_items = AlignItems::Center,
                .spacing = 13.0f,
                .children = {
                    Box {
                        .width = 42.0f,
                        .height = 42.0f,
                        .background_color = pal.icon_bg,
                        .corner_radius = 8.0f,
                        .alignment = Alignment::center(),
                        .child = Svg {
                            .path = glyph_svg_path(glyph),
                            .viewbox_size = 24.0f,
                            .fill = true,
                            .width = 20.0f,
                            .height = 20.0f,
                            .tint = pal.icon_tint
                        }
                    },
                    Expanded {
                        .child = VStack {
                            .align_items = AlignItems::Stretch,
                            .spacing = 4.0f,
                            .children = {
                                HStack {
                                    .align_items = AlignItems::Center,
                                    .spacing = 6.0f,
                                    .children = std::move(title_row_children)
                                },
                                Text {
                                    .text = description,
                                    .font_size = 11.5f,
                                    .overflow = TextOverflow::Wrap,
                                    .role = TextRole::Secondary,
                                    .max_lines = 2
                                }
                            }
                        }
                    }
                }
            },
            .pointer_reveal = true,
            .on_click = on_click
        };
    }
};

WidgetPtr make_hero_stat_pill(const char* value, const char* label) {
    return Box {
        .border_width = 1.0f,
        .corner_radius = 8.0f,
        .padding = EdgeInsets(10.0f, 14.0f),
        .theme_card = true,
        .min_width = 86.0f,
        .child = VStack {
            .align_items = AlignItems::FlexStart,
            .spacing = 2.0f,
            .children = {
                Text {
                    .text = value,
                    .font_size = 20.0f,
                    .font_weight = FontWeight::SemiBold,
                    .role = TextRole::Accent
                },
                Text {
                    .text = label,
                    .font_size = 11.0f,
                    .role = TextRole::Muted
                }
            }
        }
    };
}

// 首页顶部 Fluent 2 Hero Banner（清爽微透强调色层 + 简洁指标胶囊，纯内置控件组合）
WidgetPtr make_hero_banner(GalleryApp& app) {
    return Box {
        .background_color = Color{0.00f, 0.47f, 0.84f, 0.085f},
        .border_color = Color{0.32f, 0.72f, 1.00f, 0.16f},
        .border_width = 1.0f,
        .corner_radius = 10.0f,
        .padding = EdgeInsets(24.0f, 28.0f),
        .child = HStack {
            .align_items = AlignItems::Center,
            .spacing = 24.0f,
            .children = {
                Expanded {
                    .child = VStack {
                        .align_items = AlignItems::FlexStart,
                        .spacing = 10.0f,
                        .children = {
                            HStack {
                                .align_items = AlignItems::Center,
                                .spacing = 10.0f,
                                .children = {
                                    Text {
                                        .text = "KTUI Gallery",
                                        .font_size = 28.0f,
                                        .font_weight = FontWeight::SemiBold
                                    },
                                    Box {
                                        .background_color = Color{0.0f, 0.47f, 0.84f, 0.16f},
                                        .border_color = Color{0.38f, 0.80f, 1.0f, 0.28f},
                                        .border_width = 1.0f,
                                        .corner_radius = 10.0f,
                                        .padding = EdgeInsets(3.0f, 9.0f),
                                        .child = Text {
                                            .text = "v1.5.1 | C++20",
                                            .font_size = 11.0f,
                                            .font_weight = FontWeight::SemiBold,
                                            .role = TextRole::Accent
                                        }
                                    }
                                }
                            },
                            Text {
                                .text = "基于 C++20 的超轻量跨平台 Fluent 2 / WinUI 3 声明式 UI 框架，涵盖原生控件、响应式布局与硬件计算渲染",
                                .font_size = 13.0f,
                                .overflow = TextOverflow::Wrap,
                                .role = TextRole::Secondary
                            },
                            Wrap {
                                .spacing = 8.0f,
                                .run_spacing = 8.0f,
                                .children = {
                                    Button {
                                        .text = "探索基础控件",
                                        .variant = ButtonVariant::Accent,
                                        .on_click = [&app]() { app.nav_selected.set("button"); }
                                    },
                                    Button {
                                        .text = "外观与材质设置",
                                        .variant = ButtonVariant::Standard,
                                        .on_click = [&app]() { app.nav_selected.set("__settings__"); }
                                    },
                                    Button {
                                        .text = "关于 KerneTile",
                                        .variant = ButtonVariant::Subtle,
                                        .on_click = [&app]() { app.nav_selected.set("about"); }
                                    }
                                }
                            }
                        }
                    }
                },
                HStack {
                    .align_items = AlignItems::Center,
                    .spacing = 10.0f,
                    .children = {
                        make_hero_stat_pill("46", "原生控件"),
                        make_hero_stat_pill("8", "布局容器"),
                        make_hero_stat_pill("5", "跨平台后端")
                    }
                }
            }
        }
    };
}

WidgetPtr make_tile_section(GalleryApp& app, const std::string& title,
                            const std::string& subtitle,
                            std::initializer_list<TileItem> items) {
    std::vector<WidgetPtr> cards;
    cards.reserve(items.size());
    for (const auto& item : items) {
        const std::string route = item.route_id ? item.route_id : "";
        cards.push_back(GalleryTileCard {
            .title = item.title ? item.title : "",
            .description = item.desc ? item.desc : "",
            .category = item.category,
            .glyph = item.glyph,
            .badge = item.badge ? item.badge : "",
            .on_click = [&app, route]() {
                if (!route.empty()) {
                    app.nav_selected.set(route);
                }
            }
        });
    }
    return VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 10.0f,
        .children = {
            HStack {
                .align_items = AlignItems::Center,
                .spacing = 8.0f,
                .children = {
                    Text {
                        .text = title,
                        .font_size = 16.5f,
                        .font_weight = FontWeight::SemiBold
                    },
                    InfoBadge {
                        .value = static_cast<int>(items.size()),
                        .severity = InfoBadgeSeverity::Informational
                    }
                }
            },
            Text {
                .text = subtitle,
                .font_size = 12.0f,
                .overflow = TextOverflow::Wrap,
                .role = TextRole::Muted
            },
            // 框架内置 ResponsiveGrid：每行至少 2 列，单卡宽超 310px 自动增列并等比收窄，铺满无留白
            ResponsiveGrid {
                .max_item_width = 310.0f,
                .min_columns = 2,
                .column_spacing = 12.0f,
                .row_spacing = 12.0f,
                .cell_height = 86.0f,
                .children = std::move(cards)
            }
        }
    };
}

} // namespace

WidgetPtr build_home_page(GalleryApp& app) {
    return app.make_scroll_page(VStack {
        .align_items = AlignItems::Stretch,
        .spacing = 24.0f,
        .children = {
            make_hero_banner(app),

            // 精选与最新更新
            make_tile_section(app, "精选与最新组件", "近期新增或重点打磨的 Fluent 2 体验与原生系统能力", {
                {"ResponsiveGrid", "无留白响应式等宽自适应网格，自动增列与收缩",       "layout_responsive_grid", TileCategory::Layout,      TileGlyph::Grid,         "New"},
                {"Canvas 自由绘图","交互式自由绘图画布，支持手绘、几何图形与撤销",       "canvas",                 TileCategory::Media,       TileGlyph::Vector,       "New"},
                {"Chart 数据图表", "原生波形图、折线图、柱形图与扇形/环形图可视化",      "chart",                  TileCategory::Media,       TileGlyph::Progress,     "New"},
                {"SettingsCard",   "WinUI 3 设置卡片与可展开分组，支持图标与尾部控件",   "settings_card",          TileCategory::Layout,      TileGlyph::SettingsCard, "New"},
                {"Image 位图动图", "内置 PNG/JPEG/BMP/GIF 解码，支持多帧动图同步播放",   "image",                  TileCategory::Media,       TileGlyph::Image,        "New"},
                {"FileDialog",     "跨平台原生系统打开/保存文件与目录选择对话框",        "file_dialog",            TileCategory::Dialogs,     TileGlyph::Folder,       "New"}
            }),

            // 1. 基本输入 (10)
            make_tile_section(app, "基本输入", "按钮、开关、复选框、单选组、下拉框与滑块等核心交互控件", {
                {"Button",           "标准、强调、微妙与危险变体，含涟漪与触感按压", "button",            TileCategory::Input, TileGlyph::Button},
                {"ToggleButton",     "支持按下锁定切换状态的双态按钮",               "toggle_button",     TileCategory::Input, TileGlyph::Toggle},
                {"DropDownButton",   "点击弹出菜单浮层的下拉与拆分按钮",             "dropdown_button",   TileCategory::Input, TileGlyph::Dropdown},
                {"SegmentedControl", "带弹簧滑块指示器的分段选择器",                 "segmented_control", TileCategory::Input, TileGlyph::Segmented},
                {"CheckBox",         "支持勾选、未勾选与不确定三态的复选框",         "checkbox",          TileCategory::Input, TileGlyph::CheckBox},
                {"ToggleSwitch",     "物理弹簧阻尼切换开关，支持鼠标与触控拖动",     "toggle_switch",     TileCategory::Input, TileGlyph::Toggle},
                {"RadioButton",      "互斥单选按钮组，带缩放动画圆点",               "radio_button",      TileCategory::Input, TileGlyph::Radio},
                {"RadioCard",        "带标题与描述的卡片式单选选择器",               "radio_card",        TileCategory::Input, TileGlyph::SettingsCard},
                {"ComboBox",         "流畅展开下拉列表，支持键盘导航与滚动定位",     "combobox",          TileCategory::Input, TileGlyph::Dropdown},
                {"Slider",           "连续与步进滑动条，支持悬停提示气泡与刻度",     "slider",            TileCategory::Input, TileGlyph::Slider}
            }),

            // 2. 布局与容器 (9)
            make_tile_section(app, "布局与容器", "纯 C++20 双通道 Flex、流式换行、响应式网格、叠层与折叠容器", {
                {"Flex (HStack/VStack)", "水平/垂直弹性盒布局，支持权重伸缩与间距",  "layout_flex",       TileCategory::Layout, TileGlyph::Flex},
                {"Wrap 流式换行",        "子元素超出宽度自动折行的流式布局容器",     "layout_wrap",       TileCategory::Layout, TileGlyph::Wrap},
                {"Grid 二维网格",         "支持像素、比例与跨列合并的二维网格布局",    "layout_grid",            TileCategory::Layout, TileGlyph::Grid},
                {"ResponsiveGrid 自适应", "每行至少 N 列、超最大宽度自动增列无留白",   "layout_responsive_grid", TileCategory::Layout, TileGlyph::Grid, "New"},
                {"ZStack & Positioned",  "绝对/相对定位层叠容器，适合徽章与浮层",    "layout_zstack",     TileCategory::Layout, TileGlyph::Layers},
                {"Align & AspectRatio",  "精准对齐容器与固定宽高比约束包装器",       "layout_align",      TileCategory::Layout, TileGlyph::Wrap},
                {"SplitView 可拖拽分隔", "可拖动分割线的双面板分栏布局",             "layout_split_view", TileCategory::Layout, TileGlyph::Split},
                {"Visibility 显隐控制",  "动态切换可见、占位隐藏与折叠不占位状态",   "layout_visibility", TileCategory::Layout, TileGlyph::Eye},
                {"Expander",             "带平滑展开/收起过渡动画的可折叠面板",      "expander",          TileCategory::Layout, TileGlyph::Expander},
                {"SettingsCard",         "标准设置项卡片与 SettingsExpander 组合",   "settings_card",     TileCategory::Layout, TileGlyph::SettingsCard, "New"}
            }),

            // 3. 文本与数值 (7)
            make_tile_section(app, "文本与数值", "完整 IME 组合输入、选区编辑、撤销重做、自动补全与数值微调", {
                {"Label",          "语义化排版角色、字重、省略号与多行换行文本", "label",            TileCategory::Text, TileGlyph::Text},
                {"TextBox",        "单行编辑框，含撤销重做、剪贴板与触控手柄",   "textbox",          TileCategory::Text, TileGlyph::TextInput},
                {"TextArea",       "多行文本编辑器，支持行号滚动与平滑光标",     "text_area",        TileCategory::Text, TileGlyph::List},
                {"AutoSuggestBox", "带实时模糊联想与浮层候选列表的搜索输入框",   "auto_suggest_box", TileCategory::Text, TileGlyph::Search},
                {"GhostTextBox",   "静态如文本、点击即编辑的无边框输入框",       "pro_ghost_text",   TileCategory::Text, TileGlyph::TextInput, "New"},
                {"PasswordBox",    "支持明文窥视切换的安全密码输入框",           "password_box",     TileCategory::Text, TileGlyph::Password},
                {"NumberBox",      "带增减微调按钮、范围限制与步进的数值框",     "number_box",       TileCategory::Text, TileGlyph::Number}
            }),

            // 4. 集合与数据 (3)
            make_tile_section(app, "集合与数据", "面向海量数据的高性能视口虚拟化树、列表与数据表格", {
                {"TreeView",    "多级可展开节点树，支持复选级联与拖拽高亮",   "tree_view",    TileCategory::Collections, TileGlyph::Tree},
                {"VirtualList", "O(1) 视口虚拟化长列表，万条数据保持高帧率",  "virtual_list", TileCategory::Collections, TileGlyph::List},
                {"DataGrid",    "固定表头、点击排序、列宽调整与多选数据表格", "data_grid",    TileCategory::Collections, TileGlyph::Table}
            }),

            // 5. 导航、菜单与工具栏 (5)
            make_tile_section(app, "导航、菜单与工具栏", "自适应侧边/顶部导航栏、多标签页、面包屑与命令栏", {
                {"NavigationView", "响应式侧边/紧凑/顶部导航容器与页面过渡", "navigation_view", TileCategory::Navigation, TileGlyph::Nav},
                {"TabView",        "可新增、关闭与拖拽重排的多标签页视图",   "tab_view",        TileCategory::Navigation, TileGlyph::Tabs},
                {"BreadcrumbBar",  "层级路径面包屑导航，支持窄屏自动折叠",   "breadcrumb_bar",  TileCategory::Navigation, TileGlyph::Breadcrumb},
                {"CommandBar",     "带溢出菜单折叠的 Fluent 2 顶部命令栏",   "command_bar",     TileCategory::Navigation, TileGlyph::Toolbar},
                {"MenuFlyout",     "支持多级子菜单、分隔线与快捷键的右键菜单","menu_flyout",     TileCategory::Navigation, TileGlyph::Menu}
            }),

            // 6. 状态、反馈与弹窗 (8)
            make_tile_section(app, "状态、反馈与弹窗", "模态对话框、系统文件框、内联提示条、进度指示与轻提示", {
                {"ContentDialog", "模态确认/输入对话框，支持背景遮罩与回车", "content_dialog", TileCategory::Dialogs, TileGlyph::Dialog},
                {"FileDialog",    "调用系统原生文件打开/保存与文件夹选择器", "file_dialog",    TileCategory::Dialogs, TileGlyph::Folder, "New"},
                {"InfoBar",       "信息、成功、警告、错误四级内联横幅提示",  "info_bar",       TileCategory::Status,  TileGlyph::Info},
                {"InfoBadge",     "数字、圆点与图标角标，适合消息未读提醒",  "info_badge",     TileCategory::Status,  TileGlyph::Badge},
                {"ProgressBar",   "确定进度与不确定流光动画线性进度条",      "progress_bar",   TileCategory::Status,  TileGlyph::Progress},
                {"ProgressRing",  "平滑矢量弧线旋转加载圆环",                "progress_ring",  TileCategory::Status,  TileGlyph::Spinner},
                {"Toast",         "支持窗口内与系统级桌面角落堆叠的通知",    "toast",          TileCategory::Status,  TileGlyph::Toast},
                {"Tooltip",       "悬停延迟浮现、自动避让屏幕边缘的提示框",  "tooltip",        TileCategory::Status,  TileGlyph::Tooltip}
            }),

            // 7. 媒体、图表与系统集成 (6)
            make_tile_section(app, "媒体、图表与系统集成", "自由绘图画布、数据图表、位图动图、矢量图标与系统拖放", {
                {"Canvas 自由绘图","支持画笔、直线、矩形、圆形与橡皮擦的绘图板", "canvas",         TileCategory::Media,  TileGlyph::Vector,   "New"},
                {"Chart 数据图表", "原生波形图、柱形图、扇形图与环形图可视化",   "chart",          TileCategory::Media,  TileGlyph::Progress, "New"},
                {"Image 位图动图", "支持 Fill/Uniform/Cover 缩放与 GIF 动图",    "image",          TileCategory::Media,  TileGlyph::Image,    "New"},
                {"NanoSVG 矢量",   "内置无依赖 SVG 解析与高 DPI 矢量光栅化",     "svg",            TileCategory::Media,  TileGlyph::Vector},
                {"PersonPicture",  "支持头像照片、首字母缩写与在线状态圆环",     "person_picture", TileCategory::Media,  TileGlyph::Person},
                {"Drag & Drop",    "组件间拖拽排序与桌面文件拖入窗口回调",       "drag_drop",      TileCategory::System, TileGlyph::DragDrop, "New"}
            })
        }
    });
}

} // namespace gallery::pages
