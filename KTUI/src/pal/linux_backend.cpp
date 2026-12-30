#include <ktui/tree/deferred_unmount.hpp>
#include "linux_backend.hpp"
#include <ktui/presentation/image_buffer.hpp>
#include <dlfcn.h>

#include <kernetile/core/log.hpp>
#include <ktui/pal/platform_backend.hpp>
#include <ktui/animation/motion_settings.hpp>
#include <ktui/event/keyboard_keys.hpp>
#include <mutex>
#include <vector>
#include <deque>
#include <string>
#include <chrono>
#include <condition_variable>
#include <thread>
#include <cstdio>
#include <clocale>
#include <unordered_map>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <algorithm>

#include <poll.h>
#include <unistd.h>
#include <fcntl.h>

#if defined(KTUI_HAS_X11)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/cursorfont.h>
#if defined(KTUI_HAS_XI2)
#include <X11/extensions/XInput2.h>
#endif

namespace ktui_x11_proto {
inline constexpr unsigned long kNone               = 0L;
inline constexpr int           kSuccess            = 0;
inline constexpr int           kFalse              = 0;
inline constexpr int           kTrue               = 1;
inline constexpr unsigned long kNoSymbol           = 0L;
inline constexpr unsigned long kAnyPropertyType    = 0L;
inline constexpr unsigned long kCurrentTime        = 0L;
inline constexpr int           kPropModeReplace    = 0;
inline constexpr int           kQueuedAfterReading = 1;
inline constexpr int           kGrabModeAsync      = 1;
inline constexpr unsigned int  kInputOutput        = 1;
inline constexpr int           kRevertToParent     = 2;
inline constexpr int           kNotifyNormal       = 0;
inline constexpr int           kKeyPress           = 2;
inline constexpr int           kKeyRelease         = 3;
inline constexpr int           kButtonPress        = 4;
inline constexpr int           kButtonRelease      = 5;
inline constexpr int           kMotionNotify       = 6;
inline constexpr int           kLeaveNotify        = 8;
inline constexpr int           kFocusIn            = 9;
inline constexpr int           kFocusOut           = 10;
inline constexpr int           kExpose             = 12;
inline constexpr int           kDestroyNotify      = 17;
inline constexpr int           kConfigureNotify    = 22;
inline constexpr int           kSelectionRequest   = 30;
inline constexpr int           kSelectionNotify    = 31;
inline constexpr int           kClientMessage      = 33;
inline constexpr int           kGenericEvent       = 35;
} // namespace ktui_x11_proto

#if defined(KeyPress)
static_assert(ktui_x11_proto::kNone == None);
static_assert(ktui_x11_proto::kSuccess == Success);
static_assert(ktui_x11_proto::kKeyPress == KeyPress);
static_assert(ktui_x11_proto::kGenericEvent == GenericEvent);
#endif

#undef CursorShape
#undef None
#undef Success
#undef Status
#undef Bool
#undef True
#undef False
#undef Always
#undef Above
#undef Below
#undef TopIf
#undef BottomIf
#undef Opposite
#undef Complex
#undef Convex
#undef Unsorted
#undef FontChange
#undef AnyPropertyType
#undef CurrentTime
#undef NoSymbol
#undef RevertToNone
#undef RevertToPointerRoot
#undef RevertToParent
#undef InputOnly
#undef InputOutput
#undef NormalState
#undef IconicState
#undef DontCareState
#undef ZoomState
#undef InactiveState
#undef AllocNone
#undef AllocAll
#undef GrabSuccess
#undef GrabModeSync
#undef GrabModeAsync
#undef PropModeReplace
#undef QueuedAfterReading
#undef NotifyNormal
#undef KeyPress
#undef KeyRelease
#undef ButtonPress
#undef ButtonRelease
#undef MotionNotify
#undef EnterNotify
#undef LeaveNotify
#undef FocusIn
#undef FocusOut
#undef KeymapNotify
#undef Expose
#undef CreateNotify
#undef DestroyNotify
#undef UnmapNotify
#undef MapNotify
#undef ConfigureNotify
#undef PropertyNotify
#undef SelectionNotify
#undef SelectionRequest
#undef ClientMessage
#undef GenericEvent
#endif

namespace ktui {

#if defined(KTUI_HAS_X11)
// X11 修饰键状态解析
static inline KeyModifiers x11_state_to_modifiers(unsigned int state) {
    KeyModifiers mods{};
    mods.shift = (state & ShiftMask) != 0;
    mods.ctrl  = (state & ControlMask) != 0;
    mods.alt   = (state & Mod1Mask) != 0;
    mods.meta  = (state & Mod4Mask) != 0;
    return mods;
}
#endif

// Linux 平台任务调度器 (POSIX Thread-safe Task Dispatcher)
class LinuxDispatcher : public IPlatformDispatcher {
public:
    void post_task(Fn<void()> task) override {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_queue.push_back(std::move(task));
    }

    size_t process_tasks() override {
        std::vector<Fn<void()>> to_run;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            to_run.swap(m_queue);
        }
        for (auto& task : to_run) {
            DeferredUnmountQueue::DispatchScope unmount_guard;
            if (task) task();
        }
        return to_run.size();
    }

    bool has_pending_tasks() const override {
        std::lock_guard<std::mutex> lock(m_mutex);
        return !m_queue.empty();
    }

private:
    mutable std::mutex m_mutex;
    std::vector<Fn<void()>> m_queue;
};

// Linux 高精定时器 VSync 时钟源 (POSIX Monotonic Clock)
class LinuxVSyncSource : public IVSyncSource {
public:
    uint64_t request_frame(Fn<void(double timestamp_seconds)> callback) override {
        uint64_t id = m_next_id++;
        m_requests.push_back({id, std::move(callback)});
        return id;
    }

    void cancel_frame(uint64_t request_id) override {
        auto it = std::remove_if(m_requests.begin(), m_requests.end(),
                                 [request_id](const Request& r) { return r.id == request_id; });
        m_requests.erase(it, m_requests.end());
    }

    bool is_sleeping() const override {
        return m_requests.empty();
    }

    void tick() {
        if (m_requests.empty()) return;
        auto now = std::chrono::steady_clock::now();
        double ts = std::chrono::duration<double>(now.time_since_epoch()).count();
        auto callbacks = std::move(m_requests);
        m_requests.clear();
        for (auto& req : callbacks) {
            DeferredUnmountQueue::DispatchScope unmount_guard;
            if (req.callback) req.callback(ts);
        }
    }

private:
    struct Request {
        uint64_t id{0};
        Fn<void(double)> callback;
    };
    std::vector<Request> m_requests;
    uint64_t m_next_id{1};
};

// Linux 字体解析器
class LinuxFontResolver : public IFontResolver {
public:
    std::string resolve_font(FontFamilyCategory category, FontWeight /*weight*/ = FontWeight::Regular) override {
        switch (category) {
            case FontFamilyCategory::Monospace:
                return "monospace";
            case FontFamilyCategory::Serif:
                return "serif";
            case FontFamilyCategory::SansSerif:
            default:
                return "sans-serif";
        }
    }

    std::string resolve_font_by_name(const std::string& family_name) override {
        return family_name.empty() ? "sans-serif" : family_name;
    }
};

// Linux 平台抽象物理/虚拟窗口
class LinuxWindow : public IPlatformWindow {
public:
#if defined(KTUI_HAS_X11)
    explicit LinuxWindow(const WindowDesc& desc, Display* dpy = nullptr, XIM xim = nullptr)
        : m_title(desc.title), m_size(desc.size), m_min_size(desc.min_size),
          m_max_size(desc.max_size), m_position(desc.position),
          m_always_on_top(desc.always_on_top), m_resizable(desc.resizable),
          m_decorated(desc.decorated), m_display(dpy)
    {
        if (m_display != nullptr) {
            m_dpi_scale = detect_dpi_scale();
            int screen = DefaultScreen(m_display);
            ::Window root = RootWindow(m_display, screen);
            int depth = DefaultDepth(m_display, screen);
            Visual* visual = DefaultVisual(m_display, screen);

            int phys_w = std::max(1, static_cast<int>(std::lround(m_size.x * m_dpi_scale)));
            int phys_h = std::max(1, static_cast<int>(std::lround(m_size.y * m_dpi_scale)));
            int scr_w = DisplayWidth(m_display, screen);
            int scr_h = DisplayHeight(m_display, screen);
            int win_x = (desc.position.x >= 0.0f) 
                ? static_cast<int>(desc.position.x) 
                : std::max(0, (scr_w - phys_w) / 2);
            int win_y = (desc.position.y >= 0.0f) 
                ? static_cast<int>(desc.position.y) 
                : std::max(0, (scr_h - phys_h) / 2);
            m_position = Vec2{static_cast<float>(win_x), static_cast<float>(win_y)};

            XSetWindowAttributes swa{};
            swa.event_mask = StructureNotifyMask | ExposureMask | KeyPressMask | KeyReleaseMask |
                             ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                             LeaveWindowMask | FocusChangeMask;
            
            m_xwindow = XCreateWindow(m_display, root, win_x, win_y,
                                      static_cast<uint32_t>(phys_w),
                                      static_cast<uint32_t>(phys_h),
                                      0, depth, ktui_x11_proto::kInputOutput, visual, CWEventMask, &swa);

#if defined(KTUI_HAS_XI2)
            // 启用 XInput2 触控事件 (XI_TouchBegin / XI_TouchUpdate / XI_TouchEnd)
            {
                int xi_opcode = 0, xi_event = 0, xi_error = 0;
                if (XQueryExtension(m_display, "XInputExtension", &xi_opcode, &xi_event, &xi_error)) {
                    int major = 2, minor = 2;
                    if (XIQueryVersion(m_display, &major, &minor) == ktui_x11_proto::kSuccess && (major > 2 || (major == 2 && minor >= 2))) {
                        unsigned char mask_bytes[XIMaskLen(XI_LASTEVENT)] = {0};
                        XISetMask(mask_bytes, XI_TouchBegin);
                        XISetMask(mask_bytes, XI_TouchUpdate);
                        XISetMask(mask_bytes, XI_TouchEnd);
                        XIEventMask evmask{};
                        evmask.deviceid = XIAllMasterDevices;
                        evmask.mask_len = sizeof(mask_bytes);
                        evmask.mask = mask_bytes;
                        XISelectEvents(m_display, m_xwindow, &evmask, 1);
                    }
                }
            }
#endif

            // 1. 设置窗口标题 (兼容 Latin-1 与 UTF-8 EWMH)
            XStoreName(m_display, m_xwindow, m_title.c_str());
            Atom net_wm_name = XInternAtom(m_display, "_NET_WM_NAME", ktui_x11_proto::kFalse);
            Atom utf8_string = XInternAtom(m_display, "UTF8_STRING", ktui_x11_proto::kFalse);
            XChangeProperty(m_display, m_xwindow, net_wm_name, utf8_string, 8, ktui_x11_proto::kPropModeReplace,
                            reinterpret_cast<const unsigned char*>(m_title.c_str()), static_cast<int>(m_title.size()));

            // 2. 窗口边框装饰 (_MOTIF_WM_HINTS)
            if (!m_decorated) {
                struct MotifWmHints {
                    unsigned long flags{2}; // MWM_HINTS_DECORATIONS
                    unsigned long functions{0};
                    unsigned long decorations{0}; // 0 = 无边框
                    long input_mode{0};
                    unsigned long status{0};
                } hints;
                Atom motif_hints = XInternAtom(m_display, "_MOTIF_WM_HINTS", ktui_x11_proto::kFalse);
                XChangeProperty(m_display, m_xwindow, motif_hints, motif_hints, 32,
                                ktui_x11_proto::kPropModeReplace, reinterpret_cast<unsigned char*>(&hints), 5);
            }

            // 3. 尺寸约束与 Resizable 控制 (XSizeHints)
            update_size_hints();

            // 4. 置顶 (_NET_WM_STATE_ABOVE)
            if (m_always_on_top) {
                Atom wm_state = XInternAtom(m_display, "_NET_WM_STATE", ktui_x11_proto::kFalse);
                Atom wm_above = XInternAtom(m_display, "_NET_WM_STATE_ABOVE", ktui_x11_proto::kFalse);
                XChangeProperty(m_display, m_xwindow, wm_state, XA_ATOM, 32, ktui_x11_proto::kPropModeReplace,
                                reinterpret_cast<unsigned char*>(&wm_above), 1);
            }

            // 5. 窗口类型 (Popup / ToolWindow)
            if (desc.type == WindowType::Popup) {
                Atom wm_type = XInternAtom(m_display, "_NET_WM_WINDOW_TYPE", ktui_x11_proto::kFalse);
                Atom popup_type = XInternAtom(m_display, "_NET_WM_WINDOW_TYPE_POPUP_MENU", ktui_x11_proto::kFalse);
                XChangeProperty(m_display, m_xwindow, wm_type, XA_ATOM, 32, ktui_x11_proto::kPropModeReplace,
                                reinterpret_cast<unsigned char*>(&popup_type), 1);
            } else if (desc.type == WindowType::ToolWindow) {
                Atom wm_type = XInternAtom(m_display, "_NET_WM_WINDOW_TYPE", ktui_x11_proto::kFalse);
                Atom tool_type = XInternAtom(m_display, "_NET_WM_WINDOW_TYPE_UTILITY", ktui_x11_proto::kFalse);
                XChangeProperty(m_display, m_xwindow, wm_type, XA_ATOM, 32, ktui_x11_proto::kPropModeReplace,
                                reinterpret_cast<unsigned char*>(&tool_type), 1);
            }
            if (desc.parent_handle) {
                XSetTransientForHint(m_display, m_xwindow, reinterpret_cast<::Window>(desc.parent_handle));
            }

            // 6. 协议绑定与 GC 初始化
            Atom wm_delete = XInternAtom(m_display, "WM_DELETE_WINDOW", ktui_x11_proto::kFalse);
            XSetWMProtocols(m_display, m_xwindow, &wm_delete, 1);
            m_gc = XCreateGC(m_display, m_xwindow, 0, nullptr);

            // 7. XIM 输入法上下文初始化
            if (xim) {
                m_xic = XCreateIC(xim,
                                  XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                                  XNClientWindow, m_xwindow,
                                  XNFocusWindow, m_xwindow,
                                  nullptr);
                if (m_xic) {
                    XSetICFocus(m_xic);
                }
            }

            // 8. 默认光标
            set_cursor(CursorShape::Arrow);

            XFlush(m_display);
        }
    }
#else
    explicit LinuxWindow(const WindowDesc& desc)
        : m_title(desc.title), m_size(desc.size), m_min_size(desc.min_size),
          m_max_size(desc.max_size), m_position(desc.position),
          m_always_on_top(desc.always_on_top), m_resizable(desc.resizable),
          m_decorated(desc.decorated) {}
#endif

    ~LinuxWindow() override {
        close();
    }

    Vec2 size() const override { return m_size; }
    void set_size(Vec2 new_size) override {
        m_size = new_size;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XResizeWindow(m_display, m_xwindow, 
                          static_cast<uint32_t>(std::max(1L, std::lround(new_size.x * m_dpi_scale))), 
                          static_cast<uint32_t>(std::max(1L, std::lround(new_size.y * m_dpi_scale))));
            XFlush(m_display);
        }
#endif
        if (m_resize_handler) m_resize_handler(new_size);
    }

    Vec2 min_size() const override { return m_min_size; }
    void set_min_size(Vec2 min_sz) override { 
        m_min_size = min_sz; 
        update_size_hints();
    }
    Vec2 max_size() const override { return m_max_size; }
    void set_max_size(Vec2 max_sz) override { 
        m_max_size = max_sz; 
        update_size_hints();
    }

    Vec2 position() const override { return m_position; }
    void set_position(Vec2 pos) override {
        m_position = pos;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XMoveWindow(m_display, m_xwindow, static_cast<int>(pos.x), static_cast<int>(pos.y));
            XFlush(m_display);
        }
#endif
        if (m_move_handler) m_move_handler(pos);
    }

    void center_on_screen() override {
#if defined(KTUI_HAS_X11)
        if (m_display) {
            int screen = DefaultScreen(m_display);
            int scr_w = DisplayWidth(m_display, screen);
            int scr_h = DisplayHeight(m_display, screen);
            int phys_w = static_cast<int>(std::lround(m_size.x * m_dpi_scale));
            int phys_h = static_cast<int>(std::lround(m_size.y * m_dpi_scale));
            m_position = Vec2{static_cast<float>(std::max(0, (scr_w - phys_w) / 2)),
                              static_cast<float>(std::max(0, (scr_h - phys_h) / 2))};
            set_position(m_position);
            return;
        }
#endif
        m_position = Vec2{100.0f, 100.0f};
        set_position(m_position);
    }

    Rect screen_bounds() const override {
#if defined(KTUI_HAS_X11)
        if (m_display) {
            int screen = DefaultScreen(m_display);
            return Rect::from_xywh(0.0f, 0.0f,
                                   static_cast<float>(DisplayWidth(m_display, screen)),
                                   static_cast<float>(DisplayHeight(m_display, screen)));
        }
#endif
        return Rect::from_xywh(0.0f, 0.0f, 1920.0f, 1080.0f);
    }

    void show() override { 
        m_visible = true; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XMapWindow(m_display, m_xwindow);
            XFlush(m_display);
        }
#endif
    }

    void hide() override { 
        m_visible = false; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XUnmapWindow(m_display, m_xwindow);
            XFlush(m_display);
        }
#endif
    }
    bool is_visible() const override { return m_visible; }

    void minimize() override { 
        m_minimized = true; 
        m_maximized = false; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XIconifyWindow(m_display, m_xwindow, DefaultScreen(m_display));
            XFlush(m_display);
        }
#endif
    }

    void maximize() override { 
        if (!m_maximized && m_size.x > 0.0f && m_size.y > 0.0f) {
            m_normal_size = m_size;
        }
        m_maximized = true; 
        m_minimized = false; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            send_net_wm_state(true, "_NET_WM_STATE_MAXIMIZED_VERT", "_NET_WM_STATE_MAXIMIZED_HORZ");
        }
#endif
    }

    void restore() override { 
        m_minimized = false; 
        m_maximized = false; 
        m_fullscreen = false;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            send_net_wm_state(false, "_NET_WM_STATE_MAXIMIZED_VERT", "_NET_WM_STATE_MAXIMIZED_HORZ");
            send_net_wm_state(false, "_NET_WM_STATE_FULLSCREEN", nullptr);
            XMapWindow(m_display, m_xwindow);
            XFlush(m_display);
        }
#endif
    }

    [[nodiscard]] TitlebarHitTest hit_test_titlebar(PointF local_pos) const {
        if (!m_decorated && m_hit_test_cb) {
            return m_hit_test_cb(local_pos);
        }
        return TitlebarHitTest::Client;
    }

#if defined(KTUI_HAS_X11)
    // 通过 EWMH _NET_WM_MOVERESIZE 委托 X11 窗口管理器执行原生零延迟窗口拖动与八向拉伸
    void begin_wm_move_resize(int root_x, int root_y, long direction) {
        if (!m_display || m_xwindow == 0) return;
        // 必须先释放 XGrabPointer，否则窗口管理器无法接管拖拽！
        XUngrabPointer(m_display, ktui_x11_proto::kCurrentTime);
        Atom net_wm_moveresize = XInternAtom(m_display, "_NET_WM_MOVERESIZE", ktui_x11_proto::kFalse);
        XEvent xev{};
        xev.xclient.type = ktui_x11_proto::kClientMessage;
        xev.xclient.window = m_xwindow;
        xev.xclient.message_type = net_wm_moveresize;
        xev.xclient.format = 32;
        xev.xclient.data.l[0] = root_x;
        xev.xclient.data.l[1] = root_y;
        xev.xclient.data.l[2] = direction; // 8=_NET_WM_MOVERESIZE_MOVE, 0..7=边缘拉伸
        xev.xclient.data.l[3] = 1;         // Button1
        xev.xclient.data.l[4] = 1;         // Normal application source
        XSendEvent(m_display, DefaultRootWindow(m_display), ktui_x11_proto::kFalse,
                   SubstructureRedirectMask | SubstructureNotifyMask, &xev);
        XFlush(m_display);
    }

    // 最大化状态下直接拖拽标题栏：自动还原窗口尺寸并按点击比例锚定到光标下方，无缝衔接拖动 (对标 Windows)
    void restore_and_drag(int root_x, int root_y, float ratio_x) {
        if (!m_display || m_xwindow == 0) return;
        float nw = (m_normal_size.x > 100.0f) ? m_normal_size.x : 960.0f;
        float nh = (m_normal_size.y > 100.0f) ? m_normal_size.y : 640.0f;
        float phys_w = nw * m_dpi_scale;
        float phys_h = nh * m_dpi_scale;
        int nx = static_cast<int>(std::round(static_cast<float>(root_x) - phys_w * std::clamp(ratio_x, 0.08f, 0.92f)));
        int ny = std::max(0, root_y - static_cast<int>(std::round(16.0f * m_dpi_scale)));

        restore();
        XMoveResizeWindow(m_display, m_xwindow, nx, ny,
                          static_cast<unsigned int>(std::max(1.0f, phys_w)),
                          static_cast<unsigned int>(std::max(1.0f, phys_h)));
        XSync(m_display, ktui_x11_proto::kFalse);
        begin_wm_move_resize(root_x, root_y, 8);
    }
#endif

    bool is_minimized() const override { return m_minimized; }
    bool is_maximized() const override { return m_maximized; }

    void set_fullscreen(bool fullscreen) override { 
        m_fullscreen = fullscreen; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            send_net_wm_state(fullscreen, "_NET_WM_STATE_FULLSCREEN", nullptr);
        }
#endif
    }
    bool is_fullscreen() const override { return m_fullscreen; }

    void activate() override { 
        m_active = true; 
        m_focused = true; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XRaiseWindow(m_display, m_xwindow);
            XSetInputFocus(m_display, m_xwindow, ktui_x11_proto::kRevertToParent, ktui_x11_proto::kCurrentTime);
            if (m_xic) XSetICFocus(m_xic);
            XFlush(m_display);
        }
#endif
    }
    bool is_active() const override { return m_active; }
    void focus() override { activate(); }
    bool has_focus() const override { return m_focused; }

    void set_always_on_top(bool on_top) override { 
        m_always_on_top = on_top; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            send_net_wm_state(on_top, "_NET_WM_STATE_ABOVE", nullptr);
        }
#endif
    }
    bool is_always_on_top() const override { return m_always_on_top; }

    void flash_taskbar(bool flash) override {
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            send_net_wm_state(flash, "_NET_WM_STATE_DEMANDS_ATTENTION", nullptr);
        }
#else
        (void)flash;
#endif
    }

    std::string title() const override { return m_title; }
    void set_title(const std::string& title) override { 
        m_title = title; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XStoreName(m_display, m_xwindow, m_title.c_str());
            Atom net_wm_name = XInternAtom(m_display, "_NET_WM_NAME", ktui_x11_proto::kFalse);
            Atom utf8_string = XInternAtom(m_display, "UTF8_STRING", ktui_x11_proto::kFalse);
            XChangeProperty(m_display, m_xwindow, net_wm_name, utf8_string, 8, ktui_x11_proto::kPropModeReplace,
                            reinterpret_cast<const unsigned char*>(m_title.c_str()), static_cast<int>(m_title.size()));
            XFlush(m_display);
        }
#endif
    }
    void set_icon(const std::string& icon_path) override {
#if defined(KTUI_HAS_X11)
        if (!m_display || m_xwindow == 0 || icon_path.empty()) return;
        auto img = ImageBuffer::load_file(icon_path, 256);
        if (!img || !img->valid()) return;
        const uint32_t w = img->width;
        const uint32_t h = img->height;
        const uint8_t* src = img->frames.empty() ? img->pixels.data() : img->frames.front().pixels.data();
        std::vector<unsigned long> data;
        data.reserve(2 + static_cast<size_t>(w) * h);
        data.push_back(static_cast<unsigned long>(w));
        data.push_back(static_cast<unsigned long>(h));
        for (size_t i = 0; i < static_cast<size_t>(w) * h; ++i) {
            const unsigned long argb =
                (static_cast<unsigned long>(src[i * 4 + 3]) << 24) |
                (static_cast<unsigned long>(src[i * 4 + 0]) << 16) |
                (static_cast<unsigned long>(src[i * 4 + 1]) << 8) |
                (static_cast<unsigned long>(src[i * 4 + 2]));
            data.push_back(argb);
        }
        Atom net_wm_icon = XInternAtom(m_display, "_NET_WM_ICON", ktui_x11_proto::kFalse);
        XChangeProperty(m_display, m_xwindow, net_wm_icon, XA_CARDINAL, 32, ktui_x11_proto::kPropModeReplace,
                        reinterpret_cast<const unsigned char*>(data.data()), static_cast<int>(data.size()));
        XFlush(m_display);
#else
        (void)icon_path;
#endif
    }

    void set_resizable(bool resizable) override { 
        m_resizable = resizable; 
        update_size_hints();
    }
    bool is_resizable() const override { return m_resizable; }

    void set_opacity(float opacity) override { 
        m_opacity = std::clamp(opacity, 0.0f, 1.0f); 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            uint32_t opacity_val = static_cast<uint32_t>(m_opacity * 4294967295.0f);
            Atom net_opacity = XInternAtom(m_display, "_NET_WM_WINDOW_OPACITY", ktui_x11_proto::kFalse);
            XChangeProperty(m_display, m_xwindow, net_opacity, XA_CARDINAL, 32, ktui_x11_proto::kPropModeReplace,
                            reinterpret_cast<unsigned char*>(&opacity_val), 1);
            XFlush(m_display);
        }
#endif
    }
    float opacity() const override { return m_opacity; }

    void set_decorated(bool decorated) override { 
        m_decorated = decorated; 
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            struct MotifWmHints {
                unsigned long flags{2};
                unsigned long functions{0};
                unsigned long decorations{0};
                long input_mode{0};
                unsigned long status{0};
            } hints;
            hints.decorations = decorated ? 1 : 0;
            Atom motif_hints = XInternAtom(m_display, "_MOTIF_WM_HINTS", ktui_x11_proto::kFalse);
            XChangeProperty(m_display, m_xwindow, motif_hints, motif_hints, 32,
                            ktui_x11_proto::kPropModeReplace, reinterpret_cast<unsigned char*>(&hints), 5);
            XFlush(m_display);
        }
#endif
    }
    bool is_decorated() const override { return m_decorated; }
    void set_titlebar_hit_test_callback(Fn<TitlebarHitTest(PointF)> cb) override {
        m_hit_test_cb = std::move(cb);
    }

    float dpi_scale() const override { return m_dpi_scale; }

    uint32_t refresh_rate() const override {
#if defined(KTUI_HAS_X11)
        if (m_display) {
            using XRRScreenConfiguration = void;
            using GetScreenInfoFn = XRRScreenConfiguration* (*)(Display*, ::Window);
            using ConfigCurrentRateFn = short (*)(XRRScreenConfiguration*);
            using FreeConfigFn = void (*)(XRRScreenConfiguration*);
            static void* s_xrandr = dlopen("libXrandr.so.2", RTLD_LAZY);
            static auto s_get_info = s_xrandr ? reinterpret_cast<GetScreenInfoFn>(dlsym(s_xrandr, "XRRGetScreenInfo")) : nullptr;
            static auto s_get_rate = s_xrandr ? reinterpret_cast<ConfigCurrentRateFn>(dlsym(s_xrandr, "XRRConfigCurrentRate")) : nullptr;
            static auto s_free_info = s_xrandr ? reinterpret_cast<FreeConfigFn>(dlsym(s_xrandr, "XRRFreeScreenConfigInfo")) : nullptr;
            if (s_get_info && s_get_rate && s_free_info) {
                ::Window root = DefaultRootWindow(m_display);
                if (XRRScreenConfiguration* cfg = s_get_info(m_display, root)) {
                    short rate = s_get_rate(cfg);
                    s_free_info(cfg);
                    if (rate >= 24 && rate <= 360) {
                        return static_cast<uint32_t>(rate);
                    }
                }
            }
        }
#endif
        return 60;
    }

    float render_scale() const override { return m_dpi_scale; }

    void* get_compute_display() const override {
#if defined(KTUI_HAS_X11)
        if (m_xwindow) return m_display;
#endif
        return nullptr;
    }

    void* get_native_handle() const override { 
#if defined(KTUI_HAS_X11)
        if (m_xwindow != 0) {
            return reinterpret_cast<void*>(m_xwindow);
        }
#endif
        return const_cast<LinuxWindow*>(this); 
    }

#if defined(KTUI_HAS_X11)
    ::Window get_xwindow() const noexcept { return m_xwindow; }
    XIC get_xic() const noexcept { return m_xic; }
#endif

    void set_destroy_handler(Fn<void()> handler) {
        m_destroy_handler = std::move(handler);
    }

#if defined(KTUI_HAS_X11)
    Cursor get_or_create_cursor(unsigned int shape) {
        if (!m_display) return ktui_x11_proto::kNone;
        auto it = m_cached_cursors.find(shape);
        if (it != m_cached_cursors.end()) {
            return it->second;
        }
        Cursor c = XCreateFontCursor(m_display, shape);
        if (c != ktui_x11_proto::kNone) {
            m_cached_cursors[shape] = c;
        }
        return c;
    }
#endif

    // 鼠标光标形状切换 (对标 Windows SetCursor)
    void set_cursor(CursorShape cursor) override {
        if (m_cursor_shape == cursor) return;
        m_cursor_shape = cursor;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            unsigned int shape = XC_left_ptr;
            switch (cursor) {
                case CursorShape::IBeam:        shape = XC_xterm; break;
                case CursorShape::PointingHand: shape = XC_hand2; break;
                case CursorShape::ResizeEW:     shape = XC_sb_h_double_arrow; break;
                case CursorShape::ResizeNS:     shape = XC_sb_v_double_arrow; break;
                case CursorShape::ResizeNWSE:   shape = XC_bottom_right_corner; break;
                case CursorShape::ResizeNESW:   shape = XC_bottom_left_corner; break;
                case CursorShape::Crosshair:    shape = XC_crosshair; break;
                case CursorShape::Forbidden:    shape = XC_circle; break;
                case CursorShape::Defer:
                case CursorShape::Arrow:
                default:                        shape = XC_left_ptr; break;
            }
            Cursor xcursor = get_or_create_cursor(shape);
            if (xcursor != ktui_x11_proto::kNone) {
                XDefineCursor(m_display, m_xwindow, xcursor);
                XFlush(m_display);
            }
        }
#endif
    }

    // 输入法光标位置同步 (对标 Windows ImmSetCompositionWindow)
    void set_ime_cursor_rect(Rect cursor_rect) override {
        m_ime_cursor_rect = cursor_rect;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xic) {
            XPoint spot;
            spot.x = static_cast<short>(std::lround(cursor_rect.min_x * m_dpi_scale));
            spot.y = static_cast<short>(std::lround(cursor_rect.max_y * m_dpi_scale));
            XVaNestedList preedit_attr = XVaCreateNestedList(0, XNSpotLocation, &spot, nullptr);
            if (preedit_attr) {
                XSetICValues(m_xic, XNPreeditAttributes, preedit_attr, nullptr);
                XFree(preedit_attr);
            }
        }
#endif
    }

    void set_ime_enabled(bool enabled) override {
        m_ime_enabled = enabled;
#if defined(KTUI_HAS_X11)
        if (m_display && m_xic) {
            if (enabled) {
                XSetICFocus(m_xic);
                set_ime_cursor_rect(m_ime_cursor_rect);
            } else {
                XUnsetICFocus(m_xic);
            }
        }
#endif
    }

    // 将 CPU 光栅化帧缓冲呈现到真实 X11 物理窗口 (支持全屏及局部脏区极速直传)
    void present_rgba8(const uint8_t* rgba, uint32_t width, uint32_t height) override {
        present_rgba8_region(rgba, width, height, 0, 0, width, height);
    }

    void present_rgba8_region(const uint8_t* rgba, uint32_t width, uint32_t height,
                              uint32_t dirty_x, uint32_t dirty_y,
                              uint32_t dirty_w, uint32_t dirty_h) override {
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0 && rgba && width > 0 && height > 0 &&
            dirty_x < width && dirty_y < height && dirty_w > 0 && dirty_h > 0) {
            dirty_w = std::min(dirty_w, width - dirty_x);
            dirty_h = std::min(dirty_h, height - dirty_y);
            int screen = DefaultScreen(m_display);
            Visual* visual = DefaultVisual(m_display, screen);
            int depth = DefaultDepth(m_display, screen);

            size_t pixel_count = static_cast<size_t>(dirty_w) * dirty_h;
            m_scratch_pixels.resize(pixel_count);
            for (uint32_t r = 0; r < dirty_h; ++r) {
                const uint8_t* src_row = rgba + (static_cast<size_t>(dirty_y + r) * width + dirty_x) * 4;
                uint32_t* dst_row = m_scratch_pixels.data() + static_cast<size_t>(r) * dirty_w;
                for (uint32_t c = 0; c < dirty_w; ++c) {
                    uint8_t red   = src_row[c * 4 + 0];
                    uint8_t green = src_row[c * 4 + 1];
                    uint8_t blue  = src_row[c * 4 + 2];
                    uint8_t alpha = src_row[c * 4 + 3];
                    dst_row[c] = (static_cast<uint32_t>(alpha) << 24) |
                                 (static_cast<uint32_t>(red) << 16) |
                                 (static_cast<uint32_t>(green) << 8)  |
                                 (static_cast<uint32_t>(blue));
                }
            }

            XImage* img = XCreateImage(m_display, visual, depth, ZPixmap, 0,
                                       reinterpret_cast<char*>(m_scratch_pixels.data()),
                                       dirty_w, dirty_h, 32, 0);
            if (img) {
                XPutImage(m_display, m_xwindow, m_gc, img, 0, 0, dirty_x, dirty_y, dirty_w, dirty_h);
                img->data = nullptr; // 避免 XDestroyImage 释放 m_scratch_pixels 内存
                XDestroyImage(img);
                XFlush(m_display);
            }
        }
#else
        (void)rgba; (void)width; (void)height; (void)dirty_x; (void)dirty_y; (void)dirty_w; (void)dirty_h;
#endif
    }

    void invalidate() override {
        if (m_paint_requested) m_paint_requested();
    }
    void on_paint_requested(Fn<void()> handler) override {
        m_paint_requested = std::move(handler);
    }

    void on_close_requested(Fn<bool()> handler) override { m_close_handler = std::move(handler); }
    void on_resized(Fn<void(Vec2)> handler) override { m_resize_handler = std::move(handler); }
    void on_moved(Fn<void(Vec2)> handler) override { m_move_handler = std::move(handler); }
    void on_dpi_changed(Fn<void(float)> handler) override { m_dpi_handler = std::move(handler); }
    void on_focus_changed(Fn<void(bool)> handler) override { m_focus_handler = std::move(handler); }

    // X11 ConfigureNotify 事件通知 (物理像素 -> 逻辑 DIP)
    void notify_configure(Vec2 phys_sz, Vec2 new_pos) {
        const float inv_dpi = (m_dpi_scale > 0.0f) ? (1.0f / m_dpi_scale) : 1.0f;
        Vec2 new_sz{phys_sz.x * inv_dpi, phys_sz.y * inv_dpi};
        bool sz_changed = (new_sz.x != m_size.x || new_sz.y != m_size.y);
        bool pos_changed = (new_pos.x != m_position.x || new_pos.y != m_position.y);
        m_size = new_sz;
        m_position = new_pos;
        if (sz_changed && m_resize_handler) {
            m_resize_handler(new_sz);
        }
        if (pos_changed && m_move_handler) {
            m_move_handler(new_pos);
        }
    }

    // X11 FocusIn/Out 事件通知
    void notify_focus(bool focused) {
        m_focused = focused;
        m_active = focused;
        if (m_focus_handler) {
            m_focus_handler(focused);
        }
    }

    // ==================== Linux AT-SPI2 无障碍桥接 (惰性探测，零强制编译依赖) ====================
    void set_a11y_bridge(IA11yBridge* bridge) override {
        m_a11y_bridge = bridge;
    }

    bool is_a11y_active() const noexcept override {
        if (!m_a11y_bridge) return false;
        const char* no_bridge = std::getenv("NO_AT_BRIDGE");
        if (no_bridge && no_bridge[0] == '1') return false;
        const char* qt_a11y = std::getenv("QT_ACCESSIBILITY");
        const char* gtk_a11y = std::getenv("GTK_MODULES");
        return (qt_a11y && qt_a11y[0] == '1') ||
               (gtk_a11y && std::strstr(gtk_a11y, "atk-bridge") != nullptr);
    }

    void notify_a11y_tree_updated() override {
        if (!m_a11y_bridge || !is_a11y_active()) return;
        m_a11y_tree_revision++;
    }

    void notify_a11y_focus_changed(uint32_t node_id) override {
        if (!m_a11y_bridge || !is_a11y_active()) return;
        m_a11y_last_focused_id = node_id;
    }

    void notify_a11y_announcement(std::string_view text) override {
        if (!is_a11y_active() || text.empty()) return;
        m_a11y_last_announcement.assign(text.data(), text.size());
    }

    // 主动请求关闭窗口 (触发应用层 on_close 回调保护)
    bool request_close() {
        if (m_closed) return true;
        if (m_close_handler) {
            if (!m_close_handler()) {
                return false;
            }
        }
        close();
        return true;
    }

    void close() override {
        if (!m_closed) {
            m_closed = true;
            m_visible = false;
#if defined(KTUI_HAS_X11)
            if (m_xic) {
                XDestroyIC(m_xic);
                m_xic = nullptr;
            }
            if (m_display && m_gc) {
                XFreeGC(m_display, m_gc);
                m_gc = nullptr;
            }
            for (auto& pair : m_cached_cursors) {
                if (pair.second != ktui_x11_proto::kNone && m_display) {
                    XFreeCursor(m_display, pair.second);
                }
            }
            m_cached_cursors.clear();
            if (m_display && m_xwindow != 0) {
                ::Window win = m_xwindow;
                m_xwindow = 0;
                XDestroyWindow(m_display, win);
                XFlush(m_display);
            }
#endif
            if (m_destroy_handler) {
                m_destroy_handler();
            }
        }
    }

private:
    float detect_dpi_scale() const {
        if (const char* qt_scale = std::getenv("QT_SCALE_FACTOR")) {
            float v = static_cast<float>(std::atof(qt_scale));
            if (v >= 0.5f && v <= 4.0f) return v;
        }
        if (const char* gdk_scale = std::getenv("GDK_SCALE")) {
            float v = static_cast<float>(std::atof(gdk_scale));
            if (v >= 0.5f && v <= 4.0f) return v;
        }
#if defined(KTUI_HAS_X11)
        if (m_display) {
            char* rms = XResourceManagerString(m_display);
            if (rms) {
                char* ptr = std::strstr(rms, "Xft.dpi:");
                if (ptr) {
                    float dpi = static_cast<float>(std::atof(ptr + 8));
                    if (dpi > 20.0f && dpi < 500.0f) {
                        return std::clamp(dpi / 96.0f, 0.5f, 4.0f);
                    }
                }
            }
            int screen = DefaultScreen(m_display);
            int w_px = DisplayWidth(m_display, screen);
            int w_mm = DisplayWidthMM(m_display, screen);
            if (w_mm > 0) {
                float dpi = (static_cast<float>(w_px) / static_cast<float>(w_mm)) * 25.4f;
                if (dpi >= 80.0f && dpi <= 400.0f) {
                    return std::clamp(dpi / 96.0f, 1.0f, 4.0f);
                }
            }
        }
#endif
        return 1.0f;
    }

    void update_size_hints() {
#if defined(KTUI_HAS_X11)
        if (m_display && m_xwindow != 0) {
            XSizeHints* hints = XAllocSizeHints();
            if (hints) {
                hints->flags = PMinSize | PMaxSize;
                if (!m_resizable) {
                    hints->min_width = hints->max_width = static_cast<int>(std::lround(m_size.x * m_dpi_scale));
                    hints->min_height = hints->max_height = static_cast<int>(std::lround(m_size.y * m_dpi_scale));
                } else {
                    hints->min_width = static_cast<int>(std::lround(m_min_size.x * m_dpi_scale));
                    hints->min_height = static_cast<int>(std::lround(m_min_size.y * m_dpi_scale));
                    hints->max_width = static_cast<int>(std::min<double>(32767.0, std::lround(m_max_size.x * m_dpi_scale)));
                    hints->max_height = static_cast<int>(std::min<double>(32767.0, std::lround(m_max_size.y * m_dpi_scale)));
                }
                XSetWMNormalHints(m_display, m_xwindow, hints);
                XFree(hints);
                XFlush(m_display);
            }
        }
#endif
    }

#if defined(KTUI_HAS_X11)
    void send_net_wm_state(bool add, const char* first, const char* second) {
        if (!m_display || m_xwindow == 0) return;
        Atom wm_state = XInternAtom(m_display, "_NET_WM_STATE", ktui_x11_proto::kFalse);
        Atom a1 = first ? XInternAtom(m_display, first, ktui_x11_proto::kFalse) : ktui_x11_proto::kNone;
        Atom a2 = second ? XInternAtom(m_display, second, ktui_x11_proto::kFalse) : ktui_x11_proto::kNone;

        XEvent ev{};
        ev.xclient.type = ktui_x11_proto::kClientMessage;
        ev.xclient.window = m_xwindow;
        ev.xclient.message_type = wm_state;
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = add ? 1 : 0;
        ev.xclient.data.l[1] = static_cast<long>(a1);
        ev.xclient.data.l[2] = static_cast<long>(a2);
        ev.xclient.data.l[3] = 1;
        XSendEvent(m_display, RootWindow(m_display, DefaultScreen(m_display)),
                   ktui_x11_proto::kFalse, SubstructureNotifyMask | SubstructureRedirectMask, &ev);
        XFlush(m_display);
    }
#endif

    std::string m_title;
    Vec2 m_size{800.0f, 600.0f};
    Vec2 m_normal_size{960.0f, 640.0f};
    Vec2 m_min_size{0.0f, 0.0f};
    Vec2 m_max_size{10000.0f, 10000.0f};
    Vec2 m_position{100.0f, 100.0f};
    bool m_visible{false};
    bool m_minimized{false};
    bool m_maximized{false};
    bool m_fullscreen{false};
    bool m_active{false};
    bool m_focused{false};
    bool m_always_on_top{false};
    bool m_resizable{true};
    bool m_decorated{true};
    bool m_closed{false};
    float m_opacity{1.0f};
    float m_dpi_scale{1.0f};
    Rect m_ime_cursor_rect{};
    bool m_ime_enabled{false};
    CursorShape m_cursor_shape{CursorShape::Arrow};

#if defined(KTUI_HAS_X11)
    Display* m_display{nullptr};
    ::Window m_xwindow{0};
    GC m_gc{nullptr};
    XIC m_xic{nullptr};
    std::vector<uint32_t> m_scratch_pixels;
    std::unordered_map<unsigned int, Cursor> m_cached_cursors;
#endif

    Fn<void()> m_destroy_handler{nullptr};
    Fn<TitlebarHitTest(PointF)> m_hit_test_cb{nullptr};
    Fn<void()> m_paint_requested{nullptr};
    Fn<bool()> m_close_handler{nullptr};
    Fn<void(Vec2)> m_resize_handler{nullptr};
    Fn<void(Vec2)> m_move_handler{nullptr};
    Fn<void(float)> m_dpi_handler{nullptr};
    Fn<void(bool)> m_focus_handler{nullptr};
    IA11yBridge* m_a11y_bridge{nullptr};
    uint64_t m_a11y_tree_revision{0};
    uint32_t m_a11y_last_focused_id{0};
    std::string m_a11y_last_announcement;
};

// Linux 统一后端实现
class LinuxBackend : public IPlatformBackend {
public:
    LinuxBackend() = default;
    ~LinuxBackend() override {
        shutdown();
    }

    bool supports_os_popup() const noexcept override {
#if defined(KTUI_HAS_X11)
        return m_display != nullptr;
#else
        return false;
#endif
    }

    bool init() override {
        if (const char* gtk_anim = std::getenv("GTK_ENABLE_ANIMATIONS")) {
            if (std::string_view(gtk_anim) == "0" || std::string_view(gtk_anim) == "false") {
                MotionSettings::set_system_animations_enabled(false);
            }
        }
        if (m_wake_pipe[0] < 0 && ::pipe(m_wake_pipe) == 0) {
            for (int fd : m_wake_pipe) {
                int fl = ::fcntl(fd, F_GETFL, 0);
                if (fl >= 0) ::fcntl(fd, F_SETFL, fl | O_NONBLOCK);
                ::fcntl(fd, F_SETFD, FD_CLOEXEC);
            }
        }
#if defined(KTUI_HAS_X11)
        XInitThreads();
        XSetErrorHandler([](Display* dpy, XErrorEvent* ev) -> int {
            char buf[256];
            XGetErrorText(dpy, ev->error_code, buf, sizeof(buf));
            KT_LOG_WARN("[LinuxBackend X11 Protocol] Code %d (%s), Request: %d, Minor: %d",
                        static_cast<int>(ev->error_code), buf,
                        static_cast<int>(ev->request_code), static_cast<int>(ev->minor_code));
            return 0;
        });
        XSetIOErrorHandler([](Display*) -> int {
            KT_LOG_WARN("[LinuxBackend X11 IO] Display server disconnected.");
            return 0;
        });
        std::setlocale(LC_ALL, "");
        XSetLocaleModifiers("");
        const char* disp_env = std::getenv("DISPLAY");
        if (disp_env && disp_env[0] != '\0') {
            m_display = XOpenDisplay(disp_env);
            if (m_display) {
                KT_LOG_INFO("[LinuxBackend] Connected to X11 Display Server: %s", disp_env);
                m_xim = XOpenIM(m_display, nullptr, nullptr, nullptr);
                if (m_xim) {
                    KT_LOG_INFO("[LinuxBackend] Initialized XIM Input Method.");
                }

                // 创建专用隐藏辅助窗口以稳定管理 X11 系统剪贴板
                int screen = DefaultScreen(m_display);
                m_clip_window = XCreateSimpleWindow(m_display, RootWindow(m_display, screen),
                                                    0, 0, 1, 1, 0, 0, 0);
            }
        }
#endif
        return true;
    }

    void poll_events() override {
        m_dispatcher.process_tasks();
        m_vsync.tick();

#if defined(KTUI_HAS_X11)
        if (m_display) {
            while (XPending(m_display) > 0) {
                XEvent ev;
                XNextEvent(m_display, &ev);

                // 优先交由系统输入法过滤器处理 (fcitx / ibus / deepin-ime)
                if (XFilterEvent(&ev, ktui_x11_proto::kNone)) {
                    continue;
                }

                switch (ev.type) {
#if defined(KTUI_HAS_XI2)
                    case ktui_x11_proto::kGenericEvent: {
                        XGenericEventCookie* cookie = &ev.xcookie;
                        if (XGetEventData(m_display, cookie)) {
                            if (cookie->evtype == XI_TouchBegin ||
                                cookie->evtype == XI_TouchUpdate ||
                                cookie->evtype == XI_TouchEnd) {
                                auto* dev = static_cast<XIDeviceEvent*>(cookie->data);
                                if (dev && m_event_callback) {
                                    float inv_dpi = 1.0f;
                                    if (auto it = m_windows_map.find(dev->event); it != m_windows_map.end() && it->second && it->second->dpi_scale() > 0.0f) {
                                        inv_dpi = 1.0f / it->second->dpi_scale();
                                    }
                                    PlatformEvent pe;
                                    pe.window_handle = reinterpret_cast<void*>(dev->event);
                                    pe.position = PointF{static_cast<float>(dev->event_x) * inv_dpi, static_cast<float>(dev->event_y) * inv_dpi};
                                    pe.device_kind = PointerDeviceKind::Touch;
                                    pe.pointer_id = static_cast<uint32_t>(dev->detail);
                                    if (cookie->evtype == XI_TouchBegin) {
                                        pe.type = PlatformEventType::PointerDown;
                                        pe.button = PointerButton::Primary;
                                        pe.buttons = PointerButtons::kPrimary;
                                    } else if (cookie->evtype == XI_TouchUpdate) {
                                        pe.type = PlatformEventType::PointerMove;
                                        pe.buttons = PointerButtons::kPrimary;
                                    } else {
                                        pe.type = PlatformEventType::PointerUp;
                                        pe.button = PointerButton::Primary;
                                        pe.buttons = PointerButtons::kNone;
                                    }
                                    m_event_callback(pe);
                                }
                            }
                            XFreeEventData(m_display, cookie);
                        }
                        break;
                    }
#endif
                    case ktui_x11_proto::kConfigureNotify: {
                        auto it = m_windows_map.find(ev.xconfigure.window);
                        if (it != m_windows_map.end() && it->second) {
                            Vec2 new_sz{static_cast<float>(ev.xconfigure.width), static_cast<float>(ev.xconfigure.height)};
                            Vec2 new_pos{static_cast<float>(ev.xconfigure.x), static_cast<float>(ev.xconfigure.y)};
                            it->second->notify_configure(new_sz, new_pos);
                        }
                        if (m_event_callback) {
                            PlatformEvent pe;
                            pe.type = PlatformEventType::WindowResize;
                            pe.window_handle = reinterpret_cast<void*>(ev.xconfigure.window);
                            pe.position = Vec2{static_cast<float>(ev.xconfigure.width), static_cast<float>(ev.xconfigure.height)};
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kExpose: {
                        // 仅在最后一个 Expose 碎片到达时执行重绘，避免重复渲染
                        if (ev.xexpose.count == 0) {
                            auto it = m_windows_map.find(ev.xexpose.window);
                            if (it != m_windows_map.end() && it->second) {
                                it->second->invalidate();
                            }
                        }
                        break;
                    }
                    case ktui_x11_proto::kMotionNotify: {
                        // 标题栏按住拖动 > 4px 触发原生 X11 窗口拖动 (最大化态自动还原并锚定光标继续拖动)
                        if (m_caption_drag_pending && ev.xmotion.window == m_caption_drag_win) {
                            float ddx = static_cast<float>(ev.xmotion.x_root - m_caption_press_root_x);
                            float ddy = static_cast<float>(ev.xmotion.y_root - m_caption_press_root_y);
                            if (std::hypot(ddx, ddy) > 4.0f) {
                                m_caption_drag_pending = false;
                                auto it = m_windows_map.find(ev.xmotion.window);
                                if (it != m_windows_map.end() && it->second) {
                                    if (it->second->is_maximized()) {
                                        float cur_w = std::max(1.0f, it->second->size().x);
                                        float ratio_x = m_caption_press_local_x / cur_w;
                                        it->second->restore_and_drag(ev.xmotion.x_root, ev.xmotion.y_root, ratio_x);
                                    } else {
                                        it->second->begin_wm_move_resize(ev.xmotion.x_root, ev.xmotion.y_root, 8);
                                    }
                                }
                                break;
                            }
                        }

                        if (m_event_callback) {
                            float inv_dpi = 1.0f;
                            if (auto it = m_windows_map.find(ev.xmotion.window); it != m_windows_map.end() && it->second && it->second->dpi_scale() > 0.0f) {
                                inv_dpi = 1.0f / it->second->dpi_scale();
                            }
                            uint32_t btn_mask = PointerButtons::kNone;
                            if (ev.xmotion.state & Button1Mask) btn_mask |= PointerButtons::kPrimary;
                            if (ev.xmotion.state & Button3Mask) btn_mask |= PointerButtons::kSecondary;
                            if (ev.xmotion.state & Button2Mask) btn_mask |= PointerButtons::kMiddle;
                            PlatformEvent pe;
                            pe.type = (btn_mask == PointerButtons::kNone)
                                    ? PlatformEventType::PointerHover
                                    : PlatformEventType::PointerMove;
                            pe.window_handle = reinterpret_cast<void*>(ev.xmotion.window);
                            pe.device_kind = PointerDeviceKind::Mouse;
                            pe.buttons = btn_mask;
                            pe.position = PointF{static_cast<float>(ev.xmotion.x) * inv_dpi, static_cast<float>(ev.xmotion.y) * inv_dpi};
                            pe.modifiers = x11_state_to_modifiers(ev.xmotion.state);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kLeaveNotify: {
                        if (m_event_callback && ev.xcrossing.mode == ktui_x11_proto::kNotifyNormal) {
                            PlatformEvent pe;
                            pe.type = PlatformEventType::PointerRemoved;
                            pe.window_handle = reinterpret_cast<void*>(ev.xcrossing.window);
                            pe.device_kind = PointerDeviceKind::Mouse;
                            pe.position = PointF{-1.0f, -1.0f};
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kButtonPress: {
                        if (m_event_callback) {
                            float inv_dpi = 1.0f;
                            LinuxWindow* target_win = nullptr;
                            if (auto it = m_windows_map.find(ev.xbutton.window); it != m_windows_map.end() && it->second) {
                                target_win = it->second;
                                if (target_win->dpi_scale() > 0.0f) {
                                    inv_dpi = 1.0f / target_win->dpi_scale();
                                }
                            }
                            // 滚轮事件映射 (Button 4/5 垂直, Button 6/7 水平)
                            if (ev.xbutton.button == 4 || ev.xbutton.button == 5 ||
                                ev.xbutton.button == 6 || ev.xbutton.button == 7) {
                                PlatformEvent pe;
                                pe.type = PlatformEventType::PointerScroll;
                                pe.window_handle = reinterpret_cast<void*>(ev.xbutton.window);
                                pe.position = PointF{static_cast<float>(ev.xbutton.x) * inv_dpi, static_cast<float>(ev.xbutton.y) * inv_dpi};
                                float delta_y = (ev.xbutton.button == 4) ? -36.0f : (ev.xbutton.button == 5) ? 36.0f : 0.0f;
                                float delta_x = (ev.xbutton.button == 6) ? -36.0f : (ev.xbutton.button == 7) ? 36.0f : 0.0f;
                                pe.delta = Vec2{delta_x, delta_y};
                                m_event_callback(pe);
                                break;
                            }

                            PointF local_pt{static_cast<float>(ev.xbutton.x) * inv_dpi, static_cast<float>(ev.xbutton.y) * inv_dpi};

                            // 无边框自定义标题栏与八向边缘拉伸命中测试
                            if (ev.xbutton.button == 1 && target_win && !target_win->is_decorated()) {
                                TitlebarHitTest ht = target_win->hit_test_titlebar(local_pt);
                                if (ht == TitlebarHitTest::Caption) {
                                    m_caption_drag_pending = true;
                                    m_caption_drag_win = ev.xbutton.window;
                                    m_caption_press_root_x = ev.xbutton.x_root;
                                    m_caption_press_root_y = ev.xbutton.y_root;
                                    m_caption_press_local_x = local_pt.x;
                                } else if (!target_win->is_maximized() && target_win->is_resizable()) {
                                    long dir = -1;
                                    switch (ht) {
                                        case TitlebarHitTest::BorderTopLeft:     dir = 0; break;
                                        case TitlebarHitTest::BorderTop:         dir = 1; break;
                                        case TitlebarHitTest::BorderTopRight:    dir = 2; break;
                                        case TitlebarHitTest::BorderRight:       dir = 3; break;
                                        case TitlebarHitTest::BorderBottomRight: dir = 4; break;
                                        case TitlebarHitTest::BorderBottom:      dir = 5; break;
                                        case TitlebarHitTest::BorderBottomLeft:  dir = 6; break;
                                        case TitlebarHitTest::BorderLeft:        dir = 7; break;
                                        default: break;
                                    }
                                    if (dir >= 0) {
                                        target_win->begin_wm_move_resize(ev.xbutton.x_root, ev.xbutton.y_root, dir);
                                        break;
                                    }
                                }
                            }

                            // 鼠标捕获 (对标 Windows SetCapture；标题栏待拖动时不抢占 Grab 以便双击与拖动都丝滑)
                            if (ev.xbutton.button == 1 && !m_caption_drag_pending) {
                                XGrabPointer(m_display, ev.xbutton.window, ktui_x11_proto::kTrue,
                                             ButtonReleaseMask | PointerMotionMask,
                                             ktui_x11_proto::kGrabModeAsync, ktui_x11_proto::kGrabModeAsync,
                                             ktui_x11_proto::kNone, ktui_x11_proto::kNone, ktui_x11_proto::kCurrentTime);
                            }

                            PlatformEvent pe;
                            pe.type = PlatformEventType::PointerDown;
                            pe.window_handle = reinterpret_cast<void*>(ev.xbutton.window);
                            pe.position = local_pt;
                            pe.button = (ev.xbutton.button == 1) ? PointerButton::Primary :
                                        (ev.xbutton.button == 3) ? PointerButton::Secondary : PointerButton::Auxiliary;
                            pe.buttons = PointerButtons::from_button(pe.button);
                            pe.modifiers = x11_state_to_modifiers(ev.xbutton.state);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kButtonRelease: {
                        // 忽略鼠标滚轮的 Release 事件
                        if (ev.xbutton.button >= 4 && ev.xbutton.button <= 7) {
                            break;
                        }
                        if (ev.xbutton.button == 1) {
                            m_caption_drag_pending = false;
                            XUngrabPointer(m_display, ktui_x11_proto::kCurrentTime);
                        }

                        if (m_event_callback) {
                            float inv_dpi = 1.0f;
                            if (auto it = m_windows_map.find(ev.xbutton.window); it != m_windows_map.end() && it->second && it->second->dpi_scale() > 0.0f) {
                                inv_dpi = 1.0f / it->second->dpi_scale();
                            }
                            PlatformEvent pe;
                            pe.type = PlatformEventType::PointerUp;
                            pe.window_handle = reinterpret_cast<void*>(ev.xbutton.window);
                            pe.position = PointF{static_cast<float>(ev.xbutton.x) * inv_dpi, static_cast<float>(ev.xbutton.y) * inv_dpi};
                            pe.button = (ev.xbutton.button == 1) ? PointerButton::Primary :
                                        (ev.xbutton.button == 3) ? PointerButton::Secondary : PointerButton::Auxiliary;
                            pe.buttons = PointerButtons::kNone;
                            pe.modifiers = x11_state_to_modifiers(ev.xbutton.state);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kFocusIn: {
                        auto it = m_windows_map.find(ev.xfocus.window);
                        if (it != m_windows_map.end() && it->second) {
                            it->second->notify_focus(true);
                            if (it->second->get_xic()) {
                                XSetICFocus(it->second->get_xic());
                            }
                        }
                        if (m_event_callback) {
                            PlatformEvent pe;
                            pe.type = PlatformEventType::WindowFocusGained;
                            pe.window_handle = reinterpret_cast<void*>(ev.xfocus.window);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kFocusOut: {
                        auto it = m_windows_map.find(ev.xfocus.window);
                        if (it != m_windows_map.end() && it->second) {
                            it->second->notify_focus(false);
                            if (it->second->get_xic()) {
                                XUnsetICFocus(it->second->get_xic());
                            }
                        }
                        if (m_event_callback) {
                            PlatformEvent pe;
                            pe.type = PlatformEventType::WindowFocusLost;
                            pe.window_handle = reinterpret_cast<void*>(ev.xfocus.window);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kKeyPress: {
                        if (m_event_callback) {
                            std::vector<char> buf(128);
                            KeySym sym = ktui_x11_proto::kNoSymbol;
                            int status = 0;
                            int count = 0;

                            XIC xic = nullptr;
                            auto it = m_windows_map.find(ev.xkey.window);
                            if (it != m_windows_map.end() && it->second) {
                                xic = it->second->get_xic();
                            }

                            if (xic) {
                                count = Xutf8LookupString(xic, &ev.xkey, buf.data(), buf.size(), &sym, &status);
                                if (status == XBufferOverflow && count > 0) {
                                    buf.resize(count);
                                    count = Xutf8LookupString(xic, &ev.xkey, buf.data(), buf.size(), &sym, &status);
                                }
                                if (status != XLookupChars && status != XLookupBoth) count = 0;
                                if (status == XLookupChars) sym = ktui_x11_proto::kNoSymbol;
                            } else {
                                count = XLookupString(&ev.xkey, buf.data(), buf.size(), &sym, nullptr);
                            }

                            const uint32_t evdev_code = (ev.xkey.keycode >= 8u) ? (ev.xkey.keycode - 8u) : 0u;
                            const PhysicalKeyboardKey phys = key_map::evdev_to_physical(evdev_code);
                            const LogicalKeyboardKey logi = key_map::xkb_keysym_to_logical(static_cast<uint32_t>(sym));
                            const KeyModifiers mods = x11_state_to_modifiers(ev.xkey.state);

                            // 1. 发送 KeyDown (或由 HardwareKeyboard 自动判重的 KeyRepeat)
                            PlatformEvent pe_down;
                            pe_down.type = PlatformEventType::KeyDown;
                            pe_down.window_handle = reinterpret_cast<void*>(ev.xkey.window);
                            pe_down.physical_key = phys;
                            pe_down.logical_key = logi;
                            pe_down.modifiers = mods;
                            m_event_callback(pe_down);

                            // 2. 发送 ImeCommit 事件 (TextInput 专有通道)
                            if (count > 0 && !mods.ctrl && !mods.alt) {
                                bool is_printable = false;
                                if (count == 1) {
                                    uint8_t ch = static_cast<uint8_t>(buf[0]);
                                    is_printable = (ch >= 32 && ch != 127);
                                } else if (count > 1) {
                                    is_printable = true; // 多字节 UTF-8 (汉字等)
                                }

                                if (is_printable) {
                                    PlatformEvent pe_commit;
                                    pe_commit.type = PlatformEventType::ImeCommit;
                                    pe_commit.window_handle = reinterpret_cast<void*>(ev.xkey.window);
                                    pe_commit.text.assign(buf.data(), count);
                                    pe_commit.modifiers = mods;
                                    m_event_callback(pe_commit);
                                }
                            }
                        }
                        break;
                    }
                    case ktui_x11_proto::kKeyRelease: {
                        // 过滤 X11 键盘长按产生的假 KeyRelease 事件 (Auto-repeat filter，使 HardwareKeyboard 将下次 KeyPress 转为 KeyRepeat)
                        if (XEventsQueued(m_display, ktui_x11_proto::kQueuedAfterReading)) {
                            XEvent next_ev;
                            XPeekEvent(m_display, &next_ev);
                            if (next_ev.type == ktui_x11_proto::kKeyPress &&
                                next_ev.xkey.window == ev.xkey.window &&
                                next_ev.xkey.keycode == ev.xkey.keycode &&
                                next_ev.xkey.time == ev.xkey.time) {
                                break;
                            }
                        }

                        if (m_event_callback) {
                            KeySym sym = XLookupKeysym(&ev.xkey, 0);
                            const uint32_t evdev_code = (ev.xkey.keycode >= 8u) ? (ev.xkey.keycode - 8u) : 0u;
                            PlatformEvent pe;
                            pe.type = PlatformEventType::KeyUp;
                            pe.window_handle = reinterpret_cast<void*>(ev.xkey.window);
                            pe.physical_key = key_map::evdev_to_physical(evdev_code);
                            pe.logical_key = key_map::xkb_keysym_to_logical(static_cast<uint32_t>(sym));
                            pe.modifiers = x11_state_to_modifiers(ev.xkey.state);
                            m_event_callback(pe);
                        }
                        break;
                    }
                    case ktui_x11_proto::kClientMessage: {
                        Atom wm_protocols = XInternAtom(m_display, "WM_PROTOCOLS", ktui_x11_proto::kFalse);
                        Atom wm_delete = XInternAtom(m_display, "WM_DELETE_WINDOW", ktui_x11_proto::kFalse);
                        if (ev.xclient.message_type == wm_protocols &&
                            static_cast<Atom>(ev.xclient.data.l[0]) == wm_delete) {
                            if (m_event_callback) {
                                PlatformEvent pe;
                                pe.type = PlatformEventType::WindowCloseRequested;
                                pe.window_handle = reinterpret_cast<void*>(ev.xclient.window);
                                m_event_callback(pe);
                            }
                        }
                        break;
                    }
                    case ktui_x11_proto::kSelectionRequest: {
                        // X11 系统剪贴板服务响应 (提供跨进程复制)
                        XSelectionRequestEvent* req = &ev.xselectionrequest;
                        XEvent reply{};
                        reply.xselection.type = ktui_x11_proto::kSelectionNotify;
                        reply.xselection.display = req->display;
                        reply.xselection.requestor = req->requestor;
                        reply.xselection.selection = req->selection;
                        reply.xselection.target = req->target;
                        reply.xselection.time = req->time;
                        reply.xselection.property = ktui_x11_proto::kNone;

                        Atom utf8_atom = XInternAtom(m_display, "UTF8_STRING", ktui_x11_proto::kFalse);
                        Atom targets_atom = XInternAtom(m_display, "TARGETS", ktui_x11_proto::kFalse);

                        if (req->property != ktui_x11_proto::kNone) {
                            if (req->target == targets_atom) {
                                Atom supported[] = { targets_atom, utf8_atom, XA_STRING };
                                XChangeProperty(m_display, req->requestor, req->property, XA_ATOM, 32,
                                                ktui_x11_proto::kPropModeReplace, reinterpret_cast<const unsigned char*>(supported), 3);
                                reply.xselection.property = req->property;
                            } else if (req->target == utf8_atom || req->target == XA_STRING) {
                                std::lock_guard<std::mutex> lock(m_clip_mutex);
                                XChangeProperty(m_display, req->requestor, req->property, req->target, 8,
                                                ktui_x11_proto::kPropModeReplace, reinterpret_cast<const unsigned char*>(m_clipboard.data()),
                                                static_cast<int>(m_clipboard.size()));
                                reply.xselection.property = req->property;
                            }
                        }
                        XSendEvent(m_display, req->requestor, ktui_x11_proto::kFalse, 0, &reply);
                        XFlush(m_display);
                        break;
                    }
                    case ktui_x11_proto::kDestroyNotify: {
                        m_windows_map.erase(ev.xdestroywindow.window);
                        break;
                    }
                }
            }
        }
#endif
    }

    // 0% CPU 极低功耗事件等待 (对标 Windows MsgWaitForMultipleObjects)
    void wait_events(uint32_t timeout_ms = 0) override {
        m_dispatcher.process_tasks();
        int timeout = (timeout_ms == 0) ? -1 : static_cast<int>(timeout_ms);
#if defined(KTUI_HAS_X11)
        if (m_display) {
            XFlush(m_display);
            if (XPending(m_display) == 0) {
                struct pollfd pfds[2]{};
                nfds_t nfds = 0;
                pfds[nfds].fd = ConnectionNumber(m_display);
                pfds[nfds].events = POLLIN;
                ++nfds;
                if (m_wake_pipe[0] >= 0) {
                    pfds[nfds].fd = m_wake_pipe[0];
                    pfds[nfds].events = POLLIN;
                    ++nfds;
                }
                poll(pfds, nfds, timeout);
                drain_wake_pipe();
            }
        } else if (m_wake_pipe[0] >= 0) {
            struct pollfd pfd{};
            pfd.fd = m_wake_pipe[0];
            pfd.events = POLLIN;
            poll(&pfd, 1, timeout);
            drain_wake_pipe();
        } else if (timeout_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(timeout_ms));
        }
#else
        if (m_wake_pipe[0] >= 0) {
            struct pollfd pfd{};
            pfd.fd = m_wake_pipe[0];
            pfd.events = POLLIN;
            poll(&pfd, 1, timeout);
            drain_wake_pipe();
        } else if (timeout_ms > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(timeout_ms));
        }
#endif
        poll_events();
    }

    void wake() override {
        if (m_wake_pipe[1] >= 0) {
            const uint8_t b = 1;
            ssize_t r = ::write(m_wake_pipe[1], &b, 1);
            (void)r;
        }
    }

    std::unique_ptr<IPlatformWindow> create_window(const WindowDesc& desc) override {
#if defined(KTUI_HAS_X11)
        auto win = std::make_unique<LinuxWindow>(desc, m_display, m_xim);
        if (win->get_xwindow() != 0) {
            ::Window xw = win->get_xwindow();
            m_windows_map[xw] = win.get();
            win->set_destroy_handler([this, xw]() {
                m_windows_map.erase(xw);
            });
        }
        return win;
#else
        return std::make_unique<LinuxWindow>(desc);
#endif
    }

    IPlatformDispatcher& get_dispatcher() override { return m_dispatcher; }
    IVSyncSource& get_vsync_source() override { return m_vsync; }
    IFontResolver& get_font_resolver() override { return m_font_resolver; }

    // X11 系统剪贴板读取 (对标 Windows GetClipboardData)
    std::string get_clipboard_text() const override {
#if defined(KTUI_HAS_X11)
        if (m_display && (!m_windows_map.empty() || m_clip_window != 0)) {
            Atom clip_atom = XInternAtom(m_display, "CLIPBOARD", ktui_x11_proto::kFalse);
            ::Window owner = XGetSelectionOwner(m_display, clip_atom);
            if (owner == ktui_x11_proto::kNone) {
                clip_atom = XA_PRIMARY;
                owner = XGetSelectionOwner(m_display, clip_atom);
            }
            if (owner != ktui_x11_proto::kNone) {
                // 如果是自身进程持有的剪贴板，直接快速返回
                if (owner == m_clip_window || m_windows_map.find(owner) != m_windows_map.end()) {
                    std::lock_guard<std::mutex> lock(m_clip_mutex);
                    return m_clipboard;
                }

                // 跨进程请求转换 UTF8_STRING
                ::Window req_win = (m_clip_window != 0) ? m_clip_window : m_windows_map.begin()->first;
                Atom utf8_atom = XInternAtom(m_display, "UTF8_STRING", ktui_x11_proto::kFalse);
                Atom prop_atom = XInternAtom(m_display, "KTUI_CLIP_RECV", ktui_x11_proto::kFalse);
                XConvertSelection(m_display, clip_atom, utf8_atom, prop_atom, req_win, ktui_x11_proto::kCurrentTime);
                XFlush(m_display);

                // 等待 SelectionNotify 回复 (超时 150ms 保护)
                auto t0 = std::chrono::steady_clock::now();
                while (std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count() < 150) {
                    XEvent ev;
                    if (XCheckTypedWindowEvent(m_display, req_win, ktui_x11_proto::kSelectionNotify, &ev)) {
                        if (ev.xselection.property != ktui_x11_proto::kNone) {
                            Atom actual_type;
                            int actual_format;
                            unsigned long nitems = 0, bytes_after = 0;
                            unsigned char* prop_data = nullptr;
                            if (XGetWindowProperty(m_display, req_win, prop_atom, 0, 1024 * 1024 / 4,
                                                   ktui_x11_proto::kTrue, ktui_x11_proto::kAnyPropertyType, &actual_type, &actual_format,
                                                   &nitems, &bytes_after, &prop_data) == ktui_x11_proto::kSuccess) {
                                if (prop_data) {
                                    std::string res(reinterpret_cast<char*>(prop_data), nitems);
                                    XFree(prop_data);
                                    return res;
                                }
                            }
                        }
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(2));
                }
            }
        }
#endif
        std::lock_guard<std::mutex> lock(m_clip_mutex);
        return m_clipboard;
    }

    // X11 系统剪贴板写入 (对标 Windows SetClipboardData)
    void set_clipboard_text(const std::string& utf8_text) override {
        {
            std::lock_guard<std::mutex> lock(m_clip_mutex);
            m_clipboard = utf8_text;
        }
#if defined(KTUI_HAS_X11)
        if (m_display) {
            Atom clip_atom = XInternAtom(m_display, "CLIPBOARD", ktui_x11_proto::kFalse);
            ::Window owner = (m_clip_window != 0) ? m_clip_window : 
                           (!m_windows_map.empty() ? m_windows_map.begin()->first : ktui_x11_proto::kNone);
            if (owner != ktui_x11_proto::kNone) {
                XSetSelectionOwner(m_display, clip_atom, owner, ktui_x11_proto::kCurrentTime);
                XSetSelectionOwner(m_display, XA_PRIMARY, owner, ktui_x11_proto::kCurrentTime);
                XFlush(m_display);
            }
        }
#endif
    }

    void set_event_callback(Fn<void(const PlatformEvent&)> callback) override {
        m_event_callback = std::move(callback);
    }

    void shutdown() override {
#if defined(KTUI_HAS_X11)
        if (m_clip_window != 0 && m_display) {
            XDestroyWindow(m_display, m_clip_window);
            m_clip_window = 0;
        }
        if (m_xim) {
            XCloseIM(m_xim);
            m_xim = nullptr;
        }
        if (m_display) {
            XCloseDisplay(m_display);
            m_display = nullptr;
        }
#endif
        for (int& fd : m_wake_pipe) {
            if (fd >= 0) {
                ::close(fd);
                fd = -1;
            }
        }
    }

private:
    void drain_wake_pipe() noexcept {
        if (m_wake_pipe[0] < 0) return;
        uint8_t buf[64];
        while (::read(m_wake_pipe[0], buf, sizeof(buf)) > 0) {}
    }

    LinuxDispatcher m_dispatcher;
    LinuxVSyncSource m_vsync;
    LinuxFontResolver m_font_resolver;
    int m_wake_pipe[2]{-1, -1};

#if defined(KTUI_HAS_X11)
    Display* m_display{nullptr};
    XIM m_xim{nullptr};
    ::Window m_clip_window{0};
    std::unordered_map<::Window, LinuxWindow*> m_windows_map;
    bool m_caption_drag_pending{false};
    ::Window m_caption_drag_win{0};
    int m_caption_press_root_x{0};
    int m_caption_press_root_y{0};
    float m_caption_press_local_x{0.0f};
#endif

    mutable std::mutex m_clip_mutex;
    std::string m_clipboard;
    Fn<void(const PlatformEvent&)> m_event_callback{nullptr};
};

} // namespace ktui

#if defined(KTUI_HAS_WAYLAND)
#include "wayland_backend.hpp"
#endif
#include <cstdlib>

namespace ktui {

std::unique_ptr<IPlatformBackend> create_linux_platform_backend() {
#if defined(KTUI_HAS_WAYLAND)
    const char* force_x11 = std::getenv("KTUI_FORCE_X11");
    const char* wl_display = std::getenv("WAYLAND_DISPLAY");
    if ((!force_x11 || force_x11[0] == '\0' || force_x11[0] == '0') &&
        wl_display && wl_display[0] != '\0') {
        if (auto wl = create_wayland_platform_backend()) {
            return wl;
        }
    }
#endif
    return std::make_unique<LinuxBackend>();
}

} // namespace ktui
