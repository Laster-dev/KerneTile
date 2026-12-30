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
        const auto revision = ++m_update_revision;
        auto old_chain = std::move(it->second.annotations);
        m_devices.erase(it);
        dispatch_exits(old_chain, src_event, revision);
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

        // A nested update owns the scratch buffers from that point on.
        const auto revision = ++m_update_revision;
        m_next_chain_scratch.clear();
        m_next_locals_scratch.clear();
        m_next_chain_scratch.reserve(hit_result.size());
        m_next_locals_scratch.reserve(hit_result.size());
        for (const auto& entry : hit_result.path()) {
            if (!entry.target) continue;
            if (std::find(m_next_chain_scratch.begin(), m_next_chain_scratch.end(), entry.target) == m_next_chain_scratch.end()) {
                m_next_chain_scratch.emplace_back(entry.target);
                m_next_locals_scratch.push_back(entry.local_position);
            }
        }

        // 计算离开集合（旧有新无，保持内->外顺序）与进入集合（新有旧无，反转为外->内顺序）
        m_exited_scratch.clear();
        for (const auto& old : state.annotations) {
            auto* old_node = old.get();
            if (!old_node) continue;
            if (std::find(m_next_chain_scratch.begin(), m_next_chain_scratch.end(), old_node) == m_next_chain_scratch.end()) {
                m_exited_scratch.push_back(old);
            }
        }

        m_entered_scratch.clear();
        m_entered_locals_scratch.clear();
        for (size_t i = m_next_chain_scratch.size(); i > 0; --i) {
            RenderBox* node = m_next_chain_scratch[i - 1].get();
            if (std::find(state.annotations.begin(), state.annotations.end(), node) == state.annotations.end()) {
                m_entered_scratch.push_back(m_next_chain_scratch[i - 1]);
                m_entered_locals_scratch.push_back(m_next_locals_scratch[i - 1]);
            }
        }

        state.annotations.assign(m_next_chain_scratch.begin(), m_next_chain_scratch.end());


        // 1. 先派发 Exit（内 -> 外）
        dispatch_exits(m_exited_scratch, event, revision);
        if (revision != m_update_revision) return;

        // 2. 再派发 Enter（外 -> 内）
        for (size_t i = 0; i < m_entered_scratch.size(); ++i) {
            RenderBox* node = m_entered_scratch[i].get();
            if (!node) continue;
            node->is_hovered = true;
            if (node->on_pointer_enter) {
                PointerEnterEvent enter_ev;
                copy_pointer_metadata(enter_ev, event);
                enter_ev.local_position = m_entered_locals_scratch[i];
                node->on_pointer_enter(enter_ev);
                if (revision != m_update_revision) return;
            }
        }

        // 3. 若未按下按钮（PointerHover），派发 PointerHoverEvent（内 -> 外）
        // 帧后合成刷新 (event.synthesized) 仅在悬停拓扑实际发生 Enter/Exit 变动时补发 Hover，
        // 避免鼠标静止不动时反复唤醒 pointer_reveal / tactile_press 造成 120FPS 持续空转！
        const bool dispatch_hover = event.is_hover() && !event.down() &&
            (!event.synthesized || !m_exited_scratch.empty() || !m_entered_scratch.empty());
        if (dispatch_hover) {
            for (size_t i = 0; i < m_next_chain_scratch.size(); ++i) {
                RenderBox* target = m_next_chain_scratch[i].get();
                if (!target) continue;
                PointerHoverEvent hover_ev;
                copy_pointer_metadata(hover_ev, event);
                hover_ev.local_position = m_next_locals_scratch[i];
                if (target->on_pointer_hover) {
                    target->on_pointer_hover(hover_ev);
                    if (revision != m_update_revision) return;
                }
                if (hover_ev.is_propagation_stopped()) {
                    break;
                }
            }
        }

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
        const auto revision = ++m_update_revision;
        std::vector<MountedBoxRef<>> all_exits;
        for (auto& kv : m_devices) {
            for (const auto& ref : kv.second.annotations) {
                auto* node = ref.get();
                if (node && std::find(all_exits.begin(), all_exits.end(), node) == all_exits.end()) {
                    all_exits.push_back(ref);
                }
            }
        }
        m_devices.clear();
        dispatch_exits(all_exits, cause_event, revision);
        if (revision != m_update_revision) return;
        set_resolved_cursor(CursorShape::Arrow);
    }

    void forget_node(RenderBox* node) noexcept {
        if (!node) return;
        for (auto& kv : m_devices) {
            auto& vec = kv.second.annotations;
            std::erase_if(vec, [node](const auto& ref) { return ref.matches(node); });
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
        ++m_update_revision;
        m_devices.clear();
        m_active_cursor = CursorShape::Arrow;
    }

private:
    struct DeviceState {
        PointF last_position{0.0f, 0.0f};
        PointerDeviceKind device_kind{PointerDeviceKind::Mouse};
        PointerEvent last_event{};
        std::vector<MountedBoxRef<>> annotations; // 内 -> 外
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

    void dispatch_exits(const std::vector<MountedBoxRef<>>& exits, const PointerEvent& src_event,
                        uint64_t revision) {
        for (const auto& ref : exits) {
            auto* old_node = ref.get();
            if (!old_node) continue;
            // 若无其他鼠标准备悬停在同一节点上，清除 is_hovered
            if (!is_node_hovered_by_any_device(old_node)) {
                old_node->is_hovered = false;
                if (old_node->on_pointer_exit) {
                    PointerExitEvent exit_ev;
                    copy_pointer_metadata(exit_ev, src_event);
                    exit_ev.local_position = src_event.position - old_node->global_offset();
                    old_node->on_pointer_exit(exit_ev);
                    if (revision != m_update_revision) return;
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
            for (const auto& ref : kv.second.annotations) {
                auto* node = ref.get();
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

    uint64_t m_update_revision{};
    std::unordered_map<int32_t, DeviceState> m_devices;
    std::vector<MountedBoxRef<>> m_next_chain_scratch;
    std::vector<PointF> m_next_locals_scratch;
    std::vector<MountedBoxRef<>> m_exited_scratch;
    std::vector<MountedBoxRef<>> m_entered_scratch;
    std::vector<PointF> m_entered_locals_scratch;
    CursorShape m_active_cursor{CursorShape::Arrow};
    Fn<void(CursorShape)> m_on_cursor_changed;
};

} // namespace ktui
