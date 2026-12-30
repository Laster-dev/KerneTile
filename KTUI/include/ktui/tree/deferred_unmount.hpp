#pragma once

#include "render_node.hpp"
#include <algorithm>
#include <cassert>
#include <memory>
#include <vector>

namespace ktui {

// 帧末 / 事件派发末延迟析构队列 (Deferred Unmount Queue)
// 在指针/键盘事件冒泡期间若回调触发子树卸载或页面切换，节点所有权先转交本队列保活，
// 待整轮事件派发安全结束后统一 flush 销毁，从架构层面根治同步自毁导致的悬空指针 (UAF)。
class DeferredUnmountQueue {
public:
    static DeferredUnmountQueue& global() noexcept {
        static thread_local DeferredUnmountQueue s_queue;
        return s_queue;
    }

    class DispatchScope {
    public:
        explicit DispatchScope(DeferredUnmountQueue& q = DeferredUnmountQueue::global()) noexcept
            : m_queue(q) {
            m_queue.begin_dispatch();
        }
        ~DispatchScope() noexcept {
            m_queue.end_dispatch();
        }
        DispatchScope(const DispatchScope&) = delete;
        DispatchScope& operator=(const DispatchScope&) = delete;

    private:
        DeferredUnmountQueue& m_queue;
    };

    void begin_dispatch() noexcept { ++m_dispatch_depth; }

    void end_dispatch() noexcept {
        if (m_dispatch_depth > 0) {
            --m_dispatch_depth;
        }
        if (m_dispatch_depth == 0) {
            flush();
        }
    }

    [[nodiscard]] bool is_dispatching() const noexcept { return m_dispatch_depth > 0; }

    void defer(std::shared_ptr<RenderNode> node) {
        if (!node) return;
        if (m_dispatch_depth > 0) {
            m_pending_shared.push_back(std::move(node));
        }
    }

    void defer_raw(RenderNode* node) {
        if (!node) return;
        assert(!node->parent() && "Detach raw node from parent before defer_raw");
        if (m_dispatch_depth > 0) {
            assert(std::find(m_pending_raw.begin(), m_pending_raw.end(), node) == m_pending_raw.end() &&
                   "Duplicate defer_raw on the same RenderNode*");
            if (std::find(m_pending_raw.begin(), m_pending_raw.end(), node) == m_pending_raw.end()) {
                m_pending_raw.push_back(node);
            }
        } else {
            delete node;
        }
    }

    void flush() noexcept {
        if (is_dispatching() || m_flushing) return;
        m_flushing = true;
        while (!m_pending_shared.empty() || !m_pending_raw.empty()) {
            auto shared_batch = std::move(m_pending_shared);
            auto raw_batch = std::move(m_pending_raw);
            m_pending_shared.clear();
            m_pending_raw.clear();
            shared_batch.clear();
            for (RenderNode* n : raw_batch) {
                delete n;
            }
        }
        m_flushing = false;
    }

    [[nodiscard]] size_t pending_count() const noexcept {
        return m_pending_shared.size() + m_pending_raw.size();
    }

private:
    uint32_t m_dispatch_depth{0};
    bool m_flushing{false};
    std::vector<std::shared_ptr<RenderNode>> m_pending_shared;
    std::vector<RenderNode*> m_pending_raw;
};

} // namespace ktui
