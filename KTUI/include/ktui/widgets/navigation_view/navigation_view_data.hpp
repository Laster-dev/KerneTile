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
    Item = 0, ///< 普通可点击导航项
    Header = 1, ///< 分组标题行（不可点击）
    Separator = 2 ///< 水平分割线
};

// 内置 WinUI 3 矢量线性图标 (无需外部字体/位图即可像素级锐利绘制)
enum class NavigationIcon : uint8_t {
    None = 0, ///< 无图标
    Home, ///< 主页图标
    Controls, ///< 控件图标
    Inputs, ///< 输入图标
    Progress, ///< 进度图标
    ComboBox, ///< 下拉框图标
    Layout, ///< 布局图标
    Palette, ///< 调色板图标
    Settings, ///< 设置齿轮图标
    Info, ///< 信息图标
    Star, ///< 星标图标
    Search, ///< 搜索放大镜图标
    Folder, ///< 文件夹图标
    Code, ///< 代码图标
    Sparkles, ///< 闪光/特效图标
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

    KTUI_FLUENT_PROP(NavigationViewItem, m_props.id, id, std::string) ///< 唯一字符串标识符
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.label, label, std::string) ///< 旁侧说明标签文本
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.kind, kind, NavigationItemKind) ///< 导航项类型（普通项 / 分组标题 / 分割线）
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.icon, icon, NavigationIcon) ///< 图标字符或图标标识
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.badge, badge, std::string) ///< 导航项右侧显示的数字或状态徽章
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.disabled, disabled, bool) ///< 是否禁用控件（禁用后不响应输入并降低对比度）
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.expanded, expanded, bool) ///< 当前是否处于展开状态
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.children, children, std::vector<NavigationViewItem>) ///< 子控件或子节点集合
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.icon_painter, icon_painter, Fn<void(PaintContext&, Rect, Color)>) ///< 自定义矢量图标绘制回调
    KTUI_FLUENT_PROP_NOEXCEPT(NavigationViewItem, m_props.selects_on_invoked, selects_on_invoked, bool) ///< 点击时是否选中该导航项（false 表示纯动作按钮）
    KTUI_FLUENT_PROP(NavigationViewItem, m_props.on_click, on_click, Fn<void()>) ///< 点击该导航项时触发的自定义动作回调

    NavigationViewItem& children(std::initializer_list<NavigationViewItem> list) & { ///< 子控件或子节点集合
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
    [[nodiscard]] bool selects_on_invoked() const noexcept { return m_props.selects_on_invoked; }
    [[nodiscard]] const Fn<void()>& on_click() const noexcept { return m_props.on_click; }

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
        bool selects_on_invoked{true};
        Fn<void()> on_click{nullptr};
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
    Fn<void(PaintContext&, Rect, Color)> settings_icon_painter{nullptr};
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
