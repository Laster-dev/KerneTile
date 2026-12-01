#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/gesture_arena.hpp>
#include <ktui/event/pointer_router.hpp>
#include <ktui/event/touch_metrics.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的手势识别器体系 (GestureRecognizer + VelocityTracker)
// 取代所有 RenderBox::on_pointer_preview 与 gesture_capture_target 手写逻辑。
// ==============================================================================

class GestureRecognizer;

class GestureBindingContext {
public:
    PointerRouter pointer_router;
    GestureArenaManager gesture_arena;

    GestureBindingContext() = default;
    ~GestureBindingContext();

    void register_recognizer(GestureRecognizer* r) {
        if (!r) return;
        if (std::find(m_bound_recognizers.begin(), m_bound_recognizers.end(), r) == m_bound_recognizers.end()) {
            m_bound_recognizers.push_back(r);
        }
    }

    void unregister_recognizer(GestureRecognizer* r) noexcept {
        if (!r) return;
        m_bound_recognizers.erase(std::remove(m_bound_recognizers.begin(), m_bound_recognizers.end(), r),
                                    m_bound_recognizers.end());
    }

    void register_timer_recognizer(GestureRecognizer* r) {
        if (!r) return;
        if (std::find(m_timer_recognizers.begin(), m_timer_recognizers.end(), r) == m_timer_recognizers.end()) {
            m_timer_recognizers.push_back(r);
        }
    }

    void unregister_timer_recognizer(GestureRecognizer* r) noexcept {
        if (!r) return;
        m_timer_recognizers.erase(std::remove(m_timer_recognizers.begin(), m_timer_recognizers.end(), r),
                                  m_timer_recognizers.end());
    }

    [[nodiscard]] bool has_active_timers() const noexcept {
        return !m_timer_recognizers.empty();
    }

    void tick(std::chrono::steady_clock::time_point now);

private:
    std::vector<GestureRecognizer*> m_bound_recognizers;
    std::vector<GestureRecognizer*> m_timer_recognizers;
};

// 滑动速度估算器 (最近 100ms 采样窗口，线性加权估计 px/s)
class VelocityTracker {
public:
    struct Sample {
        uint64_t time_ms{0};
        PointF pos{0.0f, 0.0f};
    };

    void reset() noexcept {
        m_count = 0;
        m_head = 0;
    }

    void add_position(uint64_t timestamp_ms, PointF pos) noexcept {
        m_samples[m_head] = Sample{timestamp_ms, pos};
        m_head = (m_head + 1) % kCapacity;
        if (m_count < kCapacity) ++m_count;
    }

    [[nodiscard]] Vec2 estimate_velocity() const noexcept {
        if (m_count < 2) return Vec2{0.0f, 0.0f};
        const size_t newest_idx = (m_head + kCapacity - 1) % kCapacity;
        const Sample newest = m_samples[newest_idx];

        Sample oldest = newest;
        bool found = false;
        for (size_t i = 1; i < m_count; ++i) {
            const size_t idx = (m_head + kCapacity - 1 - i) % kCapacity;
            const Sample s = m_samples[idx];
            if (newest.time_ms >= s.time_ms && (newest.time_ms - s.time_ms) <= 100u) {
                oldest = s;
                found = true;
            }
        }
        if (!found) {
            const size_t prev_idx = (m_head + kCapacity - 2) % kCapacity;
            oldest = m_samples[prev_idx];
        }
        const uint64_t dt_ms = (newest.time_ms > oldest.time_ms) ? (newest.time_ms - oldest.time_ms) : 0u;
        if (dt_ms < 4u) return Vec2{0.0f, 0.0f};
        const float inv_s = 1000.0f / static_cast<float>(dt_ms);
        return Vec2{(newest.pos.x - oldest.pos.x) * inv_s, (newest.pos.y - oldest.pos.y) * inv_s};
    }

private:
    static constexpr size_t kCapacity = 20;
    std::array<Sample, kCapacity> m_samples{};
    size_t m_count{0};
    size_t m_head{0};
};

// 手势识别器抽象基类
class GestureRecognizer : public GestureArenaMember {
public:
    explicit GestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept : m_context(ctx) {
        if (m_context) m_context->register_recognizer(this);
    }
    ~GestureRecognizer() override {
        if (m_context) {
            m_context->unregister_timer_recognizer(this);
            m_context->gesture_arena.forget_member(this);
            m_context->unregister_recognizer(this);
        }
    }

    void detach_context_on_shutdown() noexcept {
        m_context = nullptr;
    }

    void bind_context(GestureBindingContext* ctx) noexcept {
        if (m_context != ctx) {
            dispose_routes();
            if (m_context) {
                m_context->unregister_timer_recognizer(this);
                m_context->gesture_arena.forget_member(this);
                m_context->unregister_recognizer(this);
            }
            m_context = ctx;
            if (m_context) {
                m_context->register_recognizer(this);
            }
        }
    }

    [[nodiscard]] GestureBindingContext* binding_context() const noexcept { return m_context; }

    Fn<bool(const PointerEvent&)> allow_pointer_predicate;

    virtual void add_pointer(const PointerEvent& event) {
        if (is_pointer_allowed(event) &&
            (!allow_pointer_predicate || allow_pointer_predicate(event))) {
            add_allowed_pointer(event);
        } else {
            handle_non_allowed_pointer(event);
        }
    }

    virtual void add_pointer_pan_zoom(const PointerPanZoomStartEvent& event) {
        (void)event;
    }

    // 定期驱动内部定时器 (例如 500ms 长按阈值)
    virtual void tick(std::chrono::steady_clock::time_point now) { (void)now; }

    virtual void dispose_routes() {}

protected:
    [[nodiscard]] virtual bool is_pointer_allowed(const PointerEvent& event) const {
        (void)event;
        return true;
    }
    virtual void add_allowed_pointer(const PointerEvent& event) = 0;
    virtual void handle_non_allowed_pointer(const PointerEvent& event) { (void)event; }

    GestureBindingContext* m_context{nullptr};
};

// 单指针流追踪识别器 (对齐 Flutter OneSequenceGestureRecognizer)
class OneSequenceGestureRecognizer : public GestureRecognizer {
public:
    using GestureRecognizer::GestureRecognizer;
    ~OneSequenceGestureRecognizer() override {
        stop_tracking_all_pointers();
    }

    void dispose_routes() override {
        stop_tracking_all_pointers();
    }

    void accept_gesture(uint32_t pointer) override {
        (void)pointer;
    }

    void reject_gesture(uint32_t pointer) override {
        stop_tracking_pointer(pointer);
    }

protected:
    virtual void handle_event(const PointerEvent& event) = 0;

    virtual void did_stop_tracking_last_pointer(uint32_t pointer) { (void)pointer; }

    void resolve(GestureDisposition disposition) {
        std::vector<GestureArenaEntry> entries;
        entries.reserve(m_entries.size());
        for (auto& kv : m_entries) {
            entries.push_back(kv.second);
        }
        m_entries.clear();
        for (auto& e : entries) {
            e.resolve(disposition);
        }
    }

    void resolve_pointer(uint32_t pointer, GestureDisposition disposition) {
        auto it = m_entries.find(pointer);
        if (it == m_entries.end()) return;
        GestureArenaEntry entry = it->second;
        m_entries.erase(it);
        entry.resolve(disposition);
    }

    void start_tracking_pointer(uint32_t pointer) {
        if (!m_context) return;
        if (m_tracked_routes.find(pointer) == m_tracked_routes.end()) {
            PointerRouter::RouteId rid = m_context->pointer_router.add_route(
                pointer, [this](const PointerEvent& ev) { handle_event(ev); });
            m_tracked_routes[pointer] = rid;
        }
        if (m_entries.find(pointer) == m_entries.end()) {
            m_entries[pointer] = m_context->gesture_arena.add(pointer, this);
        }
    }

    void stop_tracking_pointer(uint32_t pointer) {
        auto rit = m_tracked_routes.find(pointer);
        if (rit == m_tracked_routes.end()) return;
        const PointerRouter::RouteId rid = rit->second;
        m_tracked_routes.erase(rit);
        if (m_context) {
            m_context->pointer_router.remove_route(pointer, rid);
        }
        m_entries.erase(pointer);
        if (m_tracked_routes.empty()) {
            did_stop_tracking_last_pointer(pointer);
        }
    }

    void stop_tracking_all_pointers() {
        std::vector<uint32_t> ptrs;
        ptrs.reserve(m_tracked_routes.size());
        for (const auto& kv : m_tracked_routes) {
            ptrs.push_back(kv.first);
        }
        for (uint32_t ptr : ptrs) {
            stop_tracking_pointer(ptr);
        }
        m_entries.clear();
    }

    void stop_tracking_if_pointer_no_longer_down(const PointerEvent& event) {
        if (event.is_up() || event.is_cancel()) {
            stop_tracking_pointer(event.pointer);
        }
    }

    std::unordered_map<uint32_t, PointerRouter::RouteId> m_tracked_routes;
    std::unordered_map<uint32_t, GestureArenaEntry> m_entries;
};

// 主指针手势识别器 (封装 Slop 防抖距离、单指生命周期与超时控制)
class PrimaryPointerGestureRecognizer : public OneSequenceGestureRecognizer {
public:
    explicit PrimaryPointerGestureRecognizer(GestureBindingContext* ctx = nullptr,
                                             float pre_accept_slop_tolerance = touch::kTouchSlopPx) noexcept
        : OneSequenceGestureRecognizer(ctx), m_slop_tolerance(pre_accept_slop_tolerance) {}

protected:
    enum class GestureRecognizerState : uint8_t {
        Ready = 0,
        Possible = 1,
        Defunct = 2
    };

    virtual void handle_primary_pointer(const PointerEvent& event) = 0;

    virtual void did_exceed_deadline() {}

    void add_allowed_pointer(const PointerEvent& event) override {
        start_tracking_pointer(event.pointer);
        if (m_state == GestureRecognizerState::Ready) {
            m_state = GestureRecognizerState::Possible;
            m_primary_pointer = event.pointer;
            m_initial_position = event.position;
            m_initial_local_position = event.local_position;
            m_initial_device_kind = event.device_kind;
            m_initial_button = event.button;
            m_has_deadline = false;
        }
    }

    void handle_event(const PointerEvent& event) override {
        if (m_state == GestureRecognizerState::Ready || event.pointer != m_primary_pointer) {
            return;
        }
        if (m_state == GestureRecognizerState::Possible && (event.is_move() || event.is_up())) {
            const float dx = event.position.x - m_initial_position.x;
            const float dy = event.position.y - m_initial_position.y;
            const float tol = effective_slop_tolerance(event.device_kind);
            if (tol >= 0.0f && (dx * dx + dy * dy) > (tol * tol)) {
                resolve(GestureDisposition::Rejected);
                stop_tracking_pointer(m_primary_pointer);
                return;
            }
        }
        handle_primary_pointer(event);
        stop_tracking_if_pointer_no_longer_down(event);
    }

    void did_stop_tracking_last_pointer(uint32_t pointer) override {
        (void)pointer;
        m_state = GestureRecognizerState::Ready;
        stop_deadline();
    }

    void start_deadline(uint32_t ms) noexcept {
        m_has_deadline = true;
        m_deadline_tp = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        if (m_context) m_context->register_timer_recognizer(this);
    }

    void stop_deadline() noexcept {
        m_has_deadline = false;
        if (m_context) m_context->unregister_timer_recognizer(this);
    }

public:
    void tick(std::chrono::steady_clock::time_point now) override {
        if (m_has_deadline && m_state != GestureRecognizerState::Ready && now >= m_deadline_tp) {
            stop_deadline();
            did_exceed_deadline();
        }
    }

    void force_expire_deadline_for_test() {
        if (m_has_deadline && m_state != GestureRecognizerState::Ready) {
            stop_deadline();
            did_exceed_deadline();
        }
    }

    [[nodiscard]] bool has_active_deadline() const noexcept { return m_has_deadline; }

protected:
    [[nodiscard]] virtual float effective_slop_tolerance(PointerDeviceKind kind) const noexcept {
        if (m_slop_tolerance < 0.0f) return m_slop_tolerance;
        return (kind == PointerDeviceKind::Touch) ? m_slop_tolerance : std::min(m_slop_tolerance, 6.0f);
    }

    GestureRecognizerState m_state{GestureRecognizerState::Ready};
    uint32_t m_primary_pointer{0};
    PointF m_initial_position{0.0f, 0.0f};
    PointF m_initial_local_position{0.0f, 0.0f};
    PointerDeviceKind m_initial_device_kind{PointerDeviceKind::Mouse};
    PointerButton m_initial_button{PointerButton::None};
    float m_slop_tolerance{touch::kTouchSlopPx};
    bool m_has_deadline{false};
    std::chrono::steady_clock::time_point m_deadline_tp{};
};

// 点击手势识别器 (支持主左键/触控 Tap 与右键 SecondaryTap，进入 Arena 公平竞争)
class TapGestureRecognizer : public PrimaryPointerGestureRecognizer {
public:
    explicit TapGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : PrimaryPointerGestureRecognizer(ctx, touch::kTouchSlopPx) {}

    Fn<void(const PointerEvent&)> on_tap_down;
    Fn<void(const PointerEvent&)> on_tap_up;
    Fn<void(const PointerEvent&)> on_tap;
    Fn<void()> on_tap_cancel;
    Fn<void(const PointerEvent&)> on_secondary_tap_down;
    Fn<void(const PointerEvent&)> on_secondary_tap_up;
    Fn<void(const PointerEvent&)> on_secondary_tap;

    void accept_gesture(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::accept_gesture(pointer);
        if (pointer != m_primary_pointer) return;
        m_won_arena = true;
        check_up();
    }

    void reject_gesture(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::reject_gesture(pointer);
        if (pointer != m_primary_pointer) return;
        if (m_sent_tap_down && !m_won_arena) {
            fire_cancel();
        }
        reset_tap_state();
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        if (event.button == PointerButton::Primary) {
            return on_tap_down || on_tap_up || on_tap || on_tap_cancel;
        }
        if (event.button == PointerButton::Secondary) {
            return on_secondary_tap_down || on_secondary_tap_up || on_secondary_tap;
        }
        return false;
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (m_state != GestureRecognizerState::Ready) return;
        reset_tap_state();
        m_down_event = event;
        m_has_down = true;
        PrimaryPointerGestureRecognizer::add_allowed_pointer(event);
        if (!m_sent_tap_down) {
            m_sent_tap_down = true;
            if (event.button == PointerButton::Primary && on_tap_down) {
                on_tap_down(event);
            } else if (event.button == PointerButton::Secondary && on_secondary_tap_down) {
                on_secondary_tap_down(event);
            }
        }
    }

    void handle_primary_pointer(const PointerEvent& event) override {
        if (event.is_up()) {
            m_up_event = event;
            m_has_up = true;
            check_up();
        } else if (event.is_cancel()) {
            resolve(GestureDisposition::Rejected);
            if (m_sent_tap_down) {
                fire_cancel();
            }
            reset_tap_state();
        }
    }

    void did_stop_tracking_last_pointer(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::did_stop_tracking_last_pointer(pointer);
        if (m_sent_tap_down && !m_has_up && !m_won_arena) {
            fire_cancel();
        }
        reset_tap_state();
    }

private:
    void check_up() {
        if (!m_won_arena || !m_has_up) return;
        const PointerEvent up = m_up_event;
        const PointerButton btn = m_has_down ? m_down_event.button : up.button;
        reset_tap_state();
        if (btn == PointerButton::Primary) {
            if (on_tap_up) on_tap_up(up);
            if (on_tap) on_tap(up);
        } else if (btn == PointerButton::Secondary) {
            if (on_secondary_tap_up) on_secondary_tap_up(up);
            if (on_secondary_tap) on_secondary_tap(up);
        }
    }

    void fire_cancel() {
        if (on_tap_cancel && (!m_has_down || m_down_event.button == PointerButton::Primary)) {
            on_tap_cancel();
        }
    }

    void reset_tap_state() noexcept {
        m_has_down = false;
        m_has_up = false;
        m_sent_tap_down = false;
        m_won_arena = false;
    }

    PointerEvent m_down_event{};
    PointerEvent m_up_event{};
    bool m_has_down{false};
    bool m_has_up{false};
    bool m_sent_tap_down{false};
    bool m_won_arena{false};
};

// 长按手势识别器 (500ms 触控/按住阈值，超越滚动 Slop 前自动放弃)
class LongPressGestureRecognizer : public PrimaryPointerGestureRecognizer {
public:
    explicit LongPressGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : PrimaryPointerGestureRecognizer(ctx, touch::kTouchSlopPx) {}

    Fn<void(const PointerEvent&)> on_long_press_start;
    Fn<void(const PointerEvent&)> on_long_press_move_update;
    Fn<void(const PointerEvent&)> on_long_press_end;
    Fn<void()> on_long_press;
    bool touch_only{false};

    void accept_gesture(uint32_t pointer) override {
        if (pointer != m_primary_pointer) return;
        m_long_press_accepted = true;
        if (!m_started && m_deadline_elapsed) {
            start_long_press();
        }
    }

    void reject_gesture(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::reject_gesture(pointer);
        if (pointer == m_primary_pointer) {
            stop_deadline();
            m_deadline_elapsed = false;
            m_long_press_accepted = false;
            m_started = false;
        }
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        if (touch_only && event.device_kind != PointerDeviceKind::Touch) return false;
        return event.button == PointerButton::Primary &&
               (on_long_press || on_long_press_start || on_long_press_move_update || on_long_press_end);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        PrimaryPointerGestureRecognizer::add_allowed_pointer(event);
        m_initial_event = event;
        m_started = false;
        m_deadline_elapsed = false;
        m_long_press_accepted = false;
        start_deadline(static_cast<uint32_t>(touch::kLongPressSec * 1000.0f));
    }

    void did_exceed_deadline() override {
        m_deadline_elapsed = true;
        resolve(GestureDisposition::Accepted);
        if (m_long_press_accepted && !m_started) {
            start_long_press();
        }
    }

    void handle_primary_pointer(const PointerEvent& event) override {
        if (event.is_move()) {
            if (m_started && on_long_press_move_update) {
                on_long_press_move_update(event);
            }
        } else if (event.is_up()) {
            stop_deadline();
            if (m_started) {
                if (on_long_press_end) on_long_press_end(event);
            } else {
                resolve(GestureDisposition::Rejected);
            }
            m_started = false;
        } else if (event.is_cancel()) {
            stop_deadline();
            resolve(GestureDisposition::Rejected);
            m_started = false;
        }
    }

private:
    void start_long_press() {
        m_started = true;
        if (on_long_press_start) on_long_press_start(m_initial_event);
        if (on_long_press) on_long_press();
    }

    PointerEvent m_initial_event{};
    bool m_deadline_elapsed{false};
    bool m_long_press_accepted{false};
    bool m_started{false};
};

// 拖拽手势详情
struct DragStartDetails {
    PointF global_position{0.0f, 0.0f};
    PointF local_position{0.0f, 0.0f};
    PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
    uint64_t timestamp_ms{0};
};

struct DragUpdateDetails {
    PointF global_position{0.0f, 0.0f};
    PointF local_position{0.0f, 0.0f};
    Vec2 delta{0.0f, 0.0f};
    float primary_delta{0.0f};
    PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
    uint64_t timestamp_ms{0};
};

struct DragEndDetails {
    Vec2 velocity{0.0f, 0.0f};
    float primary_velocity{0.0f};
    PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
};

enum class DragAxis : uint8_t {
    Vertical = 0,
    Horizontal = 1,
    Free = 2
};

// 拖拽手势识别器基类 (对齐 Flutter Vertical/Horizontal/PanGestureRecognizer + VelocityTracker)
class DragGestureRecognizer : public OneSequenceGestureRecognizer {
public:
    explicit DragGestureRecognizer(DragAxis axis, GestureBindingContext* ctx = nullptr) noexcept
        : OneSequenceGestureRecognizer(ctx), m_axis(axis) {}

    Fn<void(const DragStartDetails&)> on_start;
    Fn<void(const DragUpdateDetails&)> on_update;
    Fn<void(const DragEndDetails&)> on_end;
    Fn<void()> on_cancel;

    // 当组件已在惯性滑动中等情况、希望 Down 即刻宣告获胜时置 true
    Fn<bool(const PointerEvent&)> should_eager_accept_on_down;
    // 允许调用方按输入位置/设备决定是否接管（例如 ScrollView 仅接管触控或滚动条区）
    Fn<bool(const PointerEvent&)> allow_pointer_predicate;
    bool touch_only{false};
    float slop_override{-1.0f};

    void accept_gesture(uint32_t pointer) override {
        if (!m_active || pointer != m_active_pointer) return;
        if (m_drag_state != DragState::Accepted) {
            m_drag_state = DragState::Accepted;
            DragStartDetails details{m_initial_global, m_initial_local, m_device_kind, m_last_ts};
            if (on_start) on_start(details);
        }
    }

    void reject_gesture(uint32_t pointer) override {
        OneSequenceGestureRecognizer::reject_gesture(pointer);
        if (m_active && pointer == m_active_pointer) {
            if (m_drag_state == DragState::Accepted && on_cancel) {
                on_cancel();
            }
            reset_drag();
        }
    }

protected:
    enum class DragState : uint8_t {
        Ready = 0,
        Possible = 1,
        Accepted = 2
    };

    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        if (touch_only && event.device_kind != PointerDeviceKind::Touch) return false;
        if (event.button != PointerButton::Primary) return false;
        if (allow_pointer_predicate && !allow_pointer_predicate(event)) return false;
        return on_start || on_update || on_end || on_cancel;
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (m_active) return; // 单指拖拽序列，已有主手指则不干扰
        start_tracking_pointer(event.pointer);
        m_active = true;
        m_active_pointer = event.pointer;
        m_drag_state = DragState::Possible;
        m_initial_global = event.position;
        m_initial_local = event.local_position;
        m_last_global = event.position;
        m_last_local = event.local_position;
        m_pending_drag_offset = Vec2{0.0f, 0.0f};
        m_device_kind = event.device_kind;
        m_last_ts = event.timestamp_ms;
        m_velocity.reset();
        m_velocity.add_position(event.timestamp_ms, event.position);

        if (should_eager_accept_on_down && should_eager_accept_on_down(event)) {
            resolve_pointer(event.pointer, GestureDisposition::Accepted);
        }
    }

    void handle_event(const PointerEvent& event) override {
        if (!m_active || event.pointer != m_active_pointer) return;
        m_last_ts = event.timestamp_ms;

        if (event.is_move()) {
            m_velocity.add_position(event.timestamp_ms, event.position);
            const Vec2 step_delta = event.position - m_last_global;
            m_last_global = event.position;
            m_last_local = event.local_position;

            Vec2 dispatch_delta = step_delta;
            if (m_drag_state == DragState::Possible) {
                m_pending_drag_offset = m_pending_drag_offset + step_delta;
                const float total_dx = event.position.x - m_initial_global.x;
                const float total_dy = event.position.y - m_initial_global.y;
                const float slop = effective_slop(event.device_kind);
                const float abs_x = std::abs(total_dx);
                const float abs_y = std::abs(total_dy);

                if (m_axis == DragAxis::Vertical) {
                    if (abs_y > slop && abs_y > abs_x * touch::kAxisLockRatio) {
                        resolve_pointer(event.pointer, GestureDisposition::Accepted);
                    } else if (abs_x > slop && abs_x > abs_y * touch::kAxisLockRatio) {
                        resolve_pointer(event.pointer, GestureDisposition::Rejected);
                        return;
                    }
                } else if (m_axis == DragAxis::Horizontal) {
                    if (abs_x > slop && abs_x > abs_y * touch::kAxisLockRatio) {
                        resolve_pointer(event.pointer, GestureDisposition::Accepted);
                    } else if (abs_y > slop && abs_y > abs_x * touch::kAxisLockRatio) {
                        resolve_pointer(event.pointer, GestureDisposition::Rejected);
                        return;
                    }
                } else {
                    if ((total_dx * total_dx + total_dy * total_dy) > (slop * slop)) {
                        resolve_pointer(event.pointer, GestureDisposition::Accepted);
                    }
                }

                if (m_drag_state == DragState::Accepted) {
                    dispatch_delta = m_pending_drag_offset;
                    m_pending_drag_offset = Vec2{0.0f, 0.0f};
                }
            }

            if (m_drag_state == DragState::Accepted && on_update) {
                DragUpdateDetails upd;
                upd.global_position = event.position;
                upd.local_position = event.local_position;
                upd.delta = dispatch_delta;
                upd.primary_delta = (m_axis == DragAxis::Vertical) ? dispatch_delta.y
                                  : ((m_axis == DragAxis::Horizontal) ? dispatch_delta.x : 0.0f);
                upd.device_kind = event.device_kind;
                upd.timestamp_ms = event.timestamp_ms;
                on_update(upd);
            }
        } else if (event.is_up()) {
            const Vec2 vel = m_velocity.estimate_velocity();
            const bool accepted = (m_drag_state == DragState::Accepted);
            const PointerDeviceKind dk = m_device_kind;
            if (!accepted) {
                resolve_pointer(event.pointer, GestureDisposition::Rejected);
            }
            stop_tracking_pointer(event.pointer);
            reset_drag();
            if (accepted && on_end) {
                DragEndDetails end_d;
                end_d.velocity = vel;
                end_d.primary_velocity = (m_axis == DragAxis::Vertical) ? vel.y
                                       : ((m_axis == DragAxis::Horizontal) ? vel.x : 0.0f);
                end_d.device_kind = dk;
                on_end(end_d);
            }
        } else if (event.is_cancel()) {
            const bool accepted = (m_drag_state == DragState::Accepted);
            resolve_pointer(event.pointer, GestureDisposition::Rejected);
            stop_tracking_pointer(event.pointer);
            reset_drag();
            if (accepted && on_cancel) {
                on_cancel();
            }
        }
    }

private:
    [[nodiscard]] float effective_slop(PointerDeviceKind kind) const noexcept {
        if (slop_override >= 0.0f) return slop_override;
        return (kind == PointerDeviceKind::Touch) ? touch::kTouchSlopPx : 4.0f;
    }

    void reset_drag() noexcept {
        m_active = false;
        m_active_pointer = 0;
        m_drag_state = DragState::Ready;
        m_pending_drag_offset = Vec2{0.0f, 0.0f};
        m_velocity.reset();
    }

    DragAxis m_axis;
    bool m_active{false};
    uint32_t m_active_pointer{0};
    DragState m_drag_state{DragState::Ready};
    PointF m_initial_global{0.0f, 0.0f};
    PointF m_initial_local{0.0f, 0.0f};
    PointF m_last_global{0.0f, 0.0f};
    PointF m_last_local{0.0f, 0.0f};
    Vec2 m_pending_drag_offset{0.0f, 0.0f};
    PointerDeviceKind m_device_kind{PointerDeviceKind::Mouse};
    uint64_t m_last_ts{0};
    VelocityTracker m_velocity;
};

class VerticalDragGestureRecognizer : public DragGestureRecognizer {
public:
    explicit VerticalDragGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : DragGestureRecognizer(DragAxis::Vertical, ctx) {}
};

class HorizontalDragGestureRecognizer : public DragGestureRecognizer {
public:
    explicit HorizontalDragGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : DragGestureRecognizer(DragAxis::Horizontal, ctx) {}
};

class PanGestureRecognizer : public DragGestureRecognizer {
public:
    explicit PanGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : DragGestureRecognizer(DragAxis::Free, ctx) {}
};

// 多指捏合缩放 / 旋转识别器 (对齐 Flutter ScaleGestureRecognizer，同时兼容多点触控与触控板 PanZoom)
struct ScaleStartDetails {
    PointF focal_point{0.0f, 0.0f};
    PointF local_focal_point{0.0f, 0.0f};
    uint32_t pointer_count{0};
};

struct ScaleUpdateDetails {
    PointF focal_point{0.0f, 0.0f};
    PointF local_focal_point{0.0f, 0.0f};
    Vec2 focal_point_delta{0.0f, 0.0f};
    float scale{1.0f};
    float rotation{0.0f};
    uint32_t pointer_count{0};
};

struct ScaleEndDetails {
    Vec2 velocity{0.0f, 0.0f};
    uint32_t pointer_count{0};
};

class ScaleGestureRecognizer : public OneSequenceGestureRecognizer {
public:
    explicit ScaleGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : OneSequenceGestureRecognizer(ctx) {}

    Fn<void(const ScaleStartDetails&)> on_start;
    Fn<void(const ScaleUpdateDetails&)> on_update;
    Fn<void(const ScaleEndDetails&)> on_end;

    void add_pointer_pan_zoom(const PointerPanZoomStartEvent& event) override {
        if (!on_start && !on_update && !on_end) return;
        start_tracking_pointer(event.pointer);
        m_pan_zoom_active = true;
        m_pan_zoom_pointer = event.pointer;
        m_last_focal = event.position;
        if (on_start) {
            on_start(ScaleStartDetails{event.position, event.local_position, 2u});
        }
        resolve_pointer(event.pointer, GestureDisposition::Accepted);
    }

    void accept_gesture(uint32_t pointer) override {
        if (m_pan_zoom_active && pointer == m_pan_zoom_pointer) return;
        if (!m_started && !m_pointers.empty()) {
            m_started = true;
            if (on_start) {
                on_start(ScaleStartDetails{compute_focal(), compute_local_focal(),
                                           static_cast<uint32_t>(m_pointers.size())});
            }
        }
    }

    void reject_gesture(uint32_t pointer) override {
        OneSequenceGestureRecognizer::reject_gesture(pointer);
        m_pointers.erase(pointer);
        if (m_pan_zoom_active && pointer == m_pan_zoom_pointer) {
            m_pan_zoom_active = false;
        }
        if (m_pointers.empty()) {
            m_started = false;
        }
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        return (event.button == PointerButton::Primary || event.device_kind == PointerDeviceKind::Touch) &&
               (on_start || on_update || on_end);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        start_tracking_pointer(event.pointer);
        m_pointers[event.pointer] = PtrState{event.position, event.local_position};
        if (m_pointers.size() == 1) {
            m_initial_focal = event.position;
            m_last_focal = event.position;
            m_initial_span = 0.0f;
            m_initial_angle = 0.0f;
            m_started = false;
        } else {
            reconfigure_multi_pointer();
            for (const auto& kv : m_pointers) {
                resolve_pointer(kv.first, GestureDisposition::Accepted);
            }
        }
    }

    void handle_event(const PointerEvent& event) override {
        if (m_pan_zoom_active && event.pointer == m_pan_zoom_pointer) {
            if (event.is_pan_zoom_update()) {
                if (on_update) {
                    on_update(ScaleUpdateDetails{
                        event.position, event.local_position, event.pan_delta,
                        event.scale, event.rotation, 2u});
                }
            } else if (event.is_pan_zoom_end() || event.is_cancel()) {
                m_pan_zoom_active = false;
                stop_tracking_pointer(event.pointer);
                if (on_end) {
                    on_end(ScaleEndDetails{Vec2{0.0f, 0.0f}, 0u});
                }
            }
            return;
        }

        auto it = m_pointers.find(event.pointer);
        if (it == m_pointers.end()) return;

        if (event.is_move()) {
            it->second = PtrState{event.position, event.local_position};
            const PointF focal = compute_focal();
            const Vec2 delta = focal - m_last_focal;
            const float span = compute_span(focal);
            const float angle = compute_angle();
            if (!m_started) {
                const float move_dist = std::hypot(focal.x - m_initial_focal.x, focal.y - m_initial_focal.y);
                if (m_pointers.size() >= 2 || move_dist > touch::kTouchSlopPx) {
                    for (const auto& kv : m_pointers) {
                        resolve_pointer(kv.first, GestureDisposition::Accepted);
                    }
                }
            }
            if (m_started && on_update) {
                const float sc = (m_initial_span > 1.0f) ? (span / m_initial_span) : 1.0f;
                const float rot = (m_pointers.size() >= 2) ? (angle - m_initial_angle) : 0.0f;
                on_update(ScaleUpdateDetails{focal, compute_local_focal(), delta, sc, rot,
                                             static_cast<uint32_t>(m_pointers.size())});
            }
            m_last_focal = focal;
        } else if (event.is_up() || event.is_cancel()) {
            m_pointers.erase(it);
            stop_tracking_pointer(event.pointer);
            if (m_pointers.empty()) {
                const bool was_started = m_started;
                m_started = false;
                if (was_started && on_end) {
                    on_end(ScaleEndDetails{Vec2{0.0f, 0.0f}, 0u});
                }
            } else {
                reconfigure_multi_pointer();
            }
        }
    }

private:
    struct PtrState {
        PointF global{0.0f, 0.0f};
        PointF local{0.0f, 0.0f};
    };

    [[nodiscard]] PointF compute_focal() const noexcept {
        if (m_pointers.empty()) return {};
        Vec2 sum{0.0f, 0.0f};
        for (const auto& kv : m_pointers) sum = sum + kv.second.global;
        const float inv = 1.0f / static_cast<float>(m_pointers.size());
        return sum * inv;
    }

    [[nodiscard]] PointF compute_local_focal() const noexcept {
        if (m_pointers.empty()) return {};
        Vec2 sum{0.0f, 0.0f};
        for (const auto& kv : m_pointers) sum = sum + kv.second.local;
        const float inv = 1.0f / static_cast<float>(m_pointers.size());
        return sum * inv;
    }

    [[nodiscard]] float compute_span(PointF focal) const noexcept {
        if (m_pointers.size() < 2) return 0.0f;
        float sum = 0.0f;
        for (const auto& kv : m_pointers) {
            sum += std::hypot(kv.second.global.x - focal.x, kv.second.global.y - focal.y);
        }
        return (sum * 2.0f) / static_cast<float>(m_pointers.size());
    }

    [[nodiscard]] float compute_angle() const noexcept {
        if (m_pointers.size() < 2) return 0.0f;
        auto it = m_pointers.begin();
        const PointF p0 = it->second.global;
        ++it;
        const PointF p1 = it->second.global;
        return std::atan2(p1.y - p0.y, p1.x - p0.x);
    }

    void reconfigure_multi_pointer() noexcept {
        m_initial_focal = compute_focal();
        m_last_focal = m_initial_focal;
        m_initial_span = compute_span(m_initial_focal);
        m_initial_angle = compute_angle();
    }

    std::unordered_map<uint32_t, PtrState> m_pointers;
    PointF m_initial_focal{0.0f, 0.0f};
    PointF m_last_focal{0.0f, 0.0f};
    float m_initial_span{0.0f};
    float m_initial_angle{0.0f};
    bool m_started{false};
    bool m_pan_zoom_active{false};
    uint32_t m_pan_zoom_pointer{0};
};

inline GestureBindingContext::~GestureBindingContext() {
    auto snapshot = m_bound_recognizers;
    m_bound_recognizers.clear();
    m_timer_recognizers.clear();
    for (GestureRecognizer* r : snapshot) {
        if (r) r->detach_context_on_shutdown();
    }
}

inline void GestureBindingContext::tick(std::chrono::steady_clock::time_point now) {
    if (m_timer_recognizers.empty()) return;
    std::vector<GestureRecognizer*> snapshot = m_timer_recognizers;
    for (GestureRecognizer* r : snapshot) {
        if (std::find(m_timer_recognizers.begin(), m_timer_recognizers.end(), r) != m_timer_recognizers.end()) {
            r->tick(now);
        }
    }
}

} // namespace ktui
