#pragma once

#include <cassert>
#include <cstdint>
#include <memory>

namespace ktui {

class RenderBox;

// UI-thread observers only. The token does not own the node or extend a dispatch.
template<class T = RenderBox>
class WeakBoxRef {
public:
    WeakBoxRef() noexcept = default;
    explicit WeakBoxRef(T* node)
        : m_ptr(node), m_alive(node ? node->alive_token() : std::weak_ptr<bool>{}) {}

    WeakBoxRef& operator=(T* node) {
        *this = WeakBoxRef(node);
        return *this;
    }
    [[nodiscard]] T* get() const noexcept {
        auto alive = m_alive.lock();
        return alive && *alive ? m_ptr : nullptr;
    }
    [[nodiscard]] explicit operator bool() const noexcept { return get() != nullptr; }
    [[nodiscard]] bool operator==(const T* node) const noexcept { return get() == node; }
    // Safe even inside a destructor. Never inspect the object at this address.
    [[nodiscard]] bool matches(const T* node) const noexcept { return m_ptr == node; }
    [[nodiscard]] T* operator->() const noexcept {
        auto* node = get();
        assert(node && "Access to a destroyed render node");
        return node;
    }

private:
    T* m_ptr{};
    std::weak_ptr<bool> m_alive;
};

// Unlike a lifetime token, a mount is invalidated even for a retained subtree
// subsequently inserted at the same address, in the same window.
template<class T = RenderBox>
class MountedBoxRef {
public:
    MountedBoxRef() noexcept = default;
    explicit MountedBoxRef(T* node)
        : m_box(node), m_generation(node ? node->mount_generation() : 0) {}

    MountedBoxRef& operator=(T* node) {
        *this = MountedBoxRef(node);
        return *this;
    }
    [[nodiscard]] T* get() const noexcept {
        T* node = m_box.get();
        return node && node->is_mount_current(m_generation) ? node : nullptr;
    }
    [[nodiscard]] explicit operator bool() const noexcept { return get() != nullptr; }
    [[nodiscard]] bool operator==(const T* node) const noexcept { return get() == node; }
    [[nodiscard]] bool matches(const T* node) const noexcept { return m_box.matches(node); }
    [[nodiscard]] T* operator->() const noexcept {
        auto* node = get();
        assert(node && "Access to a detached render node");
        return node;
    }

private:
    WeakBoxRef<T> m_box;
    uint64_t m_generation{};
};

} // namespace ktui
