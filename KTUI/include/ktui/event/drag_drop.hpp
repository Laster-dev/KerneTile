#pragma once

#include <ktui/tree/render_box.hpp>
#include <ktui/event/hit_test_tree.hpp>

namespace ktui {

// ==============================================================================
// 独立编程式拖放会话管理器 (对齐 Flutter Draggable / DragTarget)
// 支持触摸长按拖动、外部驱动或自定义手势进入 DragEnter -> DragOver -> DragLeave -> Drop -> DragEnd 全链路，
// 所有事件均经 RenderBox::handle_input_message(InputMessage::make_drag_drop(...)) 派发。
// ==============================================================================
class DragDropManager {
public:
    DragDropManager() = default;

    void begin_drag(RenderBox* source, DragPayload payload, PointF start_pos) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const MountedBoxRef next(source);
        if (m_finishing) reset_for_tree_change();
        else cancel_drag();
        if (m_active || (source && !next)) return;
        ++m_session;
        m_active = true;
        m_source = next;
        m_payload = std::move(payload);
        m_payload.source = source;
        m_last_pos = start_pos;
        if (source) send(source, DragEventType::DragStart, start_pos);
    }

    void update_drag(RenderBox* root, PointF global_pos, KeyModifiers mods = {}) {
        if (!is_dragging() || m_finishing || !root) return;
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const auto session = m_session;
        m_last_pos = global_pos;
        HitTestResult hit;
        root->hit_test(hit, global_pos);
        if (!current(session)) return;
        RenderBox* next_target = find_drop_target(hit);
        if (next_target != m_current_target.get()) {
            const MountedBoxRef next(next_target);
            if (auto* previous = m_current_target.get()) {
                send(previous, DragEventType::DragLeave, global_pos, mods);
            }
            if (!current(session) || (next_target && !next)) return;
            m_current_target = next;
            if (next_target) send(next_target, DragEventType::DragEnter, global_pos, mods);
        }
        if (current(session) && m_current_target) {
            send(m_current_target.get(), DragEventType::DragOver, global_pos, mods);
        }
    }

    bool end_drag(RenderBox* root, PointF global_pos, KeyModifiers mods = {}) {
        if (!is_dragging() || m_finishing) return false;
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const auto session = m_session;
        m_finishing = true;
        if (root) {
            HitTestResult hit;
            root->hit_test(hit, global_pos);
            if (!current(session)) return false;
            if (auto* target = find_drop_target(hit)) m_current_target = target;
        }
        const bool dropped = m_current_target &&
            send(m_current_target.get(), DragEventType::Drop, global_pos, mods);
        if (current(session) && m_source) {
            send(m_source.get(), DragEventType::DragEnd, global_pos, mods, dropped);
        }
        if (m_session == session) reset_for_tree_change();
        return dropped;
    }

    void cancel_drag() {
        if (!m_active || m_finishing) return;
        DeferredUnmountQueue::DispatchScope unmount_guard;
        const auto session = m_session;
        m_finishing = true;
        if (is_dragging() && m_current_target) {
            send(m_current_target.get(), DragEventType::DragLeave, m_last_pos);
        }
        if (current(session) && m_source) send(m_source.get(), DragEventType::DragEnd, m_last_pos);
        if (m_session == session) reset_for_tree_change();
    }

    void on_node_destroyed(RenderBox* node) noexcept {
        if (node && (m_source.matches(node) || m_current_target.matches(node) || m_payload.source == node)) {
            reset_for_tree_change();
        }
    }

    void reset_for_tree_change() noexcept {
        ++m_session;
        m_active = m_finishing = false;
        m_source = nullptr;
        m_current_target = nullptr;
        m_payload = {};
        m_last_pos = {};
    }

    [[nodiscard]] bool is_dragging() const noexcept {
        return m_active && (!m_payload.source || m_source) &&
               (m_current_target.matches(nullptr) || m_current_target);
    }
    [[nodiscard]] RenderBox* current_target() const noexcept {
        return is_dragging() ? m_current_target.get() : nullptr;
    }
    [[nodiscard]] const DragPayload& payload() const noexcept {
        static const DragPayload empty{};
        return is_dragging() ? m_payload : empty;
    }

private:
    bool current(uint64_t session) const noexcept {
        return session == m_session && is_dragging();
    }

    bool send(RenderBox* target, DragEventType kind, PointF pos, KeyModifiers mods = {}, bool accepted = false) {
        DragEvent event(kind, pos, m_payload, mods);
        event.local_position = pos - target->global_offset();
        event.accepted = accepted;
        auto result = target->handle_input_message(InputMessage::make_drag_drop(&event));
        return event.accepted || result != InputMessageResult::Ignored;
    }

    [[nodiscard]] static RenderBox* find_drop_target(const HitTestResult& hit) noexcept {
        for (const auto& entry : hit.path()) {
            if (!entry.target) continue;
            auto* dh = entry.target->drag_handlers_if_any();
            if (entry.target->is_drop_target || entry.target->on_drag_drop ||
                (dh && (dh->on_drop || dh->on_drag_over || dh->on_drag_enter))) {
                return entry.target;
            }
        }
        return nullptr;
    }

    uint64_t m_session{};
    bool m_active{};
    bool m_finishing{};
    MountedBoxRef<> m_source;
    MountedBoxRef<> m_current_target;
    DragPayload m_payload{};
    PointF m_last_pos{0.0f, 0.0f};
};

} // namespace ktui
