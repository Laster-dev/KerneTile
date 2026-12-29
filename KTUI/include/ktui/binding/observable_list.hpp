#pragma once

#include <ktui/core/fn.hpp>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace ktui {

enum class ListChangeType {
    Added,
    Removed,
    Updated,
    Reset
};

struct ListChangeEvent {
    ListChangeType type = ListChangeType::Reset;
    size_t index = 0;
    size_t count = 0;
};

// 响应式可观察动态列表 (Observable List)
// 支持细粒度 Added / Removed / Updated / Reset 变更事件与 weak_ptr 存活令牌防悬空订阅
template <typename T>
class ObservableList {
public:
    using Listener = Fn<void(const ListChangeEvent&)>;

    ObservableList() = default;
    ObservableList(std::initializer_list<T> init) : m_items(init) {}
    explicit ObservableList(std::vector<T> items) : m_items(std::move(items)) {}

    ~ObservableList() {
        if (m_alive) *m_alive = false;
    }

    ObservableList(const ObservableList&) = delete;
    ObservableList& operator=(const ObservableList&) = delete;

    void push_back(T item) {
        const size_t idx = m_items.size();
        m_items.push_back(std::move(item));
        notify({ListChangeType::Added, idx, 1});
    }

    void insert(size_t index, T item) {
        if (index > m_items.size()) index = m_items.size();
        m_items.insert(m_items.begin() + static_cast<std::ptrdiff_t>(index), std::move(item));
        notify({ListChangeType::Added, index, 1});
    }

    void set(size_t index, T item) {
        if (index < m_items.size()) {
            m_items[index] = std::move(item);
            notify({ListChangeType::Updated, index, 1});
        }
    }

    void erase(size_t index) {
        if (index < m_items.size()) {
            m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(index));
            notify({ListChangeType::Removed, index, 1});
        }
    }

    void replace_all(std::vector<T> items) {
        m_items = std::move(items);
        notify({ListChangeType::Reset, 0, m_items.size()});
    }

    void clear() {
        m_items.clear();
        ++m_clear_generation;
        notify({ListChangeType::Reset, 0, 0});
    }

    // A detached view can distinguish an explicit clear from replacing a page.
    [[nodiscard]] uint64_t clear_generation() const noexcept { return m_clear_generation; }
    [[nodiscard]] size_t size() const noexcept { return m_items.size(); }
    [[nodiscard]] bool empty() const noexcept { return m_items.empty(); }

    const T& operator[](size_t index) const { return m_items[index]; }
    T& operator[](size_t index) { return m_items[index]; }

    void notify_item_changed(size_t index) {
        if (index < m_items.size()) {
            notify({ListChangeType::Updated, index, 1});
        }
    }

    uint64_t subscribe(Listener listener) {
        const uint64_t id = ++s_next_id;
        m_listeners.push_back({id, std::move(listener)});
        return id;
    }

    void unsubscribe(uint64_t id) {
        auto it = std::remove_if(m_listeners.begin(), m_listeners.end(),
                                 [id](const Entry& e) { return e.id == id; });
        m_listeners.erase(it, m_listeners.end());
    }

    [[nodiscard]] std::weak_ptr<bool> alive_token() const noexcept { return m_alive; }

    auto begin() { return m_items.begin(); }
    auto end() { return m_items.end(); }
    auto begin() const { return m_items.begin(); }
    auto end() const { return m_items.end(); }

private:
    void notify(const ListChangeEvent& event) {
        auto current_listeners = m_listeners;
        for (auto& entry : current_listeners) {
            const bool still_live = std::any_of(m_listeners.begin(), m_listeners.end(),
                                                [&](const Entry& cur) { return cur.id == entry.id; });
            if (still_live && entry.listener) {
                entry.listener(event);
            }
        }
    }

    struct Entry {
        uint64_t id;
        Listener listener;
    };

    std::vector<T> m_items;
    uint64_t m_clear_generation{0};
    std::vector<Entry> m_listeners;
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
    inline static std::atomic<uint64_t> s_next_id{0};
};

// ==============================================================================
// ListState<T> — 引用计数托管的生命周期安全列表状态句柄（对标 State<T>）
// 可安全按值捕获进 Lambda / 页面构建函数，并直接传入 VirtualList::bind_items / DataGrid::bind_rows
// ==============================================================================
template <typename T>
class ListState {
public:
    ListState() : m_list(std::make_shared<ObservableList<T>>()) {}
    ListState(std::initializer_list<T> init) : m_list(std::make_shared<ObservableList<T>>(init)) {}
    explicit ListState(std::vector<T> items) : m_list(std::make_shared<ObservableList<T>>(std::move(items))) {}

    void push_back(T item) const { m_list->push_back(std::move(item)); }
    void insert(size_t index, T item) const { m_list->insert(index, std::move(item)); }
    void set(size_t index, T item) const { m_list->set(index, std::move(item)); }
    void erase(size_t index) const { m_list->erase(index); }
    void replace_all(std::vector<T> items) const { m_list->replace_all(std::move(items)); }
    void clear() const { m_list->clear(); }
    void notify_item_changed(size_t index) const { m_list->notify_item_changed(index); }

    [[nodiscard]] size_t size() const noexcept { return m_list->size(); }
    [[nodiscard]] bool empty() const noexcept { return m_list->empty(); }
    const T& operator[](size_t index) const { return (*m_list)[index]; }
    T& operator[](size_t index) { return (*m_list)[index]; }

    [[nodiscard]] ObservableList<T>& list() const noexcept { return *m_list; }
    [[nodiscard]] const std::shared_ptr<ObservableList<T>>& shared() const noexcept { return m_list; }

    uint64_t subscribe(typename ObservableList<T>::Listener listener) const {
        return m_list->subscribe(std::move(listener));
    }
    void unsubscribe(uint64_t id) const { m_list->unsubscribe(id); }

private:
    std::shared_ptr<ObservableList<T>> m_list;
};

namespace detail {

// A description owns the source (ListState) or borrows it (ObservableList).
// Each render node owns its subscription, even when descriptions are shared.
template <typename Node>
class ListSubscription {
public:
    struct Binding {
        std::weak_ptr<bool> alive;
        std::shared_ptr<void> owner;
        Fn<Fn<void()>(std::weak_ptr<Node>, bool)> connect;
    };
    using Descriptor = std::shared_ptr<Binding>;

    template <typename T, typename Apply>
    static Descriptor make(ObservableList<T>& list, Apply apply) {
        auto binding = std::make_shared<Binding>();
        binding->alive = list.alive_token();
        binding->connect = [raw = &list, alive = binding->alive, apply = std::move(apply)]
            (std::weak_ptr<Node> weak, bool preserve) -> Fn<void()> {
            auto node = weak.lock();
            if (!node) return nullptr;
            auto token = alive.lock();
            if (!token || !*token) {
                apply(*node, nullptr, ListChangeEvent{}, false);
                return nullptr;
            }
            apply(*node, raw, ListChangeEvent{}, preserve);
            const auto id = raw->subscribe([weak, raw, alive, apply](const ListChangeEvent& ev) {
                auto guard = alive.lock();
                if (auto n = weak.lock(); n && guard && *guard) apply(*n, raw, ev, false);
            });
            return [raw, alive, id]() {
                if (auto guard = alive.lock(); guard && *guard) raw->unsubscribe(id);
            };
        };
        return binding;
    }

    ~ListSubscription() { disconnect(); }

    bool same_source(const Descriptor& next) const {
        if (!m_binding || !next) return false;
        auto token = m_binding->alive.lock();
        return token && *token && token == next->alive.lock();
    }

    [[nodiscard]] bool suspended() const noexcept { return m_suspended; }

    void bind(const std::shared_ptr<Node>& node, const Descriptor& next) {
        const bool preserve = same_source(next) && m_unsub;
        if (preserve && next == m_binding) return;
        disconnect();
        m_binding = next;
        m_node = node;
        if (m_binding && !m_suspended) m_unsub = m_binding->connect(node, preserve);
    }

    void suspend() {
        m_suspended = true;
        disconnect();
    }

    void resume() {
        if (!m_suspended) return;
        m_suspended = false;
        if (m_binding) m_unsub = m_binding->connect(m_node, false);
    }

    void set_unsub(Fn<void()> unsub) {
        disconnect();
        m_binding.reset();
        m_unsub = std::move(unsub);
    }

private:
    void disconnect() {
        if (auto unsub = std::move(m_unsub)) unsub();
    }

    Descriptor m_binding;
    std::weak_ptr<Node> m_node;
    Fn<void()> m_unsub;
    bool m_suspended{false};
};

} // namespace detail
} // namespace ktui
