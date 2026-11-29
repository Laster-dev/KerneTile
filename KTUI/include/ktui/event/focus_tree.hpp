#pragma once

#include "event_types.hpp"
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <climits>
#include <vector>

namespace ktui {

// 全局焦点管理器 (Focus Manager)
// 负责管理当前聚焦控件节点、键盘 Tab/Shift+Tab 顺序导航、焦点环可见性与焦点切换通知
class FocusManager {
public:
    FocusManager() = default;

    // 获取当前处于聚焦状态的节点
    [[nodiscard]] RenderBox* focused_node() const noexcept {
        return m_focused_node;
    }

    // 当前是否应显示键盘焦点环 (Tab/键盘导航聚焦时为 true，鼠标点击非文本控件时为 false)
    [[nodiscard]] bool is_focus_visible() const noexcept {
        return m_focus_visible && m_focused_node != nullptr;
    }

    void set_focus_visible(bool visible) noexcept {
        m_focus_visible = visible;
    }

    void set_on_focus_changed(Fn<void(RenderBox* prev, RenderBox* next)> cb) {
        m_on_focus_changed = std::move(cb);
    }

    // 请求将焦点转移到指定节点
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

        // 旧节点失去焦点（提前更新 m_focused_node，防止回调重入 request_focus 或销毁新节点导致悬空）
        if (prev && prev->on_focus) {
            FocusEvent lost_event(false);
            prev->on_focus(lost_event);
        }

        // 若回调期间焦点未被重入改写或清除，再通知新节点获得焦点
        if (m_focused_node == node && m_focused_node && m_focused_node->on_focus) {
            FocusEvent gain_event(true);
            m_focused_node->on_focus(gain_event);
        }

        if (m_on_focus_changed) {
            m_on_focus_changed(prev, m_focused_node);
        }
    }

    // 在指定作用域（窗口根或模态弹窗根）内执行 Tab / Shift+Tab 键盘焦点遍历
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

        // tab_index > 0 优先按升序，tab_index == 0 按自然树序排列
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

    // 节点析构时安全移除悬垂焦点指针 (不触发已销毁对象的回调)
    void forget_node(RenderBox* node) noexcept {
        if (m_focused_node == node) {
            m_focused_node = nullptr;
            m_focus_visible = false;
        }
    }

    // 清除焦点
    void clear_focus() {
        m_focus_visible = false;
        request_focus(nullptr, false);
    }

private:
    struct Candidate;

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
