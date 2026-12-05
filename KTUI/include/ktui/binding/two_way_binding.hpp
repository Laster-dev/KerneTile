#pragma once

#include "property.hpp"
#include <cstdint>
#include <atomic>
#include <memory>

namespace ktui {

// 双向数据绑定 (Two-Way Binding)
// 内置 Transaction Token 事务熔断机制，彻底根除 UI 与 Model 之间的死循环递归
template <typename T>
class TwoWayBinding {
public:
    explicit TwoWayBinding(Property<T>& property)
        : m_property(&property),
          m_alive(m_property->alive_token()) {
        subscribe_self();
    }

    ~TwoWayBinding() {
        unsubscribe_self();
    }

    TwoWayBinding(const TwoWayBinding&) = delete;
    TwoWayBinding& operator=(const TwoWayBinding&) = delete;

    TwoWayBinding(TwoWayBinding&& other) noexcept
        : m_property(other.m_property),
          m_alive(other.m_alive),
          m_last_ui_token(other.m_last_ui_token),
          m_view_updater(std::move(other.m_view_updater)) {
        other.unsubscribe_self();
        other.m_property = nullptr;
        other.m_alive.reset();
        subscribe_self();
    }

    TwoWayBinding& operator=(TwoWayBinding&& other) noexcept {
        if (this != &other) {
            unsubscribe_self();
            other.unsubscribe_self();
            m_property = other.m_property;
            m_alive = std::move(other.m_alive);
            m_last_ui_token = other.m_last_ui_token;
            m_view_updater = std::move(other.m_view_updater);
            other.m_property = nullptr;
            subscribe_self();
        }
        return *this;
    }

    const T& get() const {
        if (auto guard = m_alive.lock(); guard && *guard && m_property) {
            return m_property->get();
        }
        static const T empty{};
        return empty;
    }
    [[nodiscard]] Property<T>* property() const noexcept { return m_property; }

    // 由 UI 控件在用户输入改变时调用 (生成全局递增事务 Token)
    void set_from_ui(const T& val) {
        if (auto guard = m_alive.lock(); guard && *guard && m_property) {
            uint64_t token = ++s_next_token;
            m_last_ui_token = token;
            m_property->set(val, token);
        }
    }

    // 注册视图更新回调 (当外部业务修改 Model 时通知 UI 刷新)
    void on_view_update(Fn<void(const T&)> updater) {
        m_view_updater = std::move(updater);
    }

private:
    void subscribe_self() {
        if (auto guard = m_alive.lock(); guard && *guard && m_property) {
            m_sub_id = m_property->subscribe([this](const T& val, uint64_t token) {
                // 事务回声熔断: 若当前收到的变更正是自身 UI 发出的，直接短路阻断
                if (token != 0 && token == m_last_ui_token) {
                    return;
                }
                if (m_view_updater) {
                    m_view_updater(val);
                }
            });
        }
    }

    void unsubscribe_self() noexcept {
        if (m_property && m_sub_id != 0) {
            if (auto guard = m_alive.lock(); guard && *guard) {
                m_property->unsubscribe(m_sub_id);
            }
            m_sub_id = 0;
        }
    }

    Property<T>* m_property = nullptr;
    std::weak_ptr<bool> m_alive;
    uint64_t m_sub_id = 0;
    uint64_t m_last_ui_token = 0;
    Fn<void(const T&)> m_view_updater;
    inline static std::atomic<uint64_t> s_next_token{0};
};

} // namespace ktui
