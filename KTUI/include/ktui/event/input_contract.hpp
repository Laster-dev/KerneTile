#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/text_input_client.hpp>
#include <ktui/event/hit_test_tree.hpp>
#include <ktui/a11y/semantics.hpp>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ktui {

class GestureBindingContext;
class PointerSignalResolver;

// ==============================================================================
// 全控件强制对标 Flutter 的 7 通道统一输入契约 (InputContract)
// 每个 RenderBox 子类都必须实现 handle_input_message() 且穷举全部 7 类输入消息，
// 由编译器纯虚函数 + 无 default 分支保证无任何控件遗漏任一输入通道。
// ==============================================================================

enum class InputMessageKind : uint8_t {
    Pointer = 0,
    Keyboard,
    TextInput,
    Focus,
    Semantics,
    SystemBack,
    DragDrop
};

enum class InputMessageResult : uint8_t {
    Ignored = 0,
    Handled,
    ConsumedAndStop
};

enum class TextInputMessageKind : uint8_t {
    Composition = 0,
    Commit,
    Action,
    EditingValue,
    ViewInsetsChanged
};

enum class SystemBackPhase : uint8_t {
    Start = 0,
    Progress,
    Commit,
    Cancel
};

struct InputMessage {
    InputMessageKind kind{InputMessageKind::Pointer};

    // 1. Pointer 通道
    PointerEvent* pointer{nullptr};
    const HitTestEntry* hit_entry{nullptr};
    GestureBindingContext* binding_ctx{nullptr};
    PointerSignalResolver* signal_resolver{nullptr};

    // 2. Keyboard 通道
    const KeyEvent* key_event{nullptr};

    // 3. TextInput / IME / ViewInsets 通道
    TextInputMessageKind text_input_kind{TextInputMessageKind::Composition};
    std::string_view text{};
    size_t ime_cursor_byte{0};
    TextInputAction text_action{TextInputAction::Done};
    const TextEditingValue* editing_value{nullptr};
    EdgeInsets view_insets{};

    // 4. Focus 通道
    FocusEvent* focus_event{nullptr};

    // 5. Semantics / Accessibility 通道
    const A11yAction* a11y_action{nullptr};

    // 6. SystemBack / Predictive Back 通道
    SystemBackPhase back_phase{SystemBackPhase::Commit};
    float back_progress{0.0f};
    BackGestureEdge back_edge{BackGestureEdge::Left};

    // 7. DragDrop (应用内 Draggable/DragTarget + OS FileDrop) 通道
    DragEvent* drag_event{nullptr};

    [[nodiscard]] static InputMessage make_pointer(PointerEvent* ev,
                                                   const HitTestEntry* entry = nullptr,
                                                   GestureBindingContext* ctx = nullptr,
                                                   PointerSignalResolver* resolver = nullptr) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::Pointer;
        m.pointer = ev;
        m.hit_entry = entry;
        m.binding_ctx = ctx;
        m.signal_resolver = resolver;
        return m;
    }

    [[nodiscard]] static InputMessage make_keyboard(const KeyEvent* ev) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::Keyboard;
        m.key_event = ev;
        return m;
    }

    [[nodiscard]] static InputMessage make_text_composition(std::string_view preedit, size_t cursor_byte) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::TextInput;
        m.text_input_kind = TextInputMessageKind::Composition;
        m.text = preedit;
        m.ime_cursor_byte = cursor_byte;
        return m;
    }

    [[nodiscard]] static InputMessage make_text_commit(std::string_view committed) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::TextInput;
        m.text_input_kind = TextInputMessageKind::Commit;
        m.text = committed;
        return m;
    }

    [[nodiscard]] static InputMessage make_text_action(TextInputAction action) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::TextInput;
        m.text_input_kind = TextInputMessageKind::Action;
        m.text_action = action;
        return m;
    }

    [[nodiscard]] static InputMessage make_editing_value(const TextEditingValue* val) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::TextInput;
        m.text_input_kind = TextInputMessageKind::EditingValue;
        m.editing_value = val;
        return m;
    }

    [[nodiscard]] static InputMessage make_view_insets_changed(EdgeInsets insets) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::TextInput;
        m.text_input_kind = TextInputMessageKind::ViewInsetsChanged;
        m.view_insets = insets;
        return m;
    }

    [[nodiscard]] static InputMessage make_focus(FocusEvent* ev) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::Focus;
        m.focus_event = ev;
        return m;
    }

    [[nodiscard]] static InputMessage make_semantics(const A11yAction* action) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::Semantics;
        m.a11y_action = action;
        return m;
    }

    [[nodiscard]] static InputMessage make_system_back(SystemBackPhase phase,
                                                       float progress = 0.0f,
                                                       BackGestureEdge edge = BackGestureEdge::Left) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::SystemBack;
        m.back_phase = phase;
        m.back_progress = progress;
        m.back_edge = edge;
        return m;
    }

    [[nodiscard]] static InputMessage make_drag_drop(DragEvent* ev) noexcept {
        InputMessage m;
        m.kind = InputMessageKind::DragDrop;
        m.drag_event = ev;
        return m;
    }
};

} // namespace ktui
