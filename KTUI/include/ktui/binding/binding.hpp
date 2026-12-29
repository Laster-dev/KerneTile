#pragma once

#include "property.hpp"
#include "two_way_binding.hpp"
#include "one_way_binding.hpp"
#include "converter_binding.hpp"
#include "computed.hpp"
#include "observable_list.hpp"
#include <ktui/widgets/widget.hpp>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#if !defined(NDEBUG)
#include <cstdio>
#endif

namespace ktui {

namespace detail {
// Keep the last declaration separate from the live value on a reused node.
// Bindings run afterwards, so only the fields they actually write take priority.
template <typename T>
class DeclaredValue {
public:
    [[nodiscard]] bool update(const T& value) {
        if (m_previous && *m_previous == value) return false;
        m_previous = value;
        return true;
    }

private:
    std::optional<T> m_previous;
};

inline void warn_expired_binding() noexcept {
#if !defined(NDEBUG)
    std::fprintf(stderr,
        "[KTUI] Binding skipped: bound Property<T> expired before widget mounted "
        "(dangling local Property<T> or *shared_ptr? Use ktui::State<T> instead).\n");
#endif
}
} // namespace detail

// 自动管理所有属性绑定的生命周期组（渲染节点销毁或换绑时退订）
struct BindingGroup {
    std::vector<Fn<void()>> unbinders;

    BindingGroup() = default;
    ~BindingGroup() { clear(); }
    BindingGroup(const BindingGroup&) = delete;
    BindingGroup& operator=(const BindingGroup&) = delete;
    BindingGroup(BindingGroup&&) noexcept = default;
    BindingGroup& operator=(BindingGroup&&) noexcept = default;

    void clear() {
        for (auto& fn : unbinders) {
            if (fn) fn();
        }
        unbinders.clear();
    }

    void add_unbinder(Fn<void()> unbinder) {
        if (unbinder) {
            unbinders.push_back(std::move(unbinder));
        }
    }

    void defer(Fn<void()> fn) {
        if (fn) unbinders.push_back(std::move(fn));
    }

    template <typename T, typename Func>
    void subscribe(const Property<T>& prop, Func&& fn) {
        Property<T>* p = &const_cast<Property<T>&>(prop);
        auto alive = p->alive_token();
        uint64_t token = p->subscribe([f = std::forward<Func>(fn)](const T& v, uint64_t) {
            f(v);
        });
        unbinders.push_back([p, token, alive = std::move(alive)]() {
            if (auto guard = alive.lock(); guard && *guard) {
                p->unsubscribe(token);
            }
        });
    }
    template <typename T, typename Func>
    void subscribe(const Property<T>&&, Func&&) = delete;
};

// ==================== 零包装按需无序链式绑定系统 (Zero-Wrapper Fluent Binding) ====================
// 1. 控件只存原生字段 + 1 个可空 shared_ptr<BindingHookList>（未调用 .bind() 时为 nullptr，0 堆分配）
// 2. .bind(...) 与 .bind_two_way(...) 返回 Derived& / Derived&&，可写在链式调用的任意位置（完全无序）
// 3. 消除双层 BoundWidget 堆分配与虚函数转发，带绑定控件内存与分配次数显著低于旧版

using BindingHookFn = Fn<void(const std::shared_ptr<RenderBox>&, BindingGroup&)>;
using BindingHookList = std::vector<BindingHookFn>;

// Each live node owns its subscriptions. Keep managed sources alive until
// after the group unsubscribes, even if its widget description was temporary.
struct WidgetBindingSession {
    std::shared_ptr<const BindingHookList> hooks;
    BindingGroup group;
};

class WidgetBindingStorage final : public BindingStorageBase {
public:
    explicit WidgetBindingStorage(std::shared_ptr<BindingHookList> hooks)
        : m_hooks(std::move(hooks)) {}

    void apply(const std::shared_ptr<RenderBox>& node) override {
        if (!m_hooks || !node) return;
        auto session = std::make_shared<WidgetBindingSession>();
        session->hooks = m_hooks;
        node->m_binding_session = session;
        for (const auto& hook : *session->hooks) {
            if (hook) hook(node, session->group);
            if (node->m_binding_session != session) break;
        }
    }

private:
    std::shared_ptr<BindingHookList> m_hooks;
};

template <typename Derived, typename RenderT>
class FluentMixin {
public:
    // 1. 成员 setter + Property<T> 单向绑定: .bind(&RenderText::set_text, app.title)
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, const Property<T>& prop) & {
        add_hook(make_setter_hook(setter, prop));
        return self();
    }
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, const Property<T>& prop) && {
        add_hook(make_setter_hook(setter, prop));
        return move_self();
    }
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter, const Property<T>&&) & = delete;
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter, const Property<T>&&) && = delete;

    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, std::shared_ptr<Property<T>> prop) & {
        if (prop) add_hook(make_setter_shared_hook(setter, std::move(prop)));
        return self();
    }
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, std::shared_ptr<Property<T>> prop) && {
        if (prop) add_hook(make_setter_shared_hook(setter, std::move(prop)));
        return move_self();
    }

    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, const State<T>& state) & {
        return bind(setter, state.shared());
    }
    template <typename Setter, typename T,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, const State<T>& state) && {
        return std::move(*this).bind(setter, state.shared());
    }

    // 2. 成员 setter + Property<T> + 转换器: .bind(&RenderText::set_text, app.count, [](int v){ ... })
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, const Property<T>& prop, Converter&& converter) & {
        add_hook(make_converter_hook(setter, prop, std::forward<Converter>(converter)));
        return self();
    }
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, const Property<T>& prop, Converter&& converter) && {
        add_hook(make_converter_hook(setter, prop, std::forward<Converter>(converter)));
        return move_self();
    }
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter, const Property<T>&&, Converter&&) & = delete;
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter, const Property<T>&&, Converter&&) && = delete;

    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, std::shared_ptr<Property<T>> prop, Converter&& converter) & {
        if (prop) add_hook(make_converter_shared_hook(setter, std::move(prop), std::forward<Converter>(converter)));
        return self();
    }
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, std::shared_ptr<Property<T>> prop, Converter&& converter) && {
        if (prop) add_hook(make_converter_shared_hook(setter, std::move(prop), std::forward<Converter>(converter)));
        return move_self();
    }

    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived& bind(Setter setter, const State<T>& state, Converter&& converter) & {
        return bind(setter, state.shared(), std::forward<Converter>(converter));
    }
    template <typename Setter, typename T, typename Converter,
              std::enable_if_t<std::is_member_function_pointer_v<Setter>, int> = 0>
    Derived&& bind(Setter setter, const State<T>& state, Converter&& converter) && {
        return std::move(*this).bind(setter, state.shared(), std::forward<Converter>(converter));
    }

    // 3. 通用 Lambda 绑定任意属性/多属性: .bind(app.prop, [](RenderT& n, const T& v){ ... })
    template <typename T, typename Applier>
    Derived& bind(const Property<T>& prop, Applier&& applier) & {
        add_hook(make_applier_hook(prop, std::forward<Applier>(applier)));
        return self();
    }
    template <typename T, typename Applier>
    Derived&& bind(const Property<T>& prop, Applier&& applier) && {
        add_hook(make_applier_hook(prop, std::forward<Applier>(applier)));
        return move_self();
    }
    template <typename T, typename Applier>
    Derived& bind(const Property<T>&&, Applier&&) & = delete;
    template <typename T, typename Applier>
    Derived&& bind(const Property<T>&&, Applier&&) && = delete;

    template <typename T, typename Applier>
    Derived& bind(std::shared_ptr<Property<T>> prop, Applier&& applier) & {
        if (prop) add_hook(make_applier_shared_hook(std::move(prop), std::forward<Applier>(applier)));
        return self();
    }
    template <typename T, typename Applier>
    Derived&& bind(std::shared_ptr<Property<T>> prop, Applier&& applier) && {
        if (prop) add_hook(make_applier_shared_hook(std::move(prop), std::forward<Applier>(applier)));
        return move_self();
    }

    template <typename T, typename Applier>
    Derived& bind(const State<T>& state, Applier&& applier) & {
        return bind(state.shared(), std::forward<Applier>(applier));
    }
    template <typename T, typename Applier>
    Derived&& bind(const State<T>& state, Applier&& applier) && {
        return std::move(*this).bind(state.shared(), std::forward<Applier>(applier));
    }

    // 4. 输入控件默认主值双向绑定: .bind_two_way(app.checked)
    // 通过 ADL 调用各控件按需定义的 ktui_bind_two_way(node, prop, bg)，未调用则零实例化
    template <typename T>
    Derived& bind_two_way(Property<T>& prop) & {
        add_hook(make_two_way_hook(prop));
        return self();
    }
    template <typename T>
    Derived&& bind_two_way(Property<T>& prop) && {
        add_hook(make_two_way_hook(prop));
        return move_self();
    }

    template <typename T>
    Derived& bind_two_way(std::shared_ptr<Property<T>> prop) & {
        if (prop) add_hook(make_two_way_shared_hook(std::move(prop)));
        return self();
    }
    template <typename T>
    Derived&& bind_two_way(std::shared_ptr<Property<T>> prop) && {
        if (prop) add_hook(make_two_way_shared_hook(std::move(prop)));
        return move_self();
    }

    template <typename T>
    Derived& bind_two_way(const State<T>& state) & {
        return bind_two_way(state.shared());
    }
    template <typename T>
    Derived&& bind_two_way(const State<T>& state) && {
        return std::move(*this).bind_two_way(state.shared());
    }

    // 5. 通用显式双向绑定: .bind_two_way(setter, attach_change, prop)
    template <typename Setter, typename ChangeAttacher, typename T>
    Derived& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, Property<T>& prop) & {
        add_hook(make_explicit_two_way_hook(
            std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), prop));
        return self();
    }
    template <typename Setter, typename ChangeAttacher, typename T>
    Derived&& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, Property<T>& prop) && {
        add_hook(make_explicit_two_way_hook(
            std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), prop));
        return move_self();
    }

    template <typename Setter, typename ChangeAttacher, typename T>
    Derived& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, std::shared_ptr<Property<T>> prop) & {
        if (prop) {
            add_hook(make_explicit_two_way_shared_hook(
                std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), std::move(prop)));
        }
        return self();
    }
    template <typename Setter, typename ChangeAttacher, typename T>
    Derived&& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, std::shared_ptr<Property<T>> prop) && {
        if (prop) {
            add_hook(make_explicit_two_way_shared_hook(
                std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), std::move(prop)));
        }
        return move_self();
    }

    template <typename Setter, typename ChangeAttacher, typename T>
    Derived& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, const State<T>& state) & {
        return bind_two_way(std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), state.shared());
    }
    template <typename Setter, typename ChangeAttacher, typename T>
    Derived&& bind_two_way(Setter&& setter, ChangeAttacher&& attach_change, const State<T>& state) && {
        return std::move(*this).bind_two_way(
            std::forward<Setter>(setter), std::forward<ChangeAttacher>(attach_change), state.shared());
    }

protected:
    WidgetPtr finalize_widget(WidgetPtr w) const& {
        if (w && m_bind_hooks && !m_bind_hooks->empty()) {
            w->set_binding_storage(std::make_unique<WidgetBindingStorage>(m_bind_hooks));
        }
        return w;
    }

    WidgetPtr finalize_widget(WidgetPtr w) && {
        if (w && m_bind_hooks && !m_bind_hooks->empty()) {
            w->set_binding_storage(std::make_unique<WidgetBindingStorage>(std::move(m_bind_hooks)));
        }
        return w;
    }

private:
    Derived& self() noexcept { return static_cast<Derived&>(*this); }
    Derived&& move_self() noexcept { return static_cast<Derived&&>(*this); }

    void add_hook(BindingHookFn hook) {
        if (!hook) return;
        if (!m_bind_hooks) {
            m_bind_hooks = std::make_shared<BindingHookList>();
        } else if (m_bind_hooks.use_count() > 1) {
            m_bind_hooks = std::make_shared<BindingHookList>(*m_bind_hooks);
        }
        m_bind_hooks->push_back(std::move(hook));
    }

    template <typename Setter, typename Val>
    static void invoke_setter(RenderT& node, Setter setter, Val&& val) {
        if constexpr (std::is_invocable_v<Setter, RenderT&, Val>) {
            (node.*setter)(std::forward<Val>(val));
        } else if constexpr (std::is_invocable_v<Setter, RenderT&, Val, bool>) {
            (node.*setter)(std::forward<Val>(val), true);
        } else if constexpr (std::is_invocable_v<Setter, RenderT&, Val, uint32_t>) {
            (node.*setter)(std::forward<Val>(val), 2048u);
        }
    }

    template <typename Setter, typename T>
    static BindingHookFn make_setter_hook(Setter setter, const Property<T>& prop) {
        Property<T>* p = &const_cast<Property<T>&>(prop);
        auto alive = p->alive_token();
        return [setter, p, alive = std::move(alive)](const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            if (auto guard = alive.lock(); !guard || !*guard) {
                detail::warn_expired_binding();
                return;
            }
            auto node = std::static_pointer_cast<RenderT>(raw);
            invoke_setter(*node, setter, p->get());
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, setter](const T& v) {
                if (auto n = weak.lock()) invoke_setter(*n, setter, v);
            });
        };
    }

    template <typename Setter, typename T>
    static BindingHookFn make_setter_shared_hook(Setter setter, std::shared_ptr<Property<T>> prop) {
        return [setter, p = std::move(prop)](const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            auto node = std::static_pointer_cast<RenderT>(raw);
            invoke_setter(*node, setter, p->get());
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, setter](const T& v) {
                if (auto n = weak.lock()) invoke_setter(*n, setter, v);
            });
        };
    }

    template <typename Setter, typename T, typename Converter>
    static BindingHookFn make_converter_hook(Setter setter, const Property<T>& prop, Converter&& converter) {
        Property<T>* p = &const_cast<Property<T>&>(prop);
        auto alive = p->alive_token();
        return [setter, p, alive = std::move(alive), conv = std::forward<Converter>(converter)](
                   const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            if (auto guard = alive.lock(); !guard || !*guard) {
                detail::warn_expired_binding();
                return;
            }
            auto node = std::static_pointer_cast<RenderT>(raw);
            invoke_setter(*node, setter, conv(p->get()));
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, setter, conv](const T& v) {
                if (auto n = weak.lock()) invoke_setter(*n, setter, conv(v));
            });
        };
    }

    template <typename Setter, typename T, typename Converter>
    static BindingHookFn make_converter_shared_hook(Setter setter, std::shared_ptr<Property<T>> prop, Converter&& converter) {
        return [setter, p = std::move(prop), conv = std::forward<Converter>(converter)](
                   const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            auto node = std::static_pointer_cast<RenderT>(raw);
            ((*node).*setter)(conv(p->get()));
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, setter, conv](const T& v) {
                if (auto n = weak.lock()) ((*n).*setter)(conv(v));
            });
        };
    }

    template <typename T, typename Applier>
    static BindingHookFn make_applier_hook(const Property<T>& prop, Applier&& applier) {
        Property<T>* p = &const_cast<Property<T>&>(prop);
        auto alive = p->alive_token();
        return [p, alive = std::move(alive), fn = std::forward<Applier>(applier)](
                   const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            if (auto guard = alive.lock(); !guard || !*guard) {
                detail::warn_expired_binding();
                return;
            }
            auto node = std::static_pointer_cast<RenderT>(raw);
            fn(*node, p->get());
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, fn](const T& v) {
                if (auto n = weak.lock()) fn(*n, v);
            });
        };
    }

    template <typename T, typename Applier>
    static BindingHookFn make_applier_shared_hook(std::shared_ptr<Property<T>> prop, Applier&& applier) {
        return [p = std::move(prop), fn = std::forward<Applier>(applier)](
                   const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            auto node = std::static_pointer_cast<RenderT>(raw);
            fn(*node, p->get());
            std::weak_ptr<RenderT> weak = node;
            bg.subscribe(*p, [weak, fn](const T& v) {
                if (auto n = weak.lock()) fn(*n, v);
            });
        };
    }

    template <typename T>
    static BindingHookFn make_two_way_hook(Property<T>& prop) {
        Property<T>* p = &prop;
        auto alive = p->alive_token();
        return [p, alive = std::move(alive)](const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            if (auto guard = alive.lock(); !guard || !*guard) {
                detail::warn_expired_binding();
                return;
            }
            ktui_bind_two_way(std::static_pointer_cast<RenderT>(raw), *p, bg);
        };
    }

    template <typename T>
    static BindingHookFn make_two_way_shared_hook(std::shared_ptr<Property<T>> prop) {
        return [p = std::move(prop)](const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            ktui_bind_two_way(std::static_pointer_cast<RenderT>(raw), *p, bg);
        };
    }

    template <typename Setter, typename ChangeAttacher, typename T>
    static BindingHookFn make_explicit_two_way_hook(Setter&& setter, ChangeAttacher&& attach_change,
                                                    Property<T>& prop, std::shared_ptr<Property<T>> owner = {}) {
        return [p = &prop, alive = prop.alive_token(), owner = std::move(owner),
                s = std::forward<Setter>(setter), a = std::forward<ChangeAttacher>(attach_change)](
                   const std::shared_ptr<RenderBox>& raw, BindingGroup& bg) {
            if (auto guard = alive.lock(); !guard || !*guard) {
                detail::warn_expired_binding();
                return;
            }
            auto node = std::static_pointer_cast<RenderT>(raw);
            s(*node, p->get());

            // Keep an in-flight write alive even if an observer rebinds the node.
            // Neither a retained UI callback nor the model owns the connection.
            struct Connection {
                std::weak_ptr<RenderT> view;
                std::decay_t<Setter> setter;
                std::shared_ptr<Property<T>> owner;
                bool active = true;
                bool syncing = false;

                void update(const T& value) {
                    if (auto n = view.lock()) {
                        syncing = true;
                        setter(*n, value);
                        syncing = false;
                    }
                }
            };
            auto link = std::make_shared<Connection>(Connection{node, s, owner});
            bg.defer([link] { link->active = false; });
            std::weak_ptr<Connection> weak = link;
            bg.subscribe(*p, [weak](const T& value) {
                if (auto current = weak.lock(); current && current->active && !current->syncing) {
                    current->update(value);
                }
            });
            a(*node, [weak, p, alive](const T& value) {
                auto current = weak.lock();
                if (!current || !current->active || current->syncing) return;
                auto guard = alive.lock();
                if (!guard || !*guard) return;
                current->syncing = true;
                p->set(value);
                current->syncing = false;
                // Nested observers may normalize more than once. Only echo the final correction.
                if (current->active && *guard && !(p->get() == value)) {
                    current->update(p->get());
                }
            });
        };
    }

    template <typename Setter, typename ChangeAttacher, typename T>
    static BindingHookFn make_explicit_two_way_shared_hook(Setter&& setter, ChangeAttacher&& attach_change,
                                                           std::shared_ptr<Property<T>> prop) {
        auto& source = *prop;
        return make_explicit_two_way_hook(std::forward<Setter>(setter),
                                          std::forward<ChangeAttacher>(attach_change), source, std::move(prop));
    }

    std::shared_ptr<BindingHookList> m_bind_hooks;
};

// 保留传统独立绑定辅助函数 (供 TwoWayBinding / OneWayBinding / ConverterBinding 单元测试使用)
template <typename T>
auto bind(Property<T>& prop) {
    return TwoWayBinding<T>(prop);
}

template <typename T>
auto bind(const Property<T>& prop) {
    return OneWayBinding<T>(prop);
}
template <typename T>
void bind(const Property<T>&&) = delete;

template <typename T, typename Func>
auto bind(const Property<T>& prop, Func&& converter) {
    using R = std::invoke_result_t<Func, const T&>;
    return ConverterBinding<T, R>(prop, std::forward<Func>(converter));
}
template <typename T, typename Func>
void bind(const Property<T>&&, Func&&) = delete;

} // namespace ktui
