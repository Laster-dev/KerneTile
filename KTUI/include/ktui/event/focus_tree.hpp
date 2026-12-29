#pragma once

#include "event_types.hpp"
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>
#include <vector>

namespace ktui {

enum class FocusDirection : uint8_t {
    Up = 0,
    Down,
    Left,
    Right,
    Next,
    Previous
};

// 声明式快捷键绑定激活器 (对齐 Flutter SingleActivator / Shortcuts)
struct ShortcutActivator {
    LogicalKeyboardKey key{};
    bool ctrl{false};
    bool shift{false};
    bool alt{false};
    bool meta{false};

    [[nodiscard]] bool matches(const KeyEvent& ev) const noexcept {
        return ev.logical_key == key &&
               ev.modifiers.ctrl == ctrl &&
               ev.modifiers.shift == shift &&
               ev.modifiers.alt == alt &&
               ev.modifiers.meta == meta;
    }
};

// ==============================================================================
// 全局焦点管理器 (Focus Manager)
// 1. 管理当前聚焦节点与模态焦点作用域 (FocusScope)
// 2. 沿 Focus 祖先链通过强制输入契约 handle_input_message 分发物理键盘事件
// 3. 负责 Tab / Shift+Tab 顺序导航、方向键空间焦点导航 (DirectionalFocusTraversal) 与 Shortcuts
// ==============================================================================
class FocusManager {
public:
    FocusManager() = default;

    [[nodiscard]] RenderBox* focused_node() const noexcept {
        return m_focused_node;
    }

    [[nodiscard]] bool is_focus_visible() const noexcept {
        return m_focus_visible && m_focused_node != nullptr;
    }

    void set_focus_visible(bool visible) noexcept {
        m_focus_visible = visible;
    }

    void set_on_focus_changed(Fn<void(RenderBox* prev, RenderBox* next)> cb) {
        m_on_focus_changed = std::move(cb);
    }

    void push_focus_scope(RenderBox* scope_root, bool trap_focus = true) {
        if (!scope_root) return;
        for (const auto& s : m_focus_scopes) {
            if (s.root == scope_root) return;
        }
        m_focus_scopes.push_back(ScopeEntry{scope_root, m_focused_node, trap_focus});
    }

    void pop_focus_scope(RenderBox* scope_root) {
        if (!scope_root) return;
        for (size_t i = m_focus_scopes.size(); i > 0; --i) {
            if (m_focus_scopes[i - 1].root == scope_root) {
                RenderBox* restore_target = m_focus_scopes[i - 1].saved_focus;
                m_focus_scopes.erase(m_focus_scopes.begin() + static_cast<ptrdiff_t>(i - 1));
                if (restore_target && (!m_focused_node || is_descendant_of(m_focused_node, scope_root))) {
                    request_focus(restore_target, false);
                } else if (m_focused_node && is_descendant_of(m_focused_node, scope_root)) {
                    clear_focus();
                }
                return;
            }
        }
    }

    [[nodiscard]] RenderBox* active_scope_root(RenderBox* fallback_root) const noexcept {
        for (size_t i = m_focus_scopes.size(); i > 0; --i) {
            if (m_focus_scopes[i - 1].trap_focus && m_focus_scopes[i - 1].root) {
                return m_focus_scopes[i - 1].root;
            }
        }
        return fallback_root;
    }

    void register_shortcut(ShortcutActivator activator, Fn<bool()> action) {
        if (action) {
            m_shortcuts.push_back(ShortcutEntry{activator, std::move(action)});
        }
    }

    void clear_shortcuts() noexcept {
        m_shortcuts.clear();
    }

    void request_focus(RenderBox* node, bool keyboard_initiated = false) {
        if (m_focused_node == node) {
            if (keyboard_initiated) {
                m_focus_visible = true;
            }
            return;
        }

        RenderBox* prev = m_focused_node;
        std::weak_ptr<bool> prev_alive = prev ? prev->alive_token() : std::weak_ptr<bool>{};
        m_focused_node = node;
        m_focus_visible = keyboard_initiated && (node != nullptr);

        if (prev) {
            FocusEvent lost_event(false, keyboard_initiated);
            InputMessage msg = InputMessage::make_focus(&lost_event);
            prev->handle_input_message(msg);
        }

        if (m_focused_node == node && m_focused_node) {
            FocusEvent gain_event(true, keyboard_initiated);
            InputMessage msg = InputMessage::make_focus(&gain_event);
            m_focused_node->handle_input_message(msg);
        }

        if (m_on_focus_changed) {
            auto pg = prev ? prev_alive.lock() : std::shared_ptr<bool>{};
            RenderBox* safe_prev = (pg && *pg) ? prev : nullptr;
            m_on_focus_changed(safe_prev, m_focused_node);
        }
    }

    // 沿焦点祖先链向上冒泡分发物理按键事件，遵循 KeyEventResult，并支持 Shortcuts/Actions
    KeyEventResult dispatch_key_event(RenderBox* scope_root, const KeyEvent& event) {
        DeferredUnmountQueue::DispatchScope unmount_guard;
        RenderBox* effective_scope = active_scope_root(scope_root);
        RenderBox* current = m_focused_node ? m_focused_node : effective_scope;
        const InputMessage msg = InputMessage::make_keyboard(&event);
        m_tree_mutated = false;
        while (current) {
            RenderBox* next_parent = (current == effective_scope || current == scope_root)
                ? nullptr
                : (current->parent() ? current->parent()->as_render_box() : nullptr);
            const InputMessageResult res = current->handle_input_message(msg);
            if (res == InputMessageResult::Handled) {
                return KeyEventResult::Handled;
            }
            if (res == InputMessageResult::ConsumedAndStop) {
                return KeyEventResult::SkipRemainingHandlers;
            }
            if (m_tree_mutated) {
                break;
            }
            current = next_parent;
        }
        if (event.is_down_or_repeat()) {
            const auto shortcuts = m_shortcuts;
            for (const auto& sc : shortcuts) {
                if (sc.activator.matches(event) && sc.action && sc.action()) {
                    return KeyEventResult::Handled;
                }
            }
        }
        return KeyEventResult::Ignored;
    }

    bool focus_next(RenderBox* scope_root, bool backwards = false) {
        RenderBox* effective_scope = active_scope_root(scope_root);
        if (!effective_scope) return false;

        struct Candidate {
            RenderBox* box;
            int32_t tab_order;
            size_t tree_index;
        };
        std::vector<Candidate> list;
        collect_focusables(effective_scope, list);
        if (list.empty()) return false;

        std::stable_sort(list.begin(), list.end(), [](const Candidate& a, const Candidate& b) {
            const int32_t oa = (a.tab_order > 0) ? a.tab_order : INT32_MAX;
            const int32_t ob = (b.tab_order > 0) ? b.tab_order : INT32_MAX;
            if (oa != ob) return oa < ob;
            return a.tree_index < b.tree_index;
        });

        size_t cur_idx = list.size();
        for (size_t i = 0; i < list.size(); ++i) {
            if (list[i].box == m_focused_node) {
                cur_idx = i;
                break;
            }
        }

        size_t next_idx = 0;
        if (cur_idx == list.size()) {
            next_idx = backwards ? (list.size() - 1) : 0;
        } else if (backwards) {
            next_idx = (cur_idx == 0) ? (list.size() - 1) : (cur_idx - 1);
        } else {
            next_idx = (cur_idx + 1) % list.size();
        }

        request_focus(list[next_idx].box, true);
        return true;
    }

    // 方向键 / 遥控器空间焦点遍历 (对齐 Flutter DirectionalFocusTraversalPolicy)
    bool focus_in_direction(RenderBox* scope_root, FocusDirection dir) {
        if (dir == FocusDirection::Next) return focus_next(scope_root, false);
        if (dir == FocusDirection::Previous) return focus_next(scope_root, true);

        RenderBox* effective_scope = active_scope_root(scope_root);
        if (!effective_scope) return false;

        struct Candidate {
            RenderBox* box;
            int32_t tab_order;
            size_t tree_index;
        };
        std::vector<Candidate> list;
        collect_focusables(effective_scope, list);
        if (list.empty()) return false;

        if (!m_focused_node || !is_descendant_of(m_focused_node, effective_scope)) {
            request_focus(list.front().box, true);
            return true;
        }

        const Vec2 cur_g = m_focused_node->global_offset();
        const Vec2 cur_s = m_focused_node->size();
        const PointF cur_c{cur_g.x + cur_s.x * 0.5f, cur_g.y + cur_s.y * 0.5f};

        RenderBox* best = nullptr;
        float best_score = std::numeric_limits<float>::max();

        for (const auto& c : list) {
            if (c.box == m_focused_node) continue;
            const Vec2 cg = c.box->global_offset();
            const Vec2 cs = c.box->size();
            const PointF cc{cg.x + cs.x * 0.5f, cg.y + cs.y * 0.5f};

            float primary = 0.0f;
            float ortho = 0.0f;
            bool in_cone = false;
            switch (dir) {
                case FocusDirection::Up:
                    primary = cur_c.y - cc.y;
                    ortho = std::abs(cc.x - cur_c.x);
                    in_cone = (primary > 1.0f);
                    break;
                case FocusDirection::Down:
                    primary = cc.y - cur_c.y;
                    ortho = std::abs(cc.x - cur_c.x);
                    in_cone = (primary > 1.0f);
                    break;
                case FocusDirection::Left:
                    primary = cur_c.x - cc.x;
                    ortho = std::abs(cc.y - cur_c.y);
                    in_cone = (primary > 1.0f);
                    break;
                case FocusDirection::Right:
                    primary = cc.x - cur_c.x;
                    ortho = std::abs(cc.y - cur_c.y);
                    in_cone = (primary > 1.0f);
                    break;
                default:
                    break;
            }
            if (!in_cone) continue;
            const float score = primary + ortho * 2.5f;
            if (score < best_score) {
                best_score = score;
                best = c.box;
            }
        }

        if (best) {
            request_focus(best, true);
            return true;
        }
        return false;
    }

    void forget_node(RenderBox* node) noexcept {
        m_tree_mutated = true;
        for (size_t i = m_focus_scopes.size(); i > 0; --i) {
            if (m_focus_scopes[i - 1].root == node) {
                m_focus_scopes.erase(m_focus_scopes.begin() + static_cast<ptrdiff_t>(i - 1));
            } else if (m_focus_scopes[i - 1].saved_focus == node) {
                m_focus_scopes[i - 1].saved_focus = nullptr;
            }
        }
        if (m_focused_node == node) {
            m_focused_node = nullptr;
            m_focus_visible = false;
        }
    }

    void clear_focus() {
        m_focus_visible = false;
        request_focus(nullptr, false);
    }

private:
    struct ScopeEntry {
        RenderBox* root{nullptr};
        RenderBox* saved_focus{nullptr};
        bool trap_focus{true};
    };

    struct ShortcutEntry {
        ShortcutActivator activator{};
        Fn<bool()> action;
    };

    [[nodiscard]] static bool is_descendant_of(const RenderNode* node, const RenderNode* ancestor) noexcept {
        for (const RenderNode* cur = node; cur != nullptr; cur = cur->parent()) {
            if (cur == ancestor) return true;
        }
        return false;
    }

    template <typename VecT>
    static void collect_focusables(RenderNode* node, VecT& out) {
        if (!node) return;
        if (auto* box = node->as_render_box()) {
            if (const auto* ov = box->a11y_overrides_if_any(); ov && ov->hidden) {
                return;
            }
            const Vec2 sz = box->size();
            if (sz.x <= 0.0f || sz.y <= 0.0f) {
                return;
            }
            if (box->is_focusable && box->tab_index >= 0 && !box->is_focus_disabled()) {
                out.push_back({box, box->tab_index, out.size()});
            }
        }
        for (RenderNode* child = node->first_child(); child != nullptr; child = child->next_sibling()) {
            collect_focusables(child, out);
        }
    }

    RenderBox* m_focused_node{nullptr};
    bool m_focus_visible{false};
    bool m_tree_mutated{false};
    Fn<void(RenderBox*, RenderBox*)> m_on_focus_changed;
    std::vector<ScopeEntry> m_focus_scopes;
    std::vector<ShortcutEntry> m_shortcuts;
};

} // namespace ktui
