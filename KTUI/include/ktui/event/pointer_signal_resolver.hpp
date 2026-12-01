#pragma once

#include <ktui/core/fn.hpp>
#include <ktui/event/event_types.hpp>

namespace ktui {

// ==============================================================================
// Flutter 对齐的 PointerSignalResolver
// 保证同一个滚轮 / 信号事件在嵌套容器命中链上至多被最内层注册者独占消费一次。
// ==============================================================================
class PointerSignalResolver {
public:
    using SignalCallback = Fn<void(const PointerSignalEvent&)>;

    void register_signal(const PointerSignalEvent& event, SignalCallback callback) {
        (void)event;
        if (!callback) return;
        // 命中测试路径是从最深叶子节点向祖先遍历的，因此首个注册的回调即是最内层目标
        if (!m_has_current) {
            m_first_callback = std::move(callback);
            m_has_current = true;
        }
    }

    void resolve(const PointerSignalEvent& event) {
        if (!m_has_current) {
            return;
        }
        SignalCallback cb = std::move(m_first_callback);
        m_first_callback = nullptr;
        m_has_current = false;
        if (cb) {
            cb(event);
        }
    }

    void reset() noexcept {
        m_first_callback = nullptr;
        m_has_current = false;
    }

private:
    SignalCallback m_first_callback;
    bool m_has_current{false};
};

} // namespace ktui
