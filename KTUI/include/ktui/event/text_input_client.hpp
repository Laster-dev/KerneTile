#pragma once

#include <ktui/pal/platform_types.hpp>
#include <cstdint>
#include <string>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 TextInput 通道协议 (TextEditingValue + TextInputConfiguration + ITextInputClient)
// 与物理键盘 KeyEvent 完全分离：所有 IME 组合输入、候选框跟随与文本上屏均走此专有通道。
// ==============================================================================

struct TextRange {
    int32_t start{-1};
    int32_t end{-1};

    [[nodiscard]] constexpr bool is_valid() const noexcept { return start >= 0 && end >= start; }
    [[nodiscard]] constexpr bool is_collapsed() const noexcept { return is_valid() && start == end; }
    constexpr bool operator==(const TextRange&) const noexcept = default;
};

struct TextSelection {
    int32_t base_offset{-1};
    int32_t extent_offset{-1};

    [[nodiscard]] constexpr bool is_valid() const noexcept { return base_offset >= 0 && extent_offset >= 0; }
    [[nodiscard]] constexpr bool is_collapsed() const noexcept { return is_valid() && base_offset == extent_offset; }
    [[nodiscard]] constexpr int32_t start() const noexcept {
        return (base_offset < extent_offset) ? base_offset : extent_offset;
    }
    [[nodiscard]] constexpr int32_t end() const noexcept {
        return (base_offset > extent_offset) ? base_offset : extent_offset;
    }
    constexpr bool operator==(const TextSelection&) const noexcept = default;
};

struct TextEditingValue {
    std::string text;
    TextSelection selection{};
    TextRange composing{};

    bool operator==(const TextEditingValue&) const noexcept = default;
};

enum class TextInputType : uint8_t {
    Text = 0,
    Multiline,
    Number,
    Phone,
    EmailAddress,
    Url,
    VisiblePassword
};

enum class TextInputAction : uint8_t {
    Done = 0,
    Next,
    Search,
    Send,
    Newline,
    Go,
    Previous
};

struct TextInputConfiguration {
    TextInputType input_type{TextInputType::Text};
    TextInputAction input_action{TextInputAction::Done};
    bool obscure_text{false};
    bool autocorrect{true};
    bool enable_suggestions{true};
};

// 框架级 IME 输入法宿主协议接口 (ITextInputClient)
class ITextInputClient {
public:
    virtual ~ITextInputClient() = default;

    // 声明当前控件是否接受文本/IME 输入
    [[nodiscard]] virtual bool accepts_text_input() const noexcept { return true; }

    // 声明文本输入配置（软键盘/输入法语义类型、回车动作）
    [[nodiscard]] virtual TextInputConfiguration get_text_input_configuration() const noexcept {
        return TextInputConfiguration{};
    }

    // 返回当前编辑态完整快照 (文本 / 选区 / 组合区间)
    [[nodiscard]] virtual TextEditingValue current_editing_value() const {
        return TextEditingValue{};
    }

    // 由系统 IME / 平台通道直接下发完整编辑快照（可选覆写，默认按需求配合 preedit/commit）
    virtual void update_editing_value(const TextEditingValue& value) {
        (void)value;
    }

    // 向框架汇报当前输入光标在窗口客户区中的绝对矩形坐标 (供系统输入法定位候选框)
    [[nodiscard]] virtual Rect get_ime_cursor_rect() const = 0;

    // 接收输入法组合态预编辑文本 (如拼音 "nihao")；text 为空字符串表示组合态结束/取消
    virtual void on_ime_preedit(const std::string& text, size_t cursor_byte_pos) = 0;

    // 接收最终确认上屏的 UTF-8 文本 (如 "你好" 或普通键入字符)
    virtual void on_ime_commit(const std::string& utf8_text) = 0;

    // 接收软键盘动作按键事件 (如 Done/Search/Next/Send/Newline/Go/Previous)
    virtual void on_text_input_action(TextInputAction action) {
        (void)action;
    }

    // 推进光标闪烁时钟，若光标显隐状态发生变化返回 true 并请求单帧重绘
    virtual bool tick_cursor_blink() { return false; }

    // 查询距下一次光标翻转还剩余多少毫秒 (供主事件循环精准休眠)
    [[nodiscard]] virtual uint32_t time_until_next_blink_ms() const noexcept { return 530; }
};

} // namespace ktui
