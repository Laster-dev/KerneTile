#pragma once

#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <string>

namespace ktui {

// 跨平台无障碍语义角色 (对齐 Win32 UIA ControlType 与 WAI-ARIA Role)
enum class A11yRole : uint8_t {
    None = 0,
    Window,
    Group,
    Button,
    ToggleButton,
    CheckBox,
    RadioButton,
    Switch,
    TextField,
    MultilineTextField,
    PasswordField,
    Slider,
    ComboBox,
    List,
    ListItem,
    Tab,
    TabList,
    Tree,
    TreeItem,
    Menu,
    MenuItem,
    Dialog,
    StaticText,
    Heading,
    ProgressBar,
    ScrollArea,
    Toolbar,
    Image,
    Link
};

// 无障碍状态位掩码
enum A11yState : uint32_t {
    A11yState_None      = 0u,
    A11yState_Focusable = 1u << 0,
    A11yState_Focused   = 1u << 1,
    A11yState_Disabled  = 1u << 2,
    A11yState_Checked   = 1u << 3,
    A11yState_Mixed     = 1u << 4,
    A11yState_Selected  = 1u << 5,
    A11yState_Expanded  = 1u << 6,
    A11yState_Collapsed = 1u << 7,
    A11yState_ReadOnly  = 1u << 8,
    A11yState_Password  = 1u << 9,
    A11yState_Modal     = 1u << 10,
    A11yState_Hidden    = 1u << 11,
    A11yState_Multiline = 1u << 12
};

// 无障碍远程操作指令 (由读屏器 / UIA / Web DOM 触发并回传到 RenderBox)
enum class A11yActionKind : uint8_t {
    Focus = 0,
    Invoke,
    Toggle,
    SetValue,
    SetRangeValue,
    Increment,
    Decrement,
    Expand,
    Collapse,
    Select,
    SetSelection
};

struct A11yAction {
    A11yActionKind kind{A11yActionKind::Invoke};
    std::string text_value{};
    double numeric_value{0.0};
    size_t selection_start{0};
    size_t selection_end{0};
};

// 控件上报的语义描述信息
struct SemanticInfo {
    A11yRole role{A11yRole::None};
    uint32_t state{A11yState_None};
    std::string name{};
    std::string description{};
    std::string value{};
    double range_min{0.0};
    double range_max{0.0};
    double range_value{0.0};
    double range_step{0.0};
    bool has_range{false};
    size_t selection_start{0};
    size_t selection_end{0};
};

// 应用层可选覆写的无障碍属性 (按需惰性分配，零常驻内存开销)
struct A11yOverrides {
    A11yRole role{A11yRole::None};
    bool has_role{false};
    std::string name{};
    std::string description{};
    bool hidden{false};
};

// 语义树节点快照 (供平台无障碍后端只读遍历)
struct SemanticNode {
    uint32_t id{0};
    uint32_t parent_id{0};
    uint32_t first_child_id{0};
    uint32_t next_sibling_id{0};
    uint32_t prev_sibling_id{0};
    Rect bounds_window{}; // 相对于窗口左上角的逻辑像素矩形 (含标题栏偏移)
    SemanticInfo info{};
};

// 平台后端与 Window 之间的无障碍桥接接口 (零 RTTI / 零异常)
class IA11yBridge {
public:
    virtual ~IA11yBridge() = default;
    virtual void ensure_a11y_tree_synced() = 0;
    virtual uint32_t root_node_id() const noexcept = 0;
    virtual uint32_t focused_node_id() const noexcept = 0;
    virtual const SemanticNode* find_semantic_node(uint32_t node_id) const noexcept = 0;
    virtual uint32_t hit_test_semantic_node(PointF window_logical_pos) const noexcept = 0;
    virtual bool perform_semantic_action(uint32_t node_id, const A11yAction& action) = 0;
    virtual std::string window_title_for_a11y() const = 0;
    virtual Vec2 window_size_for_a11y() const noexcept = 0;
};

} // namespace ktui
