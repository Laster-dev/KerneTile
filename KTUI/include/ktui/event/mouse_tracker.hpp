#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/hit_test_tree.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 MouseTracker
// 1. 维护每个指向设备 (device_id) 的最后位置与命中注解链
// 2. 自动 diff 前后命中集合，按 Flutter 顺序合成 PointerExitEvent (内->外) 与 PointerEnterEvent (外->内)
// 3. 派发 PointerHoverEvent，同时沿最内层非 CursorShape::Defer 节点裁决系统光标形状 (消除重复 HitTest)
// 4. 支持在布局/滚动变动后通过 update_all_devices() 主动刷新悬停与光标状态
// ==============================================================================
class MouseTracker {
public:
    using HitTestCallback = Fn<HitTestResult(PointF)>;

    MouseTracker() = default;

    void set_on_cursor_changed(Fn<void(CursorShape)> cb) {
        m_on_cursor_changed = std::move(cb);
    }

    void handle_pointer_removed(int32_t device_id, const PointerEvent& src_event) {
        auto it = m_devices.find(device_id);
        if (it == m_devices.end()) return;
        std::vector<RenderBox*> old_chain = std::move(it->second.annotations);
        m_devices.erase(it);
        dispatch_exits(old_chain, src_event);
        resolve_and_notify_cursor();
    }

    // 统一在指针事件到达（已有 HitTestResult，零额外遍历！）时驱动 Enter / Exit / Hover 与 Cursor
    void update_with_hit_test(const PointerEvent& event, const HitTestResult& hit_result) {
        if (event.device_kind == PointerDeviceKind::Touch) {
            clear_all_devices(event);
            return;
        }
        if (event.is_removed()) {
            handle_pointer_removed(event.device, event);
            return;
        }

        auto& state = m_devices[event.device];
        state.last_position = event.position;
        state.device_kind = event.device_kind;
        state.last_event = event;
        state.connected = true;

        m_next_chain_scratch.clear();
        m_next_locals_scratch.clear();
        m_next_chain_scratch.reserve(hit_result.size());
        m_next_locals_scratch.reserve(hit_result.size());
        for (const auto& entry : hit_result.path()) {
            if (!entry.target) continue;
            if (std::find(m_next_chain_scratch.begin(), m_next_chain_scratch.end(), entry.target) == m_next_chain_scratch.end()) {
                m_next_chain_scratch.push_back(entry.target);
                m_next_locals_scratch.push_back(entry.local_position);
            }
        }

        // 计算离开集合（旧有新无，保持内->外顺序）与进入集合（新有旧无，反转为外->内顺序）
        m_exited_scratch.clear();
        for (RenderBox* old_node : state.annotations) {
            if (std::find(m_next_chain_scratch.begin(), m_next_chain_scratch.end(), old_node) == m_next_chain_scratch.end()) {
                m_exited_scratch.push_back(old_node);
            }
        }

        m_entered_scratch.clear();
        m_entered_locals_scratch.clear();
        for (size_t i = m_next_chain_scratch.size(); i > 0; --i) {
            RenderBox* node = m_next_chain_scratch[i - 1];
            if (std::find(state.annotations.begin(), state.annotations.end(), node) == state.annotations.end()) {
                m_entered_scratch.push_back(node);
                m_entered_locals_scratch.push_back(m_next_locals_scratch[i - 1]);
            }
        }

        state.annotations.assign(m_next_chain_scratch.begin(), m_next_chain_scratch.end());

        m_destroyed_in_dispatch.clear();

        // 1. 先派发 Exit（内 -> 外）
        dispatch_exits(m_exited_scratch, event);

        // 2. 再派发 Enter（外 -> 内）
        for (size_t i = 0; i < m_entered_scratch.size(); ++i) {
            RenderBox* node = m_entered_scratch[i];
            if (!node || is_destroyed_in_dispatch(node)) continue;
            node->is_hovered = true;
            if (node->on_pointer_enter) {
                PointerEnterEvent enter_ev;
                copy_pointer_metadata(enter_ev, event);
                enter_ev.local_position = m_entered_locals_scratch[i];
                node->on_pointer_enter(enter_ev);
            }
        }

        // 3. 若未按下按钮（PointerHover），派发 PointerHoverEvent（内 -> 外）
        // 帧后合成刷新 (event.synthesized) 仅在悬停拓扑实际发生 Enter/Exit 变动时补发 Hover，
        // 避免鼠标静止不动时反复唤醒 pointer_reveal / tactile_press 造成 120FPS 持续空转！
        const bool dispatch_hover = event.is_hover() && !event.down() &&
            (!event.synthesized || !m_exited_scratch.empty() || !m_entered_scratch.empty());
        if (dispatch_hover) {
            for (const auto& entry : hit_result.path()) {
                RenderBox* target = entry.target;
                if (!target || is_destroyed_in_dispatch(target)) continue;
                PointerHoverEvent hover_ev;
                copy_pointer_metadata(hover_ev, event);
                hover_ev.local_position = entry.local_position;
                if (target->on_pointer_hover) {
                    target->on_pointer_hover(hover_ev);
                }
                if (hover_ev.is_propagation_stopped()) {
                    break;
                }
            }
        }

        m_destroyed_in_dispatch.clear();
        resolve_and_notify_cursor();
    }

    // 拖动或按钮释放期间保持设备坐标与按键掩码同步，但不派发 Enter/Exit/Hover
    void update_device_state(const PointerEvent& event) {
        if (event.device_kind == PointerDeviceKind::Touch) return;
        auto& state = m_devices[event.device];
        state.last_position = event.position;
        state.device_kind = event.device_kind;
        state.last_event = event;
        state.connected = true;
    }

    // 帧布局 / 滚动 / 树拓扑变动后主动刷新所有已知鼠标设备（即使鼠标坐标没变，Enter/Exit/Cursor 也立即准确更新）
    void update_all_devices(const HitTestCallback& hit_tester) {
        if (!hit_tester || m_devices.empty()) return;
        std::vector<int32_t> device_ids;
        device_ids.reserve(m_devices.size());
        for (const auto& kv : m_devices) {
            if (kv.second.connected) device_ids.push_back(kv.first);
        }
        for (int32_t dev_id : device_ids) {
            auto it = m_devices.find(dev_id);
            if (it == m_devices.end()) continue;
            // 按键按住（拖拽/按压）期间不合成 PointerHover，避免 Hover 回调干扰主动拖拽状态
            if (it->second.last_event.buttons != PointerButtons::kNone) {
                continue;
            }
            PointerHoverEvent synth_ev;
            copy_pointer_metadata(synth_ev, it->second.last_event);
            synth_ev.device = dev_id;
            synth_ev.position = it->second.last_position;
            synth_ev.buttons = PointerButtons::kNone;
            synth_ev.synthesized = true;
            HitTestResult res = hit_tester(synth_ev.position);
            update_with_hit_test(synth_ev, res);
        }
    }

    void clear_all_devices(const PointerEvent& cause_event) {
        if (m_devices.empty()) return;
        std::vector<RenderBox*> all_exits;
        for (auto& kv : m_devices) {
            for (RenderBox* node : kv.second.annotations) {
                if (std::find(all_exits.begin(), all_exits.end(), node) == all_exits.end()) {
                    all_exits.push_back(node);
                }
            }
        }
        m_devices.clear();
        m_destroyed_in_dispatch.clear();
        dispatch_exits(all_exits, cause_event);
        m_destroyed_in_dispatch.clear();
        set_resolved_cursor(CursorShape::Arrow);
    }

    void forget_node(RenderBox* node) noexcept {
        if (!node) return;
        m_destroyed_in_dispatch.push_back(node);
        for (auto& kv : m_devices) {
            auto& vec = kv.second.annotations;
            vec.erase(std::remove(vec.begin(), vec.end(), node), vec.end());
        }
    }

    [[nodiscard]] CursorShape active_cursor() const noexcept { return m_active_cursor; }

    [[nodiscard]] bool is_mouse_connected() const noexcept {
        for (const auto& kv : m_devices) {
            if (kv.second.connected && kv.second.device_kind != PointerDeviceKind::Touch) {
                return true;
            }
        }
        return false;
    }

    void clear() {
        m_devices.clear();
        m_active_cursor = CursorShape::Arrow;
    }

private:
    struct DeviceState {
        PointF last_position{0.0f, 0.0f};
        PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
        PointerEvent last_event{};
        std::vector<RenderBox*> annotations; // 内 -> 外
        bool connected{false};
    };

    static void copy_pointer_metadata(PointerEvent& dst, const PointerEvent& src) noexcept {
        dst.pointer = src.pointer;
        dst.device = src.device;
        dst.device_kind = src.device_kind;
        dst.position = src.position;
        dst.delta = src.delta;
        dst.local_delta = src.local_delta;
        dst.button = src.button;
        dst.buttons = src.buttons;
        dst.modifiers = src.modifiers;
        dst.timestamp_ms = src.timestamp_ms;
    }

    void dispatch_exits(const std::vector<RenderBox*>& exits, const PointerEvent& src_event) {
        for (RenderBox* old_node : exits) {
            if (!old_node || is_destroyed_in_dispatch(old_node)) continue;
            // 若无其他鼠标准备悬停在同一节点上，清除 is_hovered
            if (!is_node_hovered_by_any_device(old_node)) {
                old_node->is_hovered = false;
                if (old_node->on_pointer_exit) {
                    PointerExitEvent exit_ev;
                    copy_pointer_metadata(exit_ev, src_event);
                    exit_ev.local_position = src_event.position - old_node->global_offset();
                    old_node->on_pointer_exit(exit_ev);
                }
            }
        }
    }

    [[nodiscard]] bool is_node_hovered_by_any_device(RenderBox* node) const noexcept {
        for (const auto& kv : m_devices) {
            if (std::find(kv.second.annotations.begin(), kv.second.annotations.end(), node) !=
                kv.second.annotations.end()) {
                return true;
            }
        }
        return false;
    }

    void resolve_and_notify_cursor() {
        CursorShape next = CursorShape::Arrow;
        for (const auto& kv : m_devices) {
            if (!kv.second.connected) continue;
            for (RenderBox* node : kv.second.annotations) {
                if (node && node->cursor_shape != CursorShape::Defer) {
                    next = node->cursor_shape;
                    break;
                }
            }
            break;
        }
        set_resolved_cursor(next);
    }

    void set_resolved_cursor(CursorShape c) {
        if (c == CursorShape::Defer) c = CursorShape::Arrow;
        if (m_active_cursor != c) {
            m_active_cursor = c;
            if (m_on_cursor_changed) {
                m_on_cursor_changed(c);
            }
        }
    }

    [[nodiscard]] bool is_destroyed_in_dispatch(RenderBox* node) const noexcept {
        return std::find(m_destroyed_in_dispatch.begin(), m_destroyed_in_dispatch.end(), node) !=
               m_destroyed_in_dispatch.end();
    }

    std::unordered_map<int32_t, DeviceState> m_devices;
    std::vector<RenderBox*> m_destroyed_in_dispatch;
    std::vector<RenderBox*> m_next_chain_scratch;
    std::vector<PointF> m_next_locals_scratch;
    std::vector<RenderBox*> m_exited_scratch;
    std::vector<RenderBox*> m_entered_scratch;
    std::vector<PointF> m_entered_locals_scratch;
    CursorShape m_active_cursor{CursorShape::Arrow};
    Fn<void(CursorShape)> m_on_cursor_changed;
};

} // namespace ktui
