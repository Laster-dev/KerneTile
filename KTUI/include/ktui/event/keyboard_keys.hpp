#pragma once

#include <ktui/pal/platform_types.hpp>
#include <cctype>
#include <cstdint>
#include <functional>
#include <string_view>

namespace ktui {

// ==============================================================================
// Flutter 对齐的物理键位 (USB HID Usage) 与逻辑键位 (LogicalKeyboardKey) 体系
// - PhysicalKeyboardKey: 硬件扫描码映射 (0x00070000 | HID Usage ID)，与键盘布局无关
// - LogicalKeyboardKey: 语义逻辑键，Unicode 平面 [0x0..0x10FFFF]（字母统一小写），
//   非可打印控制键使用 0x00100000000ULL 高平面掩码，杜绝与 Windows VK 值耦合
// ==============================================================================

namespace PhysicalKey {
inline constexpr PhysicalKeyboardKey none{0u};
inline constexpr PhysicalKeyboardKey key_a{0x00070004u};
inline constexpr PhysicalKeyboardKey key_b{0x00070005u};
inline constexpr PhysicalKeyboardKey key_c{0x00070006u};
inline constexpr PhysicalKeyboardKey key_d{0x00070007u};
inline constexpr PhysicalKeyboardKey key_e{0x00070008u};
inline constexpr PhysicalKeyboardKey key_f{0x00070009u};
inline constexpr PhysicalKeyboardKey key_g{0x0007000Au};
inline constexpr PhysicalKeyboardKey key_h{0x0007000Bu};
inline constexpr PhysicalKeyboardKey key_i{0x0007000Cu};
inline constexpr PhysicalKeyboardKey key_j{0x0007000Du};
inline constexpr PhysicalKeyboardKey key_k{0x0007000Eu};
inline constexpr PhysicalKeyboardKey key_l{0x0007000Fu};
inline constexpr PhysicalKeyboardKey key_m{0x00070010u};
inline constexpr PhysicalKeyboardKey key_n{0x00070011u};
inline constexpr PhysicalKeyboardKey key_o{0x00070012u};
inline constexpr PhysicalKeyboardKey key_p{0x00070013u};
inline constexpr PhysicalKeyboardKey key_q{0x00070014u};
inline constexpr PhysicalKeyboardKey key_r{0x00070015u};
inline constexpr PhysicalKeyboardKey key_s{0x00070016u};
inline constexpr PhysicalKeyboardKey key_t{0x00070017u};
inline constexpr PhysicalKeyboardKey key_u{0x00070018u};
inline constexpr PhysicalKeyboardKey key_v{0x00070019u};
inline constexpr PhysicalKeyboardKey key_w{0x0007001Au};
inline constexpr PhysicalKeyboardKey key_x{0x0007001Bu};
inline constexpr PhysicalKeyboardKey key_y{0x0007001Cu};
inline constexpr PhysicalKeyboardKey key_z{0x0007001Du};

inline constexpr PhysicalKeyboardKey digit_1{0x0007001Eu};
inline constexpr PhysicalKeyboardKey digit_2{0x0007001Fu};
inline constexpr PhysicalKeyboardKey digit_3{0x00070020u};
inline constexpr PhysicalKeyboardKey digit_4{0x00070021u};
inline constexpr PhysicalKeyboardKey digit_5{0x00070022u};
inline constexpr PhysicalKeyboardKey digit_6{0x00070023u};
inline constexpr PhysicalKeyboardKey digit_7{0x00070024u};
inline constexpr PhysicalKeyboardKey digit_8{0x00070025u};
inline constexpr PhysicalKeyboardKey digit_9{0x00070026u};
inline constexpr PhysicalKeyboardKey digit_0{0x00070027u};

inline constexpr PhysicalKeyboardKey enter{0x00070028u};
inline constexpr PhysicalKeyboardKey escape{0x00070029u};
inline constexpr PhysicalKeyboardKey backspace{0x0007002Au};
inline constexpr PhysicalKeyboardKey tab{0x0007002Bu};
inline constexpr PhysicalKeyboardKey space{0x0007002Cu};
inline constexpr PhysicalKeyboardKey minus{0x0007002Du};
inline constexpr PhysicalKeyboardKey equal{0x0007002Eu};
inline constexpr PhysicalKeyboardKey bracket_left{0x0007002Fu};
inline constexpr PhysicalKeyboardKey bracket_right{0x00070030u};
inline constexpr PhysicalKeyboardKey backslash{0x00070031u};
inline constexpr PhysicalKeyboardKey semicolon{0x00070033u};
inline constexpr PhysicalKeyboardKey quote{0x00070034u};
inline constexpr PhysicalKeyboardKey backquote{0x00070035u};
inline constexpr PhysicalKeyboardKey comma{0x00070036u};
inline constexpr PhysicalKeyboardKey period{0x00070037u};
inline constexpr PhysicalKeyboardKey slash{0x00070038u};
inline constexpr PhysicalKeyboardKey caps_lock{0x00070039u};

inline constexpr PhysicalKeyboardKey f1{0x0007003Au};
inline constexpr PhysicalKeyboardKey f2{0x0007003Bu};
inline constexpr PhysicalKeyboardKey f3{0x0007003Cu};
inline constexpr PhysicalKeyboardKey f4{0x0007003Du};
inline constexpr PhysicalKeyboardKey f5{0x0007003Eu};
inline constexpr PhysicalKeyboardKey f6{0x0007003Fu};
inline constexpr PhysicalKeyboardKey f7{0x00070040u};
inline constexpr PhysicalKeyboardKey f8{0x00070041u};
inline constexpr PhysicalKeyboardKey f9{0x00070042u};
inline constexpr PhysicalKeyboardKey f10{0x00070043u};
inline constexpr PhysicalKeyboardKey f11{0x00070044u};
inline constexpr PhysicalKeyboardKey f12{0x00070045u};

inline constexpr PhysicalKeyboardKey print_screen{0x00070046u};
inline constexpr PhysicalKeyboardKey scroll_lock{0x00070047u};
inline constexpr PhysicalKeyboardKey pause{0x00070048u};
inline constexpr PhysicalKeyboardKey insert{0x00070049u};
inline constexpr PhysicalKeyboardKey home{0x0007004Au};
inline constexpr PhysicalKeyboardKey page_up{0x0007004Bu};
inline constexpr PhysicalKeyboardKey del{0x0007004Cu};
inline constexpr PhysicalKeyboardKey end{0x0007004Du};
inline constexpr PhysicalKeyboardKey page_down{0x0007004Eu};
inline constexpr PhysicalKeyboardKey arrow_right{0x0007004Fu};
inline constexpr PhysicalKeyboardKey arrow_left{0x00070050u};
inline constexpr PhysicalKeyboardKey arrow_down{0x00070051u};
inline constexpr PhysicalKeyboardKey arrow_up{0x00070052u};

inline constexpr PhysicalKeyboardKey num_lock{0x00070053u};
inline constexpr PhysicalKeyboardKey numpad_divide{0x00070054u};
inline constexpr PhysicalKeyboardKey numpad_multiply{0x00070055u};
inline constexpr PhysicalKeyboardKey numpad_subtract{0x00070056u};
inline constexpr PhysicalKeyboardKey numpad_add{0x00070057u};
inline constexpr PhysicalKeyboardKey numpad_enter{0x00070058u};
inline constexpr PhysicalKeyboardKey numpad_1{0x00070059u};
inline constexpr PhysicalKeyboardKey numpad_2{0x0007005Au};
inline constexpr PhysicalKeyboardKey numpad_3{0x0007005Bu};
inline constexpr PhysicalKeyboardKey numpad_4{0x0007005Cu};
inline constexpr PhysicalKeyboardKey numpad_5{0x0007005Du};
inline constexpr PhysicalKeyboardKey numpad_6{0x0007005Eu};
inline constexpr PhysicalKeyboardKey numpad_7{0x0007005Fu};
inline constexpr PhysicalKeyboardKey numpad_8{0x00070060u};
inline constexpr PhysicalKeyboardKey numpad_9{0x00070061u};
inline constexpr PhysicalKeyboardKey numpad_0{0x00070062u};
inline constexpr PhysicalKeyboardKey numpad_decimal{0x00070063u};
inline constexpr PhysicalKeyboardKey context_menu{0x00070065u};

inline constexpr PhysicalKeyboardKey control_left{0x000700E0u};
inline constexpr PhysicalKeyboardKey shift_left{0x000700E1u};
inline constexpr PhysicalKeyboardKey alt_left{0x000700E2u};
inline constexpr PhysicalKeyboardKey meta_left{0x000700E3u};
inline constexpr PhysicalKeyboardKey control_right{0x000700E4u};
inline constexpr PhysicalKeyboardKey shift_right{0x000700E5u};
inline constexpr PhysicalKeyboardKey alt_right{0x000700E6u};
inline constexpr PhysicalKeyboardKey meta_right{0x000700E7u};
} // namespace PhysicalKey

namespace LogicalKey {
inline constexpr uint64_t kUnicodePlaneMask = 0x00000000001FFFFFULL;
inline constexpr uint64_t kFlutterPlane     = 0x00100000000ULL;

inline constexpr LogicalKeyboardKey none{0ULL};
inline constexpr LogicalKeyboardKey space{0x00000020ULL};
inline constexpr LogicalKeyboardKey quote{0x00000027ULL};
inline constexpr LogicalKeyboardKey comma{0x0000002CULL};
inline constexpr LogicalKeyboardKey minus{0x0000002DULL};
inline constexpr LogicalKeyboardKey period{0x0000002EULL};
inline constexpr LogicalKeyboardKey slash{0x0000002FULL};

inline constexpr LogicalKeyboardKey digit_0{0x00000030ULL};
inline constexpr LogicalKeyboardKey digit_1{0x00000031ULL};
inline constexpr LogicalKeyboardKey digit_2{0x00000032ULL};
inline constexpr LogicalKeyboardKey digit_3{0x00000033ULL};
inline constexpr LogicalKeyboardKey digit_4{0x00000034ULL};
inline constexpr LogicalKeyboardKey digit_5{0x00000035ULL};
inline constexpr LogicalKeyboardKey digit_6{0x00000036ULL};
inline constexpr LogicalKeyboardKey digit_7{0x00000037ULL};
inline constexpr LogicalKeyboardKey digit_8{0x00000038ULL};
inline constexpr LogicalKeyboardKey digit_9{0x00000039ULL};

inline constexpr LogicalKeyboardKey semicolon{0x0000003BULL};
inline constexpr LogicalKeyboardKey equal{0x0000003DULL};
inline constexpr LogicalKeyboardKey bracket_left{0x0000005BULL};
inline constexpr LogicalKeyboardKey backslash{0x0000005CULL};
inline constexpr LogicalKeyboardKey bracket_right{0x0000005DULL};
inline constexpr LogicalKeyboardKey backquote{0x00000060ULL};

inline constexpr LogicalKeyboardKey key_a{0x00000061ULL};
inline constexpr LogicalKeyboardKey key_b{0x00000062ULL};
inline constexpr LogicalKeyboardKey key_c{0x00000063ULL};
inline constexpr LogicalKeyboardKey key_d{0x00000064ULL};
inline constexpr LogicalKeyboardKey key_e{0x00000065ULL};
inline constexpr LogicalKeyboardKey key_f{0x00000066ULL};
inline constexpr LogicalKeyboardKey key_g{0x00000067ULL};
inline constexpr LogicalKeyboardKey key_h{0x00000068ULL};
inline constexpr LogicalKeyboardKey key_i{0x00000069ULL};
inline constexpr LogicalKeyboardKey key_j{0x0000006AULL};
inline constexpr LogicalKeyboardKey key_k{0x0000006BULL};
inline constexpr LogicalKeyboardKey key_l{0x0000006CULL};
inline constexpr LogicalKeyboardKey key_m{0x0000006DULL};
inline constexpr LogicalKeyboardKey key_n{0x0000006EULL};
inline constexpr LogicalKeyboardKey key_o{0x0000006FULL};
inline constexpr LogicalKeyboardKey key_p{0x00000070ULL};
inline constexpr LogicalKeyboardKey key_q{0x00000071ULL};
inline constexpr LogicalKeyboardKey key_r{0x00000072ULL};
inline constexpr LogicalKeyboardKey key_s{0x00000073ULL};
inline constexpr LogicalKeyboardKey key_t{0x00000074ULL};
inline constexpr LogicalKeyboardKey key_u{0x00000075ULL};
inline constexpr LogicalKeyboardKey key_v{0x00000076ULL};
inline constexpr LogicalKeyboardKey key_w{0x00000077ULL};
inline constexpr LogicalKeyboardKey key_x{0x00000078ULL};
inline constexpr LogicalKeyboardKey key_y{0x00000079ULL};
inline constexpr LogicalKeyboardKey key_z{0x0000007AULL};

// 非可打印控制键 (对齐 Flutter HID / Flutter Plane)
inline constexpr LogicalKeyboardKey backspace{kFlutterPlane | 0x00000008ULL};
inline constexpr LogicalKeyboardKey tab{kFlutterPlane | 0x00000009ULL};
inline constexpr LogicalKeyboardKey enter{kFlutterPlane | 0x0000000DULL};
inline constexpr LogicalKeyboardKey escape{kFlutterPlane | 0x0000001BULL};
inline constexpr LogicalKeyboardKey del{kFlutterPlane | 0x0000007FULL};

inline constexpr LogicalKeyboardKey caps_lock{kFlutterPlane | 0x00000104ULL};
inline constexpr LogicalKeyboardKey num_lock{kFlutterPlane | 0x0000010AULL};
inline constexpr LogicalKeyboardKey scroll_lock{kFlutterPlane | 0x0000010CULL};

inline constexpr LogicalKeyboardKey arrow_down{kFlutterPlane | 0x00000301ULL};
inline constexpr LogicalKeyboardKey arrow_left{kFlutterPlane | 0x00000302ULL};
inline constexpr LogicalKeyboardKey arrow_right{kFlutterPlane | 0x00000303ULL};
inline constexpr LogicalKeyboardKey arrow_up{kFlutterPlane | 0x00000304ULL};
inline constexpr LogicalKeyboardKey end{kFlutterPlane | 0x00000305ULL};
inline constexpr LogicalKeyboardKey home{kFlutterPlane | 0x00000306ULL};
inline constexpr LogicalKeyboardKey page_down{kFlutterPlane | 0x00000307ULL};
inline constexpr LogicalKeyboardKey page_up{kFlutterPlane | 0x00000308ULL};
inline constexpr LogicalKeyboardKey insert{kFlutterPlane | 0x00000407ULL};

inline constexpr LogicalKeyboardKey pause{kFlutterPlane | 0x00000509ULL};
inline constexpr LogicalKeyboardKey print_screen{kFlutterPlane | 0x00000608ULL};
inline constexpr LogicalKeyboardKey context_menu{kFlutterPlane | 0x00000701ULL};

inline constexpr LogicalKeyboardKey f1{kFlutterPlane | 0x00000801ULL};
inline constexpr LogicalKeyboardKey f2{kFlutterPlane | 0x00000802ULL};
inline constexpr LogicalKeyboardKey f3{kFlutterPlane | 0x00000803ULL};
inline constexpr LogicalKeyboardKey f4{kFlutterPlane | 0x00000804ULL};
inline constexpr LogicalKeyboardKey f5{kFlutterPlane | 0x00000805ULL};
inline constexpr LogicalKeyboardKey f6{kFlutterPlane | 0x00000806ULL};
inline constexpr LogicalKeyboardKey f7{kFlutterPlane | 0x00000807ULL};
inline constexpr LogicalKeyboardKey f8{kFlutterPlane | 0x00000808ULL};
inline constexpr LogicalKeyboardKey f9{kFlutterPlane | 0x00000809ULL};
inline constexpr LogicalKeyboardKey f10{kFlutterPlane | 0x0000080AULL};
inline constexpr LogicalKeyboardKey f11{kFlutterPlane | 0x0000080BULL};
inline constexpr LogicalKeyboardKey f12{kFlutterPlane | 0x0000080CULL};

inline constexpr LogicalKeyboardKey numpad_0{kFlutterPlane | 0x00000900ULL};
inline constexpr LogicalKeyboardKey numpad_1{kFlutterPlane | 0x00000901ULL};
inline constexpr LogicalKeyboardKey numpad_2{kFlutterPlane | 0x00000902ULL};
inline constexpr LogicalKeyboardKey numpad_3{kFlutterPlane | 0x00000903ULL};
inline constexpr LogicalKeyboardKey numpad_4{kFlutterPlane | 0x00000904ULL};
inline constexpr LogicalKeyboardKey numpad_5{kFlutterPlane | 0x00000905ULL};
inline constexpr LogicalKeyboardKey numpad_6{kFlutterPlane | 0x00000906ULL};
inline constexpr LogicalKeyboardKey numpad_7{kFlutterPlane | 0x00000907ULL};
inline constexpr LogicalKeyboardKey numpad_8{kFlutterPlane | 0x00000908ULL};
inline constexpr LogicalKeyboardKey numpad_9{kFlutterPlane | 0x00000909ULL};
inline constexpr LogicalKeyboardKey numpad_decimal{kFlutterPlane | 0x0000090AULL};
inline constexpr LogicalKeyboardKey numpad_divide{kFlutterPlane | 0x0000090BULL};
inline constexpr LogicalKeyboardKey numpad_multiply{kFlutterPlane | 0x0000090CULL};
inline constexpr LogicalKeyboardKey numpad_subtract{kFlutterPlane | 0x0000090DULL};
inline constexpr LogicalKeyboardKey numpad_add{kFlutterPlane | 0x0000090EULL};
inline constexpr LogicalKeyboardKey numpad_enter{kFlutterPlane | 0x0000090FULL};

inline constexpr LogicalKeyboardKey shift_left{kFlutterPlane | 0x00000A01ULL};
inline constexpr LogicalKeyboardKey shift_right{kFlutterPlane | 0x00000A02ULL};
inline constexpr LogicalKeyboardKey control_left{kFlutterPlane | 0x00000A03ULL};
inline constexpr LogicalKeyboardKey control_right{kFlutterPlane | 0x00000A04ULL};
inline constexpr LogicalKeyboardKey alt_left{kFlutterPlane | 0x00000A05ULL};
inline constexpr LogicalKeyboardKey alt_right{kFlutterPlane | 0x00000A06ULL};
inline constexpr LogicalKeyboardKey meta_left{kFlutterPlane | 0x00000A07ULL};
inline constexpr LogicalKeyboardKey meta_right{kFlutterPlane | 0x00000A08ULL};

[[nodiscard]] constexpr bool is_shift(LogicalKeyboardKey k) noexcept {
    return k == shift_left || k == shift_right;
}
[[nodiscard]] constexpr bool is_control(LogicalKeyboardKey k) noexcept {
    return k == control_left || k == control_right;
}
[[nodiscard]] constexpr bool is_alt(LogicalKeyboardKey k) noexcept {
    return k == alt_left || k == alt_right;
}
[[nodiscard]] constexpr bool is_meta(LogicalKeyboardKey k) noexcept {
    return k == meta_left || k == meta_right;
}
[[nodiscard]] constexpr bool is_modifier(LogicalKeyboardKey k) noexcept {
    return is_shift(k) || is_control(k) || is_alt(k) || is_meta(k);
}

[[nodiscard]] constexpr LogicalKeyboardKey from_unicode(uint32_t codepoint) noexcept {
    if (codepoint >= 'A' && codepoint <= 'Z') {
        codepoint = static_cast<uint32_t>(codepoint - 'A' + 'a');
    }
    return LogicalKeyboardKey{static_cast<uint64_t>(codepoint) & kUnicodePlaneMask};
}
} // namespace LogicalKey

namespace key_map {

struct KeyPair {
    PhysicalKeyboardKey physical;
    LogicalKeyboardKey logical;
};

// 从 Set 1 PC/XT 扫描码 (Win32 lParam >> 16) 转 USB HID PhysicalKeyboardKey
[[nodiscard]] constexpr PhysicalKeyboardKey win32_scancode_to_physical(uint16_t scancode, bool extended) noexcept {
    if (extended) {
        switch (scancode) {
            case 0x1C: return PhysicalKey::numpad_enter;
            case 0x1D: return PhysicalKey::control_right;
            case 0x35: return PhysicalKey::numpad_divide;
            case 0x37: return PhysicalKey::print_screen;
            case 0x38: return PhysicalKey::alt_right;
            case 0x45: return PhysicalKey::num_lock;
            case 0x46: return PhysicalKey::pause;
            case 0x47: return PhysicalKey::home;
            case 0x48: return PhysicalKey::arrow_up;
            case 0x49: return PhysicalKey::page_up;
            case 0x4B: return PhysicalKey::arrow_left;
            case 0x4D: return PhysicalKey::arrow_right;
            case 0x4F: return PhysicalKey::end;
            case 0x50: return PhysicalKey::arrow_down;
            case 0x51: return PhysicalKey::page_down;
            case 0x52: return PhysicalKey::insert;
            case 0x53: return PhysicalKey::del;
            case 0x5B: return PhysicalKey::meta_left;
            case 0x5C: return PhysicalKey::meta_right;
            case 0x5D: return PhysicalKey::context_menu;
            default: break;
        }
    }
    switch (scancode) {
        case 0x01: return PhysicalKey::escape;
        case 0x02: return PhysicalKey::digit_1;
        case 0x03: return PhysicalKey::digit_2;
        case 0x04: return PhysicalKey::digit_3;
        case 0x05: return PhysicalKey::digit_4;
        case 0x06: return PhysicalKey::digit_5;
        case 0x07: return PhysicalKey::digit_6;
        case 0x08: return PhysicalKey::digit_7;
        case 0x09: return PhysicalKey::digit_8;
        case 0x0A: return PhysicalKey::digit_9;
        case 0x0B: return PhysicalKey::digit_0;
        case 0x0C: return PhysicalKey::minus;
        case 0x0D: return PhysicalKey::equal;
        case 0x0E: return PhysicalKey::backspace;
        case 0x0F: return PhysicalKey::tab;
        case 0x10: return PhysicalKey::key_q;
        case 0x11: return PhysicalKey::key_w;
        case 0x12: return PhysicalKey::key_e;
        case 0x13: return PhysicalKey::key_r;
        case 0x14: return PhysicalKey::key_t;
        case 0x15: return PhysicalKey::key_y;
        case 0x16: return PhysicalKey::key_u;
        case 0x17: return PhysicalKey::key_i;
        case 0x18: return PhysicalKey::key_o;
        case 0x19: return PhysicalKey::key_p;
        case 0x1A: return PhysicalKey::bracket_left;
        case 0x1B: return PhysicalKey::bracket_right;
        case 0x1C: return PhysicalKey::enter;
        case 0x1D: return PhysicalKey::control_left;
        case 0x1E: return PhysicalKey::key_a;
        case 0x1F: return PhysicalKey::key_s;
        case 0x20: return PhysicalKey::key_d;
        case 0x21: return PhysicalKey::key_f;
        case 0x22: return PhysicalKey::key_g;
        case 0x23: return PhysicalKey::key_h;
        case 0x24: return PhysicalKey::key_j;
        case 0x25: return PhysicalKey::key_k;
        case 0x26: return PhysicalKey::key_l;
        case 0x27: return PhysicalKey::semicolon;
        case 0x28: return PhysicalKey::quote;
        case 0x29: return PhysicalKey::backquote;
        case 0x2A: return PhysicalKey::shift_left;
        case 0x2B: return PhysicalKey::backslash;
        case 0x2C: return PhysicalKey::key_z;
        case 0x2D: return PhysicalKey::key_x;
        case 0x2E: return PhysicalKey::key_c;
        case 0x2F: return PhysicalKey::key_v;
        case 0x30: return PhysicalKey::key_b;
        case 0x31: return PhysicalKey::key_n;
        case 0x32: return PhysicalKey::key_m;
        case 0x33: return PhysicalKey::comma;
        case 0x34: return PhysicalKey::period;
        case 0x35: return PhysicalKey::slash;
        case 0x36: return PhysicalKey::shift_right;
        case 0x37: return PhysicalKey::numpad_multiply;
        case 0x38: return PhysicalKey::alt_left;
        case 0x39: return PhysicalKey::space;
        case 0x3A: return PhysicalKey::caps_lock;
        case 0x3B: return PhysicalKey::f1;
        case 0x3C: return PhysicalKey::f2;
        case 0x3D: return PhysicalKey::f3;
        case 0x3E: return PhysicalKey::f4;
        case 0x3F: return PhysicalKey::f5;
        case 0x40: return PhysicalKey::f6;
        case 0x41: return PhysicalKey::f7;
        case 0x42: return PhysicalKey::f8;
        case 0x43: return PhysicalKey::f9;
        case 0x44: return PhysicalKey::f10;
        case 0x45: return PhysicalKey::pause;
        case 0x46: return PhysicalKey::scroll_lock;
        case 0x47: return PhysicalKey::numpad_7;
        case 0x48: return PhysicalKey::numpad_8;
        case 0x49: return PhysicalKey::numpad_9;
        case 0x4A: return PhysicalKey::numpad_subtract;
        case 0x4B: return PhysicalKey::numpad_4;
        case 0x4C: return PhysicalKey::numpad_5;
        case 0x4D: return PhysicalKey::numpad_6;
        case 0x4E: return PhysicalKey::numpad_add;
        case 0x4F: return PhysicalKey::numpad_1;
        case 0x50: return PhysicalKey::numpad_2;
        case 0x51: return PhysicalKey::numpad_3;
        case 0x52: return PhysicalKey::numpad_0;
        case 0x53: return PhysicalKey::numpad_decimal;
        case 0x57: return PhysicalKey::f11;
        case 0x58: return PhysicalKey::f12;
        default:   return PhysicalKeyboardKey{scancode ? (0x00078000u | scancode) : 0u};
    }
}

[[nodiscard]] constexpr LogicalKeyboardKey win32_vk_to_logical(uint32_t vk, bool extended = false) noexcept {
    if (vk >= 'A' && vk <= 'Z') {
        return LogicalKey::from_unicode(vk);
    }
    if (vk >= '0' && vk <= '9') {
        return LogicalKey::from_unicode(vk);
    }
    switch (vk) {
        case 0x08: return LogicalKey::backspace;
        case 0x09: return LogicalKey::tab;
        case 0x0D: return extended ? LogicalKey::numpad_enter : LogicalKey::enter;
        case 0x10: return LogicalKey::shift_left;
        case 0x11: return extended ? LogicalKey::control_right : LogicalKey::control_left;
        case 0x12: return extended ? LogicalKey::alt_right : LogicalKey::alt_left;
        case 0x13: return LogicalKey::pause;
        case 0x14: return LogicalKey::caps_lock;
        case 0x1B: return LogicalKey::escape;
        case 0x20: return LogicalKey::space;
        case 0x21: return LogicalKey::page_up;
        case 0x22: return LogicalKey::page_down;
        case 0x23: return LogicalKey::end;
        case 0x24: return LogicalKey::home;
        case 0x25: return LogicalKey::arrow_left;
        case 0x26: return LogicalKey::arrow_up;
        case 0x27: return LogicalKey::arrow_right;
        case 0x28: return LogicalKey::arrow_down;
        case 0x2C: return LogicalKey::print_screen;
        case 0x2D: return LogicalKey::insert;
        case 0x2E: return LogicalKey::del;
        case 0x5B: return LogicalKey::meta_left;
        case 0x5C: return LogicalKey::meta_right;
        case 0x5D: return LogicalKey::context_menu;
        case 0x60: return LogicalKey::numpad_0;
        case 0x61: return LogicalKey::numpad_1;
        case 0x62: return LogicalKey::numpad_2;
        case 0x63: return LogicalKey::numpad_3;
        case 0x64: return LogicalKey::numpad_4;
        case 0x65: return LogicalKey::numpad_5;
        case 0x66: return LogicalKey::numpad_6;
        case 0x67: return LogicalKey::numpad_7;
        case 0x68: return LogicalKey::numpad_8;
        case 0x69: return LogicalKey::numpad_9;
        case 0x6A: return LogicalKey::numpad_multiply;
        case 0x6B: return LogicalKey::numpad_add;
        case 0x6D: return LogicalKey::numpad_subtract;
        case 0x6E: return LogicalKey::numpad_decimal;
        case 0x6F: return LogicalKey::numpad_divide;
        case 0x70: return LogicalKey::f1;
        case 0x71: return LogicalKey::f2;
        case 0x72: return LogicalKey::f3;
        case 0x73: return LogicalKey::f4;
        case 0x74: return LogicalKey::f5;
        case 0x75: return LogicalKey::f6;
        case 0x76: return LogicalKey::f7;
        case 0x77: return LogicalKey::f8;
        case 0x78: return LogicalKey::f9;
        case 0x79: return LogicalKey::f10;
        case 0x7A: return LogicalKey::f11;
        case 0x7B: return LogicalKey::f12;
        case 0x90: return LogicalKey::num_lock;
        case 0x91: return LogicalKey::scroll_lock;
        case 0xA0: return LogicalKey::shift_left;
        case 0xA1: return LogicalKey::shift_right;
        case 0xA2: return LogicalKey::control_left;
        case 0xA3: return LogicalKey::control_right;
        case 0xA4: return LogicalKey::alt_left;
        case 0xA5: return LogicalKey::alt_right;
        case 0xBA: return LogicalKey::semicolon;
        case 0xBB: return LogicalKey::equal;
        case 0xBC: return LogicalKey::comma;
        case 0xBD: return LogicalKey::minus;
        case 0xBE: return LogicalKey::period;
        case 0xBF: return LogicalKey::slash;
        case 0xC0: return LogicalKey::backquote;
        case 0xDB: return LogicalKey::bracket_left;
        case 0xDC: return LogicalKey::backslash;
        case 0xDD: return LogicalKey::bracket_right;
        case 0xDE: return LogicalKey::quote;
        default:   return LogicalKeyboardKey{LogicalKey::kFlutterPlane | 0x00100000ULL | static_cast<uint64_t>(vk)};
    }
}

[[nodiscard]] constexpr PhysicalKeyboardKey win32_vk_fallback_physical(uint32_t vk, bool extended) noexcept {
    if (vk >= 'A' && vk <= 'Z') {
        return PhysicalKeyboardKey{PhysicalKey::key_a.usb_hid_usage + (vk - 'A')};
    }
    if (vk >= '1' && vk <= '9') {
        return PhysicalKeyboardKey{PhysicalKey::digit_1.usb_hid_usage + (vk - '1')};
    }
    if (vk == '0') return PhysicalKey::digit_0;
    switch (vk) {
        case 0x08: return PhysicalKey::backspace;
        case 0x09: return PhysicalKey::tab;
        case 0x0D: return extended ? PhysicalKey::numpad_enter : PhysicalKey::enter;
        case 0x10: return PhysicalKey::shift_left;
        case 0x11: return extended ? PhysicalKey::control_right : PhysicalKey::control_left;
        case 0x12: return extended ? PhysicalKey::alt_right : PhysicalKey::alt_left;
        case 0x1B: return PhysicalKey::escape;
        case 0x20: return PhysicalKey::space;
        case 0x21: return PhysicalKey::page_up;
        case 0x22: return PhysicalKey::page_down;
        case 0x23: return PhysicalKey::end;
        case 0x24: return PhysicalKey::home;
        case 0x25: return PhysicalKey::arrow_left;
        case 0x26: return PhysicalKey::arrow_up;
        case 0x27: return PhysicalKey::arrow_right;
        case 0x28: return PhysicalKey::arrow_down;
        case 0x2D: return PhysicalKey::insert;
        case 0x2E: return PhysicalKey::del;
        case 0x5B: return PhysicalKey::meta_left;
        case 0x5C: return PhysicalKey::meta_right;
        case 0x70: return PhysicalKey::f1;
        case 0x71: return PhysicalKey::f2;
        case 0x72: return PhysicalKey::f3;
        case 0x73: return PhysicalKey::f4;
        case 0x74: return PhysicalKey::f5;
        case 0x75: return PhysicalKey::f6;
        case 0x76: return PhysicalKey::f7;
        case 0x77: return PhysicalKey::f8;
        case 0x78: return PhysicalKey::f9;
        case 0x79: return PhysicalKey::f10;
        case 0x7A: return PhysicalKey::f11;
        case 0x7B: return PhysicalKey::f12;
        default:   return PhysicalKey::none;
    }
}

// Linux evdev (input-event-codes.h) -> USB HID PhysicalKeyboardKey (Wayland 直接传 key，X11 传 evdev = keycode - 8)
[[nodiscard]] constexpr PhysicalKeyboardKey evdev_to_physical(uint32_t evdev_code) noexcept {
    switch (evdev_code) {
        case 1:   return PhysicalKey::escape;
        case 2:   return PhysicalKey::digit_1;
        case 3:   return PhysicalKey::digit_2;
        case 4:   return PhysicalKey::digit_3;
        case 5:   return PhysicalKey::digit_4;
        case 6:   return PhysicalKey::digit_5;
        case 7:   return PhysicalKey::digit_6;
        case 0x08:return PhysicalKey::digit_7;
        case 9:   return PhysicalKey::digit_8;
        case 10:  return PhysicalKey::digit_9;
        case 11:  return PhysicalKey::digit_0;
        case 12:  return PhysicalKey::minus;
        case 13:  return PhysicalKey::equal;
        case 14:  return PhysicalKey::backspace;
        case 15:  return PhysicalKey::tab;
        case 16:  return PhysicalKey::key_q;
        case 17:  return PhysicalKey::key_w;
        case 18:  return PhysicalKey::key_e;
        case 19:  return PhysicalKey::key_r;
        case 20:  return PhysicalKey::key_t;
        case 21:  return PhysicalKey::key_y;
        case 22:  return PhysicalKey::key_u;
        case 23:  return PhysicalKey::key_i;
        case 24:  return PhysicalKey::key_o;
        case 25:  return PhysicalKey::key_p;
        case 26:  return PhysicalKey::bracket_left;
        case 27:  return PhysicalKey::bracket_right;
        case 28:  return PhysicalKey::enter;
        case 29:  return PhysicalKey::control_left;
        case 30:  return PhysicalKey::key_a;
        case 31:  return PhysicalKey::key_s;
        case 32:  return PhysicalKey::key_d;
        case 33:  return PhysicalKey::key_f;
        case 34:  return PhysicalKey::key_g;
        case 35:  return PhysicalKey::key_h;
        case 36:  return PhysicalKey::key_j;
        case 37:  return PhysicalKey::key_k;
        case 38:  return PhysicalKey::key_l;
        case 39:  return PhysicalKey::semicolon;
        case 40:  return PhysicalKey::quote;
        case 41:  return PhysicalKey::backquote;
        case 42:  return PhysicalKey::shift_left;
        case 43:  return PhysicalKey::backslash;
        case 44:  return PhysicalKey::key_z;
        case 45:  return PhysicalKey::key_x;
        case 46:  return PhysicalKey::key_c;
        case 47:  return PhysicalKey::key_v;
        case 48:  return PhysicalKey::key_b;
        case 49:  return PhysicalKey::key_n;
        case 50:  return PhysicalKey::key_m;
        case 51:  return PhysicalKey::comma;
        case 52:  return PhysicalKey::period;
        case 53:  return PhysicalKey::slash;
        case 54:  return PhysicalKey::shift_right;
        case 55:  return PhysicalKey::numpad_multiply;
        case 56:  return PhysicalKey::alt_left;
        case 57:  return PhysicalKey::space;
        case 58:  return PhysicalKey::caps_lock;
        case 59:  return PhysicalKey::f1;
        case 60:  return PhysicalKey::f2;
        case 61:  return PhysicalKey::f3;
        case 62:  return PhysicalKey::f4;
        case 63:  return PhysicalKey::f5;
        case 64:  return PhysicalKey::f6;
        case 65:  return PhysicalKey::f7;
        case 66:  return PhysicalKey::f8;
        case 67:  return PhysicalKey::f9;
        case 68:  return PhysicalKey::f10;
        case 69:  return PhysicalKey::num_lock;
        case 70:  return PhysicalKey::scroll_lock;
        case 71:  return PhysicalKey::numpad_7;
        case 72:  return PhysicalKey::numpad_8;
        case 73:  return PhysicalKey::numpad_9;
        case 74:  return PhysicalKey::numpad_subtract;
        case 75:  return PhysicalKey::numpad_4;
        case 76:  return PhysicalKey::numpad_5;
        case 77:  return PhysicalKey::numpad_6;
        case 78:  return PhysicalKey::numpad_add;
        case 79:  return PhysicalKey::numpad_1;
        case 80:  return PhysicalKey::numpad_2;
        case 81:  return PhysicalKey::numpad_3;
        case 82:  return PhysicalKey::numpad_0;
        case 83:  return PhysicalKey::numpad_decimal;
        case 87:  return PhysicalKey::f11;
        case 88:  return PhysicalKey::f12;
        case 96:  return PhysicalKey::numpad_enter;
        case 97:  return PhysicalKey::control_right;
        case 98:  return PhysicalKey::numpad_divide;
        case 99:  return PhysicalKey::print_screen;
        case 100: return PhysicalKey::alt_right;
        case 102: return PhysicalKey::home;
        case 103: return PhysicalKey::arrow_up;
        case 104: return PhysicalKey::page_up;
        case 105: return PhysicalKey::arrow_left;
        case 106: return PhysicalKey::arrow_right;
        case 107: return PhysicalKey::end;
        case 108: return PhysicalKey::arrow_down;
        case 109: return PhysicalKey::page_down;
        case 110: return PhysicalKey::insert;
        case 111: return PhysicalKey::del;
        case 119: return PhysicalKey::pause;
        case 125: return PhysicalKey::meta_left;
        case 126: return PhysicalKey::meta_right;
        case 127: return PhysicalKey::context_menu;
        default:  return PhysicalKeyboardKey{evdev_code ? (0x00079000u | evdev_code) : 0u};
    }
}

// X11 KeySym / XKB keysym -> LogicalKeyboardKey
[[nodiscard]] constexpr LogicalKeyboardKey xkb_keysym_to_logical(uint32_t sym) noexcept {
    if (sym >= 0x0020u && sym <= 0x007Eu) {
        return LogicalKey::from_unicode(sym);
    }
    switch (sym) {
        case 0xFF08u: return LogicalKey::backspace;
        case 0xFF09u: return LogicalKey::tab;
        case 0xFF0Du: return LogicalKey::enter;
        case 0xFF13u: return LogicalKey::pause;
        case 0xFF14u: return LogicalKey::scroll_lock;
        case 0xFF1Bu: return LogicalKey::escape;
        case 0xFFFFu: return LogicalKey::del;
        case 0xFF50u: return LogicalKey::home;
        case 0xFF51u: return LogicalKey::arrow_left;
        case 0xFF52u: return LogicalKey::arrow_up;
        case 0xFF53u: return LogicalKey::arrow_right;
        case 0xFF54u: return LogicalKey::arrow_down;
        case 0xFF55u: return LogicalKey::page_up;
        case 0xFF56u: return LogicalKey::page_down;
        case 0xFF57u: return LogicalKey::end;
        case 0xFF61u: return LogicalKey::print_screen;
        case 0xFF63u: return LogicalKey::insert;
        case 0xFF67u: return LogicalKey::context_menu;
        case 0xFF7Fu: return LogicalKey::num_lock;
        case 0xFF8Du: return LogicalKey::numpad_enter;
        case 0xFFAAu: return LogicalKey::numpad_multiply;
        case 0xFFABu: return LogicalKey::numpad_add;
        case 0xFFADu: return LogicalKey::numpad_subtract;
        case 0xFFAEu: return LogicalKey::numpad_decimal;
        case 0xFFAFu: return LogicalKey::numpad_divide;
        case 0xFFB0u: return LogicalKey::numpad_0;
        case 0xFFB1u: return LogicalKey::numpad_1;
        case 0xFFB2u: return LogicalKey::numpad_2;
        case 0xFFB3u: return LogicalKey::numpad_3;
        case 0xFFB4u: return LogicalKey::numpad_4;
        case 0xFFB5u: return LogicalKey::numpad_5;
        case 0xFFB6u: return LogicalKey::numpad_6;
        case 0xFFB7u: return LogicalKey::numpad_7;
        case 0xFFB8u: return LogicalKey::numpad_8;
        case 0xFFB9u: return LogicalKey::numpad_9;
        case 0xFFBEu: return LogicalKey::f1;
        case 0xFFBFu: return LogicalKey::f2;
        case 0xFFC0u: return LogicalKey::f3;
        case 0xFFC1u: return LogicalKey::f4;
        case 0xFFC2u: return LogicalKey::f5;
        case 0xFFC3u: return LogicalKey::f6;
        case 0xFFC4u: return LogicalKey::f7;
        case 0xFFC5u: return LogicalKey::f8;
        case 0xFFC6u: return LogicalKey::f9;
        case 0xFFC7u: return LogicalKey::f10;
        case 0xFFC8u: return LogicalKey::f11;
        case 0xFFC9u: return LogicalKey::f12;
        case 0xFFE1u: return LogicalKey::shift_left;
        case 0xFFE2u: return LogicalKey::shift_right;
        case 0xFFE3u: return LogicalKey::control_left;
        case 0xFFE4u: return LogicalKey::control_right;
        case 0xFFE5u: return LogicalKey::caps_lock;
        case 0xFFE9u: return LogicalKey::alt_left;
        case 0xFFEAu: return LogicalKey::alt_right;
        case 0xFFEBu: return LogicalKey::meta_left;
        case 0xFFECu: return LogicalKey::meta_right;
        case 0xFE20u: return LogicalKey::tab; // ISO_Left_Tab
        default:      return LogicalKeyboardKey{LogicalKey::kFlutterPlane | 0x00200000ULL | static_cast<uint64_t>(sym)};
    }
}

// macOS Cocoa keyCode (Carbon HIToolbox) -> USB HID PhysicalKeyboardKey
[[nodiscard]] constexpr PhysicalKeyboardKey macos_keycode_to_physical(uint16_t kc) noexcept {
    switch (kc) {
        case 0x00: return PhysicalKey::key_a;
        case 0x0B: return PhysicalKey::key_b;
        case 0x08: return PhysicalKey::key_c;
        case 0x02: return PhysicalKey::key_d;
        case 0x0E: return PhysicalKey::key_e;
        case 0x03: return PhysicalKey::key_f;
        case 0x05: return PhysicalKey::key_g;
        case 0x04: return PhysicalKey::key_h;
        case 0x22: return PhysicalKey::key_i;
        case 0x26: return PhysicalKey::key_j;
        case 0x28: return PhysicalKey::key_k;
        case 0x25: return PhysicalKey::key_l;
        case 0x2E: return PhysicalKey::key_m;
        case 0x2D: return PhysicalKey::key_n;
        case 0x1F: return PhysicalKey::key_o;
        case 0x23: return PhysicalKey::key_p;
        case 0x0C: return PhysicalKey::key_q;
        case 0x0F: return PhysicalKey::key_r;
        case 0x01: return PhysicalKey::key_s;
        case 0x11: return PhysicalKey::key_t;
        case 0x20: return PhysicalKey::key_u;
        case 0x09: return PhysicalKey::key_v;
        case 0x0D: return PhysicalKey::key_w;
        case 0x07: return PhysicalKey::key_x;
        case 0x10: return PhysicalKey::key_y;
        case 0x06: return PhysicalKey::key_z;
        case 0x12: return PhysicalKey::digit_1;
        case 0x13: return PhysicalKey::digit_2;
        case 0x14: return PhysicalKey::digit_3;
        case 0x15: return PhysicalKey::digit_4;
        case 0x17: return PhysicalKey::digit_5;
        case 0x16: return PhysicalKey::digit_6;
        case 0x1A: return PhysicalKey::digit_7;
        case 0x1C: return PhysicalKey::digit_8;
        case 0x19: return PhysicalKey::digit_9;
        case 0x1D: return PhysicalKey::digit_0;
        case 0x24: return PhysicalKey::enter;
        case 0x35: return PhysicalKey::escape;
        case 0x33: return PhysicalKey::backspace;
        case 0x30: return PhysicalKey::tab;
        case 0x31: return PhysicalKey::space;
        case 0x1B: return PhysicalKey::minus;
        case 0x18: return PhysicalKey::equal;
        case 0x21: return PhysicalKey::bracket_left;
        case 0x1E: return PhysicalKey::bracket_right;
        case 0x2A: return PhysicalKey::backslash;
        case 0x29: return PhysicalKey::semicolon;
        case 0x27: return PhysicalKey::quote;
        case 0x32: return PhysicalKey::backquote;
        case 0x2B: return PhysicalKey::comma;
        case 0x2F: return PhysicalKey::period;
        case 0x2C: return PhysicalKey::slash;
        case 0x39: return PhysicalKey::caps_lock;
        case 0x7A: return PhysicalKey::f1;
        case 0x78: return PhysicalKey::f2;
        case 0x63: return PhysicalKey::f3;
        case 0x76: return PhysicalKey::f4;
        case 0x60: return PhysicalKey::f5;
        case 0x61: return PhysicalKey::f6;
        case 0x62: return PhysicalKey::f7;
        case 0x64: return PhysicalKey::f8;
        case 0x65: return PhysicalKey::f9;
        case 0x6D: return PhysicalKey::f10;
        case 0x67: return PhysicalKey::f11;
        case 0x6F: return PhysicalKey::f12;
        case 0x72: return PhysicalKey::insert;
        case 0x73: return PhysicalKey::home;
        case 0x74: return PhysicalKey::page_up;
        case 0x75: return PhysicalKey::del;
        case 0x77: return PhysicalKey::end;
        case 0x79: return PhysicalKey::page_down;
        case 0x7C: return PhysicalKey::arrow_right;
        case 0x7B: return PhysicalKey::arrow_left;
        case 0x7D: return PhysicalKey::arrow_down;
        case 0x7E: return PhysicalKey::arrow_up;
        case 0x4C: return PhysicalKey::numpad_enter;
        case 0x38: return PhysicalKey::shift_left;
        case 0x3C: return PhysicalKey::shift_right;
        case 0x3B: return PhysicalKey::control_left;
        case 0x3E: return PhysicalKey::control_right;
        case 0x3A: return PhysicalKey::alt_left;
        case 0x3D: return PhysicalKey::alt_right;
        case 0x37: return PhysicalKey::meta_left;
        case 0x36: return PhysicalKey::meta_right;
        default:   return PhysicalKeyboardKey{0x0007A000u | kc};
    }
}

[[nodiscard]] constexpr LogicalKeyboardKey macos_keycode_to_logical(uint16_t kc, uint32_t char_ignoring_mods) noexcept {
    switch (kc) {
        case 0x24: return LogicalKey::enter;
        case 0x4C: return LogicalKey::numpad_enter;
        case 0x35: return LogicalKey::escape;
        case 0x33: return LogicalKey::backspace;
        case 0x30: return LogicalKey::tab;
        case 0x31: return LogicalKey::space;
        case 0x39: return LogicalKey::caps_lock;
        case 0x72: return LogicalKey::insert;
        case 0x73: return LogicalKey::home;
        case 0x74: return LogicalKey::page_up;
        case 0x75: return LogicalKey::del;
        case 0x77: return LogicalKey::end;
        case 0x79: return LogicalKey::page_down;
        case 0x7B: return LogicalKey::arrow_left;
        case 0x7C: return LogicalKey::arrow_right;
        case 0x7D: return LogicalKey::arrow_down;
        case 0x7E: return LogicalKey::arrow_up;
        case 0x7A: return LogicalKey::f1;
        case 0x78: return LogicalKey::f2;
        case 0x63: return LogicalKey::f3;
        case 0x76: return LogicalKey::f4;
        case 0x60: return LogicalKey::f5;
        case 0x61: return LogicalKey::f6;
        case 0x62: return LogicalKey::f7;
        case 0x64: return LogicalKey::f8;
        case 0x65: return LogicalKey::f9;
        case 0x6D: return LogicalKey::f10;
        case 0x67: return LogicalKey::f11;
        case 0x6F: return LogicalKey::f12;
        case 0x38: return LogicalKey::shift_left;
        case 0x3C: return LogicalKey::shift_right;
        case 0x3B: return LogicalKey::control_left;
        case 0x3E: return LogicalKey::control_right;
        case 0x3A: return LogicalKey::alt_left;
        case 0x3D: return LogicalKey::alt_right;
        case 0x37: return LogicalKey::meta_left;
        case 0x36: return LogicalKey::meta_right;
        default: break;
    }
    if (char_ignoring_mods >= 0x20u && char_ignoring_mods < 0xF700u && char_ignoring_mods != 0x7Fu) {
        return LogicalKey::from_unicode(char_ignoring_mods);
    }
    return LogicalKeyboardKey{LogicalKey::kFlutterPlane | 0x00300000ULL | static_cast<uint64_t>(kc)};
}

// Android AKEYCODE_* / scancode -> PhysicalKeyboardKey & LogicalKeyboardKey
[[nodiscard]] constexpr KeyPair android_keycode_to_pair(int32_t kc, int32_t scancode = 0) noexcept {
    // 若底层上报 Linux evdev 物理扫描码则直接复用 evdev 表
    PhysicalKeyboardKey phys = (scancode > 0) ? evdev_to_physical(static_cast<uint32_t>(scancode)) : PhysicalKey::none;
    if (kc >= 29 && kc <= 54) { // AKEYCODE_A..Z
        uint32_t off = static_cast<uint32_t>(kc - 29);
        if (!phys.valid()) phys = PhysicalKeyboardKey{PhysicalKey::key_a.usb_hid_usage + off};
        return {phys, LogicalKeyboardKey{LogicalKey::key_a.key_id + off}};
    }
    if (kc >= 7 && kc <= 16) { // AKEYCODE_0..9
        uint32_t off = static_cast<uint32_t>(kc - 7);
        if (!phys.valid()) {
            phys = (off == 0) ? PhysicalKey::digit_0 : PhysicalKeyboardKey{PhysicalKey::digit_1.usb_hid_usage + off - 1};
        }
        return {phys, LogicalKeyboardKey{LogicalKey::digit_0.key_id + off}};
    }
    switch (kc) {
        case 62:  return {phys.valid() ? phys : PhysicalKey::space, LogicalKey::space};
        case 61:  return {phys.valid() ? phys : PhysicalKey::tab, LogicalKey::tab};
        case 66:  return {phys.valid() ? phys : PhysicalKey::enter, LogicalKey::enter};
        case 160: return {phys.valid() ? phys : PhysicalKey::numpad_enter, LogicalKey::numpad_enter};
        case 67:  return {phys.valid() ? phys : PhysicalKey::backspace, LogicalKey::backspace};
        case 111: return {phys.valid() ? phys : PhysicalKey::escape, LogicalKey::escape};
        case 112: return {phys.valid() ? phys : PhysicalKey::del, LogicalKey::del};
        case 122: return {phys.valid() ? phys : PhysicalKey::home, LogicalKey::home};
        case 123: return {phys.valid() ? phys : PhysicalKey::end, LogicalKey::end};
        case 92:  return {phys.valid() ? phys : PhysicalKey::page_up, LogicalKey::page_up};
        case 93:  return {phys.valid() ? phys : PhysicalKey::page_down, LogicalKey::page_down};
        case 21:  return {phys.valid() ? phys : PhysicalKey::arrow_left, LogicalKey::arrow_left};
        case 19:  return {phys.valid() ? phys : PhysicalKey::arrow_up, LogicalKey::arrow_up};
        case 22:  return {phys.valid() ? phys : PhysicalKey::arrow_right, LogicalKey::arrow_right};
        case 20:  return {phys.valid() ? phys : PhysicalKey::arrow_down, LogicalKey::arrow_down};
        case 59:  return {phys.valid() ? phys : PhysicalKey::shift_left, LogicalKey::shift_left};
        case 60:  return {phys.valid() ? phys : PhysicalKey::shift_right, LogicalKey::shift_right};
        case 113: return {phys.valid() ? phys : PhysicalKey::control_left, LogicalKey::control_left};
        case 114: return {phys.valid() ? phys : PhysicalKey::control_right, LogicalKey::control_right};
        case 57:  return {phys.valid() ? phys : PhysicalKey::alt_left, LogicalKey::alt_left};
        case 58:  return {phys.valid() ? phys : PhysicalKey::alt_right, LogicalKey::alt_right};
        case 117: return {phys.valid() ? phys : PhysicalKey::meta_left, LogicalKey::meta_left};
        case 118: return {phys.valid() ? phys : PhysicalKey::meta_right, LogicalKey::meta_right};
        case 131: return {phys.valid() ? phys : PhysicalKey::f1, LogicalKey::f1};
        case 132: return {phys.valid() ? phys : PhysicalKey::f2, LogicalKey::f2};
        case 133: return {phys.valid() ? phys : PhysicalKey::f3, LogicalKey::f3};
        case 134: return {phys.valid() ? phys : PhysicalKey::f4, LogicalKey::f4};
        case 135: return {phys.valid() ? phys : PhysicalKey::f5, LogicalKey::f5};
        case 136: return {phys.valid() ? phys : PhysicalKey::f6, LogicalKey::f6};
        case 137: return {phys.valid() ? phys : PhysicalKey::f7, LogicalKey::f7};
        case 138: return {phys.valid() ? phys : PhysicalKey::f8, LogicalKey::f8};
        case 139: return {phys.valid() ? phys : PhysicalKey::f9, LogicalKey::f9};
        case 140: return {phys.valid() ? phys : PhysicalKey::f10, LogicalKey::f10};
        case 141: return {phys.valid() ? phys : PhysicalKey::f11, LogicalKey::f11};
        case 142: return {phys.valid() ? phys : PhysicalKey::f12, LogicalKey::f12};
        default:
            return {phys, LogicalKeyboardKey{LogicalKey::kFlutterPlane | 0x00400000ULL | static_cast<uint64_t>(kc)}};
    }
}

// Web KeyboardEvent.code -> PhysicalKeyboardKey
[[nodiscard]] inline PhysicalKeyboardKey web_code_to_physical(std::string_view code) noexcept {
    if (code.size() == 4 && code.substr(0, 3) == "Key" && code[3] >= 'A' && code[3] <= 'Z') {
        return PhysicalKeyboardKey{PhysicalKey::key_a.usb_hid_usage + static_cast<uint32_t>(code[3] - 'A')};
    }
    if (code.size() == 6 && code.substr(0, 5) == "Digit" && code[5] >= '0' && code[5] <= '9') {
        return (code[5] == '0')
            ? PhysicalKey::digit_0
            : PhysicalKeyboardKey{PhysicalKey::digit_1.usb_hid_usage + static_cast<uint32_t>(code[5] - '1')};
    }
    if (code == "Enter") return PhysicalKey::enter;
    if (code == "NumpadEnter") return PhysicalKey::numpad_enter;
    if (code == "Escape") return PhysicalKey::escape;
    if (code == "Backspace") return PhysicalKey::backspace;
    if (code == "Tab") return PhysicalKey::tab;
    if (code == "Space") return PhysicalKey::space;
    if (code == "Delete") return PhysicalKey::del;
    if (code == "Insert") return PhysicalKey::insert;
    if (code == "Home") return PhysicalKey::home;
    if (code == "End") return PhysicalKey::end;
    if (code == "PageUp") return PhysicalKey::page_up;
    if (code == "PageDown") return PhysicalKey::page_down;
    if (code == "ArrowLeft") return PhysicalKey::arrow_left;
    if (code == "ArrowUp") return PhysicalKey::arrow_up;
    if (code == "ArrowRight") return PhysicalKey::arrow_right;
    if (code == "ArrowDown") return PhysicalKey::arrow_down;
    if (code == "ShiftLeft") return PhysicalKey::shift_left;
    if (code == "ShiftRight") return PhysicalKey::shift_right;
    if (code == "ControlLeft") return PhysicalKey::control_left;
    if (code == "ControlRight") return PhysicalKey::control_right;
    if (code == "AltLeft") return PhysicalKey::alt_left;
    if (code == "AltRight") return PhysicalKey::alt_right;
    if (code == "MetaLeft") return PhysicalKey::meta_left;
    if (code == "MetaRight") return PhysicalKey::meta_right;
    if (code == "CapsLock") return PhysicalKey::caps_lock;
    if (code == "F1") return PhysicalKey::f1;
    if (code == "F2") return PhysicalKey::f2;
    if (code == "F3") return PhysicalKey::f3;
    if (code == "F4") return PhysicalKey::f4;
    if (code == "F5") return PhysicalKey::f5;
    if (code == "F6") return PhysicalKey::f6;
    if (code == "F7") return PhysicalKey::f7;
    if (code == "F8") return PhysicalKey::f8;
    if (code == "F9") return PhysicalKey::f9;
    if (code == "F10") return PhysicalKey::f10;
    if (code == "F11") return PhysicalKey::f11;
    if (code == "F12") return PhysicalKey::f12;
    return PhysicalKey::none;
}

// Web KeyboardEvent.key (+ legacy keyCode fallback) -> LogicalKeyboardKey
[[nodiscard]] inline LogicalKeyboardKey web_key_to_logical(std::string_view key, uint32_t legacy_vk = 0, std::string_view code = {}) noexcept {
    if (key.size() == 1) {
        return LogicalKey::from_unicode(static_cast<unsigned char>(key[0]));
    }
    if (key == "Enter") return (code == "NumpadEnter") ? LogicalKey::numpad_enter : LogicalKey::enter;
    if (key == "Escape" || key == "Esc") return LogicalKey::escape;
    if (key == "Backspace") return LogicalKey::backspace;
    if (key == "Tab") return LogicalKey::tab;
    if (key == "Delete" || key == "Del") return LogicalKey::del;
    if (key == "Insert") return LogicalKey::insert;
    if (key == "Home") return LogicalKey::home;
    if (key == "End") return LogicalKey::end;
    if (key == "PageUp") return LogicalKey::page_up;
    if (key == "PageDown") return LogicalKey::page_down;
    if (key == "ArrowLeft" || key == "Left") return LogicalKey::arrow_left;
    if (key == "ArrowUp" || key == "Up") return LogicalKey::arrow_up;
    if (key == "ArrowRight" || key == "Right") return LogicalKey::arrow_right;
    if (key == "ArrowDown" || key == "Down") return LogicalKey::arrow_down;
    if (key == "Shift") return (code == "ShiftRight") ? LogicalKey::shift_right : LogicalKey::shift_left;
    if (key == "Control") return (code == "ControlRight") ? LogicalKey::control_right : LogicalKey::control_left;
    if (key == "Alt" || key == "AltGraph") return (code == "AltRight" || key == "AltGraph") ? LogicalKey::alt_right : LogicalKey::alt_left;
    if (key == "Meta" || key == "OS") return (code == "MetaRight") ? LogicalKey::meta_right : LogicalKey::meta_left;
    if (key == "CapsLock") return LogicalKey::caps_lock;
    if (key == "F1") return LogicalKey::f1;
    if (key == "F2") return LogicalKey::f2;
    if (key == "F3") return LogicalKey::f3;
    if (key == "F4") return LogicalKey::f4;
    if (key == "F5") return LogicalKey::f5;
    if (key == "F6") return LogicalKey::f6;
    if (key == "F7") return LogicalKey::f7;
    if (key == "F8") return LogicalKey::f8;
    if (key == "F9") return LogicalKey::f9;
    if (key == "F10") return LogicalKey::f10;
    if (key == "F11") return LogicalKey::f11;
    if (key == "F12") return LogicalKey::f12;
    return legacy_vk ? win32_vk_to_logical(legacy_vk) : LogicalKey::none;
}

} // namespace key_map

} // namespace ktui

namespace std {
template <>
struct hash<ktui::PhysicalKeyboardKey> {
    size_t operator()(ktui::PhysicalKeyboardKey k) const noexcept {
        return std::hash<uint32_t>{}(k.usb_hid_usage);
    }
};
template <>
struct hash<ktui::LogicalKeyboardKey> {
    size_t operator()(ktui::LogicalKeyboardKey k) const noexcept {
        return std::hash<uint64_t>{}(k.key_id);
    }
};
} // namespace std
