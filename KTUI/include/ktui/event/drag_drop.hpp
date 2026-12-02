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
        cancel_drag();
        m_active = true;
        m_source = source;
        m_payload = std::move(payload);
        m_payload.source = source;
        m_last_pos = start_pos;
        if (m_source) {
            DragEvent start_ev(DragEventType::DragStart, start_pos, m_payload);
            start_ev.local_position = start_pos - m_source->global_offset();
            InputMessage msg = InputMessage::make_drag_drop(&start_ev);
            m_source->handle_input_message(msg);
        }
    }

    void update_drag(RenderBox* root, PointF global_pos, KeyModifiers mods = {}) {
        if (!m_active || !root) return;
        m_last_pos = global_pos;
        HitTestResult hit;
        root->hit_test(hit, global_pos);

        RenderBox* next_target = find_drop_target(hit);
        if (next_target != m_current_target) {
            if (m_current_target) {
                DragEvent leave_ev(DragEventType::DragLeave, global_pos, m_payload, mods);
                leave_ev.local_position = global_pos - m_current_target->global_offset();
                InputMessage msg = InputMessage::make_drag_drop(&leave_ev);
                m_current_target->handle_input_message(msg);
            }
            m_current_target = next_target;
            if (m_current_target) {
                DragEvent enter_ev(DragEventType::DragEnter, global_pos, m_payload, mods);
                enter_ev.local_position = global_pos - m_current_target->global_offset();
                InputMessage msg = InputMessage::make_drag_drop(&enter_ev);
                m_current_target->handle_input_message(msg);
            }
        }
        if (m_current_target) {
            DragEvent over_ev(DragEventType::DragOver, global_pos, m_payload, mods);
            over_ev.local_position = global_pos - m_current_target->global_offset();
            InputMessage msg = InputMessage::make_drag_drop(&over_ev);
            m_current_target->handle_input_message(msg);
        }
    }

    bool end_drag(RenderBox* root, PointF global_pos, KeyModifiers mods = {}) {
        if (!m_active) return false;
        m_last_pos = global_pos;
        bool dropped = false;

        RenderBox* target = m_current_target;
        if (root) {
            HitTestResult hit;
            root->hit_test(hit, global_pos);
            if (RenderBox* hit_target = find_drop_target(hit)) {
                target = hit_target;
            }
        }
        if (target) {
            DragEvent drop_ev(DragEventType::Drop, global_pos, m_payload, mods);
            drop_ev.local_position = global_pos - target->global_offset();
            InputMessage msg = InputMessage::make_drag_drop(&drop_ev);
            const InputMessageResult res = target->handle_input_message(msg);
            dropped = drop_ev.accepted || (res != InputMessageResult::Ignored);
        }
        if (m_source) {
            DragEvent end_ev(DragEventType::DragEnd, global_pos, m_payload, mods);
            end_ev.local_position = global_pos - m_source->global_offset();
            end_ev.accepted = dropped;
            InputMessage msg = InputMessage::make_drag_drop(&end_ev);
            m_source->handle_input_message(msg);
        }
        reset();
        return dropped;
    }

    void cancel_drag() {
        if (!m_active) return;
        if (m_current_target) {
            DragEvent leave_ev(DragEventType::DragLeave, m_last_pos, m_payload);
            leave_ev.local_position = m_last_pos - m_current_target->global_offset();
            InputMessage msg = InputMessage::make_drag_drop(&leave_ev);
            m_current_target->handle_input_message(msg);
        }
        if (m_source) {
            DragEvent end_ev(DragEventType::DragEnd, m_last_pos, m_payload);
            end_ev.local_position = m_last_pos - m_source->global_offset();
            InputMessage msg = InputMessage::make_drag_drop(&end_ev);
            m_source->handle_input_message(msg);
        }
        reset();
    }

    void on_node_destroyed(RenderBox* node) noexcept {
        if (m_source == node) m_source = nullptr;
        if (m_current_target == node) m_current_target = nullptr;
    }

    [[nodiscard]] bool is_dragging() const noexcept { return m_active; }
    [[nodiscard]] RenderBox* current_target() const noexcept { return m_current_target; }
    [[nodiscard]] const DragPayload& payload() const noexcept { return m_payload; }

private:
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

    void reset() noexcept {
        m_active = false;
        m_source = nullptr;
        m_current_target = nullptr;
        m_payload = DragPayload{};
        m_last_pos = PointF{0.0f, 0.0f};
    }

    bool m_active{false};
    RenderBox* m_source{nullptr};
    RenderBox* m_current_target{nullptr};
    DragPayload m_payload{};
    PointF m_last_pos{0.0f, 0.0f};
};

} // namespace ktui
