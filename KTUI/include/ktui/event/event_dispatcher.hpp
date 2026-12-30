#pragma once

#include "event_types.hpp"
#include "focus_tree.hpp"
#include "gesture_recognizer.hpp"
#include "hardware_keyboard.hpp"
#include "hit_test_tree.hpp"
#include "mouse_tracker.hpp"
#include "pointer_signal_resolver.hpp"
#include <ktui/tree/deferred_unmount.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <chrono>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的统一输入总调度器 (GestureBinding + RendererBinding + ServicesBinding)
// 1. PointerDown 时执行一次 HitTest 并按 pointer_id 缓存 HitTestResult，Move/Up/Cancel 零遍历复用
// 2. 通过 PointerRouter + GestureArenaManager 支持多指并发与统一手势竞争，彻底淘汰隧道捕获 hack
// 3. 通过 MouseTracker 统一合成 Enter / Exit / Hover 与单通道 CursorShape 裁决
// 4. 通过 PointerSignalResolver 确保滚轮事件至多被最内层注册者消费一次
// 5. 通过 HardwareKeyboard + FocusManager 严格管理物理键盘状态表与 KeyEventResult 冒泡
// ==============================================================================
class EventDispatcher {
public:
    using HitTestOverrideFn = Fn<bool(HitTestResult&, PointF, PointerDeviceKind)>;

    EventDispatcher() = default;

    [[nodiscard]] MouseTracker& mouse_tracker() noexcept { return m_mouse_tracker; }
    [[nodiscard]] const MouseTracker& mouse_tracker() const noexcept { return m_mouse_tracker; }

    [[nodiscard]] HardwareKeyboard& hardware_keyboard() noexcept { return m_hardware_keyboard; }
    [[nodiscard]] const HardwareKeyboard& hardware_keyboard() const noexcept { return m_hardware_keyboard; }

    [[nodiscard]] GestureBindingContext& gesture_context() noexcept { return m_binding_ctx; }
    [[nodiscard]] GestureArenaManager& gesture_arena() noexcept { return m_binding_ctx.gesture_arena; }
    [[nodiscard]] PointerRouter& pointer_router() noexcept { return m_binding_ctx.pointer_router; }
    [[nodiscard]] PointerSignalResolver& signal_resolver() noexcept { return m_signal_resolver; }

    void set_on_cursor_changed(Fn<void(CursorShape)> cb) {
        m_mouse_tracker.set_on_cursor_changed(std::move(cb));
    }

    // 供外部自定义复合 HitTest（例如先测 OverlayManager 浮层再回落主场景树）
    void set_hit_test_override(HitTestOverrideFn fn) {
        m_hit_test_override = std::move(fn);
    }

    [[nodiscard]] HitTestResult perform_hit_test(RenderBox* root, PointF pos, PointerDeviceKind kind) const {
        HitTestResult res;
        if (m_hit_test_override) {
            m_hit_test_override(res, pos, kind);
            return res;
        }
        if (!root) return res;
        if (kind == PointerDeviceKind::Touch) {
            root->hit_test_touch(res, pos);
        } else {
            root->hit_test(res, pos);
        }
        return res;
    }

    // 分发指针事件（同时兼容直接构造 PointerEvent 的单测与 PAL 转换事件）
    void dispatch_pointer_event(RenderBox* root, PointerEvent& event) {
        if (!root && !m_hit_test_override && event.kind_tag != PointerEventKind::Cancel) return;
        DeferredUnmountQueue::DispatchScope unmount_guard;

        if (m_is_dragging && !is_dragging()) end_drag_session();
        // Nested dispatch must not reset an outer handler's mutation flag.
        const auto revision = m_tree_revision;
        // 0. 兼容单测中构造 PointerEvent(PointerMove) 且无按键时自动归一化 Hover（桌面鼠标非拖拽态）
        PointerEventKind eff_kind = event.kind_tag;
        if (eff_kind == PointerEventKind::Move && event.device_kind != PointerDeviceKind::Touch &&
            event.buttons == PointerButtons::kNone && m_hit_tests.find(event.pointer) == m_hit_tests.end() &&
            !m_is_dragging) {
            eff_kind = PointerEventKind::Hover;
        }

        switch (eff_kind) {
            case PointerEventKind::Added: {
                if (event.device_kind != PointerDeviceKind::Touch) {
                    HitTestResult hit = perform_hit_test(root, event.position, event.device_kind);
                    m_mouse_tracker.update_with_hit_test(event, hit);
                }
                break;
            }
            case PointerEventKind::Removed: {
                m_mouse_tracker.handle_pointer_removed(event.device, event);
                break;
            }
            case PointerEventKind::Hover: {
                if (event.device_kind == PointerDeviceKind::Touch) break;
                PointerHoverEvent hover_ev;
                hover_ev.pointer = event.pointer;
                hover_ev.device = event.device;
                hover_ev.device_kind = event.device_kind;
                hover_ev.position = event.position;
                hover_ev.local_position = event.position;
                hover_ev.delta = event.delta;
                hover_ev.buttons = PointerButtons::kNone;
                hover_ev.modifiers = event.modifiers;
                hover_ev.timestamp_ms = event.timestamp_ms;
                HitTestResult hit = perform_hit_test(root, hover_ev.position, hover_ev.device_kind);
                m_mouse_tracker.update_with_hit_test(hover_ev, hit);
                break;
            }
            case PointerEventKind::Down: {
                touch::InputModeTracker::notify(event.device_kind);
                if (event.button == PointerButton::None) {
                    event.button = PointerButton::Primary;
                }
                if (event.buttons == PointerButtons::kNone) {
                    event.buttons = PointerButtons::from_button(event.button);
                }

                if (event.device_kind == PointerDeviceKind::Touch) {
                    m_mouse_tracker.clear_all_devices(event);
                }

                HitTestResult hit = perform_hit_test(root, event.position, event.device_kind);
                if (event.device_kind != PointerDeviceKind::Touch) {
                    m_mouse_tracker.update_with_hit_test(event, hit);
                }

                if (revision != m_tree_revision) break;
                capture_path(event.pointer, hit);
                if (RenderBox* first = hit.first_target()) {
                    m_active_targets[event.pointer] = first;
                    first->is_active = true;
                }

                // 拖拽启动候选记录（仅主指针左键/触控）
                if (!m_is_dragging && event.button == PointerButton::Primary) {
                    m_drag_candidate = nullptr;
                    for (const auto& entry : hit.path()) {
                        if (entry.target && entry.target->is_draggable) {
                            auto* dh = entry.target->drag_handlers_if_any();
                            if (dh && dh->on_drag_start) {
                                m_drag_candidate = entry.target;
                                m_drag_start_pos = event.position;
                                m_drag_pointer_id = event.pointer;
                                break;
                            }
                        }
                    }
                }

                // 沿命中路径从叶子向根调用 handle_event (触发 GestureRecognizer::add_pointer 与原始 listener)
                // 注意：即使子节点在原始 listener 调用 stop_propagation()，仍需继续将祖先手势识别器加入 Arena 公平竞争
                bool raw_stopped = false;
                for (const auto& entry : hit.path()) {
                    RenderBox* target = entry.target;
                    if (!target) continue;
                    PointerEvent local_ev = event.transformed(entry.local_position);
                    if (!raw_stopped) {
                        InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &entry, &m_binding_ctx, &m_signal_resolver);
                        const InputMessageResult ptr_res = target->handle_input_message(ptr_msg);
                        if (local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) {
                            raw_stopped = true;
                            event.stop_propagation();
                        }
                    } else {
                        for (GestureRecognizer* r : target->recognizers()) {
                            if (r) {
                                r->bind_context(&m_binding_ctx);
                                r->add_pointer(local_ev);
                            }
                        }
                    }
                    if (revision != m_tree_revision) {
                        break;
                    }
                }
                m_binding_ctx.gesture_arena.close(event.pointer);
                break;
            }
            case PointerEventKind::Move: {
                if (event.device_kind != PointerDeviceKind::Touch) {
                    m_mouse_tracker.update_device_state(event);
                }
                // 1. 窗口内拖放会话判定
                if (!m_is_dragging && m_drag_candidate && event.pointer == m_drag_pointer_id) {
                    auto* cand_dh = m_drag_candidate->drag_handlers_if_any();
                    if (cand_dh && cand_dh->on_drag_start) {
                        const float dx = event.position.x - m_drag_start_pos.x;
                        const float dy = event.position.y - m_drag_start_pos.y;
                        const float slop_sq = (event.device_kind == PointerDeviceKind::Touch)
                            ? (touch::kTouchSlopPx * touch::kTouchSlopPx)
                            : 25.0f;
                        if (dx * dx + dy * dy >= slop_sq) {
                            DragPayload payload;
                            payload.source = m_drag_candidate.get();
                            DragEvent start_ev(DragEventType::DragStart, event.position, std::move(payload), event.modifiers);
                            start_ev.local_position = event.position - m_drag_candidate->global_offset();
                            const auto candidate = m_drag_candidate;
                            cand_dh->on_drag_start(start_ev);
                            if (!candidate || candidate.get() != m_drag_candidate.get() ||
                                m_drag_pointer_id != event.pointer || m_is_dragging) break;
                            if (start_ev.accepted || !start_ev.payload.empty()) {
                                m_is_dragging = true;
                                m_drag_source = m_drag_candidate;
                                m_drag_payload = std::move(start_ev.payload);
                                m_drag_payload.source = m_drag_source.get();
                                m_drop_target = nullptr;
                                PointerEvent cancel_ev = event;
                                cancel_ev.kind_tag = PointerEventKind::Cancel;
                                m_binding_ctx.pointer_router.route(cancel_ev);
                                m_binding_ctx.pointer_router.clear_pointer(event.pointer);
                                m_binding_ctx.gesture_arena.sweep(event.pointer);
                            } else {
                                m_drag_candidate = nullptr;
                            }
                        }
                    }
                }
                if (m_is_dragging && event.pointer == m_drag_pointer_id) {
                    HitTestResult drag_hit = perform_hit_test(root, event.position, event.device_kind);
                    RenderBox* new_drop = find_drop_target(drag_hit);
                    if (new_drop != m_drop_target.get()) {
                        if (m_drop_target) {
                            DragEvent leave_ev(DragEventType::DragLeave, event.position, m_drag_payload, event.modifiers);
                            leave_ev.local_position = event.position - m_drop_target->global_offset();
                            InputMessage msg = InputMessage::make_drag_drop(&leave_ev);
                            m_drop_target->handle_input_message(msg);
                        }
                        if (revision != m_tree_revision) break;
                        m_drop_target = new_drop;
                        if (m_drop_target) {
                            DragEvent enter_ev(DragEventType::DragEnter, event.position, m_drag_payload, event.modifiers);
                            enter_ev.local_position = event.position - m_drop_target->global_offset();
                            InputMessage msg = InputMessage::make_drag_drop(&enter_ev);
                            m_drop_target->handle_input_message(msg);
                        }
                        if (revision != m_tree_revision) break;
                    }
                    if (m_drop_target) {
                        DragEvent over_ev(DragEventType::DragOver, event.position, m_drag_payload, event.modifiers);
                        over_ev.local_position = event.position - m_drop_target->global_offset();
                        InputMessage msg = InputMessage::make_drag_drop(&over_ev);
                        m_drop_target->handle_input_message(msg);
                    }
                    break;
                }

                // 2. 通过 PointerRouter 直接通知竞争中的 GestureRecognizer（零 HitTest）
                m_binding_ctx.pointer_router.route(event);

                // 3. 沿 PointerDown 缓存路径派发 raw Move（若路由期间触发了节点销毁则跳过悬空路径）
                if (revision == m_tree_revision) {
                    if (auto hit_it = m_hit_tests.find(event.pointer); hit_it != m_hit_tests.end()) {
                        const CapturedPath cached = hit_it->second;
                        for (const auto& entry : cached) {
                            RenderBox* target = entry.target.get();
                            if (!target) continue;
                            PointerEvent local_ev = event.transformed(event.position + entry.viewport_offset - target->global_offset());
                            HitTestEntry dyn_entry{target, local_ev.local_position, entry.viewport_offset};
                            InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &dyn_entry, &m_binding_ctx, &m_signal_resolver);
                            const InputMessageResult ptr_res = target->handle_input_message(ptr_msg);
                            if (revision != m_tree_revision || local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) {
                                break;
                            }
                        }
                    }
                }
                break;
            }
            case PointerEventKind::Up: {
                if (m_is_dragging && event.pointer == m_drag_pointer_id) {
                    HitTestResult drop_hit = perform_hit_test(root, event.position, event.device_kind);
                    RenderBox* drop_node = find_drop_target(drop_hit);
                    if (!drop_node) drop_node = m_drop_target.get();
                    m_drop_target = drop_node;
                    bool dropped = false;
                    if (drop_node) {
                        DragEvent drop_ev(DragEventType::Drop, event.position, m_drag_payload, event.modifiers);
                        drop_ev.local_position = event.position - drop_node->global_offset();
                        InputMessage msg = InputMessage::make_drag_drop(&drop_ev);
                        const InputMessageResult res = drop_node->handle_input_message(msg);
                        dropped = drop_ev.accepted || (res != InputMessageResult::Ignored);
                    }
                    if (is_dragging()) {
                        DragEvent end_ev(DragEventType::DragEnd, event.position, m_drag_payload, event.modifiers);
                        end_ev.local_position = event.position - m_drag_source->global_offset();
                        end_ev.accepted = dropped;
                        InputMessage msg = InputMessage::make_drag_drop(&end_ev);
                        m_drag_source->handle_input_message(msg);
                    }
                    end_drag_session();
                    clear_active_for_pointer(event.pointer);
                    m_hit_tests.erase(event.pointer);
                    m_binding_ctx.pointer_router.clear_pointer(event.pointer);
                    m_binding_ctx.gesture_arena.sweep(event.pointer);
                    if (event.device_kind != PointerDeviceKind::Touch) {
                        PointerEvent post_ev = event;
                        post_ev.buttons &= ~PointerButtons::from_button(event.button);
                        HitTestResult post_hit = perform_hit_test(root, event.position, event.device_kind);
                        m_mouse_tracker.update_with_hit_test(post_ev, post_hit);
                    }
                    break;
                }

                // 取出并移除该 pointer 的缓存 HitTest 路径
                CapturedPath cached;
                if (auto hit_it = m_hit_tests.find(event.pointer); hit_it != m_hit_tests.end()) {
                    cached = std::move(hit_it->second);
                    m_hit_tests.erase(hit_it);
                }

                // 先路由给 PointerRouter（使 Tap/Drag 在 sweep 前拿到 Up 事件）
                m_binding_ctx.pointer_router.route(event);

                // 沿缓存路径派发 raw Up（若路由回调已销毁子树则禁止访问栈上旧 cached 路径）
                if (revision == m_tree_revision) {
                    for (const auto& entry : cached) {
                        RenderBox* target = entry.target.get();
                        if (!target) continue;
                        PointerEvent local_ev = event.transformed(event.position + entry.viewport_offset - target->global_offset());
                        HitTestEntry dyn_entry{target, local_ev.local_position, entry.viewport_offset};
                        InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &dyn_entry, &m_binding_ctx, &m_signal_resolver);
                        const InputMessageResult ptr_res = target->handle_input_message(ptr_msg);
                        if (revision != m_tree_revision || local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) {
                            break;
                        }
                    }
                }

                // 若没有任何更内层 recognizer hold，sweep 收尾决议获胜者
                m_binding_ctx.gesture_arena.sweep(event.pointer);
                clear_active_for_pointer(event.pointer);
                if (event.pointer == m_drag_pointer_id) {
                    m_drag_candidate = nullptr;
                }

                // 非触控指针抬起后刷新 Hover / Cursor 状态
                if (event.device_kind != PointerDeviceKind::Touch) {
                    PointerEvent post_ev = event;
                    post_ev.buttons &= ~PointerButtons::from_button(event.button);
                    HitTestResult post_hit = perform_hit_test(root, event.position, event.device_kind);
                    m_mouse_tracker.update_with_hit_test(post_ev, post_hit);
                }
                break;
            }
            case PointerEventKind::Cancel: {
                CapturedPath cached;
                if (auto hit_it = m_hit_tests.find(event.pointer); hit_it != m_hit_tests.end()) {
                    cached = std::move(hit_it->second);
                    m_hit_tests.erase(hit_it);
                }
                m_binding_ctx.pointer_router.route(event);
                if (revision == m_tree_revision) {
                    for (const auto& entry : cached) {
                        RenderBox* target = entry.target.get();
                        if (!target) continue;
                        PointerEvent local_ev = event.transformed(Vec2{-10000.0f, -10000.0f});
                        HitTestEntry dyn_entry{target, local_ev.local_position};
                        InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &dyn_entry, &m_binding_ctx, &m_signal_resolver);
                        target->handle_input_message(ptr_msg);
                        if (revision != m_tree_revision) break;
                    }
                }
                clear_active_for_pointer(event.pointer);
                m_binding_ctx.pointer_router.clear_pointer(event.pointer);
                m_binding_ctx.gesture_arena.sweep(event.pointer);
                if (event.pointer == m_drag_pointer_id) {
                    end_drag_session();
                }
                if (event.device_kind != PointerDeviceKind::Touch) {
                    PointerEvent cancel_post = event;
                    cancel_post.buttons = PointerButtons::kNone;
                    m_mouse_tracker.update_device_state(cancel_post);
                }
                break;
            }
            case PointerEventKind::Scroll: {
                HitTestResult hit = perform_hit_test(root, event.position, event.device_kind);
                m_signal_resolver.reset();
                for (const auto& entry : hit.path()) {
                    RenderBox* target = entry.target;
                    if (!target) continue;
                    PointerEvent local_ev = event.transformed(entry.local_position);
                    InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &entry, &m_binding_ctx, &m_signal_resolver);
                    target->handle_input_message(ptr_msg);
                    if (revision != m_tree_revision) break;
                }
                m_signal_resolver.resolve(static_cast<const PointerSignalEvent&>(event));
                break;
            }
            case PointerEventKind::PanZoomStart: {
                HitTestResult hit = perform_hit_test(root, event.position, PointerDeviceKind::Trackpad);
                if (revision != m_tree_revision) break;
                capture_path(event.pointer, hit);
                bool raw_stopped = false;
                for (const auto& entry : hit.path()) {
                    RenderBox* target = entry.target;
                    if (!target) continue;
                    PointerEvent local_ev = event.transformed(entry.local_position);
                    if (!raw_stopped) {
                        InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &entry, &m_binding_ctx, &m_signal_resolver);
                        const InputMessageResult ptr_res = target->handle_input_message(ptr_msg);
                        if (local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) {
                            raw_stopped = true;
                        }
                    } else {
                        const auto& pz = static_cast<const PointerPanZoomStartEvent&>(local_ev);
                        for (GestureRecognizer* r : target->recognizers()) {
                            if (r) {
                                r->bind_context(&m_binding_ctx);
                                r->add_pointer_pan_zoom(pz);
                            }
                        }
                    }
                    if (revision != m_tree_revision) break;
                }
                m_binding_ctx.gesture_arena.close(event.pointer);
                break;
            }
            case PointerEventKind::PanZoomUpdate: {
                m_binding_ctx.pointer_router.route(event);
                if (revision == m_tree_revision) {
                    if (auto hit_it = m_hit_tests.find(event.pointer); hit_it != m_hit_tests.end()) {
                        const CapturedPath cached = hit_it->second;
                        for (const auto& entry : cached) {
                            if (!entry.target) continue;
                            PointerEvent local_ev = event.transformed(event.position + entry.viewport_offset - entry.target->global_offset());
                            HitTestEntry dyn_entry{entry.target.get(), local_ev.local_position, entry.viewport_offset};
                            InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &dyn_entry, &m_binding_ctx, &m_signal_resolver);
                            const InputMessageResult ptr_res = entry.target->handle_input_message(ptr_msg);
                            if (revision != m_tree_revision || local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) break;
                        }
                    }
                }
                break;
            }
            case PointerEventKind::PanZoomEnd: {
                CapturedPath cached;
                if (auto hit_it = m_hit_tests.find(event.pointer); hit_it != m_hit_tests.end()) {
                    cached = std::move(hit_it->second);
                    m_hit_tests.erase(hit_it);
                }
                m_binding_ctx.pointer_router.route(event);
                if (revision == m_tree_revision) {
                    for (const auto& entry : cached) {
                        if (!entry.target) continue;
                        PointerEvent local_ev = event.transformed(event.position + entry.viewport_offset - entry.target->global_offset());
                        HitTestEntry dyn_entry{entry.target.get(), local_ev.local_position, entry.viewport_offset};
                        InputMessage ptr_msg = InputMessage::make_pointer(&local_ev, &dyn_entry, &m_binding_ctx, &m_signal_resolver);
                        const InputMessageResult ptr_res = entry.target->handle_input_message(ptr_msg);
                        if (revision != m_tree_revision || local_ev.is_propagation_stopped() || ptr_res == InputMessageResult::ConsumedAndStop) break;
                    }
                }
                m_binding_ctx.gesture_arena.sweep(event.pointer);
                break;
            }
            default:
                break;
        }
    }

    // 帧布局 / 滚动变动后刷新所有悬停设备与光标
    void refresh_hover_after_frame(RenderBox* root) {
        if (!root && !m_hit_test_override) return;
        DeferredUnmountQueue::DispatchScope unmount_guard;
        m_mouse_tracker.update_all_devices([this, root](PointF pos) {
            return perform_hit_test(root, pos, PointerDeviceKind::Mouse);
        });
    }

    void tick_gestures(std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now()) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        m_binding_ctx.tick(now);
    }

    [[nodiscard]] bool has_active_gestures() const noexcept {
        return m_binding_ctx.has_active_timers();
    }

    bool dispatch_file_drop(RenderBox* root, PointF position,
                            const std::vector<std::string>& files,
                            KeyModifiers mods = {}) {
        if ((!root && !m_hit_test_override) || files.empty()) return false;
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const auto revision = m_tree_revision;
        HitTestResult result = perform_hit_test(root, position, PointerDeviceKind::Mouse);

        DragPayload payload;
        payload.mime_type = "text/uri-list";
        payload.files = files;
        payload.source = nullptr;

        DragEvent ev(DragEventType::Drop, position, std::move(payload), mods);
        for (const auto& entry : result.path()) {
            RenderBox* target = entry.target;
            if (!target) continue;
            ev.local_position = entry.local_position;
            InputMessage msg = InputMessage::make_drag_drop(&ev);
            const InputMessageResult res = target->handle_input_message(msg);
            if (res != InputMessageResult::Ignored || ev.accepted || ev.is_propagation_stopped() || revision != m_tree_revision) {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool is_dragging() const noexcept {
        return m_is_dragging && m_drag_source && (m_drop_target.matches(nullptr) || m_drop_target);
    }
    [[nodiscard]] const DragPayload& active_drag_payload() const noexcept {
        static const DragPayload empty{};
        return is_dragging() ? m_drag_payload : empty;
    }

    // 通过 HardwareKeyboard 状态机 + FocusManager 冒泡派发物理按键事件
    KeyEventResult dispatch_platform_key_event(FocusManager& focus_mgr, RenderBox* key_root, const PlatformEvent& pe) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const MountedBoxRef scope(key_root);
        const auto events = m_hardware_keyboard.process_platform_key(pe);
        KeyEventResult final_result = KeyEventResult::Ignored;
        for (const auto& ev : events) {
            if (key_root && !scope) break;
            const KeyEventResult r = dispatch_key_event_direct(focus_mgr, key_root, ev);
            if (r != KeyEventResult::Ignored) {
                final_result = r;
            }
        }
        return final_result;
    }

    KeyEventResult dispatch_key_event_direct(FocusManager& focus_mgr, RenderBox* key_root, const KeyEvent& ev) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const MountedBoxRef scope(key_root);
        KeyEventResult res = m_hardware_keyboard.dispatch_global_handlers(ev);
        if (res != KeyEventResult::Ignored) {
            return res;
        }
        if (key_root && !scope) return KeyEventResult::Ignored;
        return focus_mgr.dispatch_key_event(key_root, ev);
    }

    void on_window_focus_lost(FocusManager& focus_mgr, RenderBox* key_root, uint64_t timestamp_ms = 0) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const MountedBoxRef scope(key_root);
        const auto releases = m_hardware_keyboard.clear_pressed_keys(timestamp_ms);
        for (const auto& ev : releases) {
            if (key_root && !scope) break;
            dispatch_key_event_direct(focus_mgr, key_root, ev);
        }
        cancel_active_interaction();
    }

    [[nodiscard]] RenderBox* active_target(uint32_t pointer_id = 0) const noexcept {
        if (auto it = m_active_targets.find(pointer_id); it != m_active_targets.end()) {
            return it->second.get();
        }
        return m_active_targets.empty() ? nullptr : m_active_targets.begin()->second.get();
    }

    [[nodiscard]] bool has_active_pointer(uint32_t pointer_id) const noexcept {
        return m_active_targets.find(pointer_id) != m_active_targets.end() ||
               m_hit_tests.find(pointer_id) != m_hit_tests.end();
    }

    void forget_node(RenderBox* node) noexcept {
        if (!node) return;
        ++m_tree_revision;
        m_mouse_tracker.forget_node(node);
        for (auto it = m_active_targets.begin(); it != m_active_targets.end(); ) {
            if (it->second.matches(node)) {
                it = m_active_targets.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = m_hit_tests.begin(); it != m_hit_tests.end();) {
            std::erase_if(it->second, [node](const auto& e) { return e.target.matches(node); });
            if (it->second.empty()) it = m_hit_tests.erase(it);
            else ++it;
        }
        if (m_drag_candidate.matches(node) || m_drag_source.matches(node) ||
            m_drag_payload.source == node || m_drop_target.matches(node)) end_drag_session();
    }

    void cancel_active_interaction() {
        std::vector<uint32_t> ptrs;
        ptrs.reserve(m_active_targets.size());
        for (const auto& kv : m_active_targets) {
            ptrs.push_back(kv.first);
        }
        for (uint32_t pid : ptrs) {
            PointerCancelEvent cancel_ev;
            cancel_ev.pointer = pid;
            cancel_ev.device_kind = touch::InputModeTracker::current();
            cancel_ev.position = Vec2{-10000.0f, -10000.0f};
            dispatch_pointer_event(nullptr, cancel_ev);
        }
        end_drag_session();
    }

    void clear() {
        ++m_tree_revision;
        m_mouse_tracker.clear();
        m_hardware_keyboard.reset();
        m_binding_ctx.pointer_router.clear();
        m_binding_ctx.gesture_arena.clear();
        m_signal_resolver.reset();
        m_hit_tests.clear();
        m_active_targets.clear();
        end_drag_session();
    }

private:
    void clear_active_for_pointer(uint32_t pointer_id) noexcept {
        auto it = m_active_targets.find(pointer_id);
        if (it != m_active_targets.end()) {
            if (it->second) it->second->is_active = false;
            m_active_targets.erase(it);
        }
    }

    static RenderBox* find_drop_target(const HitTestResult& result) noexcept {
        for (const auto& entry : result.path()) {
            if (!entry.target) continue;
            auto* dh = entry.target->drag_handlers_if_any();
            if (entry.target->is_drop_target || entry.target->on_drag_drop ||
                (dh && (dh->on_drop || dh->on_drag_over))) {
                return entry.target;
            }
        }
        return nullptr;
    }

    void end_drag_session() noexcept {
        m_is_dragging = false;
        m_drag_candidate = nullptr;
        m_drag_source = nullptr;
        m_drop_target = nullptr;
        m_drag_pointer_id = 0;
        m_drag_payload = DragPayload{};
    }

    GestureBindingContext m_binding_ctx;
    PointerSignalResolver m_signal_resolver;
    MouseTracker m_mouse_tracker;
    HardwareKeyboard m_hardware_keyboard;
    HitTestOverrideFn m_hit_test_override;

    // Only retained paths pay for mount checks. Ordinary hit testing stays raw.
    struct Capture {
        MountedBoxRef<> target;
        Vec2 viewport_offset;
    };
    using CapturedPath = std::vector<Capture>;
    void capture_path(uint32_t pointer, const HitTestResult& hit) {
        auto& path = m_hit_tests[pointer];
        path.clear();
        path.reserve(hit.size());
        for (const auto& entry : hit.path()) {
            if (entry.target) path.push_back({MountedBoxRef(entry.target), entry.viewport_offset});
        }
    }
    std::unordered_map<uint32_t, CapturedPath> m_hit_tests;
    std::unordered_map<uint32_t, MountedBoxRef<>> m_active_targets;
    uint64_t m_tree_revision{};

    bool m_is_dragging{false};
    PointF m_drag_start_pos{0.0f, 0.0f};
    uint32_t m_drag_pointer_id{0};
    MountedBoxRef<> m_drag_candidate;
    MountedBoxRef<> m_drag_source;
    MountedBoxRef<> m_drop_target;
    DragPayload m_drag_payload{};
};

} // namespace ktui
