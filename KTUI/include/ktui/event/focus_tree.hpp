#pragma once

#include "event_types.hpp"
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <climits>
#include <vector>

namespace ktui {

// ==============================================================================
// 全局焦点管理器 (Focus Manager)
// 1. 管理当前聚焦节点与模态焦点作用域 (FocusScope)
// 2. 沿 Focus 祖先链分发物理键盘事件，严格遵循 KeyEventResult (Ignored/Handled/SkipRemainingHandlers)
// 3. 负责 Tab / Shift+Tab 顺序焦点导航与焦点环可见性控制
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

    void request_focus(RenderBox* node, bool keyboard_initiated = false) {
        if (m_focused_node == node) {
            if (keyboard_initiated) {
                m_focus_visible = true;
            }
            return;
        }

        RenderBox* prev = m_focused_node;
        m_focused_node = node;
        m_focus_visible = keyboard_initiated && (node != nullptr);

        if (prev && prev->on_focus) {
            FocusEvent lost_event(false);
            prev->on_focus(lost_event);
        }

        if (m_focused_node == node && m_focused_node && m_focused_node->on_focus) {
            FocusEvent gain_event(true);
            m_focused_node->on_focus(gain_event);
        }

        if (m_on_focus_changed) {
            m_on_focus_changed(prev, m_focused_node);
        }
    }

    // 沿焦点祖先链向上冒泡分发物理按键事件，返回最终消费决策
    KeyEventResult dispatch_key_event(RenderBox* scope_root, const KeyEvent& event) {
        RenderBox* current = m_focused_node ? m_focused_node : scope_root;
        while (current) {
            if (current->on_key_event) {
                const KeyEventResult res = current->on_key_event(event);
                if (res != KeyEventResult::Ignored) {
                    return res;
                }
            }
            if (current == scope_root) {
                break;
            }
            current = current->parent() ? current->parent()->as_render_box() : nullptr;
        }
        return KeyEventResult::Ignored;
    }

    bool focus_next(RenderBox* scope_root, bool backwards = false) {
        if (!scope_root) return false;

        struct Candidate {
            RenderBox* box;
            int32_t tab_order;
            size_t tree_index;
        };
        std::vector<Candidate> list;
        collect_focusables(scope_root, list);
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

    void forget_node(RenderBox* node) noexcept {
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
    Fn<void(RenderBox*, RenderBox*)> m_on_focus_changed;
};

} // namespace ktui
