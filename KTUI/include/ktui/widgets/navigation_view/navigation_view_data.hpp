#pragma once

#include <ktui/core/strings.hpp>

#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/widgets/widget.hpp>

#include <cstdint>
#include <ktui/core/fn.hpp>
#include <string>
#include <vector>

namespace ktui {

// WinUI 3 NavigationView 面板展示模式
enum class NavigationPaneDisplayMode : uint8_t {
    Auto = 0,        // 响应式自适应 (宽屏 Expanded / 中屏 Compact / 窄屏 Minimal)
    Left = 1,        // 左侧固定展开 (点击汉堡键在 Expanded <-> Compact 间切换)
    LeftCompact = 2, // 左侧紧凑图标栏 (48px)
    LeftMinimal = 3, // 极简隐藏模式 (仅显示汉堡键，点击以浮层滑出)
    Top = 4          // 顶部水平导航栏模式 (底部 3px 强调色滑动指示条)
};

// 导航项类型
enum class NavigationItemKind : uint8_t {
    Item = 0,
    Header = 1,
    Separator = 2
};

// 内置 WinUI 3 矢量线性图标 (无需外部字体/位图即可像素级锐利绘制)
enum class NavigationIcon : uint8_t {
    None = 0,
    Home,
    Controls,
    Inputs,
    Progress,
    ComboBox,
    Layout,
    Palette,
    Settings,
    Info,
    Star,
    Search,
    Folder,
    Code,
    Sparkles,
    // WinUI 3 Gallery 官方分类线性图标
    BasicInput,     // 方框内勾选 (Checkbox)
    Collections,    // 3x3 表格网格 (Grid)
    DateTime,       // 日历与时钟 (CalendarClock)
    Dialogs,        // 对话气泡 (Chat)
    LayoutPanel,    // 卡片布局框 (Layout)
    Media,          // 圆角播放框 (Play/Video)
    MenusToolbars,  // 软盘保存 (Save)
    Motion,         // 闪电 (Flash)
    Navigation,     // 三条横线 (Navigation)
    Scrolling,      // 上下双向箭头 (Scroll)
    System,         // 显示器/笔记本 (Laptop)
    Text,           // 大小写 Aa 字体 (TextFont)
    Windowing       // 双重叠窗口 (WindowMultiple)
};

// 导航项数据描述 (支持层级子项、InfoBadge 徽标、禁用态、自定义图标绘制器)
class NavigationViewItem {
public:
    NavigationViewItem() = default;
    NavigationViewItem(std::string label) { m_props.label = std::move(label); }
    NavigationViewItem(const char* label) { m_props.label = label ? label : ""; }
    NavigationViewItem(std::string id, std::string label, NavigationIcon icon = NavigationIcon::None) {
        m_props.id = std::move(id);
        m_props.label = std::move(label);
        m_props.icon = icon;
    }

    KTUI_FLUENT_PROP(NavigationViewItem, m_props.id, id, std::string)
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.label, label, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.kind, kind, NavigationItemKind)
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.icon, icon, NavigationIcon)
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.badge, badge, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.disabled, disabled, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.expanded, expanded, bool)
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.children, children, std::vector<NavigationViewItem>)
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.icon_painter, icon_painter, Fn<void(PaintContext&, Rect, Color)>)

    NavigationViewItem& children(std::initializer_list<NavigationViewItem> list) & {
        m_props.children.assign(list.begin(), list.end());
        return *this;
    }
    NavigationViewItem&& children(std::initializer_list<NavigationViewItem> list) && {
        m_props.children.assign(list.begin(), list.end());
        return std::move(*this);
    }

    [[nodiscard]] const std::string& id() const noexcept { return m_props.id; }
    [[nodiscard]] const std::string& label() const noexcept { return m_props.label; }
    [[nodiscard]] NavigationItemKind kind() const noexcept { return m_props.kind; }
    [[nodiscard]] NavigationIcon icon() const noexcept { return m_props.icon; }
    [[nodiscard]] const std::string& badge() const noexcept { return m_props.badge; }
    [[nodiscard]] bool disabled() const noexcept { return m_props.disabled; }
    [[nodiscard]] bool expanded() const noexcept { return m_props.expanded; }
    [[nodiscard]] std::vector<NavigationViewItem>& children() noexcept { return m_props.children; }
    [[nodiscard]] const std::vector<NavigationViewItem>& children() const noexcept { return m_props.children; }
    [[nodiscard]] const Fn<void(PaintContext&, Rect, Color)>& icon_painter() const noexcept { return m_props.icon_painter; }

    static NavigationViewItem header(std::string title);
    static NavigationViewItem separator();

    [[nodiscard]] const std::string& effective_id() const noexcept {
        return m_props.id.empty() ? m_props.label : m_props.id;
    }

private:
    struct Props {
        std::string id;
        std::string label;
        NavigationItemKind kind{NavigationItemKind::Item};
        NavigationIcon icon{NavigationIcon::None};
        std::string badge;
        bool disabled{false};
        bool expanded{false};
        std::vector<NavigationViewItem> children;
        Fn<void(PaintContext&, Rect, Color)> icon_painter{nullptr};
    } m_props;
};

// NavigationView 数据层契约
struct NavigationViewData {
    std::vector<NavigationViewItem> menu_items;
    std::vector<NavigationViewItem> footer_items;

    std::string selected_id;
    std::string pane_title;
    std::string header;

    NavigationPaneDisplayMode pane_display_mode{NavigationPaneDisplayMode::Auto};
    bool is_pane_open{true};
    bool is_pane_toggle_button_visible{true};
    bool is_back_button_visible{true};
    bool is_back_enabled{false};
    bool is_settings_visible{true};
    bool is_search_box_visible{false};
    std::string search_placeholder{FrameworkStrings::current().nav_search_placeholder};
    std::string settings_label{FrameworkStrings::current().nav_settings_label};
    std::string settings_id{"__settings__"};

    float open_pane_length{240.0f};             // 展开宽度 (WinUI 3 默认 240~320px)
    float compact_pane_length{48.0f};           // 紧凑图标栏宽度 (WinUI 3 48px)
    float compact_mode_threshold_width{641.0f}; // WinUI 3 CompactModeThresholdWidth
    float expanded_mode_threshold_width{900.0f};// WinUI 3 ExpandedModeThresholdWidth

    Fn<void(const std::string&)> on_selection_changed{nullptr};
    Fn<void()> on_back_requested{nullptr};
    Fn<void(bool)> on_pane_toggled{nullptr};
    std::optional<bool> enable_pointer_reveal{std::nullopt};
    PopupPresentationMode popup_mode{PopupPresentationMode::Auto};
};

enum class NavigationChromeButton : uint8_t {
    None = 0,
    Back = 1,
    Toggle = 2
};

struct NavigationFlatRow {
    const NavigationViewItem* item{nullptr};
    const NavigationViewItem* parent{nullptr};
    int depth{0};
    bool is_footer{false};
    bool is_settings{false};
    float height{36.0f};
};

struct NavigationTopItemLayout {
    const NavigationViewItem* item{nullptr};
    Rect rect{};
    bool is_settings{false};
};

} // namespace ktui
