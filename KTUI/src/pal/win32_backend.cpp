#if defined(_WIN32)

#include "win32_backend.hpp"
#include <ktui/animation/motion_settings.hpp>
#include <ktui/event/keyboard_keys.hpp>
#include <ktui/presentation/image_buffer.hpp>
#include <ktui/presentation/mica_backdrop.hpp>
#include <ktui/theme/theme.hpp>
#include <dwmapi.h>
#include <imm.h>
#include <algorithm>
#include <cmath>
#if defined(_M_X64) || defined(__x86_64__) || defined(__SSE2__) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define KTUI_WIN32_HAS_SSE2 1
#include <emmintrin.h>
#else
#define KTUI_WIN32_HAS_SSE2 0
#endif

namespace ktui {

SystemAccentPalette query_system_accent_palette() noexcept {
    static SystemAccentPalette s_cached{};
    static ULONGLONG s_last_query_tick = 0;
    const ULONGLONG now = ::GetTickCount64();
    if (s_last_query_tick != 0 && (now - s_last_query_tick) < 1000ULL) {
        return s_cached;
    }
    s_last_query_tick = now;

    SystemAccentPalette out{};
    BYTE palette[32]{};
    DWORD cb = sizeof(palette);
    if (::RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
            L"AccentPalette",
            RRF_RT_REG_BINARY,
            nullptr,
            palette,
            &cb) == ERROR_SUCCESS &&
        cb >= 20) {
        auto from_rgb = [](const BYTE* p) noexcept -> Color {
            return Color{
                static_cast<float>(p[0]) / 255.0f,
                static_cast<float>(p[1]) / 255.0f,
                static_cast<float>(p[2]) / 255.0f,
                1.0f
            };
        };
        out.light2 = from_rgb(palette + 4);   // index 1: SystemAccentColorLight2
        out.base   = from_rgb(palette + 12);  // index 3: SystemAccentColor
        out.dark1  = from_rgb(palette + 16);  // index 4: SystemAccentColorDark1
        out.valid  = true;
        s_cached = out;
        return s_cached;
    }

    DWORD abgr = 0;
    DWORD dw_cb = sizeof(abgr);
    if (::RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\DWM",
            L"AccentColor",
            RRF_RT_REG_DWORD,
            nullptr,
            &abgr,
            &dw_cb) == ERROR_SUCCESS) {
        const float r = static_cast<float>(abgr & 0xFFu) / 255.0f;
        const float g = static_cast<float>((abgr >> 8) & 0xFFu) / 255.0f;
        const float b = static_cast<float>((abgr >> 16) & 0xFFu) / 255.0f;
        out.base = Color{r, g, b, 1.0f};
        out.light2 = Color{
            r + (1.0f - r) * 0.28f,
            g + (1.0f - g) * 0.28f,
            b + (1.0f - b) * 0.28f,
            1.0f
        };
        out.dark1 = Color{r * 0.80f, g * 0.80f, b * 0.80f, 1.0f};
        out.valid = true;
    }
    s_cached = out;
    return s_cached;
}

namespace {
struct DwmMargins { int left, right, top, bottom; };
using DwmExtendFrameFn = HRESULT(WINAPI*)(HWND, const DwmMargins*);
using DwmSetAttrFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
using DwmDefWndProcFn = BOOL(WINAPI*)(HWND, UINT, WPARAM, LPARAM, LRESULT*);
using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
using SetProcessDpiAwarenessContextFn = BOOL(WINAPI*)(HANDLE);
using SetProcessDpiAwarenessFn = HRESULT(WINAPI*)(int);
using SetProcessDPIAwareFn = BOOL(WINAPI*)();

void enable_process_dpi_awareness() noexcept {
    HMODULE u32 = GetModuleHandleW(L"user32.dll");
    if (u32) {
        if (auto fn_ctx = reinterpret_cast<SetProcessDpiAwarenessContextFn>(
                GetProcAddress(u32, "SetProcessDpiAwarenessContext"))) {
            // -4 = PER_MONITOR_AWARE_V2 (Win10 1703+), -3 = PER_MONITOR_AWARE (Win10 1607)
            if (fn_ctx(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-4))) ||
                fn_ctx(reinterpret_cast<HANDLE>(static_cast<intptr_t>(-3)))) {
                return;
            }
        }
    }
    if (HMODULE shcore = LoadLibraryW(L"shcore.dll")) {
        auto fn_aware = reinterpret_cast<SetProcessDpiAwarenessFn>(
            GetProcAddress(shcore, "SetProcessDpiAwareness"));
        if (fn_aware && SUCCEEDED(fn_aware(2 /* PROCESS_PER_MONITOR_DPI_AWARE */))) {
            return;
        }
    }
    if (u32) {
        if (auto fn_legacy = reinterpret_cast<SetProcessDPIAwareFn>(
                GetProcAddress(u32, "SetProcessDPIAware"))) {
            fn_legacy();
        }
    }
}

float query_window_dpi_scale(HWND hwnd) {
    if (hwnd) {
        static auto get_dpi_for_window = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
        if (get_dpi_for_window) {
            UINT dpi = get_dpi_for_window(hwnd);
            if (dpi >= 48 && dpi <= 960) {
                return static_cast<float>(dpi) / 96.0f;
            }
        }
        static auto get_dpi_for_monitor = []() noexcept -> GetDpiForMonitorFn {
            HMODULE shcore = LoadLibraryW(L"shcore.dll");
            return shcore ? reinterpret_cast<GetDpiForMonitorFn>(
                GetProcAddress(shcore, "GetDpiForMonitor")) : nullptr;
        }();
        if (get_dpi_for_monitor) {
            HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
            UINT dpi_x = 0, dpi_y = 0;
            if (mon && SUCCEEDED(get_dpi_for_monitor(mon, 0 /* MDT_EFFECTIVE_DPI */, &dpi_x, &dpi_y)) &&
                dpi_x >= 48 && dpi_x <= 960) {
                return static_cast<float>(dpi_x) / 96.0f;
            }
        }
        HDC hdc = GetDC(hwnd);
        if (hdc) {
            int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
            ReleaseDC(hwnd, hdc);
            if (dpi >= 48 && dpi <= 960) {
                return static_cast<float>(dpi) / 96.0f;
            }
        }
    }
    return 1.0f;
}

HMODULE get_dwm_module() {
    static HMODULE s_dwm = LoadLibraryW(L"dwmapi.dll");
    return s_dwm;
}

bool call_dwm_def_window_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam, LRESULT* out_result) {
    if (HMODULE dwm = get_dwm_module()) {
        static auto fn = reinterpret_cast<DwmDefWndProcFn>(GetProcAddress(dwm, "DwmDefWindowProc"));
        if (fn) {
            return fn(hwnd, msg, wparam, lparam, out_result) != FALSE;
        }
    }
    return false;
}

void query_frameless_resize_insets(float dpi_scale, int& out_x, int& out_y) noexcept {
    using GetSystemMetricsForDpiFn = int(WINAPI*)(int, UINT);
    static auto fn = reinterpret_cast<GetSystemMetricsForDpiFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetSystemMetricsForDpi"));
    const UINT dpi = static_cast<UINT>(std::lround(std::max(0.5f, dpi_scale) * 96.0f));
    if (fn) {
        const int pad = fn(SM_CXPADDEDBORDER, dpi);
        out_x = fn(SM_CXSIZEFRAME, dpi) + pad;
        out_y = fn(SM_CYSIZEFRAME, dpi) + pad;
    } else {
        const int pad = GetSystemMetrics(SM_CXPADDEDBORDER);
        out_x = GetSystemMetrics(SM_CXSIZEFRAME) + pad;
        out_y = GetSystemMetrics(SM_CYSIZEFRAME) + pad;
    }
}

const OSVERSIONINFOEXW& windows_version() noexcept {
    static const auto version = []() noexcept {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) return OSVERSIONINFOEXW{};
        using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
        auto get_version = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
        OSVERSIONINFOEXW info{};
        info.dwOSVersionInfoSize = sizeof(info);
        if (!get_version || get_version(reinterpret_cast<OSVERSIONINFOW*>(&info)) != 0) return OSVERSIONINFOEXW{};
        return info;
    }();
    return version;
}

bool is_windows_7() noexcept {
    const auto& os = windows_version();
    return os.dwMajorVersion == 6 && os.dwMinorVersion == 1 && os.wProductType == VER_NT_WORKSTATION;
}

bool is_win11_22h2_or_newer() noexcept {
    const auto& os = windows_version();
    return os.dwMajorVersion > 10 || (os.dwMajorVersion == 10 && os.dwBuildNumber >= 22621);
}

void apply_win7_dwm_chrome(HWND hwnd, bool decorated) {
    HMODULE dwm = get_dwm_module();
    if (!dwm) return;
    if (auto set_attr = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
        const DWMNCRENDERINGPOLICY policy = decorated ? DWMNCRP_USEWINDOWSTYLE : DWMNCRP_DISABLED;
        set_attr(hwnd, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
    }
    if (auto extend_fn = reinterpret_cast<DwmExtendFrameFn>(GetProcAddress(dwm, "DwmExtendFrameIntoClientArea"))) {
        const DwmMargins margins{};
        extend_fn(hwnd, &margins);
    }
}

void apply_frameless_dwm_chrome(HWND hwnd, bool maximized, bool dark_mode_enabled, bool full_client_backdrop = false) {
    if (!hwnd) return;
    HMODULE dwm = get_dwm_module();
    if (!dwm) return;
    if (auto set_attr = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
        constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
        constexpr DWORD kDwmwaWindowCornerPreference = 33;
        constexpr DWORD kDwmwaBorderColor = 34;
        constexpr DWORD kDwmwaCaptionColor = 35;
        constexpr DWORD kDwmwcpDoNotRound = 1;
        constexpr DWORD kDwmwcpRound = 2;
        constexpr COLORREF kDwmwaColorNone = 0xFFFFFFFE;
        BOOL dark_mode = dark_mode_enabled ? TRUE : FALSE;
        set_attr(hwnd, kDwmwaUseImmersiveDarkMode, &dark_mode, sizeof(dark_mode));
        DWORD pref = maximized ? kDwmwcpDoNotRound : kDwmwcpRound;
        set_attr(hwnd, kDwmwaWindowCornerPreference, &pref, sizeof(pref));
        set_attr(hwnd, kDwmwaBorderColor, &kDwmwaColorNone, sizeof(kDwmwaColorNone));
        // 注意：DWMWA_COLOR_NONE (0xFFFFFFFE) 仅对 DWMWA_BORDER_COLOR 有效；
        // 传给 DWMWA_CAPTION_COLOR 会被 DWM 当作 RGB(254,255,255) 纯白色绘制，在 Pure-GDI 无边框窗口顶部及最大化动画期间露出明显白边！
        // 设为与当前深浅主题一致的实色，既阻止系统强调色染标题栏，又彻底消除顶部白边。
        const COLORREF caption_color = dark_mode_enabled ? RGB(28, 28, 32) : RGB(243, 243, 243);
        set_attr(hwnd, kDwmwaCaptionColor, &caption_color, sizeof(caption_color));
    }
    if (auto extend_fn = reinterpret_cast<DwmExtendFrameFn>(GetProcAddress(dwm, "DwmExtendFrameIntoClientArea"))) {
        // 对齐 CUI.Core Window::UpdateDwmChrome():
        // 非最大化时仅延伸底部 1px {0,0,0,1} 保留 DWM 原生阴影，避免顶部延伸触发 Win10 Aero Caption 裁切；
        // 启用 Win11 原生系统背景材质 (Mica / MicaAlt / Acrylic) 时需全客户区延伸 {-1,-1,-1,-1}。
        DwmMargins margins = full_client_backdrop
            ? DwmMargins{-1, -1, -1, -1}
            : (maximized ? DwmMargins{0, 0, 0, 0} : DwmMargins{0, 0, 0, 1});
        extend_fn(hwnd, &margins);
    }
    SetWindowRgn(hwnd, nullptr, FALSE);
}

} // namespace

Win32Backend* Win32Backend::s_instance = nullptr;
static const wchar_t* kWin32ClassName = L"KTUI_Window_Class";

static std::wstring utf8_to_wstring(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) return L"";
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &out[0], len);
    return out;
}

static std::string wstring_to_utf8(std::wstring_view wide) {
    if (wide.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &out[0], len, nullptr, nullptr);
    return out;
}

// ==================== Win32Window ====================

Win32Window::Win32Window(const WindowDesc& desc, HINSTANCE hinstance)
    : m_hinstance(hinstance),
      m_title(desc.title),
      m_size(desc.size),
      m_min_size(desc.min_size),
      m_max_size(desc.max_size),
      m_position(desc.position),
      m_always_on_top(desc.always_on_top),
      m_resizable(desc.resizable),
      m_decorated(desc.decorated),
      m_is_popup(desc.type == WindowType::Popup),
      m_transparent(desc.transparent) {

    // 对齐 CUI.Core 窗口原理：保留 WS_OVERLAPPEDWINDOW (含 WS_CAPTION)，让 DWM 识别为标准顶层应用窗口，
    // 从而原生拥有系统最小化/最大化/还原过渡动画与 Win11 Snap Layout；非客户区由 WM_NCCALCSIZE 返回 0 接管。
    DWORD style = WS_OVERLAPPEDWINDOW;
    if (!m_resizable) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }

    DWORD ex_style = desc.parent_handle ? 0 : WS_EX_APPWINDOW;
    if (m_always_on_top) {
        ex_style |= WS_EX_TOPMOST;
    }
    if (desc.type == WindowType::ToolWindow) {
        ex_style = WS_EX_TOOLWINDOW;
    } else if (desc.type == WindowType::Popup) {
        style = WS_POPUP;
        ex_style = WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
        if (m_transparent) {
            ex_style |= WS_EX_LAYERED;
        }
    }
#if !defined(KERNETILE_PURE_GDI)
    if (desc.use_composition && desc.type != WindowType::Popup && !m_transparent && is_win11_22h2_or_newer()) {
        // DirectComposition 透明合成交换链必须关闭 HWND GDI 重定向位图，否则背景会被白色 GDI 表面遮挡
        ex_style |= 0x00200000L; // WS_EX_NOREDIRECTIONBITMAP
        m_has_no_redirection_bitmap = true;
        if (!m_decorated) {
            // 无边框自绘标题栏模式下移除 WS_SYSMENU，防止 DWM 在全客户区透明框架下绘制原生控制按钮与自绘按钮重叠
            style &= ~WS_SYSMENU;
        }
    }
#endif

    const bool auto_center = !m_is_popup && (m_position.x < 0.0f && m_position.y < 0.0f);
    int x = (!m_is_popup && m_position.x < 0.0f) ? CW_USEDEFAULT : static_cast<int>(std::lround(m_position.x));
    int y = (!m_is_popup && m_position.y < 0.0f) ? CW_USEDEFAULT : static_cast<int>(std::lround(m_position.y));
    int w = static_cast<int>(m_size.x);
    int h = static_cast<int>(m_size.y);
    if (m_decorated) {
        RECT adj{0, 0, w, h};
        AdjustWindowRectEx(&adj, style, FALSE, ex_style);
        w = adj.right - adj.left;
        h = adj.bottom - adj.top;
    }

    std::wstring wtitle = utf8_to_wstring(m_title);

    HWND owner_hwnd = static_cast<HWND>(desc.parent_handle);
    if (desc.type == WindowType::Popup && owner_hwnd && ::GetForegroundWindow() != owner_hwnd) {
        owner_hwnd = nullptr;
    }

    m_hwnd = CreateWindowExW(
        ex_style,
        kWin32ClassName,
        wtitle.c_str(),
        style,
        x, y, w, h,
        owner_hwnd,
        nullptr,
        m_hinstance,
        this
    );

    if (m_hwnd) {
        m_dpi_scale = query_window_dpi_scale(m_hwnd);
        HDC hdc = GetDC(m_hwnd);
        if (hdc) {
            m_refresh_rate = static_cast<uint32_t>(GetDeviceCaps(hdc, VREFRESH));
            if (m_refresh_rate <= 1) m_refresh_rate = 60;
            ReleaseDC(m_hwnd, hdc);
        }

        int phys_w = std::max(1, static_cast<int>(std::lround(desc.size.x * m_dpi_scale)));
        int phys_h = std::max(1, static_cast<int>(std::lround(desc.size.y * m_dpi_scale)));
        if (m_decorated) {
            RECT adj{0, 0, phys_w, phys_h};
            AdjustWindowRectEx(&adj, style, FALSE, ex_style);
            phys_w = adj.right - adj.left;
            phys_h = adj.bottom - adj.top;
        } else if (uses_native_resize_frame()) {
            int fx = 0, fy = 0;
            query_frameless_resize_insets(m_dpi_scale, fx, fy);
            phys_w += fx * 2;
            phys_h += fy;
        }

        int pos_x = x;
        int pos_y = y;
        if (auto_center) {
            HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
            MONITORINFO mi{sizeof(mi)};
            if (GetMonitorInfoW(hmon, &mi)) {
                pos_x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - phys_w) / 2;
                pos_y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - phys_h) / 2;
            }
        }
        const UINT swp_flags = SWP_NOZORDER | SWP_NOACTIVATE |
            (!m_decorated ? SWP_FRAMECHANGED : 0);
        SetWindowPos(m_hwnd, nullptr, pos_x, pos_y, phys_w, phys_h, swp_flags);
        if (!m_decorated && !m_transparent) {
            update_dwm_chrome();
        }

        RECT client_rect;
        GetClientRect(m_hwnd, &client_rect);
        m_size = Vec2{static_cast<float>(client_rect.right - client_rect.left) / m_dpi_scale,
                      static_cast<float>(client_rect.bottom - client_rect.top) / m_dpi_scale};

        // 直接设置 WS_EX_ACCEPTFILES 启用 OS 文件拖放，避免启动时静态加载 shell32.dll (+20MB 内存)
        LONG_PTR cur_ex = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
        SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, cur_ex | WS_EX_ACCEPTFILES);

        // 允许标准权限资源管理器向管理员权限窗口拖放文件 (Win32 UIPI 消息过滤白名单)
        if (HMODULE u32 = GetModuleHandleW(L"user32.dll")) {
            using ChangeWindowMessageFilterExFn = BOOL(WINAPI*)(HWND, UINT, DWORD, void*);
            if (auto fn_filter = reinterpret_cast<ChangeWindowMessageFilterExFn>(
                    GetProcAddress(u32, "ChangeWindowMessageFilterEx"))) {
                constexpr DWORD kMsgFltAllow = 1;
                constexpr UINT kWmCopyGlobalData = 0x0049;
                fn_filter(m_hwnd, WM_DROPFILES, kMsgFltAllow, nullptr);
                fn_filter(m_hwnd, WM_COPYDATA, kMsgFltAllow, nullptr);
                fn_filter(m_hwnd, kWmCopyGlobalData, kMsgFltAllow, nullptr);
            }
        }
    }
}

Win32Window::~Win32Window() {
    if (m_alive) *m_alive = false;
    m_uia_host.detach();
    release_gdi_surface();
    if (m_custom_icon) {
        DestroyIcon(m_custom_icon);
        m_custom_icon = nullptr;
    }
    if (m_hwnd) {
        HWND hwnd = m_hwnd;
        m_hwnd = nullptr;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        if (auto* backend = Win32Backend::instance()) {
            backend->unregister_window(hwnd);
        }
        DestroyWindow(hwnd);
    }
}

void Win32Window::release_gdi_surface() {
    if (m_mem_dc) {
        if (m_dib_old_obj) {
            SelectObject(m_mem_dc, m_dib_old_obj);
            m_dib_old_obj = nullptr;
        }
        DeleteDC(m_mem_dc);
        m_mem_dc = nullptr;
    }
    if (m_dib_bitmap) {
        DeleteObject(m_dib_bitmap);
        m_dib_bitmap = nullptr;
    }
    m_dib_bits = nullptr;
    m_dib_w = 0;
    m_dib_h = 0;
}

void Win32Window::set_size(Vec2 new_size) {
    if (!m_hwnd) return;
    float w = std::clamp(new_size.x, m_min_size.x, m_max_size.x);
    float h = std::clamp(new_size.y, m_min_size.y, m_max_size.y);
    int phys_w = std::max(1, static_cast<int>(std::lround(w * m_dpi_scale)));
    int phys_h = std::max(1, static_cast<int>(std::lround(h * m_dpi_scale)));
    if (m_decorated) {
        RECT adj{0, 0, phys_w, phys_h};
        DWORD style = static_cast<DWORD>(GetWindowLongW(m_hwnd, GWL_STYLE));
        DWORD ex_style = static_cast<DWORD>(GetWindowLongW(m_hwnd, GWL_EXSTYLE));
        AdjustWindowRectEx(&adj, style, FALSE, ex_style);
        phys_w = adj.right - adj.left;
        phys_h = adj.bottom - adj.top;
    } else if (uses_native_resize_frame()) {
        int fx = 0, fy = 0;
        query_frameless_resize_insets(m_dpi_scale, fx, fy);
        phys_w += fx * 2;
        phys_h += fy;
    }
    SetWindowPos(m_hwnd, nullptr, 0, 0, phys_w, phys_h,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32Window::set_position(Vec2 pos) {
    if (!m_hwnd) return;
    SetWindowPos(m_hwnd, nullptr, static_cast<int>(pos.x), static_cast<int>(pos.y),
                 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Win32Window::center_on_screen() {
    if (!m_hwnd) return;
    HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(hmon, &mi)) {
        int mon_w = mi.rcWork.right - mi.rcWork.left;
        int mon_h = mi.rcWork.bottom - mi.rcWork.top;
        RECT wr{};
        GetWindowRect(m_hwnd, &wr);
        int win_w = wr.right - wr.left;
        int win_h = wr.bottom - wr.top;
        int x = mi.rcWork.left + (mon_w - win_w) / 2;
        int y = mi.rcWork.top + (mon_h - win_h) / 2;
        set_position(Vec2{static_cast<float>(x), static_cast<float>(y)});
    }
}

Rect Win32Window::screen_bounds() const {
    if (!m_hwnd) return Rect{0, 0, 0, 0};
    RECT r;
    GetWindowRect(m_hwnd, &r);
    return Rect::from_xywh(static_cast<float>(r.left), static_cast<float>(r.top),
                           static_cast<float>(r.right - r.left), static_cast<float>(r.bottom - r.top));
}

Vec2 Win32Window::client_to_screen_pos(Vec2 local_dip) const {
    if (!m_hwnd) return Vec2{m_position.x + local_dip.x, m_position.y + local_dip.y};
    POINT pt{0, 0};
    ClientToScreen(m_hwnd, &pt);
    const float scale = (m_dpi_scale > 0.0f) ? m_dpi_scale : 1.0f;
    return Vec2{
        static_cast<float>(pt.x) + std::round(local_dip.x * scale),
        static_cast<float>(pt.y) + std::round(local_dip.y * scale)
    };
}

Rect Win32Window::monitor_work_area_in_client_dip() const {
    if (!m_hwnd) return Rect::from_xywh(0.0f, 0.0f, m_size.x, m_size.y);
    POINT pt{0, 0};
    ClientToScreen(m_hwnd, &pt);
    HMONITOR hmon = nullptr;
    if (::IsIconic(m_hwnd)) {
        POINT cur{};
        ::GetCursorPos(&cur);
        hmon = MonitorFromPoint(cur, MONITOR_DEFAULTTONEAREST);
    } else {
        hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
    }
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(hmon, &mi)) {
        return Rect::from_xywh(0.0f, 0.0f, m_size.x, m_size.y);
    }
    const float inv_scale = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
    const float left   = static_cast<float>(mi.rcWork.left   - pt.x) * inv_scale;
    const float top    = static_cast<float>(mi.rcWork.top    - pt.y) * inv_scale;
    const float right  = static_cast<float>(mi.rcWork.right  - pt.x) * inv_scale;
    const float bottom = static_cast<float>(mi.rcWork.bottom - pt.y) * inv_scale;
    return Rect{left, top, right, bottom};
}

Rect Win32Window::monitor_work_area_for_client_dip(Vec2 local_dip) const {
    if (!m_hwnd) return Rect::from_xywh(0.0f, 0.0f, m_size.x, m_size.y);
    POINT pt{0, 0};
    ClientToScreen(m_hwnd, &pt);
    const float scale = (m_dpi_scale > 0.0f) ? m_dpi_scale : 1.0f;
    POINT target_pt{
        pt.x + static_cast<LONG>(std::lround(local_dip.x * scale)),
        pt.y + static_cast<LONG>(std::lround(local_dip.y * scale))
    };
    HMONITOR hmon = MonitorFromPoint(target_pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(hmon, &mi)) {
        return monitor_work_area_in_client_dip();
    }
    const float inv_scale = 1.0f / scale;
    const float left   = static_cast<float>(mi.rcWork.left   - pt.x) * inv_scale;
    const float top    = static_cast<float>(mi.rcWork.top    - pt.y) * inv_scale;
    const float right  = static_cast<float>(mi.rcWork.right  - pt.x) * inv_scale;
    const float bottom = static_cast<float>(mi.rcWork.bottom - pt.y) * inv_scale;
    return Rect{left, top, right, bottom};
}

Rect Win32Window::monitor_uv_rect() const {
    if (!m_hwnd) return Rect::from_xywh(0.0f, 0.0f, 1.0f, 1.0f);
    POINT pt_client{0, 0};
    ClientToScreen(m_hwnd, &pt_client);
    RECT cr{};
    GetClientRect(m_hwnd, &cr);
    const float cw = static_cast<float>(std::max<LONG>(1, cr.right - cr.left));
    const float ch = static_cast<float>(std::max<LONG>(1, cr.bottom - cr.top));

    HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{sizeof(mi)};
    if (!GetMonitorInfoW(hmon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    const float mw = static_cast<float>(std::max<LONG>(1, mi.rcMonitor.right - mi.rcMonitor.left));
    const float mh = static_cast<float>(std::max<LONG>(1, mi.rcMonitor.bottom - mi.rcMonitor.top));
    const float rel_x = static_cast<float>(pt_client.x - mi.rcMonitor.left);
    const float rel_y = static_cast<float>(pt_client.y - mi.rcMonitor.top);
    return Rect::from_xywh(rel_x / mw, rel_y / mh, cw / mw, ch / mh);
}

void Win32Window::show() {
    if (m_hwnd) {
        if (m_is_popup) {
            SetWindowPos(m_hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        } else {
            ShowWindow(m_hwnd, SW_SHOW);
        }
        UpdateWindow(m_hwnd);
    }
}

void Win32Window::hide() {
    if (m_hwnd) {
        ShowWindow(m_hwnd, SW_HIDE);
    }
}

bool Win32Window::is_visible() const {
    return m_hwnd && IsWindowVisible(m_hwnd);
}

void Win32Window::minimize() {
    if (m_hwnd) SendMessageW(m_hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
}

void Win32Window::maximize() {
    if (m_hwnd) SendMessageW(m_hwnd, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
}

void Win32Window::restore() {
    if (m_hwnd) SendMessageW(m_hwnd, WM_SYSCOMMAND, SC_RESTORE, 0);
}

bool Win32Window::is_minimized() const {
    return m_hwnd && IsIconic(m_hwnd);
}

bool Win32Window::is_maximized() const {
    return m_hwnd && IsZoomed(m_hwnd);
}

void Win32Window::set_fullscreen(bool fullscreen) {
    if (!m_hwnd || m_fullscreen == fullscreen) return;
    m_fullscreen = fullscreen;

    DWORD style = GetWindowLongW(m_hwnd, GWL_STYLE);
    if (fullscreen) {
        GetWindowRect(m_hwnd, &m_normal_rect);
        HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        GetMonitorInfoW(hmon, &mi);
        SetWindowLongW(m_hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
        SetWindowPos(m_hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                     mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    } else {
        SetWindowLongW(m_hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPos(m_hwnd, nullptr, m_normal_rect.left, m_normal_rect.top,
                     m_normal_rect.right - m_normal_rect.left,
                     m_normal_rect.bottom - m_normal_rect.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
}

void Win32Window::activate() {
    if (m_hwnd) {
        SetForegroundWindow(m_hwnd);
    }
}

bool Win32Window::is_active() const {
    return m_hwnd && GetForegroundWindow() == m_hwnd;
}

void Win32Window::focus() {
    if (m_hwnd) SetFocus(m_hwnd);
}

bool Win32Window::has_focus() const {
    return m_hwnd && GetFocus() == m_hwnd;
}

void Win32Window::set_always_on_top(bool always_on_top) {
    if (!m_hwnd) return;
    m_always_on_top = always_on_top;
    SetWindowPos(m_hwnd, always_on_top ? HWND_TOPMOST : HWND_NOTOPMOST,
                 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void Win32Window::flash_taskbar(bool flash) {
    if (!m_hwnd) return;
    FLASHWINFO fi{sizeof(fi)};
    fi.hwnd = m_hwnd;
    fi.dwFlags = flash ? (FLASHW_ALL | FLASHW_TIMER) : FLASHW_STOP;
    fi.uCount = 3;
    FlashWindowEx(&fi);
}

void Win32Window::set_title(const std::string& title) {
    if (!m_hwnd) return;
    m_title = title;
    std::wstring wtitle = utf8_to_wstring(title);
    SetWindowTextW(m_hwnd, wtitle.c_str());
}

void Win32Window::set_icon(const std::string& icon_path) {
    if (!m_hwnd || icon_path.empty()) return;
    HICON new_icon = nullptr;

    auto has_ico_ext = [](const std::string& p) {
        if (p.size() < 4) return false;
        std::string ext = p.substr(p.size() - 4);
        for (char& c : ext) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return ext == ".ico";
    };

    if (has_ico_ext(icon_path)) {
        std::wstring wpath = utf8_to_wstring(icon_path);
        new_icon = static_cast<HICON>(LoadImageW(
            nullptr, wpath.c_str(), IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE));
    } else if (auto img = ImageBuffer::load_file(icon_path, 256); img && img->valid()) {
        const uint32_t w = img->width;
        const uint32_t h = img->height;
        BITMAPV5HEADER bi{};
        bi.bV5Size = sizeof(BITMAPV5HEADER);
        bi.bV5Width = static_cast<LONG>(w);
        bi.bV5Height = -static_cast<LONG>(h); // top-down
        bi.bV5Planes = 1;
        bi.bV5BitCount = 32;
        bi.bV5Compression = BI_BITFIELDS;
        bi.bV5RedMask   = 0x00FF0000u;
        bi.bV5GreenMask = 0x0000FF00u;
        bi.bV5BlueMask  = 0x000000FFu;
        bi.bV5AlphaMask = 0xFF000000u;

        void* bits = nullptr;
        HDC hdc = GetDC(nullptr);
        HBITMAP color_bmp = CreateDIBSection(
            hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
        ReleaseDC(nullptr, hdc);

        if (color_bmp && bits) {
            const uint8_t* src = img->frames.empty() ? img->pixels.data() : img->frames.front().pixels.data();
            auto* dst = static_cast<uint8_t*>(bits);
            const size_t px_count = static_cast<size_t>(w) * h;
            for (size_t i = 0; i < px_count; ++i) {
                dst[i * 4 + 0] = src[i * 4 + 2]; // B
                dst[i * 4 + 1] = src[i * 4 + 1]; // G
                dst[i * 4 + 2] = src[i * 4 + 0]; // R
                dst[i * 4 + 3] = src[i * 4 + 3]; // A
            }
            HBITMAP mask_bmp = CreateBitmap(static_cast<int>(w), static_cast<int>(h), 1, 1, nullptr);
            if (mask_bmp) {
                ICONINFO ii{};
                ii.fIcon = TRUE;
                ii.hbmMask = mask_bmp;
                ii.hbmColor = color_bmp;
                new_icon = CreateIconIndirect(&ii);
                DeleteObject(mask_bmp);
            }
            DeleteObject(color_bmp);
        } else if (color_bmp) {
            DeleteObject(color_bmp);
        }
    }

    if (new_icon) {
        SendMessageW(m_hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(new_icon));
        SendMessageW(m_hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(new_icon));
        if (m_custom_icon) {
            DestroyIcon(m_custom_icon);
        }
        m_custom_icon = new_icon;
    }
}

void Win32Window::set_resizable(bool resizable) {
    if (!m_hwnd || m_resizable == resizable) return;
    m_resizable = resizable;
    update_window_style();
}

void Win32Window::set_opacity(float opacity) {
    if (!m_hwnd) return;
    const float clamped = std::clamp(opacity, 0.0f, 1.0f);
    if (std::abs(m_opacity - clamped) < 0.002f) return;
    m_opacity = clamped;
    if (m_transparent) {
        // 逐像素透明分层窗口由 UpdateLayeredWindow 的 SourceConstantAlpha 统一控制透明度，不可混用 SetLayeredWindowAttributes
        return;
    }
    DWORD ex_style = GetWindowLongW(m_hwnd, GWL_EXSTYLE);
    if (m_opacity < 1.0f) {
        if ((ex_style & WS_EX_LAYERED) == 0) {
            SetWindowLongW(m_hwnd, GWL_EXSTYLE, ex_style | WS_EX_LAYERED);
        }
        BYTE alpha = static_cast<BYTE>(m_opacity * 255.0f);
        SetLayeredWindowAttributes(m_hwnd, 0, alpha, LWA_ALPHA);
    } else if ((ex_style & WS_EX_LAYERED) != 0) {
        SetWindowLongW(m_hwnd, GWL_EXSTYLE, ex_style & ~WS_EX_LAYERED);
    }
}

void Win32Window::set_decorated(bool decorated) {
    if (!m_hwnd || m_decorated == decorated) return;
    m_decorated = decorated;
    if (decorated && !m_transparent && is_windows_7()) {
        apply_win7_dwm_chrome(m_hwnd, true);
    }
    update_window_style();
}

bool Win32Window::uses_native_resize_frame() const noexcept {
    // 仅在关闭 GDI 重定向位图 (WS_EX_NOREDIRECTIONBITMAP / DirectComposition) 时启用外延非客户区缩放边框；
    // Pure-GDI 模式下让 DefWindowProcW 处理 WM_NCCALCSIZE/WM_NCPAINT 会在窗口顶部绘制 2~3px 纯白非客户区顶边。
    return !m_decorated && m_resizable && !m_is_popup && !m_transparent && m_has_no_redirection_bitmap && !is_windows_7();
}

void Win32Window::update_dwm_chrome() {
    if (!m_hwnd || m_decorated || m_transparent) return;
    const bool maximized = IsZoomed(m_hwnd) != FALSE;
    m_last_maximized = maximized;
    if (is_windows_7()) {
        apply_win7_dwm_chrome(m_hwnd, false);
        return;
    }
    if (m_native_backdrop_active) {
        // 原生材质已全客户区延伸 {-1,-1,-1,-1}，最大化/还原切换时仅更新圆角偏好，避免重复调用 DwmExtendFrameIntoClientArea 触发 DWM 重建材质表面导致卡顿
        if (HMODULE dwm = get_dwm_module()) {
            if (auto set_attr = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) {
                constexpr DWORD kDwmwaWindowCornerPreference = 33;
                constexpr DWORD kDwmwcpDoNotRound = 1;
                constexpr DWORD kDwmwcpRound = 2;
                DWORD pref = maximized ? kDwmwcpDoNotRound : kDwmwcpRound;
                set_attr(m_hwnd, kDwmwaWindowCornerPreference, &pref, sizeof(pref));
            }
        }
        return;
    }
    apply_frameless_dwm_chrome(m_hwnd, maximized, m_native_backdrop_dark, false);
}

bool Win32Window::supports_native_backdrop() const noexcept {
    if (m_transparent || !m_has_no_redirection_bitmap) return false;
    return is_win11_22h2_or_newer() && get_dwm_module() != nullptr;
}

bool Win32Window::set_native_backdrop(uint8_t backdrop_type, bool is_dark) {
    m_native_backdrop_dark = is_dark;
    m_native_backdrop_type = backdrop_type;
    if (!m_hwnd || m_transparent || !supports_native_backdrop()) {
        m_native_backdrop_active = false;
        return false;
    }
    HMODULE dwm = get_dwm_module();
    if (!dwm) {
        m_native_backdrop_active = false;
        return false;
    }
    auto set_attr = reinterpret_cast<DwmSetAttrFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
    auto extend_fn = reinterpret_cast<DwmExtendFrameFn>(GetProcAddress(dwm, "DwmExtendFrameIntoClientArea"));
    if (!set_attr || !extend_fn) {
        m_native_backdrop_active = false;
        return false;
    }

    constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
    constexpr DWORD kDwmwaSystemBackdropType = 38;
    constexpr DWORD kDwmsbtNone = 1;
    constexpr DWORD kDwmsbtMainWindow = 2;      // Mica
    constexpr DWORD kDwmsbtTransientWindow = 3; // Acrylic
    constexpr DWORD kDwmsbtTabbedWindow = 4;    // MicaAlt

    BOOL dark_mode = is_dark ? TRUE : FALSE;
    set_attr(m_hwnd, kDwmwaUseImmersiveDarkMode, &dark_mode, sizeof(dark_mode));

    DWORD dwm_backdrop = kDwmsbtNone;
    switch (backdrop_type) {
        case 1: dwm_backdrop = kDwmsbtMainWindow; break;
        case 2: dwm_backdrop = kDwmsbtTabbedWindow; break;
        case 3: dwm_backdrop = kDwmsbtTransientWindow; break;
        default: dwm_backdrop = kDwmsbtNone; break;
    }

    const HRESULT hr = set_attr(m_hwnd, kDwmwaSystemBackdropType, &dwm_backdrop, sizeof(dwm_backdrop));
    if (FAILED(hr) || backdrop_type == 0) {
        m_native_backdrop_active = false;
        if (!m_decorated) {
            update_dwm_chrome();
        } else {
            DwmMargins margins{0, 0, 0, 0};
            extend_fn(m_hwnd, &margins);
        }
        return false;
    }

    m_native_backdrop_active = true;
    if (!m_decorated) {
        apply_frameless_dwm_chrome(m_hwnd, IsZoomed(m_hwnd) != FALSE, is_dark, true);
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    } else {
        DwmMargins margins{-1, -1, -1, -1};
        extend_fn(m_hwnd, &margins);
    }
    return true;
}

void Win32Window::update_window_style() {
    DWORD style = WS_OVERLAPPEDWINDOW;
    if (!m_resizable) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    }
    if (!m_decorated && m_has_no_redirection_bitmap) {
        style &= ~WS_SYSMENU;
    }
    SetWindowLongW(m_hwnd, GWL_STYLE, style);
    if (!m_decorated) {
        update_dwm_chrome();
    }
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
}

void Win32Window::present_rgba8(const uint8_t* rgba, uint32_t width, uint32_t height) {
    present_rgba8_region(rgba, width, height, 0, 0, width, height);
}

void Win32Window::present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                                       uint32_t dirty_x, uint32_t dirty_y,
                                       uint32_t dirty_w, uint32_t dirty_h) {
    if (!m_hwnd || !rgba || width == 0 || height == 0 || dirty_w == 0 || dirty_h == 0) return;
    if (dirty_x >= width || dirty_y >= height) return;
    dirty_w = std::min(dirty_w, width - dirty_x);
    dirty_h = std::min(dirty_h, height - dirty_y);

    HDC hdc = GetDC(m_hwnd);
    if (!hdc) return;

    // 持久化 CreateDIBSection (BI_RGB BGRA8) + 缓存 Memory DC + BitBlt：
    // 1. 免除 SetDIBitsToDevice 每帧用户态->内核态整块拷贝开销，DWM 直接硬件合成 BitBlt (快 3x-5x)
    // 2. 仅在 CPU/GDI 呈现时惰性分配，D3D12 模式下零内存占用
    if (!m_mem_dc || !m_dib_bits || m_dib_w != width || m_dib_h != height) {
        release_gdi_surface();
        m_mem_dc = CreateCompatibleDC(hdc);
        if (m_mem_dc) {
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = static_cast<LONG>(width);
            bmi.bmiHeader.biHeight = -static_cast<LONG>(height); // top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            void* bits = nullptr;
            m_dib_bitmap = CreateDIBSection(m_mem_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
            if (m_dib_bitmap && bits) {
                m_dib_old_obj = SelectObject(m_mem_dc, m_dib_bitmap);
                m_dib_bits = static_cast<uint32_t*>(bits);
                m_dib_w = width;
                m_dib_h = height;
                // 重建 DIBSection 时同步全帧像素，避免局部脏区外残留黑块
                dirty_x = 0;
                dirty_y = 0;
                dirty_w = width;
                dirty_h = height;
            } else {
                release_gdi_surface();
            }
        }
    }

    if (m_mem_dc && m_dib_bits) {
        const uint32_t* src_base = reinterpret_cast<const uint32_t*>(rgba);
#if KTUI_WIN32_HAS_SSE2
        const __m128i mask_ga = _mm_set1_epi32(static_cast<int>(0xFF00FF00u));
        const __m128i mask_r  = _mm_set1_epi32(static_cast<int>(0x000000FFu));
        const __m128i mask_b  = _mm_set1_epi32(static_cast<int>(0x00FF0000u));
#endif
        for (uint32_t row = 0; row < dirty_h; ++row) {
            const size_t row_off = static_cast<size_t>(dirty_y + row) * width + dirty_x;
            const uint32_t* srow = src_base + row_off;
            uint32_t* drow = m_dib_bits + row_off;
            uint32_t col = 0;
#if KTUI_WIN32_HAS_SSE2
            for (; col + 4u <= dirty_w; col += 4u) {
                __m128i px = _mm_loadu_si128(reinterpret_cast<const __m128i*>(srow + col));
                __m128i ga = _mm_and_si128(px, mask_ga);
                __m128i r_to_b = _mm_slli_epi32(_mm_and_si128(px, mask_r), 16);
                __m128i b_to_r = _mm_srli_epi32(_mm_and_si128(px, mask_b), 16);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(drow + col),
                                 _mm_or_si128(ga, _mm_or_si128(r_to_b, b_to_r)));
            }
#endif
            for (; col < dirty_w; ++col) {
                uint32_t px = srow[col];
                drow[col] = (px & 0xFF00FF00u) | ((px & 0x00FF0000u) >> 16) | ((px & 0x000000FFu) << 16);
            }
        }
        if (m_transparent) {
            SIZE wnd_size{static_cast<LONG>(width), static_cast<LONG>(height)};
            POINT pt_src{0, 0};
            BLENDFUNCTION blend{};
            blend.BlendOp = AC_SRC_OVER;
            blend.BlendFlags = 0;
            blend.SourceConstantAlpha = static_cast<BYTE>(std::clamp(
                static_cast<int>(std::lround(m_opacity * 255.0f)), 0, 255));
            blend.AlphaFormat = AC_SRC_ALPHA;
            UpdateLayeredWindow(m_hwnd, hdc, nullptr, &wnd_size, m_mem_dc, &pt_src, 0, &blend, ULW_ALPHA);
        } else {
            BitBlt(hdc, static_cast<int>(dirty_x), static_cast<int>(dirty_y),
                   static_cast<int>(dirty_w), static_cast<int>(dirty_h),
                   m_mem_dc, static_cast<int>(dirty_x), static_cast<int>(dirty_y), SRCCOPY);
        }
    }

    ReleaseDC(m_hwnd, hdc);
}

uint8_t* Win32Window::acquire_native_bgra8_surface(uint32_t width, uint32_t height, bool& out_reallocated) {
    out_reallocated = false;
    if (!m_hwnd || width == 0 || height == 0) return nullptr;
    if (m_mem_dc && m_dib_bits && m_dib_w == width && m_dib_h == height) {
        return reinterpret_cast<uint8_t*>(m_dib_bits);
    }

    HDC hdc = GetDC(m_hwnd);
    if (!hdc) return nullptr;
    release_gdi_surface();
    m_mem_dc = CreateCompatibleDC(hdc);
    if (m_mem_dc) {
        BITMAPINFO bmi{};
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = static_cast<LONG>(width);
        bmi.bmiHeader.biHeight = -static_cast<LONG>(height); // top-down BGRA8
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        bmi.bmiHeader.biCompression = BI_RGB;
        void* bits = nullptr;
        m_dib_bitmap = CreateDIBSection(m_mem_dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (m_dib_bitmap && bits) {
            m_dib_old_obj = SelectObject(m_mem_dc, m_dib_bitmap);
            m_dib_bits = static_cast<uint32_t*>(bits);
            m_dib_w = width;
            m_dib_h = height;
            out_reallocated = true;
        } else {
            release_gdi_surface();
        }
    }
    ReleaseDC(m_hwnd, hdc);
    return reinterpret_cast<uint8_t*>(m_dib_bits);
}

void Win32Window::present_native_bgra8_region(uint32_t width, uint32_t height,
                                              uint32_t dirty_x, uint32_t dirty_y,
                                              uint32_t dirty_w, uint32_t dirty_h) {
    if (!m_hwnd || !m_mem_dc || !m_dib_bits || m_dib_w != width || m_dib_h != height) return;
    if (dirty_w == 0 || dirty_h == 0 || dirty_x >= width || dirty_y >= height) return;
    dirty_w = std::min(dirty_w, width - dirty_x);
    dirty_h = std::min(dirty_h, height - dirty_y);

    HDC hdc = GetDC(m_hwnd);
    if (!hdc) return;
    if (m_transparent) {
        SIZE wnd_size{static_cast<LONG>(width), static_cast<LONG>(height)};
        POINT pt_src{0, 0};
        BLENDFUNCTION blend{};
        blend.BlendOp = AC_SRC_OVER;
        blend.BlendFlags = 0;
        blend.SourceConstantAlpha = static_cast<BYTE>(std::clamp(
            static_cast<int>(std::lround(m_opacity * 255.0f)), 0, 255));
        blend.AlphaFormat = AC_SRC_ALPHA;
        UpdateLayeredWindow(m_hwnd, hdc, nullptr, &wnd_size, m_mem_dc, &pt_src, 0, &blend, ULW_ALPHA);
    } else {
        BitBlt(hdc, static_cast<int>(dirty_x), static_cast<int>(dirty_y),
               static_cast<int>(dirty_w), static_cast<int>(dirty_h),
               m_mem_dc, static_cast<int>(dirty_x), static_cast<int>(dirty_y), SRCCOPY);
    }
    ReleaseDC(m_hwnd, hdc);
}

void Win32Window::invalidate() {
    // Win32 桌面主循环由 Application::run() 按显示器原生刷新率通过 needs_redraw() 统一节拍驱动并走局部脏区呈现；
    // 若此处调用 InvalidateRect() 会额外触发 WM_PAINT -> render_frame(true)，导致每次鼠标移动/滚轮都双重渲染并强制全屏刷屏！
    // 系统级窗口曝光/还原仍会由 OS 原生派发 WM_PAINT 正常触发曝光恢复。
    // 仅投递轻量级空唤醒消息以打断空闲阻塞的 GetMessageW/MsgWaitForMultipleObjects（如后台线程投递 UI 任务时）。
    if (m_hwnd) {
        PostMessageW(m_hwnd, WM_APP + 1, 0, 0);
    }
}

void Win32Window::set_ime_enabled(bool enabled) {
    m_ime_enabled = enabled;
    if (!m_hwnd) return;
    ImmAssociateContextEx(m_hwnd, nullptr, enabled ? IACE_DEFAULT : 0);
    if (enabled) {
        set_ime_cursor_rect(m_ime_cursor_rect);
    }
}

void Win32Window::set_ime_cursor_rect(Rect cursor_rect) {
    m_ime_cursor_rect = cursor_rect;
    if (!m_hwnd || !m_ime_enabled) return;

    HIMC himc = ImmGetContext(m_hwnd);
    if (himc) {
        const float s = m_dpi_scale;
        COMPOSITIONFORM cf{};
        cf.dwStyle = CFS_POINT;
        cf.ptCurrentPos.x = static_cast<LONG>(std::lround(cursor_rect.min_x * s));
        cf.ptCurrentPos.y = static_cast<LONG>(std::lround(cursor_rect.min_y * s));
        ImmSetCompositionWindow(himc, &cf);

        CANDIDATEFORM cand{};
        cand.dwIndex = 0;
        cand.dwStyle = CFS_EXCLUDE;
        cand.ptCurrentPos.x = static_cast<LONG>(std::lround(cursor_rect.min_x * s));
        cand.ptCurrentPos.y = static_cast<LONG>(std::lround(cursor_rect.max_y * s));
        cand.rcArea.left = static_cast<LONG>(std::lround(cursor_rect.min_x * s));
        cand.rcArea.top = static_cast<LONG>(std::lround(cursor_rect.min_y * s));
        cand.rcArea.right = static_cast<LONG>(std::lround(cursor_rect.max_x * s));
        cand.rcArea.bottom = static_cast<LONG>(std::lround((cursor_rect.max_y + 4.0f) * s));
        ImmSetCandidateWindow(himc, &cand);

        ImmReleaseContext(m_hwnd, himc);
    }
}

static HCURSOR load_win32_cursor(CursorShape shape) {
    WORD id = 32512; // IDC_ARROW
    switch (shape) {
        case CursorShape::IBeam:        id = 32513; break; // IDC_IBEAM
        case CursorShape::PointingHand: id = 32649; break; // IDC_HAND
        case CursorShape::ResizeEW:     id = 32644; break; // IDC_SIZEWE
        case CursorShape::ResizeNS:     id = 32645; break; // IDC_SIZENS
        case CursorShape::ResizeNWSE:   id = 32642; break; // IDC_SIZENWSE
        case CursorShape::ResizeNESW:   id = 32643; break; // IDC_SIZENESW
        case CursorShape::Crosshair:    id = 32515; break; // IDC_CROSS
        case CursorShape::Forbidden:    id = 32648; break; // IDC_NO
        case CursorShape::Defer:
        case CursorShape::Arrow:
        default:                        id = 32512; break; // IDC_ARROW
    }
    return LoadCursorW(nullptr, MAKEINTRESOURCEW(id));
}

void Win32Window::set_cursor(CursorShape cursor) {
    HCURSOR hcur = load_win32_cursor(cursor);
    if (m_cursor_shape == cursor && GetCursor() == hcur) return;
    m_cursor_shape = cursor;
    SetCursor(hcur);
}

void Win32Window::close() {
    if (m_hwnd) {
        // 同步销毁原生窗口：回调已解绑，异步 WM_CLOSE 在消息循环退出后可能不再被分发
        HWND hwnd = m_hwnd;
        DestroyWindow(hwnd);
    }
}

LRESULT Win32Window::handle_message(UINT msg, WPARAM wparam, LPARAM lparam) {
    if (!m_hwnd) return 0;
    switch (msg) {
        case WM_ERASEBKGND:
            return 1; // 禁止 GDI 擦除背景防止闪烁

        case WM_MOUSEACTIVATE:
            if (m_is_popup) {
                return MA_NOACTIVATE; // 独立弹出浮窗点击时绝不抢占宿主窗口焦点，避免触发宿主失焦自动关闭
            }
            break;

        case WM_NCACTIVATE:
            if (!m_decorated) {
                if (uses_native_resize_frame()) {
                    // 保留 DWM 外延透明缩放边框时，通过 lparam = -1 通知系统更新激活态但不重绘经典标题栏
                    return DefWindowProcW(m_hwnd, msg, wparam, static_cast<LPARAM>(-1));
                }
                return TRUE; // 对齐 CUI.Core：禁止系统绘制原生非客户区激活标题栏
            }
            break;

        case WM_NCPAINT:
            if (!m_decorated) {
                if (uses_native_resize_frame()) {
                    // 交由 DWM 绘制左/右/下 8px 透明外延缩放边框；若吞掉 WM_NCPAINT 会导致外延区未初始化而显示大白边
                    break;
                }
                return 0; // 对齐 CUI.Core：禁止系统绘制原生非客户区边框
            }
            break;

        case WM_SYNCPAINT:
            if (!m_decorated && !uses_native_resize_frame()) {
                return 0;
            }
            break;

        case WM_SETCURSOR: {
            if (LOWORD(lparam) == HTCLIENT) {
                SetCursor(load_win32_cursor(m_cursor_shape));
                return TRUE;
            }
            break;
        }

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(m_hwnd, &ps);
            EndPaint(m_hwnd, &ps);
            if (m_minimized || IsIconic(m_hwnd)) return 0;
            // 纯拖动窗口移动期间 (尺寸未变) 由 DWM 硬件平移表面，禁止触发同步全屏重绘
            if (m_in_size_move && !m_size_dirty_in_modal) {
                return 0;
            }
            if (m_on_paint) {
                m_on_paint();
            }
            return 0;
        }

        case WM_CAPTURECHANGED: {
            if (reinterpret_cast<HWND>(lparam) != m_hwnd && Win32Backend::instance()) {
                PlatformEvent pe{};
                pe.type = PlatformEventType::PointerCancel;
                pe.window_handle = static_cast<void*>(m_hwnd);
                pe.pointer_id = 1;
                pe.device_kind = PointerDeviceKind::Mouse;
                Win32Backend::instance()->dispatch_platform_event(pe);
            }
            return 0;
        }
        case WM_LBUTTONDOWN:
            SetCapture(m_hwnd);
            return 0;

        case WM_LBUTTONUP:
            ReleaseCapture();
            return 0;

        case WM_IME_STARTCOMPOSITION: {
            set_ime_cursor_rect(m_ime_cursor_rect);
            return 0; // 由 KTUI 控件自行绘制预编辑下划线，不显示系统默认悬浮小黑框
        }

        case WM_IME_COMPOSITION: {
            HIMC himc = ImmGetContext(m_hwnd);
            if (himc) {
                if (lparam & (GCS_COMPSTR | GCS_CURSORPOS)) {
                    LONG bytes = ImmGetCompositionStringW(himc, GCS_COMPSTR, nullptr, 0);
                    std::string utf8_comp;
                    size_t cursor_byte = std::string::npos;
                    if (bytes > 0) {
                        std::wstring wide(static_cast<size_t>(bytes) / sizeof(wchar_t), L'\0');
                        ImmGetCompositionStringW(himc, GCS_COMPSTR, &wide[0], static_cast<DWORD>(bytes));
                        utf8_comp = wstring_to_utf8(wide);
                        const LONG cursor = ImmGetCompositionStringW(himc, GCS_CURSORPOS, nullptr, 0);
                        if (cursor >= 0 && static_cast<size_t>(cursor) <= wide.size()) {
                            cursor_byte = wstring_to_utf8(std::wstring_view(wide).substr(0, cursor)).size();
                        }
                    }
                    if (Win32Backend::instance()) {
                        PlatformEvent pe{};
                        pe.type = PlatformEventType::ImeComposition;
                        pe.window_handle = static_cast<void*>(m_hwnd);
                        pe.text = std::move(utf8_comp);
                        pe.ime_cursor_byte = cursor_byte;
                        pe.timestamp_ms = GetTickCount64();
                        Win32Backend::instance()->dispatch_platform_event(pe);
                    }
                }
                if (lparam & GCS_RESULTSTR) {
                    LONG bytes = ImmGetCompositionStringW(himc, GCS_RESULTSTR, nullptr, 0);
                    if (bytes > 0) {
                        std::wstring wide(static_cast<size_t>(bytes) / sizeof(wchar_t), L'\0');
                        ImmGetCompositionStringW(himc, GCS_RESULTSTR, &wide[0], static_cast<DWORD>(bytes));
                        std::string utf8_res = wstring_to_utf8(wide);
                        if (Win32Backend::instance() && !utf8_res.empty()) {
                            PlatformEvent pe{};
                            pe.type = PlatformEventType::ImeCommit;
                            pe.window_handle = static_cast<void*>(m_hwnd);
                            pe.text = std::move(utf8_res);
                            pe.timestamp_ms = GetTickCount64();
                            Win32Backend::instance()->dispatch_platform_event(pe);
                        }
                    }
                }
                ImmReleaseContext(m_hwnd, himc);
            }
            return 0;
        }

        case WM_IME_ENDCOMPOSITION: {
            if (Win32Backend::instance()) {
                PlatformEvent pe{};
                pe.type = PlatformEventType::ImeComposition;
                pe.window_handle = static_cast<void*>(m_hwnd);
                pe.text = "";
                pe.timestamp_ms = GetTickCount64();
                Win32Backend::instance()->dispatch_platform_event(pe);
            }
            return 0;
        }

        case WM_IME_CHAR:
            // GCS_RESULTSTR already delivered the committed text.
            return 0;

        case WM_CHAR: {
            const auto ch = static_cast<wchar_t>(wparam);
            if (ch >= 0xd800 && ch <= 0xdbff) {
                m_pending_high_surrogate = ch;
                return 0;
            }
            const auto high = std::exchange(m_pending_high_surrogate, wchar_t{});
            if (ch >= 32 && ch != 127) {
                std::wstring ws;
                if (ch >= 0xdc00 && ch <= 0xdfff) {
                    if (!high) return 0;
                    ws.push_back(high);
                }
                ws.push_back(ch);
                std::string utf8 = wstring_to_utf8(ws);
                if (Win32Backend::instance() && !utf8.empty()) {
                    PlatformEvent pe{};
                    pe.type = PlatformEventType::ImeCommit;
                    pe.window_handle = static_cast<void*>(m_hwnd);
                    pe.text = std::move(utf8);
                    pe.timestamp_ms = GetTickCount64();
                    Win32Backend::instance()->dispatch_platform_event(pe);
                }
            }
            return 0;
        }

        case WM_SIZE: {
            // Minimized dimensions are not a usable layout or swap-chain size.
            if (wparam == SIZE_MINIMIZED) {
                m_minimized = true;
                return 0;
            }
            const bool restoring = m_minimized;
            m_minimized = false;
            UINT width = LOWORD(lparam);
            UINT height = HIWORD(lparam);
            const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
            m_size = Vec2{static_cast<float>(width) * inv_dpi, static_cast<float>(height) * inv_dpi};
            if (!m_decorated) {
                const bool maximized = IsZoomed(m_hwnd) != FALSE;
                if (maximized != m_last_maximized) {
                    update_dwm_chrome();
                }
            }
            if (m_on_resized) {
                m_on_resized(m_size);
            }
            if (m_hwnd && width > 0 && height > 0 && m_on_paint) {
                // Let the restore transition unwind before rendering/presenting the first frame.
                if (restoring) {
                    InvalidateRect(m_hwnd, nullptr, FALSE);
                    return 0;
                }
                if (m_in_size_move) {
                    // 按显示器原生刷新率 (60/120/144Hz+) 用 QPC 高精度节拍实时重绘，彻底消除拖动边框时的 32fps 卡顿感
                    if (m_qpc_inv_freq <= 0.0) {
                        LARGE_INTEGER freq{};
                        if (QueryPerformanceFrequency(&freq) && freq.QuadPart > 0) {
                            m_qpc_inv_freq = 1.0 / static_cast<double>(freq.QuadPart);
                        }
                    }
                    LARGE_INTEGER now_qpc{};
                    QueryPerformanceCounter(&now_qpc);
                    const double target_hz = static_cast<double>(std::clamp(m_refresh_rate, 60u, 240u));
                    const double min_interval_sec = 0.85 / target_hz;
                    const double elapsed_sec = (m_last_size_paint_qpc > 0 && m_qpc_inv_freq > 0.0)
                        ? static_cast<double>(now_qpc.QuadPart - m_last_size_paint_qpc) * m_qpc_inv_freq
                        : min_interval_sec;
                    if (elapsed_sec >= min_interval_sec) {
                        m_last_size_paint_qpc = now_qpc.QuadPart;
                        m_size_dirty_in_modal = false;
                        m_on_paint();
                    } else {
                        m_size_dirty_in_modal = true;
                    }
                    ValidateRect(m_hwnd, nullptr);
                } else {
                    m_on_paint();
                    ValidateRect(m_hwnd, nullptr);
                }
            }
            return 0;
        }
        case WM_ENTERSIZEMOVE: {
            m_in_size_move = true;
            m_size_dirty_in_modal = false;
            m_move_start_pos = m_position;
            // 启动匹配显示器刷新率的兜底定时器，仅补绘被节拍合并的最后一帧，避免空转重绘与 WM_SIZE 争抢
            constexpr UINT_PTR kModalSizeMoveTimerId = 0x5A1Eu;
            const UINT period_ms = std::max<UINT>(8u, 1000u / std::clamp(m_refresh_rate, 60u, 144u));
            SetTimer(m_hwnd, kModalSizeMoveTimerId, period_ms, nullptr);
            return 0;
        }
        case WM_EXITSIZEMOVE: {
            constexpr UINT_PTR kModalSizeMoveTimerId = 0x5A1Eu;
            KillTimer(m_hwnd, kModalSizeMoveTimerId);
            m_in_size_move = false;
            const bool need_final_resize_paint = m_size_dirty_in_modal;
            m_size_dirty_in_modal = false;
            if (!IsIconic(m_hwnd)) {
                if (need_final_resize_paint && m_on_paint) {
                    m_on_paint();
                    ValidateRect(m_hwnd, nullptr);
                } else if (m_on_moved &&
                           (m_position.x != m_move_start_pos.x || m_position.y != m_move_start_pos.y)) {
                    m_on_moved(m_position);
                }
            }
            return 0;
        }
        case WM_TIMER: {
            constexpr UINT_PTR kModalSizeMoveTimerId = 0x5A1Eu;
            if (wparam == kModalSizeMoveTimerId && m_in_size_move && !IsIconic(m_hwnd)) {
                if (m_size_dirty_in_modal && m_on_paint) {
                    m_size_dirty_in_modal = false;
                    LARGE_INTEGER now_qpc{};
                    QueryPerformanceCounter(&now_qpc);
                    m_last_size_paint_qpc = now_qpc.QuadPart;
                    m_on_paint();
                    ValidateRect(m_hwnd, nullptr);
                }
                return 0;
            }
            break;
        }
        case WM_MOVE: {
            int x = static_cast<short>(LOWORD(lparam));
            int y = static_cast<short>(HIWORD(lparam));
            m_position = Vec2{static_cast<float>(x), static_cast<float>(y)};
            // 拖动窗口期间由 DWM 硬件直接平移表面，禁止每像素同步 m_on_paint() 触发全屏重绘与 Mica 瓦片失效；
            // 拖拽结束后在 WM_EXITSIZEMOVE 统一同步一次最终位置（非拖拽的编程定位则直接通知 m_on_moved）。
            if (!m_in_size_move && m_on_moved) {
                m_on_moved(m_position);
            }
            return 0;
        }
        case WM_SETTINGCHANGE: {
            if (wparam == SPI_SETDESKWALLPAPER) {
                MicaBackdropEngine::invalidate_wallpaper();
                if (!IsIconic(m_hwnd) && m_on_paint) {
                    m_on_paint();
                }
            } else if (wparam == SPI_SETCLIENTAREAANIMATION || wparam == SPI_SETANIMATION || wparam == 0) {
                BOOL client_anim = TRUE;
                if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &client_anim, 0)) {
                    MotionSettings::set_system_animations_enabled(client_anim != FALSE);
                }
            }
            break;
        }
        case WM_DWMCOMPOSITIONCHANGED:
            if (is_windows_7()) update_dwm_chrome();
            break;
        case WM_THEMECHANGED: {
            MicaBackdropEngine::invalidate_wallpaper();
            if (!IsIconic(m_hwnd) && m_on_paint) {
                m_on_paint();
            }
            break;
        }
        case WM_DISPLAYCHANGE: {
            HDC hdc = GetDC(m_hwnd);
            if (hdc) {
                const uint32_t hz = static_cast<uint32_t>(GetDeviceCaps(hdc, VREFRESH));
                if (hz > 1) m_refresh_rate = hz;
                ReleaseDC(m_hwnd, hdc);
            }
            if (!IsIconic(m_hwnd) && m_on_paint) {
                m_on_paint();
            }
            break;
        }
        case WM_POWERBROADCAST: {
            if (wparam == PBT_APMRESUMEAUTOMATIC || wparam == PBT_APMRESUMESUSPEND) {
                if (!IsIconic(m_hwnd) && m_on_paint) {
                    m_on_paint();
                }
            }
            break;
        }
        case WM_GETOBJECT: {
            LRESULT uia_res = 0;
            if (m_uia_host.handle_get_object(wparam, lparam, uia_res)) {
                return uia_res;
            }
            break;
        }
        case WM_CLOSE: {
            if (m_on_close && !m_close_notified) {
                auto alive = m_alive;
                if (!m_on_close()) {
                    return 0; // 拦截阻止关闭
                }
                if (!alive || !*alive) return 0;
                m_close_notified = true;
            }
            break;
        }
        case WM_DESTROY: {
            if (m_on_close && !m_close_notified) {
                // Native ownership can destroy a popup without WM_CLOSE. Mark this
                // final before the callback so the logical window cannot veto it.
                m_close_notified = true;
                auto alive = m_alive;
                (void)m_on_close();
                if (!alive || !*alive) return 0;
            }
            break;
        }
        case WM_NCDESTROY: {
            HWND dying_hwnd = m_hwnd;
            if (auto* backend = Win32Backend::instance()) {
                backend->unregister_window(dying_hwnd);
            }
            SetWindowLongPtrW(dying_hwnd, GWLP_USERDATA, 0);
            m_hwnd = nullptr;
            return DefWindowProcW(dying_hwnd, msg, wparam, lparam);
        }
        case WM_DPICHANGED: {
            const float next_dpi = static_cast<float>(LOWORD(wparam)) / 96.0f;
            if (next_dpi > 0.1f) {
                m_dpi_scale = next_dpi;
                m_uia_host.set_dpi_scale(m_dpi_scale);
            }
            RECT* prc = reinterpret_cast<RECT*>(lparam);
            if (prc) {
                SetWindowPos(m_hwnd, nullptr, prc->left, prc->top,
                             prc->right - prc->left, prc->bottom - prc->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
            }
            RECT client_rect{};
            if (GetClientRect(m_hwnd, &client_rect)) {
                m_size = Vec2{static_cast<float>(client_rect.right - client_rect.left) / m_dpi_scale,
                              static_cast<float>(client_rect.bottom - client_rect.top) / m_dpi_scale};
            }
            if (m_on_dpi_changed) {
                m_on_dpi_changed(m_dpi_scale);
            }
            if (m_on_paint && !IsIconic(m_hwnd)) {
                m_on_paint();
                ValidateRect(m_hwnd, nullptr);
            }
            return 0;
        }
        case WM_SETFOCUS: {
            if (m_on_focus_changed) m_on_focus_changed(true);
            return 0;
        }
        case WM_KILLFOCUS: {
            m_pending_high_surrogate = 0;
            if (m_on_focus_changed) m_on_focus_changed(false);
            return 0;
        }
        case WM_NCCALCSIZE: {
            if (!m_decorated) {
                if (is_windows_7()) return 0;
                if (IsIconic(m_hwnd)) {
                    return DefWindowProcW(m_hwnd, msg, wparam, lparam);
                }
                if (wparam == TRUE) {
                    auto* params = reinterpret_cast<NCCALCSIZE_PARAMS*>(lparam);
                    if (IsZoomed(m_hwnd)) {
                        HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
                        MONITORINFO mi{sizeof(mi)};
                        if (GetMonitorInfoW(hmon, &mi)) {
                            params->rgrc[0] = mi.rcWork;
                        }
                        return 0;
                    }
                    if (uses_native_resize_frame()) {
                        // 保留 Windows 10/11 原生 DWM 透明外延缩放边框（左/右/下向外扩展约 8~12px），
                        // 拓宽边框拖拽范围的同时不向内覆盖窗口滚动条；顶部维持 orig_top 避免出现原生标题栏条带。
                        const LONG orig_top = params->rgrc[0].top;
                        DefWindowProcW(m_hwnd, msg, wparam, lparam);
                        params->rgrc[0].top = orig_top;
                        return 0;
                    }
                    return 0;
                }
                return 0;
            }
            break;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lparam);
            const float s = (m_dpi_scale > 0.0f) ? m_dpi_scale : 1.0f;
            int extra_w = 0, extra_h = 0;
            if (uses_native_resize_frame()) {
                int fx = 0, fy = 0;
                query_frameless_resize_insets(s, fx, fy);
                extra_w = fx * 2;
                extra_h = fy;
            }
            mmi->ptMinTrackSize.x = static_cast<LONG>(std::lround(m_min_size.x * s)) + extra_w;
            mmi->ptMinTrackSize.y = static_cast<LONG>(std::lround(m_min_size.y * s)) + extra_h;
            mmi->ptMaxTrackSize.x = static_cast<LONG>(std::min<double>(32767.0, std::lround(m_max_size.x * s) + extra_w));
            mmi->ptMaxTrackSize.y = static_cast<LONG>(std::min<double>(32767.0, std::lround(m_max_size.y * s) + extra_h));
            if (!m_decorated) {
                HMONITOR hmon = MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{sizeof(mi)};
                if (GetMonitorInfoW(hmon, &mi)) {
                    mmi->ptMaxPosition.x = mi.rcWork.left - mi.rcMonitor.left;
                    mmi->ptMaxPosition.y = mi.rcWork.top - mi.rcMonitor.top;
                    mmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
                    mmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
                }
            }
            return 0;
        }
        case WM_NCHITTEST: {
            if (!m_decorated && m_titlebar_hit_test) {
                POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
                ScreenToClient(m_hwnd, &pt);
                if (uses_native_resize_frame() && !IsZoomed(m_hwnd)) {
                    RECT cr{};
                    if (GetClientRect(m_hwnd, &cr)) {
                        const int cw = cr.right - cr.left;
                        const int ch = cr.bottom - cr.top;
                        const bool out_l = pt.x < 0;
                        const bool out_r = pt.x >= cw;
                        const bool out_t = pt.y < 0;
                        const bool out_b = pt.y >= ch;
                        if (out_l || out_r || out_t || out_b) {
                            const int corner = std::max(16, static_cast<int>(std::lround(16.0f * m_dpi_scale)));
                            const bool near_l = out_l || pt.x < corner;
                            const bool near_r = out_r || pt.x >= cw - corner;
                            const bool near_t = out_t || pt.y < corner;
                            const bool near_b = out_b || pt.y >= ch - corner;
                            if (near_t && near_l) return HTTOPLEFT;
                            if (near_t && near_r) return HTTOPRIGHT;
                            if (near_b && near_l) return HTBOTTOMLEFT;
                            if (near_b && near_r) return HTBOTTOMRIGHT;
                            if (out_l) return HTLEFT;
                            if (out_r) return HTRIGHT;
                            if (out_t) return HTTOP;
                            if (out_b) return HTBOTTOM;
                        }
                    }
                }
                const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
                TitlebarHitTest ht = m_titlebar_hit_test(PointF{static_cast<float>(pt.x) * inv_dpi,
                                                                static_cast<float>(pt.y) * inv_dpi});
                switch (ht) {
                    case TitlebarHitTest::Caption: return HTCAPTION;
                    // 对齐 CUI.Core：最大化按钮必须返回 HTMAXBUTTON，才能触发 Windows 11 原生分屏布局 (Snap Layouts)
                    case TitlebarHitTest::CloseBtn: return HTCLOSE;
                    case TitlebarHitTest::MaximizeBtn: return HTMAXBUTTON;
                    case TitlebarHitTest::MinimizeBtn: return HTMINBUTTON;
                    case TitlebarHitTest::BorderLeft: return HTLEFT;
                    case TitlebarHitTest::BorderRight: return HTRIGHT;
                    case TitlebarHitTest::BorderTop: return HTTOP;
                    case TitlebarHitTest::BorderBottom: return HTBOTTOM;
                    case TitlebarHitTest::BorderTopLeft: return HTTOPLEFT;
                    case TitlebarHitTest::BorderTopRight: return HTTOPRIGHT;
                    case TitlebarHitTest::BorderBottomLeft: return HTBOTTOMLEFT;
                    case TitlebarHitTest::BorderBottomRight: return HTBOTTOMRIGHT;
                    default: return HTCLIENT;
                }
            }
            break;
        }
        case WM_DROPFILES: {
            void* hdrop = reinterpret_cast<void*>(wparam);
            if (hdrop) {
                using DragQueryPointFn = BOOL(WINAPI*)(void*, POINT*);
                using DragQueryFileWFn = UINT(WINAPI*)(void*, UINT, LPWSTR, UINT);
                using DragFinishFn = void(WINAPI*)(void*);
                // 按需动态加载 shell32.dll，仅在用户真正拖入文件时触发，平时零 Shell 内存占用
                HMODULE hshell = LoadLibraryW(L"shell32.dll");
                auto fn_query_pt = hshell ? reinterpret_cast<DragQueryPointFn>(GetProcAddress(hshell, "DragQueryPoint")) : nullptr;
                auto fn_query_file = hshell ? reinterpret_cast<DragQueryFileWFn>(GetProcAddress(hshell, "DragQueryFileW")) : nullptr;
                auto fn_finish = hshell ? reinterpret_cast<DragFinishFn>(GetProcAddress(hshell, "DragFinish")) : nullptr;
                if (fn_query_pt && fn_query_file && fn_finish) {
                    POINT pt{0, 0};
                    fn_query_pt(hdrop, &pt);
                    UINT count = fn_query_file(hdrop, 0xFFFFFFFFu, nullptr, 0);
                    PlatformEvent pe{};
                    pe.type = PlatformEventType::FileDrop;
                    pe.window_handle = static_cast<void*>(m_hwnd);
                    const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
                    pe.position = Vec2{static_cast<float>(pt.x) * inv_dpi, static_cast<float>(pt.y) * inv_dpi};
                    pe.timestamp_ms = GetTickCount64();
                    pe.dropped_files.reserve(count);
                    for (UINT i = 0; i < count; ++i) {
                        UINT wlen = fn_query_file(hdrop, i, nullptr, 0);
                        if (wlen > 0) {
                            std::wstring wpath(static_cast<size_t>(wlen) + 1, L'\0');
                            fn_query_file(hdrop, i, wpath.data(), wlen + 1);
                            int utf8_len = WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), static_cast<int>(wlen),
                                                               nullptr, 0, nullptr, nullptr);
                            if (utf8_len > 0) {
                                std::string utf8(static_cast<size_t>(utf8_len), '\0');
                                WideCharToMultiByte(CP_UTF8, 0, wpath.c_str(), static_cast<int>(wlen),
                                                    utf8.data(), utf8_len, nullptr, nullptr);
                                pe.dropped_files.push_back(std::move(utf8));
                            }
                        }
                    }
                    fn_finish(hdrop);
                    if (!pe.dropped_files.empty() && Win32Backend::instance()) {
                        Win32Backend::instance()->dispatch_platform_event(pe);
                    }
                }
                if (hshell) {
                    FreeLibrary(hshell);
                }
            }
            return 0;
        }
        case WM_NCMOUSEMOVE: {
            if (!m_decorated) {
                POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
                ScreenToClient(m_hwnd, &pt);
                if (Win32Backend::instance()) {
                    const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
                    PlatformEvent pe{};
                    pe.type = PlatformEventType::PointerHover;
                    pe.window_handle = static_cast<void*>(m_hwnd);
                    pe.device_kind = PointerDeviceKind::Mouse;
                    pe.position = Vec2{static_cast<float>(pt.x) * inv_dpi, static_cast<float>(pt.y) * inv_dpi};
                    pe.timestamp_ms = GetTickCount64();
                    Win32Backend::instance()->dispatch_platform_event(pe);
                }
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE | TME_NONCLIENT, m_hwnd, 0};
                TrackMouseEvent(&tme);

                if (!m_native_backdrop_active) {
                    // 窄范围交由 DwmDefWindowProc 处理，启用 Win11 最大化按钮悬停分屏布局 (Snap Layouts)
                    // 注意：开启全客户区透明材质时调用 DwmDefWindowProc 会让 DWM 在右上角绘制原生控制按钮与自绘按钮重叠
                    LRESULT dwm_res = 0;
                    if (call_dwm_def_window_proc(m_hwnd, msg, wparam, lparam, &dwm_res)) {
                        return dwm_res;
                    }
                }
            }
            break;
        }
        case WM_NCMOUSELEAVE: {
            if (!m_decorated && Win32Backend::instance()) {
                PlatformEvent pe{};
                pe.type = PlatformEventType::PointerRemoved;
                pe.window_handle = static_cast<void*>(m_hwnd);
                pe.device_kind = PointerDeviceKind::Mouse;
                pe.position = Vec2{-1.0f, -1.0f};
                pe.timestamp_ms = GetTickCount64();
                Win32Backend::instance()->dispatch_platform_event(pe);
            }
            break;
        }
        case WM_NCLBUTTONDOWN:
        case WM_NCRBUTTONDOWN: {
            if (Win32Backend::instance()) {
                PlatformEvent pe{};
                pe.type = PlatformEventType::PointerDown;
                pe.window_handle = static_cast<void*>(m_hwnd);
                pe.device_kind = PointerDeviceKind::Mouse;
                pe.button = (msg == WM_NCRBUTTONDOWN) ? PointerButton::Secondary : PointerButton::Primary;
                pe.position = Vec2{-9999.0f, -9999.0f};
                pe.timestamp_ms = GetTickCount64();
                Win32Backend::instance()->dispatch_platform_event(pe);
            }
            if (msg == WM_NCLBUTTONDOWN && !m_decorated &&
                (wparam == HTCLOSE || wparam == HTMAXBUTTON || wparam == HTMINBUTTON)) {
                return 0; // 吞掉默认绘制，防止系统在自绘标题栏上重绘旧版原生按钮
            }
            break;
        }
        case WM_NCLBUTTONUP: {
            if (!m_decorated) {
                if (wparam == HTCLOSE) {
                    PostMessageW(m_hwnd, WM_CLOSE, 0, 0);
                    return 0;
                }
                if (wparam == HTMAXBUTTON) {
                    SendMessageW(m_hwnd, WM_SYSCOMMAND, IsZoomed(m_hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
                    return 0;
                }
                if (wparam == HTMINBUTTON) {
                    SendMessageW(m_hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
                    return 0;
                }
            }
            break;
        }
        default:
            break;
    }
    return DefWindowProcW(m_hwnd, msg, wparam, lparam);
}

// ==================== Win32Backend ====================

Win32Backend::Win32Backend() {
    s_instance = this;
    m_hinstance = GetModuleHandleW(nullptr);
}

Win32Backend::~Win32Backend() {
    shutdown();
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

bool Win32Backend::init() {
    m_ui_thread_id = GetCurrentThreadId();
    if (m_class_registered) return true;

    // 动态启用 DPI 感知：Win10 Per-Monitor V2/V1 -> Win8.1 shcore -> Win7 SetProcessDPIAware
    enable_process_dpi_awareness();

    // 同步 Windows 辅助功能「动画效果」系统开关 (SPI_GETCLIENTAREAANIMATION)
    {
        BOOL client_anim = TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &client_anim, 0)) {
            MotionSettings::set_system_animations_enabled(client_anim != FALSE);
        }
    }

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = static_wnd_proc;
    wc.hInstance = m_hinstance;
    wc.lpszClassName = kWin32ClassName;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = nullptr; // 自绘背景，无闪烁
    wc.style = 0; // 禁止 CS_HREDRAW|CS_VREDRAW 触发冗余全屏 WM_PAINT

    if (!RegisterClassExW(&wc)) {
        return false;
    }
    if (!m_wait_timer) {
        m_wait_timer = CreateWaitableTimerExW(
            nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        if (!m_wait_timer) {
            m_wait_timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        }
    }
    m_class_registered = true;
    return true;
}

std::unique_ptr<IPlatformWindow> Win32Backend::create_window(const WindowDesc& desc) {
    if (!m_class_registered) {
        init();
    }
    auto win = std::make_unique<Win32Window>(desc, m_hinstance);
    if (win->hwnd()) {
        bool found_w = false;
        for (auto& kv : m_window_map) { if (kv.first == win->hwnd()) { kv.second = win.get(); found_w = true; break; } }
        if (!found_w) m_window_map.emplace_back(win->hwnd(), win.get());
        if (m_primary_hwnd.load(std::memory_order_relaxed) == nullptr) {
            m_primary_hwnd.store(win->hwnd(), std::memory_order_release);
        }
    }
    return win;
}

void Win32Backend::unregister_window(HWND hwnd) {
    if (!hwnd) return;
    std::erase_if(m_window_map, [hwnd](const auto& kv) { return kv.first == hwnd; });
    if (m_primary_hwnd.load(std::memory_order_relaxed) == hwnd) {
        m_primary_hwnd.store(m_window_map.empty() ? nullptr : m_window_map.front().first,
                             std::memory_order_release);
    }
}

void Win32Backend::poll_events() {
    m_dispatcher.process_tasks();

    m_mouse_move_seen = false;
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            m_quit_requested = true;
            break;
        }
        // 合并队列中连续同窗口同按键状态的 WM_MOUSEMOVE，避免 500~1000Hz 高回报率鼠标每帧触发数十次冗余全树 HitTest
        if (msg.message == WM_MOUSEMOVE) {
            m_mouse_move_seen = true;
            MSG next_msg;
            while (PeekMessageW(&next_msg, msg.hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_NOREMOVE)) {
                if (next_msg.wParam != msg.wParam) break;
                PeekMessageW(&msg, msg.hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE);
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void Win32Backend::wait_events(uint32_t timeout_ms) {
    wait_events_us(static_cast<uint64_t>(timeout_ms) * 1000ULL);
}

void Win32Backend::wait_events_us(uint64_t timeout_us) {
    m_dispatcher.process_tasks();
    if (m_quit_requested) return;

    if (timeout_us == 0) {
        MSG msg;
        BOOL ret = GetMessageW(&msg, nullptr, 0, 0);
        if (ret <= 0) {
            m_quit_requested = true;
            return;
        }
        if (msg.message == WM_MOUSEMOVE) {
            MSG next_msg;
            while (PeekMessageW(&next_msg, msg.hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_NOREMOVE)) {
                if (next_msg.wParam != msg.wParam) break;
                PeekMessageW(&msg, msg.hwnd, WM_MOUSEMOVE, WM_MOUSEMOVE, PM_REMOVE);
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
        poll_events();
        if (msg.message == WM_MOUSEMOVE) m_mouse_move_seen = true;
    } else {
        // 空队列下持续排除 QS_MOUSEMOVE 会让 Windows 把正常绘制的窗口误判为无响应。
        // 仅在上一轮收到移动时合并后续高频输入，鼠标停下后下一轮即恢复完整等待。
        const bool coalesce_moves = m_mouse_move_seen && timeout_us <= 20000ULL;
        const DWORD wake_mask = coalesce_moves ? (QS_ALLINPUT & ~QS_MOUSEMOVE) : QS_ALLINPUT;
        bool waited = false;
        if (m_wait_timer) {
            LARGE_INTEGER due_time{};
            due_time.QuadPart = -static_cast<LONGLONG>(timeout_us) * 10LL;
            if (SetWaitableTimer(m_wait_timer, &due_time, 0, nullptr, nullptr, FALSE)) {
                MsgWaitForMultipleObjectsEx(1, &m_wait_timer, INFINITE, wake_mask, MWMO_INPUTAVAILABLE);
                waited = true;
            }
        }
        if (!waited) {
            const DWORD fallback_ms = static_cast<DWORD>(std::max<uint64_t>(1ULL, (timeout_us + 999ULL) / 1000ULL));
            MsgWaitForMultipleObjectsEx(0, nullptr, fallback_ms, wake_mask, MWMO_INPUTAVAILABLE);
        }
        poll_events();
    }
}

void Win32Backend::wake() {
    HWND hwnd = m_primary_hwnd.load(std::memory_order_acquire);
    if (hwnd && PostMessageW(hwnd, WM_APP + 1, 0, 0)) {
        return;
    }
    if (m_ui_thread_id != 0) {
        PostThreadMessageW(m_ui_thread_id, WM_NULL, 0, 0);
    }
}

void Win32Backend::post_quit(int exit_code) {
    m_quit_requested = true;
    if (m_ui_thread_id != 0) {
        PostThreadMessageW(m_ui_thread_id, WM_QUIT, static_cast<WPARAM>(exit_code), 0);
    } else {
        PostQuitMessage(exit_code);
    }
}

std::string Win32Backend::get_clipboard_text() const {
    if (!OpenClipboard(nullptr)) return "";
    std::string result;
    HANDLE hdata = GetClipboardData(CF_UNICODETEXT);
    if (hdata) {
        const wchar_t* wstr = static_cast<const wchar_t*>(GlobalLock(hdata));
        if (wstr) {
            result = wstring_to_utf8(std::wstring(wstr));
            GlobalUnlock(hdata);
        }
    }
    CloseClipboard();
    return result;
}

void Win32Backend::set_clipboard_text(const std::string& utf8_text) {
    std::wstring wide = utf8_to_wstring(utf8_text);
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    size_t bytes = (wide.size() + 1) * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hmem) {
        void* ptr = GlobalLock(hmem);
        if (ptr) {
            std::memcpy(ptr, wide.c_str(), bytes);
            GlobalUnlock(hmem);
            if (!SetClipboardData(CF_UNICODETEXT, hmem)) {
                GlobalFree(hmem);
            }
        } else {
            GlobalFree(hmem);
        }
    }
    CloseClipboard();
}

void Win32Backend::dispatch_platform_event(const PlatformEvent& event) {
    if (m_event_callback) {
        m_event_callback(event);
    }
}

void Win32Backend::shutdown() {
    m_window_map.clear();
    if (m_wait_timer) {
        CloseHandle(m_wait_timer);
        m_wait_timer = nullptr;
    }
    if (m_class_registered) {
        UnregisterClassW(kWin32ClassName, m_hinstance);
        m_class_registered = false;
    }
}

LRESULT CALLBACK Win32Backend::static_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_APP + 1) {
        return 0;
    }
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        if (cs && cs->lpCreateParams) {
            auto* win = static_cast<Win32Window*>(cs->lpCreateParams);
            win->attach_hwnd(hwnd);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(win));
            if (s_instance) {
                bool found = false;
                for (auto& kv : s_instance->m_window_map) { if (kv.first == hwnd) { kv.second = win; found = true; break; } }
                if (!found) s_instance->m_window_map.emplace_back(hwnd, win);
            }
        }
    }

    Win32Window* win = reinterpret_cast<Win32Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!win && s_instance) {
        for (const auto& kv : s_instance->m_window_map) {
            if (kv.first == hwnd) { win = kv.second; break; }
        }
    }

    if (win) {
        auto alive = win->alive_token();
        const bool is_forwarded_msg =
            (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) ||
            msg == WM_MOUSELEAVE || msg == WM_CAPTURECHANGED ||
            msg == WM_KEYDOWN || msg == WM_KEYUP ||
            msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP ||
            msg == WM_KILLFOCUS ||
            (msg >= 0x0245u && msg <= 0x024Cu);
        if (s_instance && is_forwarded_msg) {
            // 处理统一输入事件转发
            PlatformEvent pe{};
            pe.window_handle = static_cast<void*>(hwnd);
            pe.timestamp_ms = GetTickCount64();
            pe.modifiers.shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            pe.modifiers.ctrl  = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            pe.modifiers.alt   = (GetKeyState(VK_MENU) & 0x8000) != 0;
            const float inv_dpi = (win->dpi_scale() > 0.0f) ? (1.0f / win->dpi_scale()) : 1.0f;
            auto make_mouse_buttons = [](WPARAM wp) noexcept -> uint32_t {
                uint32_t mask = PointerButtons::kNone;
                if (wp & MK_LBUTTON)  mask |= PointerButtons::kPrimary;
                if (wp & MK_RBUTTON)  mask |= PointerButtons::kSecondary;
                if (wp & MK_MBUTTON)  mask |= PointerButtons::kMiddle;
                if (wp & MK_XBUTTON1) mask |= PointerButtons::kBack;
                if (wp & MK_XBUTTON2) mask |= PointerButtons::kForward;
                return mask;
            };
            auto detect_pointer_kind = []() noexcept -> PointerDeviceKind {
                constexpr LPARAM kTouchPenMask = 0xFFFFFF00L;
                constexpr LPARAM kTouchPenSig  = 0xFF515700L;
                LPARAM extra = GetMessageExtraInfo();
                if ((extra & kTouchPenMask) == kTouchPenSig) {
                    return (extra & 0x80L) ? PointerDeviceKind::Touch : PointerDeviceKind::Pen;
                }
                return PointerDeviceKind::Mouse;
            };

            // 支持 Win8/10/11 原生 WM_POINTER* (真多指触控 ID / 接触面积 / 手写笔压感与倾斜)
            constexpr UINT kMsgPointerUpdate         = 0x0245u;
            constexpr UINT kMsgPointerDown           = 0x0246u;
            constexpr UINT kMsgPointerUp             = 0x0247u;
            constexpr UINT kMsgPointerLeave          = 0x024Au;
            constexpr UINT kMsgPointerCaptureChanged = 0x024Cu;
            if (msg == kMsgPointerUpdate || msg == kMsgPointerDown || msg == kMsgPointerUp ||
                msg == kMsgPointerLeave || msg == kMsgPointerCaptureChanged) {
                using GetPtrTypeFn = BOOL(WINAPI*)(UINT32, POINTER_INPUT_TYPE*);
                using GetPtrInfoFn = BOOL(WINAPI*)(UINT32, POINTER_INFO*);
                using GetPtrTouchFn = BOOL(WINAPI*)(UINT32, POINTER_TOUCH_INFO*);
                using GetPtrPenFn = BOOL(WINAPI*)(UINT32, POINTER_PEN_INFO*);
                HMODULE u32 = GetModuleHandleW(L"user32.dll");
                static auto fn_get_type = u32 ? reinterpret_cast<GetPtrTypeFn>(GetProcAddress(u32, "GetPointerType")) : nullptr;
                static auto fn_get_info = u32 ? reinterpret_cast<GetPtrInfoFn>(GetProcAddress(u32, "GetPointerInfo")) : nullptr;
                static auto fn_get_touch = u32 ? reinterpret_cast<GetPtrTouchFn>(GetProcAddress(u32, "GetPointerTouchInfo")) : nullptr;
                static auto fn_get_pen = u32 ? reinterpret_cast<GetPtrPenFn>(GetProcAddress(u32, "GetPointerPenInfo")) : nullptr;

                const UINT32 pid = GET_POINTERID_WPARAM(wparam);
                POINTER_INPUT_TYPE ptype = PT_MOUSE;
                POINTER_INFO pinfo{};
                if (fn_get_type && fn_get_info && fn_get_type(pid, &ptype) && fn_get_info(pid, &pinfo) &&
                    (ptype == PT_TOUCH || ptype == PT_PEN)) {
                    POINT pt = pinfo.ptPixelLocation;
                    ScreenToClient(hwnd, &pt);
                    const Vec2 logical_pos{static_cast<float>(pt.x) * inv_dpi, static_cast<float>(pt.y) * inv_dpi};
                    const bool in_client_body = (logical_pos.y >= 0.0f &&
                        (!win->is_decorated() ? true : true));
                    (void)in_client_body;

                    pe.pointer_id = pid;
                    pe.device_id = static_cast<int32_t>(pid);
                    pe.position = logical_pos;
                    pe.device_kind = (ptype == PT_PEN)
                        ? ((pinfo.pointerFlags & 0x00000400u) ? PointerDeviceKind::InvertedStylus : PointerDeviceKind::Pen)
                        : PointerDeviceKind::Touch;

                    uint32_t mask = PointerButtons::kNone;
                    if (pinfo.pointerFlags & POINTER_FLAG_FIRSTBUTTON)  mask |= PointerButtons::kPrimary;
                    if (pinfo.pointerFlags & POINTER_FLAG_SECONDBUTTON) mask |= PointerButtons::kSecondary;
                    if (pinfo.pointerFlags & POINTER_FLAG_THIRDBUTTON)  mask |= PointerButtons::kMiddle;
                    pe.buttons = mask;

                    if (ptype == PT_TOUCH && fn_get_touch) {
                        POINTER_TOUCH_INFO tinfo{};
                        if (fn_get_touch(pid, &tinfo)) {
                            if (tinfo.touchMask & TOUCH_MASK_CONTACTAREA) {
                                pe.contact_size = Vec2{
                                    static_cast<float>(tinfo.rcContact.right - tinfo.rcContact.left) * inv_dpi,
                                    static_cast<float>(tinfo.rcContact.bottom - tinfo.rcContact.top) * inv_dpi};
                            }
                            if (tinfo.touchMask & TOUCH_MASK_PRESSURE) {
                                pe.pressure = static_cast<float>(tinfo.pressure) / 1024.0f;
                            }
                        }
                    } else if (ptype == PT_PEN && fn_get_pen) {
                        POINTER_PEN_INFO pen{};
                        if (fn_get_pen(pid, &pen)) {
                            if (pen.penMask & PEN_MASK_PRESSURE) {
                                pe.pressure = static_cast<float>(pen.pressure) / 1024.0f;
                            }
                            if (pen.penMask & PEN_MASK_ROTATION) {
                                pe.orientation = static_cast<float>(pen.rotation) * (3.14159265f / 180.0f);
                            }
                            if (pen.penMask & PEN_MASK_TILT_X) {
                                pe.tilt = std::hypot(static_cast<float>(pen.tiltX), static_cast<float>(pen.tiltY)) *
                                          (3.14159265f / 180.0f);
                            }
                        }
                    }

                    if (msg == kMsgPointerCaptureChanged || (pinfo.pointerFlags & POINTER_FLAG_CANCELED)) {
                        pe.type = PlatformEventType::PointerCancel;
                        s_instance->dispatch_platform_event(pe);
                        return 0;
                    } else if (msg == kMsgPointerLeave) {
                        pe.type = PlatformEventType::PointerRemoved;
                        s_instance->dispatch_platform_event(pe);
                        return 0;
                    } else if (msg == kMsgPointerDown) {
                        pe.type = PlatformEventType::PointerDown;
                        pe.button = PointerButtons::first_button(mask);
                        if (pe.button == PointerButton::None) {
                            pe.button = PointerButton::Primary;
                            pe.buttons |= PointerButtons::kPrimary;
                        }
                        s_instance->dispatch_platform_event(pe);
                        return 0;
                    } else if (msg == kMsgPointerUp) {
                        pe.type = PlatformEventType::PointerUp;
                        pe.button = PointerButton::Primary;
                        s_instance->dispatch_platform_event(pe);
                        return 0;
                    } else if (msg == kMsgPointerUpdate) {
                        const bool in_contact = (pinfo.pointerFlags & POINTER_FLAG_INCONTACT) != 0;
                        pe.type = (in_contact || pe.device_kind == PointerDeviceKind::Touch)
                                ? PlatformEventType::PointerMove
                                : PlatformEventType::PointerHover;
                        s_instance->dispatch_platform_event(pe);
                        return 0;
                    }
                }
            }

            switch (msg) {
                case WM_MOUSEMOVE: {
                    if (!win->mouse_leave_tracked()) {
                        TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                        if (TrackMouseEvent(&tme)) {
                            win->set_mouse_leave_tracked(true);
                        }
                    }
                    pe.buttons = make_mouse_buttons(wparam);
                    pe.device_kind = detect_pointer_kind();
                    pe.type = (pe.buttons == PointerButtons::kNone && pe.device_kind != PointerDeviceKind::Touch)
                            ? PlatformEventType::PointerHover
                            : PlatformEventType::PointerMove;
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                }
                case WM_MOUSELEAVE:
                    win->set_mouse_leave_tracked(false);
                    pe.type = PlatformEventType::PointerRemoved;
                    pe.device_kind = PointerDeviceKind::Mouse;
                    pe.position = Vec2{-1.0f, -1.0f};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_CAPTURECHANGED: {
                    if (reinterpret_cast<HWND>(lparam) != hwnd && Win32Backend::instance()) {
                        PlatformEvent cancel_pe{};
                        cancel_pe.type = PlatformEventType::PointerCancel;
                        cancel_pe.window_handle = static_cast<void*>(hwnd);
                        cancel_pe.pointer_id = 1;
                        cancel_pe.device_kind = PointerDeviceKind::Mouse;
                        Win32Backend::instance()->dispatch_platform_event(cancel_pe);
                    }
                    return 0;
                }
        case WM_LBUTTONDOWN:
                    pe.type = PlatformEventType::PointerDown;
                    pe.button = PointerButton::Primary;
                    pe.buttons = make_mouse_buttons(wparam) | PointerButtons::kPrimary;
                    pe.device_kind = detect_pointer_kind();
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_LBUTTONUP:
                    pe.type = PlatformEventType::PointerUp;
                    pe.button = PointerButton::Primary;
                    pe.buttons = make_mouse_buttons(wparam);
                    pe.device_kind = detect_pointer_kind();
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_RBUTTONDOWN:
                    pe.type = PlatformEventType::PointerDown;
                    pe.button = PointerButton::Secondary;
                    pe.buttons = make_mouse_buttons(wparam) | PointerButtons::kSecondary;
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_RBUTTONUP:
                    pe.type = PlatformEventType::PointerUp;
                    pe.button = PointerButton::Secondary;
                    pe.buttons = make_mouse_buttons(wparam);
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_MBUTTONDOWN:
                    pe.type = PlatformEventType::PointerDown;
                    pe.button = PointerButton::Auxiliary;
                    pe.buttons = make_mouse_buttons(wparam) | PointerButtons::kMiddle;
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_MBUTTONUP:
                    pe.type = PlatformEventType::PointerUp;
                    pe.button = PointerButton::Auxiliary;
                    pe.buttons = make_mouse_buttons(wparam);
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                case WM_XBUTTONDOWN:
                case WM_XBUTTONUP: {
                    const bool is_down = (msg == WM_XBUTTONDOWN);
                    const UINT xb = GET_XBUTTON_WPARAM(wparam);
                    pe.type = is_down ? PlatformEventType::PointerDown : PlatformEventType::PointerUp;
                    pe.button = (xb == XBUTTON2) ? PointerButton::Forward : PointerButton::Back;
                    pe.buttons = make_mouse_buttons(wparam);
                    if (is_down) pe.buttons |= PointerButtons::from_button(pe.button);
                    pe.position = Vec2{static_cast<float>(static_cast<short>(LOWORD(lparam))) * inv_dpi,
                                       static_cast<float>(static_cast<short>(HIWORD(lparam))) * inv_dpi};
                    s_instance->dispatch_platform_event(pe);
                    break;
                }
                case WM_MOUSEWHEEL:
                case WM_MOUSEHWHEEL: {
                    POINT pt{static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))};
                    ScreenToClient(hwnd, &pt);
                    short wheel_delta = GET_WHEEL_DELTA_WPARAM(wparam);
                    pe.type = PlatformEventType::PointerScroll;
                    pe.buttons = make_mouse_buttons(GET_KEYSTATE_WPARAM(wparam));
                    pe.position = Vec2{static_cast<float>(pt.x) * inv_dpi, static_cast<float>(pt.y) * inv_dpi};
                    const float amount = static_cast<float>(wheel_delta) / 120.0f * 36.0f;
                    pe.delta = (msg == WM_MOUSEHWHEEL) ? Vec2{amount, 0.0f} : Vec2{0.0f, -amount};
                    s_instance->dispatch_platform_event(pe);
                    break;
                }
                case WM_KEYDOWN:
                case WM_SYSKEYDOWN: {
                    const bool is_repeat = (lparam & (1 << 30)) != 0;
                    const bool extended = (lparam & (1 << 24)) != 0;
                    const uint16_t scancode = static_cast<uint16_t>((lparam >> 16) & 0xFFu);
                    pe.type = is_repeat ? PlatformEventType::KeyRepeat : PlatformEventType::KeyDown;
                    pe.physical_key = key_map::win32_scancode_to_physical(scancode, extended);
                    if (!pe.physical_key.valid()) {
                        pe.physical_key = key_map::win32_vk_fallback_physical(static_cast<uint32_t>(wparam), extended);
                    }
                    pe.logical_key = key_map::win32_vk_to_logical(static_cast<uint32_t>(wparam), extended);
                    s_instance->dispatch_platform_event(pe);
                    break;
                }
                case WM_KEYUP:
                case WM_SYSKEYUP: {
                    const bool extended = (lparam & (1 << 24)) != 0;
                    const uint16_t scancode = static_cast<uint16_t>((lparam >> 16) & 0xFFu);
                    pe.type = PlatformEventType::KeyUp;
                    pe.physical_key = key_map::win32_scancode_to_physical(scancode, extended);
                    if (!pe.physical_key.valid()) {
                        pe.physical_key = key_map::win32_vk_fallback_physical(static_cast<uint32_t>(wparam), extended);
                    }
                    pe.logical_key = key_map::win32_vk_to_logical(static_cast<uint32_t>(wparam), extended);
                    s_instance->dispatch_platform_event(pe);
                    break;
                }
                case WM_KILLFOCUS:
                    pe.type = PlatformEventType::WindowFocusLost;
                    s_instance->dispatch_platform_event(pe);
                    break;
                default:
                    break;
            }
        }
        if (!alive || !*alive) {
            return DefWindowProcW(hwnd, msg, wparam, lparam);
        }
        return win->handle_message(msg, wparam, lparam);
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

} // namespace ktui

#endif // defined(_WIN32)
