#pragma once

#include "property.hpp"
#include <cstdint>
#include <memory>

namespace ktui {

// 单向只读数据绑定 (One-Way Binding)
template <typename T>
class OneWayBinding {
public:
    explicit OneWayBinding(const Property<T>& property)
        : m_property(&const_cast<Property<T>&>(property)),
          m_alive(m_property->alive_token()) {
        subscribe_self();
    }

    ~OneWayBinding() {
        unsubscribe_self();
    }

    OneWayBinding(const OneWayBinding&) = delete;
    OneWayBinding& operator=(const OneWayBinding&) = delete;

    OneWayBinding(OneWayBinding&& other) noexcept
        : m_property(other.m_property),
          m_alive(other.m_alive),
          m_view_updater(std::move(other.m_view_updater)) {
        other.unsubscribe_self();
        other.m_property = nullptr;
        other.m_alive.reset();
        subscribe_self();
    }

    OneWayBinding& operator=(OneWayBinding&& other) noexcept {
        if (this != &other) {
            unsubscribe_self();
            other.unsubscribe_self();
            m_property = other.m_property;
            m_alive = std::move(other.m_alive);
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

    void on_view_update(Fn<void(const T&)> updater) {
        m_view_updater = std::move(updater);
    }

private:
    void subscribe_self() {
        if (auto guard = m_alive.lock(); guard && *guard && m_property) {
            m_sub_id = m_property->subscribe([this](const T& val, uint64_t /*token*/) {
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
    Fn<void(const T&)> m_view_updater;
};

} // namespace ktui
