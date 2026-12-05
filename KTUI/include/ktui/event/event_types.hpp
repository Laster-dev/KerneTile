#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/event/keyboard_keys.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace ktui {

class RenderBox;

// UI 统一事件基类 (支持冒泡/默认行为阻止，保留供 DragEvent / FocusEvent 使用)
class UIEvent {
public:
    virtual ~UIEvent() = default;

    void stop_propagation() noexcept { m_propagation_stopped = true; }
    [[nodiscard]] bool is_propagation_stopped() const noexcept { return m_propagation_stopped; }

    void prevent_default() noexcept { m_default_prevented = true; }
    [[nodiscard]] bool is_default_prevented() const noexcept { return m_default_prevented; }

private:
    bool m_propagation_stopped{false};
    bool m_default_prevented{false};
};

// Flutter 对齐的细粒度指针事件标签 (零 RTTI 分支判断)
enum class PointerEventKind : uint8_t {
    Added = 0,
    Removed,
    Hover,
    Enter,
    Exit,
    Down,
    Move,
    Up,
    Cancel,
    Scroll,
    PanZoomStart,
    PanZoomUpdate,
    PanZoomEnd
};

// 指针事件统一基类 (对齐 Flutter PointerEvent: 触控、鼠标、手写笔、触控板同轨)
class PointerEvent : public UIEvent {
public:
    PointerEventKind kind_tag{PointerEventKind::Move};
    PlatformEventType type{PlatformEventType::PointerMove}; // 对应底层 PAL 类型
    uint32_t pointer{0};                                  // 单次按下-抬起生命周期 ID (多指触控隔离)
    int32_t device{0};                                    // 物理设备 ID (MouseTracker 区分设备)
    PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
    PointF position{0.0f, 0.0f};                          // 窗口客户区逻辑坐标
    PointF local_position{0.0f, 0.0f};                    // 目标 RenderBox 局部坐标
    Vec2 delta{0.0f, 0.0f};                               // 指针移动或滚轮偏移增量
    Vec2 local_delta{0.0f, 0.0f};                         // 局部坐标系增量
    PointerButton button{PointerButton::None};            // 本次变更的按键
    uint32_t buttons{PointerButtons::kNone};              // 当前按下键位掩码 (Hover 为 0)
    Vec2 contact_size{0.0f, 0.0f};                        // 触控接触面积
    float pressure{1.0f};
    float pressure_min{0.0f};
    float pressure_max{1.0f};
    float tilt{0.0f};
    float orientation{0.0f};
    Vec2 pan{0.0f, 0.0f};                                 // Trackpad 平移累计
    Vec2 pan_delta{0.0f, 0.0f};                           // Trackpad 平移增量
    float scale{1.0f};                                    // Trackpad 缩放比例
    float rotation{0.0f};                                 // Trackpad 旋转弧度
    bool synthesized{false};
    KeyModifiers modifiers{};
    uint64_t timestamp_ms{0};

    PointerEvent() = default;
    explicit PointerEvent(PointerEventKind k) noexcept : kind_tag(k) { sync_platform_type(); }
    PointerEvent(PlatformEventType t, PointF pos, PointerButton btn = PointerButton::None,
                 KeyModifiers mods = KeyModifiers{}, Vec2 d = Vec2{})
        : type(t), position(pos), local_position(pos), delta(d), local_delta(d),
          button(btn), modifiers(mods) {
        switch (t) {
            case PlatformEventType::PointerAdded:        kind_tag = PointerEventKind::Added; break;
            case PlatformEventType::PointerRemoved:      kind_tag = PointerEventKind::Removed; break;
            case PlatformEventType::PointerHover:        kind_tag = PointerEventKind::Hover; break;
            case PlatformEventType::PointerDown:         kind_tag = PointerEventKind::Down;
                if (btn == PointerButton::None) button = PointerButton::Primary;
                buttons = PointerButtons::from_button(button);
                break;
            case PlatformEventType::PointerUp:           kind_tag = PointerEventKind::Up;
                if (btn == PointerButton::None) button = PointerButton::Primary;
                break;
            case PlatformEventType::PointerCancel:       kind_tag = PointerEventKind::Cancel; break;
            case PlatformEventType::PointerScroll:       kind_tag = PointerEventKind::Scroll; break;
            case PlatformEventType::PointerPanZoomStart: kind_tag = PointerEventKind::PanZoomStart; break;
            case PlatformEventType::PointerPanZoomUpdate:kind_tag = PointerEventKind::PanZoomUpdate; break;
            case PlatformEventType::PointerPanZoomEnd:   kind_tag = PointerEventKind::PanZoomEnd; break;
            case PlatformEventType::PointerMove:
            default:                                     kind_tag = PointerEventKind::Move; break;
        }
    }

    [[nodiscard]] bool is_added() const noexcept { return kind_tag == PointerEventKind::Added; }
    [[nodiscard]] bool is_removed() const noexcept { return kind_tag == PointerEventKind::Removed; }
    [[nodiscard]] bool is_hover() const noexcept { return kind_tag == PointerEventKind::Hover; }
    [[nodiscard]] bool is_enter() const noexcept { return kind_tag == PointerEventKind::Enter; }
    [[nodiscard]] bool is_exit() const noexcept { return kind_tag == PointerEventKind::Exit; }
    [[nodiscard]] bool is_down() const noexcept { return kind_tag == PointerEventKind::Down; }
    [[nodiscard]] bool is_move() const noexcept { return kind_tag == PointerEventKind::Move; }
    [[nodiscard]] bool is_up() const noexcept { return kind_tag == PointerEventKind::Up; }
    [[nodiscard]] bool is_cancel() const noexcept { return kind_tag == PointerEventKind::Cancel; }
    [[nodiscard]] bool is_scroll() const noexcept { return kind_tag == PointerEventKind::Scroll; }
    [[nodiscard]] bool is_pan_zoom_start() const noexcept { return kind_tag == PointerEventKind::PanZoomStart; }
    [[nodiscard]] bool is_pan_zoom_update() const noexcept { return kind_tag == PointerEventKind::PanZoomUpdate; }
    [[nodiscard]] bool is_pan_zoom_end() const noexcept { return kind_tag == PointerEventKind::PanZoomEnd; }

    [[nodiscard]] bool down() const noexcept { return buttons != PointerButtons::kNone || is_down(); }
    [[nodiscard]] bool is_touch() const noexcept { return device_kind == PointerDeviceKind::Touch; }
    [[nodiscard]] bool is_mouse() const noexcept { return device_kind == PointerDeviceKind::Mouse; }
    [[nodiscard]] bool has_button(uint32_t mask) const noexcept { return (buttons & mask) != 0; }

    [[nodiscard]] PointerEvent transformed(PointF target_local_pos) const noexcept {
        PointerEvent copy = *this;
        copy.local_position = target_local_pos;
        copy.local_delta = delta;
        return copy;
    }

private:
    void sync_platform_type() noexcept {
        switch (kind_tag) {
            case PointerEventKind::Added:         type = PlatformEventType::PointerAdded; break;
            case PointerEventKind::Removed:       type = PlatformEventType::PointerRemoved; break;
            case PointerEventKind::Hover:
            case PointerEventKind::Enter:
            case PointerEventKind::Exit:          type = PlatformEventType::PointerHover; break;
            case PointerEventKind::Down:          type = PlatformEventType::PointerDown; break;
            case PointerEventKind::Move:          type = PlatformEventType::PointerMove; break;
            case PointerEventKind::Up:            type = PlatformEventType::PointerUp; break;
            case PointerEventKind::Cancel:        type = PlatformEventType::PointerCancel; break;
            case PointerEventKind::Scroll:        type = PlatformEventType::PointerScroll; break;
            case PointerEventKind::PanZoomStart:  type = PlatformEventType::PointerPanZoomStart; break;
            case PointerEventKind::PanZoomUpdate: type = PlatformEventType::PointerPanZoomUpdate; break;
            case PointerEventKind::PanZoomEnd:    type = PlatformEventType::PointerPanZoomEnd; break;
        }
    }
};

// Flutter 对齐的具体细分指针事件类（全部零 RTTI 轻量构造）
struct PointerAddedEvent : PointerEvent {
    PointerAddedEvent() : PointerEvent(PointerEventKind::Added) {}
};
struct PointerRemovedEvent : PointerEvent {
    PointerRemovedEvent() : PointerEvent(PointerEventKind::Removed) {}
};
struct PointerHoverEvent : PointerEvent {
    PointerHoverEvent() : PointerEvent(PointerEventKind::Hover) {}
};
struct PointerEnterEvent : PointerEvent {
    PointerEnterEvent() : PointerEvent(PointerEventKind::Enter) { synthesized = true; }
};
struct PointerExitEvent : PointerEvent {
    PointerExitEvent() : PointerEvent(PointerEventKind::Exit) { synthesized = true; }
};
struct PointerDownEvent : PointerEvent {
    PointerDownEvent() : PointerEvent(PointerEventKind::Down) {}
};
struct PointerMoveEvent : PointerEvent {
    PointerMoveEvent() : PointerEvent(PointerEventKind::Move) {}
};
struct PointerUpEvent : PointerEvent {
    PointerUpEvent() : PointerEvent(PointerEventKind::Up) {}
};
struct PointerCancelEvent : PointerEvent {
    PointerCancelEvent() : PointerEvent(PointerEventKind::Cancel) {}
};
struct PointerSignalEvent : PointerEvent {
    using PointerEvent::PointerEvent;
};
struct PointerScrollEvent : PointerSignalEvent {
    PointerScrollEvent() : PointerSignalEvent(PointerEventKind::Scroll) {}
    [[nodiscard]] Vec2 scroll_delta() const noexcept { return delta; }
};
struct PointerPanZoomStartEvent : PointerEvent {
    PointerPanZoomStartEvent() : PointerEvent(PointerEventKind::PanZoomStart) { device_kind = PointerDeviceKind::Trackpad; }
};
struct PointerPanZoomUpdateEvent : PointerEvent {
    PointerPanZoomUpdateEvent() : PointerEvent(PointerEventKind::PanZoomUpdate) { device_kind = PointerDeviceKind::Trackpad; }
};
struct PointerPanZoomEndEvent : PointerEvent {
    PointerPanZoomEndEvent() : PointerEvent(PointerEventKind::PanZoomEnd) { device_kind = PointerDeviceKind::Trackpad; }
};

// 物理键盘事件流结果 (对齐 Flutter KeyEventResult)
enum class KeyEventResult : uint8_t {
    Ignored = 0,             // 未消费，继续沿 Focus 链向上冒泡
    Handled = 1,             // 已消费，拦截事件并不再继续冒泡
    SkipRemainingHandlers = 2 // 忽略但阻止后续框架处理器，交给系统原生默认行为
};

// 物理键盘事件类型标签
enum class KeyEventKind : uint8_t {
    Down = 0,
    Up = 1,
    Repeat = 2
};

// 物理键盘事件 (对齐 Flutter KeyEvent / KeyDownEvent / KeyUpEvent / KeyRepeatEvent)
// 彻底剥离 IME 组合文本输入：仅负责快捷键、方向导航与控制键
class KeyEvent : public UIEvent {
public:
    KeyEventKind kind{KeyEventKind::Down};
    PlatformEventType type{PlatformEventType::KeyDown};
    PhysicalKeyboardKey physical_key{};
    LogicalKeyboardKey logical_key{};
    std::string character; // 单键关联的轻量可打印字符 (组合输入不走此字段)
    KeyModifiers modifiers{};
    uint64_t timestamp_ms{0};
    bool synthesized{false};

    KeyEvent() = default;
    KeyEvent(KeyEventKind k, PhysicalKeyboardKey phys, LogicalKeyboardKey logi,
             std::string ch = "", KeyModifiers mods = KeyModifiers{}, uint64_t ts = 0, bool synth = false)
        : kind(k),
          type(k == KeyEventKind::Up ? PlatformEventType::KeyUp
               : (k == KeyEventKind::Repeat ? PlatformEventType::KeyRepeat : PlatformEventType::KeyDown)),
          physical_key(phys),
          logical_key(logi),
          character(std::move(ch)),
          modifiers(mods),
          timestamp_ms(ts),
          synthesized(synth) {}

    [[nodiscard]] bool is_down() const noexcept { return kind == KeyEventKind::Down; }
    [[nodiscard]] bool is_up() const noexcept { return kind == KeyEventKind::Up; }
    [[nodiscard]] bool is_repeat() const noexcept { return kind == KeyEventKind::Repeat; }
    [[nodiscard]] bool is_down_or_repeat() const noexcept {
        return kind == KeyEventKind::Down || kind == KeyEventKind::Repeat;
    }
};

struct KeyDownEvent : KeyEvent {
    KeyDownEvent(PhysicalKeyboardKey phys, LogicalKeyboardKey logi,
                 std::string ch = "", KeyModifiers mods = KeyModifiers{}, uint64_t ts = 0, bool synth = false)
        : KeyEvent(KeyEventKind::Down, phys, logi, std::move(ch), mods, ts, synth) {}
};

struct KeyUpEvent : KeyEvent {
    KeyUpEvent(PhysicalKeyboardKey phys, LogicalKeyboardKey logi,
               KeyModifiers mods = KeyModifiers{}, uint64_t ts = 0, bool synth = false)
        : KeyEvent(KeyEventKind::Up, phys, logi, "", mods, ts, synth) {}
};

struct KeyRepeatEvent : KeyEvent {
    KeyRepeatEvent(PhysicalKeyboardKey phys, LogicalKeyboardKey logi,
                   std::string ch = "", KeyModifiers mods = KeyModifiers{}, uint64_t ts = 0, bool synth = false)
        : KeyEvent(KeyEventKind::Repeat, phys, logi, std::move(ch), mods, ts, synth) {}
};

// 焦点变化事件
class FocusEvent : public UIEvent {
public:
    bool gained_focus{false};
    bool keyboard_initiated{false};

    explicit FocusEvent(bool gained, bool kbd_initiated = false) noexcept
        : gained_focus(gained), keyboard_initiated(kbd_initiated) {}
};

// 拖拽事件阶段
enum class DragEventType : uint8_t {
    DragStart = 0,
    DragEnter,
    DragOver,
    DragLeave,
    Drop,
    DragEnd
};

// 拖拽载荷 (同时支持窗口内控件拖拽与操作系统文件拖放)
struct DragPayload {
    std::string mime_type;
    std::string data;
    std::vector<std::string> files;
    RenderBox* source{nullptr};

    [[nodiscard]] bool empty() const noexcept {
        return mime_type.empty() && data.empty() && files.empty();
    }
};

// 统一拖拽事件 (支持窗口内控件拖拽与 OS 文件拖放)
class DragEvent : public UIEvent {
public:
    DragEventType type{DragEventType::DragOver};
    PointF position{0.0f, 0.0f};
    PointF local_position{0.0f, 0.0f};
    DragPayload payload;
    KeyModifiers modifiers;
    bool accepted{false};

    DragEvent() = default;
    DragEvent(DragEventType t, PointF pos, DragPayload p = {}, KeyModifiers mods = {})
        : type(t), position(pos), local_position(pos), payload(std::move(p)), modifiers(mods) {}
};

} // namespace ktui
