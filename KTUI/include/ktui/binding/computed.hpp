#pragma once

#include <ktui/binding/property.hpp>
#include <ktui/core/fn.hpp>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

namespace ktui {

// 兼容旧版惰性求值计算属性 (Computed Property)
template <typename T>
class Computed {
public:
    explicit Computed(Fn<T()> compute_fn)
        : m_compute_fn(std::move(compute_fn)) {}

    T get() const {
        return m_compute_fn ? m_compute_fn() : T{};
    }

    operator T() const {
        return get();
    }

private:
    Fn<T()> m_compute_fn;
};

template <typename Func>
auto computed(Func&& fn) {
    using ReturnType = std::invoke_result_t<Func>;
    return Computed<ReturnType>(std::forward<Func>(fn));
}

// ==============================================================================
// 真正响应式派生属性 (Reactive Memoized Derived<T> — 对标 SolidJS / GPUI)
// - 公有继承 State<T>，可直接传入 .bind(&RenderXxx::set_xxx, derived) 与 .subscribe(...)
// - 自动订阅所有输入 Property<U> / State<U> 依赖，任一依赖变更时自动重算并 Memoization 过滤
// - 析构时通过 weak_ptr alive_token 安全退订所有上游依赖，彻底杜绝 UAF
// ==============================================================================
template <typename T>
class Derived : public State<T> {
public:
    using UnsubFn = Fn<void()>;

    explicit Derived(State<T> state)
        : State<T>(std::move(state)) {}

    [[nodiscard]] const State<T>& state() const noexcept { return *this; }
};

namespace detail {

template <typename U>
Property<U>& unwrap_dep_property(Property<U>& p) noexcept { return p; }

template <typename U>
Property<U>& unwrap_dep_property(State<U>& s) noexcept { return s.property(); }

template <typename U>
Property<U>& unwrap_dep_property(const State<U>& s) noexcept {
    return *s.shared();
}

template <typename U>
Property<U>& unwrap_dep_property(Derived<U>& d) noexcept { return d.property(); }

template <typename Dep, typename RecomputeFn>
Fn<void()> subscribe_derived_dep(Dep& dep, RecomputeFn recompute) {
    auto& prop = unwrap_dep_property(dep);
    auto alive = prop.alive_token();
    auto* raw = &prop;
    const uint64_t sid = prop.subscribe([recompute = std::move(recompute)](const auto&) {
        recompute();
    });
    return [raw, alive, sid]() {
        if (auto guard = alive.lock(); guard && *guard) {
            raw->unsubscribe(sid);
        }
    };
}

struct DerivedDepsKeeper {
    std::vector<Fn<void()>> unsubs;
    ~DerivedDepsKeeper() {
        for (auto& u : unsubs) {
            if (u) u();
        }
    }
};

} // namespace detail

// 多依赖自动追踪响应式派生属性：
//   auto label = ktui::computed([&]{ return first.get() + " " + last.get(); }, first, last);
//   Text{}.bind(&RenderText::set_text, label);
template <typename Func, typename FirstDep, typename... RestDeps>
auto computed(Func&& fn, FirstDep& first_dep, RestDeps&... rest_deps) {
    using ReturnType = std::decay_t<std::invoke_result_t<Func>>;
    auto fn_shared = std::make_shared<std::decay_t<Func>>(std::forward<Func>(fn));
    State<ReturnType> out_state((*fn_shared)());
    auto out_prop = out_state.shared();
    std::weak_ptr<Property<ReturnType>> weak_out = out_prop;

    auto recompute = [fn_shared, weak_out]() {
        if (auto locked = weak_out.lock()) {
            locked->set((*fn_shared)());
        }
    };

    auto keeper = std::make_shared<detail::DerivedDepsKeeper>();
    keeper->unsubs.reserve(1 + sizeof...(RestDeps));
    keeper->unsubs.push_back(detail::subscribe_derived_dep(first_dep, recompute));
    (keeper->unsubs.push_back(detail::subscribe_derived_dep(rest_deps, recompute)), ...);
    out_prop->set_owned_deps(std::move(keeper));

    return Derived<ReturnType>(std::move(out_state));
}

} // namespace ktui
