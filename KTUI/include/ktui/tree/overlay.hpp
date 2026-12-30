#pragma once

#include <ktui/pal/platform_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/tree/deferred_unmount.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/event/hit_test_tree.hpp>
#include <ktui/layout/box_constraints.hpp>
#include <memory>
#include <vector>
#include <algorithm>

namespace ktui {

class Window;

// 弹出层呈现模式 (Popup Presentation Mode)
// - Auto: 跟随宿主窗口默认策略（默认窗口内部绘制 InWindow，不自动创建系统浮窗）
// - OsWindow: 显式指定系统级独立浮窗（可突破宿主窗口边界；单窗口平台如 Web/Android/Headless 自动回退内部绘制）
// - InWindow: 显式指定窗口内部绘制（受限于宿主窗口边界）
enum class PopupPresentationMode : uint8_t {
    Auto = 0,
    OsWindow = 1,
    InWindow = 2
};

// 浮层条目 (Overlay Entry)
// 脱离父级容器 hardware clip 限制，在最顶层独立布局、渲染与捕获交互
struct OverlayEntry {
    uint64_t id{0};
    std::shared_ptr<RenderBox> content{nullptr};
    Vec2 global_pos{0.0f, 0.0f};
    Vec2 size{0.0f, 0.0f};
    bool dismiss_on_outside_click{true};
    bool is_modal{false};
    bool center_in_viewport{false};    // true 时每帧随 window_size 自动重新居中（如 ContentDialog 在窗口最大化/缩放时）
    bool allow_hit_passthrough{false}; // true 时若 content->hit_test 返回 false，则放行事件穿透到底层真实控件（如聚光灯镂空区）
    bool allow_os_popup{false};        // true 时允许升级为独立 OS 顶层无边框 Popup 浮窗
    bool force_os_popup{false};        // true 时（搭配 allow_os_popup）在桌面端始终以独立 OS 浮窗弹出
    PopupPresentationMode presentation_mode{PopupPresentationMode::Auto}; // 可选：指定 Auto / OsWindow / InWindow
    Color barrier_color{Color{0.0f, 0.0f, 0.0f, 0.50f}};
    Fn<void()> on_dismiss{nullptr};
    Fn<bool()> on_request_dismiss{nullptr}; // 可选：返回 true 表示浮层自行播放退场动画并在结束后调用 hide_overlay
};

// 浮层与弹出层管理器 (OverlayManager)
class OverlayManager {
public:
    OverlayManager() = default;
    ~OverlayManager() = default;

    void set_on_detach(Fn<void(RenderNode*)> hook) { m_on_detach = std::move(hook); }

    // 显示一个浮层条目，返回其全局唯一 ID
    uint64_t show(OverlayEntry entry) {
        if (entry.id == 0) {
            entry.id = m_next_id++;
        }
        if (entry.content) {
            assert(!entry.content->parent() && "Detach a child before showing it as an overlay");
            entry.content->set_subtree_detached(false);
            entry.content->set_offset(entry.global_pos);
        }
        m_entries.push_back(std::move(entry));
        return m_entries.back().id;
    }

    // 动态更新指定浮层的全局坐标（供 Toast 平滑沉降/补位等动画使用）
    void update_position(uint64_t id, Vec2 global_pos) noexcept {
        for (auto& e : m_entries) {
            if (e.id == id) {
                e.global_pos = global_pos;
                if (e.content) {
                    e.content->set_offset(global_pos);
                }
                return;
            }
        }
    }

    // 动态更新指定浮层的逻辑尺寸（供 AutoSuggestBox 等动态内容浮层同步尺寸）
    void update_size(uint64_t id, Vec2 new_size) noexcept {
        for (auto& e : m_entries) {
            if (e.id == id) {
                e.size = new_size;
                return;
            }
        }
    }

    // 按 ID 关闭指定浮层
    void hide(uint64_t id) {
        auto it = std::find_if(m_entries.begin(), m_entries.end(), [id](const OverlayEntry& e) {
            return e.id == id;
        });
        if (it != m_entries.end()) {
            auto removed = std::move(*it);
            m_entries.erase(it);
            finish_dismiss(removed);
        }
    }

    // 关闭最顶层浮层
    void dismiss_top() {
        if (!m_entries.empty()) {
            auto top = std::move(m_entries.back());
            m_entries.pop_back();
            finish_dismiss(top);
        }
    }

    // 关闭所有浮层
    void dismiss_all() {
        while (!m_entries.empty()) {
            dismiss_top();
        }
    }

    // 关闭所有非模态 anchored 浮层
    void dismiss_non_modal() {
        std::vector<OverlayEntry> removed;
        auto it = m_entries.begin();
        while (it != m_entries.end()) {
            if (!it->is_modal && it->dismiss_on_outside_click) {
                removed.push_back(std::move(*it));
                it = m_entries.erase(it);
            } else {
                ++it;
            }
        }
        for (auto& e : removed) finish_dismiss(e);
    }

    [[nodiscard]] bool has_active_overlay() const noexcept {
        return !m_entries.empty();
    }

    [[nodiscard]] bool has_modal_overlay() const noexcept {
        return std::any_of(m_entries.begin(), m_entries.end(), [](const OverlayEntry& e) {
            return e.is_modal;
        });
    }

    // 返回最顶层模态浮层的内容根节点 (用于 ContentDialog 等模态对话框的 Tab 焦点陷阱)
    [[nodiscard]] RenderBox* top_modal_content() const noexcept {
        for (auto it = m_entries.rbegin(); it != m_entries.rend(); ++it) {
            if (it->is_modal && it->content) return it->content.get();
        }
        return nullptr;
    }

    [[nodiscard]] size_t overlay_count() const noexcept {
        return m_entries.size();
    }

    [[nodiscard]] const std::vector<OverlayEntry>& entries() const noexcept {
        return m_entries;
    }

    [[nodiscard]] bool needs_redraw() const noexcept {
        return std::any_of(m_entries.begin(), m_entries.end(), [](const OverlayEntry& entry) {
            const auto& content = entry.content;
            return content && (content->needs_paint() || content->child_needs_paint() ||
                               content->needs_layout() || content->child_needs_layout());
        });
    }

    // 绘制所有激活的浮层（在主场景树绘制完成且弹出所有 clip 后在最顶层绘制）
    void layout_and_paint(PaintContext& ctx, Vec2 window_size) {
        if (m_entries.empty()) return;

        // 1. 若存在模态弹窗，先全屏绘制半透明阻断遮罩
        for (const auto& entry : m_entries) {
            if (entry.is_modal) {
                ctx.draw_rect(Rect::from_xywh(0.0f, 0.0f, window_size.x, window_size.y),
                              entry.barrier_color, 0.0f, 0.0f);
                break;
            }
        }

        // 2. 快照后先布局（确定真实尺寸再算居中偏移），再在最顶层绘制各个浮层
        DeferredUnmountQueue::DispatchScope unmount_guard;
        struct Snapshot {
            OverlayEntry entry;
            uint64_t generation;
        };
        std::vector<Snapshot> snapshot;
        snapshot.reserve(m_entries.size());
        for (const auto& e : m_entries) {
            if (e.content) snapshot.push_back({e, e.content->mount_generation()});
        }
        for (auto& [entry, generation] : snapshot) {
            if (!entry.content->is_mount_current(generation)) continue;

            // 布局浮层内容
            BoxConstraints constraints = (entry.size.x > 0.0f && entry.size.y > 0.0f)
                ? BoxConstraints::tight(entry.size)
                : BoxConstraints::loose(window_size);
            entry.content->layout(constraints);
            if (!entry.content->is_mount_current(generation)) continue;
            entry.content->clear_dirty_recursive();

            if (entry.center_in_viewport) {
                Vec2 sz = (entry.size.x > 0.0f && entry.size.y > 0.0f) ? entry.size : entry.content->size();
                Vec2 centered{
                    std::max(12.0f, std::round((window_size.x - sz.x) * 0.5f)),
                    std::max(44.0f, std::round((window_size.y - sz.y) * 0.5f))
                };
                entry.global_pos = centered;
                for (auto& live : m_entries) {
                    if (live.id == entry.id) {
                        live.global_pos = centered;
                        break;
                    }
                }
            }

            // 更新浮层节点的全局绝对偏移
            entry.content->set_offset(entry.global_pos);

            // 绘制浮层（使用 OffsetScope 平移到浮层全局坐标）
            PaintContext::OffsetScope scope(ctx, entry.global_pos);
            entry.content->paint(ctx);
        }
    }

    // 在 PointerDown 时先检测点击是否落在当前浮层外部，触发自动收起与模态拦截判定
    // 返回 true 表示应阻断本次按下事件穿透到下层（如模态遮罩拦截）
    bool process_outside_clicks_on_down(Vec2 win_pos) {
        if (m_entries.empty()) return false;
        for (size_t i = m_entries.size(); i > 0; --i) {
            if (i - 1 >= m_entries.size()) continue;
            auto& entry = m_entries[i - 1];
            if (!entry.content) continue;
            Vec2 sz = (entry.size.x > 0.0f && entry.size.y > 0.0f) ? entry.size : entry.content->size();
            Rect entry_rect = Rect::from_xywh(entry.global_pos.x, entry.global_pos.y, sz.x, sz.y);
            if (entry_rect.contains(win_pos)) {
                return false;
            }
            if (entry.dismiss_on_outside_click) {
                uint64_t id_to_dismiss = entry.id;
                bool was_modal = entry.is_modal;
                if (entry.on_request_dismiss) {
                    auto req = entry.on_request_dismiss;
                    entry.dismiss_on_outside_click = false;
                    entry.allow_hit_passthrough = !was_modal; // 模态退场动画期间仍拦截底层输入
                    const bool handled = req();
                    if (i - 1 > m_entries.size()) i = m_entries.size() + 1;
                    if (handled) {
                        if (was_modal) return true;
                        continue;
                    }
                }
                hide(id_to_dismiss);
                if (was_modal) return true;
                if (i - 1 > m_entries.size()) i = m_entries.size() + 1;
                continue;
            }
            if (entry.is_modal) {
                return true;
            }
        }
        return false;
    }

    // 供统一 HitTest 管线优先测试所有激活浮层（从顶层向下）
    // out_blocked == true 表示浮层或模态遮罩阻断穿透至底层主场景树
    bool hit_test_overlays(HitTestResult& result, Vec2 win_pos, PointerDeviceKind device_kind, bool& out_blocked) const {
        out_blocked = false;
        if (m_entries.empty()) return false;

        for (size_t i = m_entries.size(); i > 0; --i) {
            const auto& entry = m_entries[i - 1];
            if (!entry.content) continue;
            Vec2 sz = (entry.size.x > 0.0f && entry.size.y > 0.0f) ? entry.size : entry.content->size();
            Rect entry_rect = Rect::from_xywh(entry.global_pos.x, entry.global_pos.y, sz.x, sz.y);

            if (entry_rect.contains(win_pos)) {
                PointF local_p{win_pos.x - entry.global_pos.x, win_pos.y - entry.global_pos.y};
                const bool hit_ok = (device_kind == PointerDeviceKind::Touch)
                    ? entry.content->hit_test_touch(result, local_p)
                    : entry.content->hit_test(result, local_p);
                if (hit_ok) {
                    out_blocked = true;
                    return true;
                }
                if (entry.allow_hit_passthrough) {
                    continue;
                }
                out_blocked = true;
                return false;
            }
            if (entry.is_modal) {
                out_blocked = true;
                return false;
            }
        }
        return false;
    }

private:
    Fn<void(RenderNode*)> m_on_detach;
    void finish_dismiss(OverlayEntry& entry) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        if (entry.content) {
            entry.content->set_subtree_detached(true);
            if (m_on_detach) m_on_detach(entry.content.get());
        }
        DeferredUnmountQueue::global().defer(entry.content);
        if (entry.on_dismiss) entry.on_dismiss();
    }

    std::vector<OverlayEntry> m_entries;
    uint64_t m_next_id{1};
};

} // namespace ktui
