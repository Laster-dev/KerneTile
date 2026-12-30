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
#include <memory>
#include <optional>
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

    [[nodiscard]] bool is_bound(const GestureRecognizer* r) const noexcept {
        return std::find(m_bound_recognizers.begin(), m_bound_recognizers.end(), r) != m_bound_recognizers.end();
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
        if (m_alive) *m_alive = false;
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
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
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

    void start_tracking_pointer(uint32_t pointer,
                                std::optional<PointF> local_origin = std::nullopt) {
        if (!m_context) return;
        if (m_tracked_routes.find(pointer) == m_tracked_routes.end()) {
            PointerRouter::RouteId rid = m_context->pointer_router.add_route(
                pointer, [this](const PointerEvent& ev) { handle_event(ev); }, local_origin);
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
        Defunct = 2,
        Accepted = 3
    };

    virtual void handle_primary_pointer(const PointerEvent& event) = 0;

    virtual void did_exceed_deadline() {}

    void add_allowed_pointer(const PointerEvent& event) override {
        start_tracking_pointer(event.pointer, event.position - event.local_position);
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
                auto alive = m_alive;
                resolve(GestureDisposition::Rejected);
                if (!*alive) return;
                stop_tracking_pointer(m_primary_pointer);
                return;
            }
        }
        auto alive = m_alive;
        handle_primary_pointer(event);
        if (!*alive) return;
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
        if (!m_has_down || pointer != m_tap_pointer) return;
        m_won_arena = true;
        check_up();
    }

    void reject_gesture(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::reject_gesture(pointer);
        if (!m_has_down || pointer != m_tap_pointer) return;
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
        m_tap_pointer = event.pointer;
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
            auto alive = m_alive;
            resolve(GestureDisposition::Rejected);
            if (!*alive) return;
            if (m_sent_tap_down) {
                fire_cancel();
                if (!*alive) return;
            }
            reset_tap_state();
        }
    }

    void did_stop_tracking_last_pointer(uint32_t pointer) override {
        PrimaryPointerGestureRecognizer::did_stop_tracking_last_pointer(pointer);
        if (m_has_up && !m_won_arena) {
            // 保留 Up 快照等待随后的 GestureArena::sweep() 裁决
            return;
        }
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
        auto alive = m_alive;
        if (btn == PointerButton::Primary) {
            if (on_tap_up) on_tap_up(up);
            if (!*alive) return;
            if (on_tap) on_tap(up);
        } else if (btn == PointerButton::Secondary) {
            if (on_secondary_tap_up) on_secondary_tap_up(up);
            if (!*alive) return;
            if (on_secondary_tap) on_secondary_tap(up);
        }
    }

    void fire_cancel() {
        if (on_tap_cancel && (!m_has_down || m_down_event.button == PointerButton::Primary)) {
            on_tap_cancel();
        }
    }

    void reset_tap_state() noexcept {
        m_tap_pointer = 0;
        m_has_down = false;
        m_has_up = false;
        m_sent_tap_down = false;
        m_won_arena = false;
    }

    uint32_t m_tap_pointer{0};
    PointerEvent m_down_event{};
    PointerEvent m_up_event{};
    bool m_has_down{false};
    bool m_has_up{false};
    bool m_sent_tap_down{false};
    bool m_won_arena{false};
};

// 长按移动更新详情 (对齐 Flutter LongPressMoveUpdateDetails)
struct LongPressMoveUpdateDetails {
    PointF global_position{0.0f, 0.0f};
    PointF local_position{0.0f, 0.0f};
    Vec2 offset_from_origin{0.0f, 0.0f};
    Vec2 local_offset_from_origin{0.0f, 0.0f};
};

// 长按手势识别器 (500ms 触控/按住阈值，超越滚动 Slop 前自动放弃)
class LongPressGestureRecognizer : public PrimaryPointerGestureRecognizer {
public:
    explicit LongPressGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : PrimaryPointerGestureRecognizer(ctx, touch::kTouchSlopPx) {}

    Fn<void(const PointerEvent&)> on_long_press_start;
    Fn<void(const PointerEvent&)> on_long_press_move_update;
    Fn<void(const LongPressMoveUpdateDetails&)> on_long_press_move_details;
    Fn<void(const PointerEvent&)> on_long_press_end;
    Fn<void()> on_long_press_up;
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
               (on_long_press || on_long_press_start || on_long_press_move_update ||
                on_long_press_move_details || on_long_press_end || on_long_press_up);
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
            if (m_started) {
                if (on_long_press_move_update) on_long_press_move_update(event);
                if (on_long_press_move_details) {
                    LongPressMoveUpdateDetails details;
                    details.global_position = event.position;
                    details.local_position = event.local_position;
                    details.offset_from_origin = event.position - m_initial_event.position;
                    details.local_offset_from_origin = event.local_position - m_initial_event.local_position;
                    on_long_press_move_details(details);
                }
            }
        } else if (event.is_up()) {
            stop_deadline();
            if (m_started) {
                if (on_long_press_end) on_long_press_end(event);
                if (on_long_press_up) on_long_press_up();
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
        m_state = GestureRecognizerState::Accepted;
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
        start_tracking_pointer(event.pointer, event.position - event.local_position);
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

                auto alive = m_alive;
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
                if (alive && !*alive) return;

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
            auto alive = m_alive;
            if (!accepted) {
                resolve_pointer(event.pointer, GestureDisposition::Rejected);
                if (!*alive) return;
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
            auto alive = m_alive;
            resolve_pointer(event.pointer, GestureDisposition::Rejected);
            if (!*alive) return;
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
        start_tracking_pointer(event.pointer, event.position - event.local_position);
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
        start_tracking_pointer(event.pointer, event.position - event.local_position);
        m_pointers[event.pointer] = PtrState{event.position, event.local_position};
        if (m_pointers.size() == 1) {
            m_initial_focal = event.position;
            m_last_focal = event.position;
            m_initial_span = 0.0f;
            m_initial_angle = 0.0f;
            m_started = false;
        } else {
            reconfigure_multi_pointer();
            auto alive = m_alive;
            std::vector<uint32_t> ptrs;
            ptrs.reserve(m_pointers.size());
            for (const auto& kv : m_pointers) ptrs.push_back(kv.first);
            for (uint32_t ptr : ptrs) {
                resolve_pointer(ptr, GestureDisposition::Accepted);
                if (alive && !*alive) return;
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
                    auto alive = m_alive;
                    std::vector<uint32_t> ptrs;
                    ptrs.reserve(m_pointers.size());
                    for (const auto& kv : m_pointers) ptrs.push_back(kv.first);
                    for (uint32_t ptr : ptrs) {
                        resolve_pointer(ptr, GestureDisposition::Accepted);
                        if (alive && !*alive) return;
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

// ==============================================================================
// 双击手势识别器 (对齐 Flutter DoubleTapGestureRecognizer)
// ==============================================================================
class DoubleTapGestureRecognizer : public GestureRecognizer {
public:
    static constexpr uint32_t kDoubleTapTimeoutMs = 300;
    static constexpr float kDoubleTapSlopPx = 100.0f;
    static constexpr float kTouchSlopPx = 18.0f;

    explicit DoubleTapGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : GestureRecognizer(ctx) {}

    ~DoubleTapGestureRecognizer() override {
        dispose_routes();
    }

    Fn<void(const PointerEvent&)> on_double_tap_down;
    Fn<void(const PointerEvent&)> on_double_tap;
    Fn<void()> on_double_tap_cancel;

    void dispose_routes() override {
        stop_timer();
        clear_trackers();
    }

    void accept_gesture(uint32_t pointer) override {
        (void)pointer;
    }

    void reject_gesture(uint32_t pointer) override {
        auto it = m_trackers.find(pointer);
        if (it == m_trackers.end()) return;
        const bool is_second = m_has_first_tap && (pointer == m_second_pointer);
        remove_tracker(pointer);
        if (m_has_first_tap && pointer == m_first_pointer) {
            stop_timer();
            m_has_first_tap = false;
        }
        if (is_second) {
            if (m_sent_down && on_double_tap_cancel) on_double_tap_cancel();
            reset_state();
        }
    }

    void tick(std::chrono::steady_clock::time_point now) override {
        if (!m_timer_active) return;
        if (now >= m_deadline) {
            m_timer_active = false;
            if (m_context) m_context->unregister_timer_recognizer(this);
            // 第一下等待超时：主动释放竞技场 hold 并让出，使互斥的 TapGestureRecognizer 立即触发单击
            if (m_has_first_tap) {
                auto alive = m_alive;
                const uint32_t fp = m_first_pointer;
                resolve_tracker(fp, GestureDisposition::Rejected);
                if (alive && !*alive) return;
                remove_tracker(fp);
                if (m_context) m_context->gesture_arena.release(fp);
            }
            reset_state();
        }
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        return event.button == PointerButton::Primary &&
               (on_double_tap || on_double_tap_down || on_double_tap_cancel);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (!m_context) return;
        if (m_has_first_tap) {
            const float dist = std::hypot(event.position.x - m_first_pos.x,
                                          event.position.y - m_first_pos.y);
            if (dist > kDoubleTapSlopPx) {
                const uint32_t fp = m_first_pointer;
                stop_timer();
                resolve_tracker(fp, GestureDisposition::Rejected);
                remove_tracker(fp);
                if (m_context) m_context->gesture_arena.release(fp);
                reset_state();
            }
        }

        if (!m_has_first_tap) {
            register_tracker(event);
            m_has_first_tap = true;
            m_first_up = false;
            m_first_pointer = event.pointer;
            m_first_pos = event.position;
            start_timer();
        } else if (m_first_up && !m_has_second_tap) {
            register_tracker(event);
            m_has_second_tap = true;
            m_second_pointer = event.pointer;
            m_second_down_pos = event.position;
            m_sent_down = true;
            if (on_double_tap_down) on_double_tap_down(event);
        }
    }

private:
    struct TapEntry {
        PointerRouter::RouteId route_id{0};
        GestureArenaEntry arena_entry{};
        PointF initial_pos{0.0f, 0.0f};
    };

    void register_tracker(const PointerEvent& ev) {
        if (!m_context) return;
        const std::optional<PointF> origin = ev.position - ev.local_position;
        const PointerRouter::RouteId rid = m_context->pointer_router.add_route(
            ev.pointer,
            [this](const PointerEvent& route_ev) { handle_routed_event(route_ev); },
            origin);
        GestureArenaEntry entry = m_context->gesture_arena.add(ev.pointer, this);
        m_trackers[ev.pointer] = TapEntry{rid, std::move(entry), ev.position};
    }

    void remove_tracker(uint32_t pointer) {
        auto it = m_trackers.find(pointer);
        if (it == m_trackers.end()) return;
        if (m_context) {
            m_context->pointer_router.remove_route(pointer, it->second.route_id);
        }
        m_trackers.erase(it);
    }

    void resolve_tracker(uint32_t pointer, GestureDisposition disp) {
        auto it = m_trackers.find(pointer);
        if (it == m_trackers.end()) return;
        GestureArenaEntry entry = std::move(it->second.arena_entry);
        entry.resolve(disp);
    }

    void clear_trackers() {
        if (m_context) {
            for (const auto& kv : m_trackers) {
                m_context->pointer_router.remove_route(kv.first, kv.second.route_id);
            }
        }
        m_trackers.clear();
        reset_state();
    }

    void handle_routed_event(const PointerEvent& ev) {
        auto it = m_trackers.find(ev.pointer);
        if (it == m_trackers.end()) return;
        const PointF init_pos = it->second.initial_pos;

        if (ev.is_move()) {
            const float dist = std::hypot(ev.position.x - init_pos.x, ev.position.y - init_pos.y);
            if (dist > kTouchSlopPx) {
                auto alive = m_alive;
                if (ev.pointer == m_second_pointer && m_sent_down && on_double_tap_cancel) {
                    on_double_tap_cancel();
                    if (alive && !*alive) return;
                }
                resolve_tracker(ev.pointer, GestureDisposition::Rejected);
                if (alive && !*alive) return;
                remove_tracker(ev.pointer);
                if (ev.pointer == m_first_pointer) {
                    const uint32_t fp = m_first_pointer;
                    stop_timer();
                    if (m_context) m_context->gesture_arena.release(fp);
                    reset_state();
                } else if (ev.pointer == m_second_pointer) {
                    const uint32_t fp = m_first_pointer;
                    resolve_tracker(fp, GestureDisposition::Rejected);
                    if (alive && !*alive) return;
                    remove_tracker(fp);
                    if (m_context) m_context->gesture_arena.release(fp);
                    stop_timer();
                    reset_state();
                }
            }
        } else if (ev.is_up()) {
            if (ev.pointer == m_first_pointer) {
                m_first_up = true;
                if (m_context) m_context->gesture_arena.hold(m_first_pointer);
            } else if (ev.pointer == m_second_pointer) {
                auto alive = m_alive;
                const uint32_t fp = m_first_pointer;
                const uint32_t sp = m_second_pointer;
                stop_timer();
                resolve_tracker(fp, GestureDisposition::Accepted);
                if (alive && !*alive) return;
                resolve_tracker(sp, GestureDisposition::Accepted);
                if (alive && !*alive) return;
                remove_tracker(fp);
                remove_tracker(sp);
                if (m_context) m_context->gesture_arena.release(fp);
                m_sent_down = false;
                if (on_double_tap) {
                    on_double_tap(ev);
                    if (alive && !*alive) return;
                }
                reset_state();
            }
        } else if (ev.is_cancel()) {
            auto alive = m_alive;
            if (ev.pointer == m_second_pointer && m_sent_down && on_double_tap_cancel) {
                on_double_tap_cancel();
                if (alive && !*alive) return;
            }
            const uint32_t fp = m_first_pointer;
            resolve_tracker(ev.pointer, GestureDisposition::Rejected);
            if (alive && !*alive) return;
            remove_tracker(ev.pointer);
            if (m_has_first_tap && m_first_up) {
                if (m_context) m_context->gesture_arena.release(fp);
            }
            stop_timer();
            reset_state();
        }
    }

    void start_timer() {
        if (!m_context) return;
        m_timer_active = true;
        m_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(kDoubleTapTimeoutMs);
        m_context->register_timer_recognizer(this);
    }

    void stop_timer() noexcept {
        if (!m_timer_active) return;
        m_timer_active = false;
        if (m_context) m_context->unregister_timer_recognizer(this);
    }

    void reset_state() noexcept {
        m_has_first_tap = false;
        m_first_up = false;
        m_has_second_tap = false;
        m_sent_down = false;
        m_first_pointer = 0;
        m_second_pointer = 0;
    }

    std::unordered_map<uint32_t, TapEntry> m_trackers;
    bool m_has_first_tap{false};
    bool m_first_up{false};
    bool m_has_second_tap{false};
    bool m_sent_down{false};
    uint32_t m_first_pointer{0};
    uint32_t m_second_pointer{0};
    PointF m_first_pos{0.0f, 0.0f};
    PointF m_second_down_pos{0.0f, 0.0f};
    bool m_timer_active{false};
    std::chrono::steady_clock::time_point m_deadline{};
};

// ==============================================================================
// 多指独立轻点识别器 (对齐 Flutter MultiTapGestureRecognizer)
// ==============================================================================
class MultiTapGestureRecognizer : public GestureRecognizer {
public:
    explicit MultiTapGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : GestureRecognizer(ctx) {}

    ~MultiTapGestureRecognizer() override {
        dispose_routes();
    }

    Fn<void(uint32_t pointer, const PointerEvent&)> on_tap_down;
    Fn<void(uint32_t pointer, const PointerEvent&)> on_tap;
    Fn<void(uint32_t pointer)> on_tap_cancel;
    float touch_slop{touch::kTouchSlopPx};

    void dispose_routes() override {
        if (m_context) {
            for (const auto& kv : m_taps) {
                m_context->pointer_router.remove_route(kv.first, kv.second.route_id);
            }
        }
        m_taps.clear();
    }

    void accept_gesture(uint32_t pointer) override {
        auto it = m_taps.find(pointer);
        if (it == m_taps.end()) return;
        it->second.won_arena = true;
        if (!it->second.sent_down) {
            it->second.sent_down = true;
            if (on_tap_down) on_tap_down(pointer, it->second.down_event);
        }
        if (it->second.has_up) {
            const PointerEvent up_ev = it->second.up_event;
            remove_tap(pointer);
            if (on_tap) on_tap(pointer, up_ev);
        }
    }

    void reject_gesture(uint32_t pointer) override {
        auto it = m_taps.find(pointer);
        if (it == m_taps.end()) return;
        const bool notify_cancel = it->second.sent_down;
        remove_tap(pointer);
        if (notify_cancel && on_tap_cancel) on_tap_cancel(pointer);
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        return event.button == PointerButton::Primary &&
               (on_tap_down || on_tap || on_tap_cancel);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (!m_context) return;
        const std::optional<PointF> origin = event.position - event.local_position;
        const PointerRouter::RouteId rid = m_context->pointer_router.add_route(
            event.pointer,
            [this](const PointerEvent& route_ev) { handle_routed_event(route_ev); },
            origin);
        GestureArenaEntry entry = m_context->gesture_arena.add(event.pointer, this);
        TapState st;
        st.route_id = rid;
        st.arena_entry = std::move(entry);
        st.down_event = event;
        m_taps[event.pointer] = std::move(st);
    }

private:
    struct TapState {
        PointerRouter::RouteId route_id{0};
        GestureArenaEntry arena_entry{};
        PointerEvent down_event{};
        PointerEvent up_event{};
        bool sent_down{false};
        bool won_arena{false};
        bool has_up{false};
    };

    void remove_tap(uint32_t pointer) {
        auto it = m_taps.find(pointer);
        if (it == m_taps.end()) return;
        if (m_context) {
            m_context->pointer_router.remove_route(pointer, it->second.route_id);
        }
        m_taps.erase(it);
    }

    void handle_routed_event(const PointerEvent& ev) {
        auto it = m_taps.find(ev.pointer);
        if (it == m_taps.end()) return;

        if (ev.is_move()) {
            const float dist = std::hypot(ev.position.x - it->second.down_event.position.x,
                                          ev.position.y - it->second.down_event.position.y);
            if (dist > touch_slop) {
                const bool cancel = it->second.sent_down;
                GestureArenaEntry entry = std::move(it->second.arena_entry);
                remove_tap(ev.pointer);
                entry.resolve(GestureDisposition::Rejected);
                if (cancel && on_tap_cancel) on_tap_cancel(ev.pointer);
            }
        } else if (ev.is_up()) {
            it->second.has_up = true;
            it->second.up_event = ev;
            if (it->second.won_arena) {
                const PointerEvent up_ev = it->second.up_event;
                remove_tap(ev.pointer);
                if (on_tap) on_tap(ev.pointer, up_ev);
            } else {
                GestureArenaEntry entry = std::move(it->second.arena_entry);
                entry.resolve(GestureDisposition::Accepted);
            }
        } else if (ev.is_cancel()) {
            const bool cancel = it->second.sent_down;
            GestureArenaEntry entry = std::move(it->second.arena_entry);
            remove_tap(ev.pointer);
            entry.resolve(GestureDisposition::Rejected);
            if (cancel && on_tap_cancel) on_tap_cancel(ev.pointer);
        }
    }

    std::unordered_map<uint32_t, TapState> m_taps;
};

// ==============================================================================
// 重压手势识别器 (对齐 Flutter ForcePressGestureRecognizer)
// ==============================================================================
struct ForcePressDetails {
    PointF global_position{0.0f, 0.0f};
    PointF local_position{0.0f, 0.0f};
    float pressure{0.0f};
};

class ForcePressGestureRecognizer : public OneSequenceGestureRecognizer {
public:
    explicit ForcePressGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : OneSequenceGestureRecognizer(ctx) {}

    float start_pressure{0.4f};
    float peak_pressure{0.85f};

    Fn<void(const ForcePressDetails&)> on_start;
    Fn<void(const ForcePressDetails&)> on_peak;
    Fn<void(const ForcePressDetails&)> on_update;
    Fn<void(const ForcePressDetails&)> on_end;

    void accept_gesture(uint32_t pointer) override {
        if (pointer != m_pointer) return;
        m_accepted = true;
    }

    void reject_gesture(uint32_t pointer) override {
        OneSequenceGestureRecognizer::reject_gesture(pointer);
        if (pointer == m_pointer) reset_force();
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        return event.button == PointerButton::Primary &&
               (on_start || on_peak || on_update || on_end);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (m_active) return;
        m_active = true;
        m_pointer = event.pointer;
        m_accepted = false;
        m_started = false;
        m_peaked = false;
        start_tracking_pointer(event.pointer, event.position - event.local_position);
        evaluate_pressure(event);
    }

    void handle_event(const PointerEvent& event) override {
        if (!m_active || event.pointer != m_pointer) return;
        if (event.is_move()) {
            evaluate_pressure(event);
        } else if (event.is_up() || event.is_cancel()) {
            const float p = normalized_pressure(event);
            if (m_started && on_end) {
                on_end(ForcePressDetails{event.position, event.local_position, p});
            } else {
                resolve(GestureDisposition::Rejected);
            }
            stop_tracking_pointer(event.pointer);
            reset_force();
        }
    }

private:
    [[nodiscard]] static float normalized_pressure(const PointerEvent& ev) noexcept {
        const float span = ev.pressure_max - ev.pressure_min;
        if (span > 1e-4f) {
            return std::clamp((ev.pressure - ev.pressure_min) / span, 0.0f, 1.0f);
        }
        return std::clamp(ev.pressure, 0.0f, 1.0f);
    }

    void evaluate_pressure(const PointerEvent& ev) {
        const float p = normalized_pressure(ev);
        const ForcePressDetails d{ev.position, ev.local_position, p};
        if (!m_started && p >= start_pressure) {
            m_started = true;
            resolve(GestureDisposition::Accepted);
            if (on_start) on_start(d);
        }
        if (m_started) {
            if (!m_peaked && p >= peak_pressure) {
                m_peaked = true;
                if (on_peak) on_peak(d);
            }
            if (on_update) on_update(d);
        }
    }

    void reset_force() noexcept {
        m_active = false;
        m_pointer = 0;
        m_accepted = false;
        m_started = false;
        m_peaked = false;
    }

    bool m_active{false};
    uint32_t m_pointer{0};
    bool m_accepted{false};
    bool m_started{false};
    bool m_peaked{false};
};

// ==============================================================================
// 多指独立拖拽识别器 (对齐 Flutter ImmediateMultiDragGestureRecognizer / DelayedMultiDragGestureRecognizer)
// ==============================================================================
class MultiDragGestureRecognizerBase : public GestureRecognizer {
public:
    explicit MultiDragGestureRecognizerBase(bool delayed, GestureBindingContext* ctx = nullptr) noexcept
        : GestureRecognizer(ctx), m_delayed(delayed) {}

    ~MultiDragGestureRecognizerBase() override {
        dispose_routes();
    }

    Fn<void(uint32_t pointer, const DragStartDetails&)> on_start;
    Fn<void(uint32_t pointer, const DragUpdateDetails&)> on_update;
    Fn<void(uint32_t pointer, const DragEndDetails&)> on_end;
    Fn<void(uint32_t pointer)> on_cancel;
    uint32_t delay_ms{480};

    void dispose_routes() override {
        if (m_context) {
            m_context->unregister_timer_recognizer(this);
            for (const auto& kv : m_sessions) {
                m_context->pointer_router.remove_route(kv.first, kv.second.route_id);
            }
        }
        m_sessions.clear();
    }

    void accept_gesture(uint32_t pointer) override {
        auto it = m_sessions.find(pointer);
        if (it == m_sessions.end() || it->second.accepted) return;
        it->second.arena_won = true;
        if (!it->second.delay_elapsed) return;
        it->second.accepted = true;
        if (on_start) {
            on_start(pointer, DragStartDetails{it->second.initial_global, it->second.initial_local,
                                               it->second.device_kind, it->second.last_ts});
        }
    }

    void reject_gesture(uint32_t pointer) override {
        auto it = m_sessions.find(pointer);
        if (it == m_sessions.end()) return;
        const bool was_accepted = it->second.accepted;
        remove_session(pointer);
        if (was_accepted && on_cancel) on_cancel(pointer);
    }

    void tick(std::chrono::steady_clock::time_point now) override {
        if (!m_delayed) return;
        std::vector<uint32_t> ready_pointers;
        bool any_waiting = false;
        for (const auto& kv : m_sessions) {
            if (!kv.second.delay_elapsed && !kv.second.accepted) {
                if (now >= kv.second.deadline) {
                    ready_pointers.push_back(kv.first);
                } else {
                    any_waiting = true;
                }
            }
        }
        if (!any_waiting && m_context) {
            m_context->unregister_timer_recognizer(this);
        }
        auto alive = m_alive;
        for (uint32_t ptr : ready_pointers) {
            auto it = m_sessions.find(ptr);
            if (it == m_sessions.end()) continue;
            it->second.delay_elapsed = true;
            if (it->second.arena_won && !it->second.accepted) {
                it->second.accepted = true;
                if (on_start) {
                    on_start(ptr, DragStartDetails{it->second.initial_global, it->second.initial_local,
                                                   it->second.device_kind, it->second.last_ts});
                    if (alive && !*alive) return;
                }
            } else {
                GestureArenaEntry entry = std::move(it->second.arena_entry);
                entry.resolve(GestureDisposition::Accepted);
                if (alive && !*alive) return;
            }
        }
    }

protected:
    [[nodiscard]] bool is_pointer_allowed(const PointerEvent& event) const override {
        return event.button == PointerButton::Primary &&
               (on_start || on_update || on_end || on_cancel);
    }

    void add_allowed_pointer(const PointerEvent& event) override {
        if (!m_context) return;
        const std::optional<PointF> origin = event.position - event.local_position;
        const PointerRouter::RouteId rid = m_context->pointer_router.add_route(
            event.pointer,
            [this](const PointerEvent& route_ev) { handle_routed_event(route_ev); },
            origin);
        GestureArenaEntry entry = m_context->gesture_arena.add(event.pointer, this);
        Session s;
        s.route_id = rid;
        s.arena_entry = std::move(entry);
        s.initial_global = event.position;
        s.initial_local = event.local_position;
        s.last_global = event.position;
        s.device_kind = event.device_kind;
        s.last_ts = event.timestamp_ms;
        s.velocity.add_position(event.timestamp_ms, event.position);
        s.delay_elapsed = !m_delayed;
        if (m_delayed) {
            s.deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
            m_context->register_timer_recognizer(this);
        }
        auto [inserted_it, ok] = m_sessions.emplace(event.pointer, std::move(s));
        (void)ok;
        if (!m_delayed) {
            GestureArenaEntry imm = std::move(inserted_it->second.arena_entry);
            imm.resolve(GestureDisposition::Accepted);
        }
    }

private:
    struct Session {
        PointerRouter::RouteId route_id{0};
        GestureArenaEntry arena_entry{};
        PointF initial_global{0.0f, 0.0f};
        PointF initial_local{0.0f, 0.0f};
        PointF last_global{0.0f, 0.0f};
        PointerDeviceKind device_kind{PointerDeviceKind::Touch};
        uint64_t last_ts{0};
        VelocityTracker velocity{};
        std::chrono::steady_clock::time_point deadline{};
        bool delay_elapsed{false};
        bool arena_won{false};
        bool accepted{false};
    };

    void remove_session(uint32_t pointer) {
        auto it = m_sessions.find(pointer);
        if (it == m_sessions.end()) return;
        if (m_context) {
            m_context->pointer_router.remove_route(pointer, it->second.route_id);
        }
        m_sessions.erase(it);
        if (m_delayed && m_context) {
            bool any_waiting = false;
            for (const auto& kv : m_sessions) {
                if (!kv.second.delay_elapsed && !kv.second.accepted) {
                    any_waiting = true;
                    break;
                }
            }
            if (!any_waiting) m_context->unregister_timer_recognizer(this);
        }
    }

    void handle_routed_event(const PointerEvent& ev) {
        auto it = m_sessions.find(ev.pointer);
        if (it == m_sessions.end()) return;

        if (ev.is_move()) {
            it->second.velocity.add_position(ev.timestamp_ms, ev.position);
            if (!it->second.delay_elapsed) {
                const float dist = std::hypot(ev.position.x - it->second.initial_global.x,
                                              ev.position.y - it->second.initial_global.y);
                if (dist > touch::kTouchSlopPx) {
                    GestureArenaEntry entry = std::move(it->second.arena_entry);
                    remove_session(ev.pointer);
                    entry.resolve(GestureDisposition::Rejected);
                    return;
                }
            } else if (it->second.accepted && on_update) {
                const Vec2 d = ev.position - it->second.last_global;
                it->second.last_global = ev.position;
                it->second.last_ts = ev.timestamp_ms;
                if (std::abs(d.x) > 1e-4f || std::abs(d.y) > 1e-4f) {
                    on_update(ev.pointer, DragUpdateDetails{
                        ev.position, ev.local_position, d, std::hypot(d.x, d.y),
                        ev.device_kind, ev.timestamp_ms});
                }
            }
        } else if (ev.is_up()) {
            it->second.velocity.add_position(ev.timestamp_ms, ev.position);
            const bool was_accepted = it->second.accepted;
            const Vec2 vel = it->second.velocity.estimate_velocity();
            const PointerDeviceKind dk = it->second.device_kind;
            GestureArenaEntry entry = std::move(it->second.arena_entry);
            remove_session(ev.pointer);
            if (!was_accepted) {
                entry.resolve(GestureDisposition::Rejected);
            } else if (on_end) {
                on_end(ev.pointer, DragEndDetails{vel, std::hypot(vel.x, vel.y), dk});
            }
        } else if (ev.is_cancel()) {
            const bool was_accepted = it->second.accepted;
            GestureArenaEntry entry = std::move(it->second.arena_entry);
            remove_session(ev.pointer);
            if (!was_accepted) {
                entry.resolve(GestureDisposition::Rejected);
            } else if (on_cancel) {
                on_cancel(ev.pointer);
            }
        }
    }

    bool m_delayed{false};
    std::unordered_map<uint32_t, Session> m_sessions;
};

class ImmediateMultiDragGestureRecognizer : public MultiDragGestureRecognizerBase {
public:
    explicit ImmediateMultiDragGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : MultiDragGestureRecognizerBase(false, ctx) {}
};

class DelayedMultiDragGestureRecognizer : public MultiDragGestureRecognizerBase {
public:
    explicit DelayedMultiDragGestureRecognizer(GestureBindingContext* ctx = nullptr) noexcept
        : MultiDragGestureRecognizerBase(true, ctx) {}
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
