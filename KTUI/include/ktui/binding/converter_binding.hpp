#pragma once

#include "property.hpp"
#include <cstdint>
#include <memory>

namespace ktui {

// 类型转换与表达式绑定 (Converter Binding: T -> R)
template <typename T, typename R>
class ConverterBinding {
public:
    ConverterBinding(const Property<T>& property, Fn<R(const T&)> converter)
        : m_property(&const_cast<Property<T>&>(property)),
          m_alive(m_property->alive_token()),
          m_converter(std::move(converter)) {
        subscribe_self();
    }

    ~ConverterBinding() {
        unsubscribe_self();
    }

    ConverterBinding(const ConverterBinding&) = delete;
    ConverterBinding& operator=(const ConverterBinding&) = delete;

    ConverterBinding(ConverterBinding&& other) noexcept
        : m_property(other.m_property),
          m_alive(other.m_alive),
          m_converter(std::move(other.m_converter)),
          m_view_updater(std::move(other.m_view_updater)) {
        other.unsubscribe_self();
        other.m_property = nullptr;
        other.m_alive.reset();
        subscribe_self();
    }

    ConverterBinding& operator=(ConverterBinding&& other) noexcept {
        if (this != &other) {
            unsubscribe_self();
            other.unsubscribe_self();
            m_property = other.m_property;
            m_alive = std::move(other.m_alive);
            m_converter = std::move(other.m_converter);
            m_view_updater = std::move(other.m_view_updater);
            other.m_property = nullptr;
            subscribe_self();
        }
        return *this;
    }

    R get() const {
        if (auto guard = m_alive.lock(); guard && *guard && m_property && m_converter) {
            return m_converter(m_property->get());
        }
        return R{};
    }

    void on_view_update(Fn<void(const R&)> updater) {
        m_view_updater = std::move(updater);
    }

private:
    void subscribe_self() {
        if (auto guard = m_alive.lock(); guard && *guard && m_property) {
            m_sub_id = m_property->subscribe([this](const T& val, uint64_t /*token*/) {
                if (m_view_updater && m_converter) {
                    m_view_updater(m_converter(val));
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
    Fn<R(const T&)> m_converter;
    uint64_t m_sub_id = 0;
    Fn<void(const R&)> m_view_updater;
};

} // namespace ktui
