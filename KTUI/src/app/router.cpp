#include <ktui/app/router.hpp>

#include <ktui/widgets/text/text_logic.hpp>
#include <ktui/widgets/layout_primitives/layout_primitives_logic.hpp>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace ktui {

#ifdef __EMSCRIPTEN__
namespace {
Router* g_web_hash_router = nullptr;
}

extern "C" {
EMSCRIPTEN_KEEPALIVE void ktui_router_on_web_hashchange(const char* hash_str) {
    if (g_web_hash_router && hash_str) {
        g_web_hash_router->handle_external_hash_change(std::string(hash_str));
    }
}
}

EM_JS(void, ktui_js_router_install_hash_listener, (), {
    if (window.__ktuiRouterHashInstalled) return;
    window.__ktuiRouterHashInstalled = true;
    window.addEventListener('hashchange', function() {
        var h = window.location.hash || '#/';
        if (h.startsWith('#')) h = h.substring(1);
        if (!h.startsWith('/')) h = '/' + h;
        if (typeof Module !== 'undefined' && Module.ccall) {
            Module.ccall('ktui_router_on_web_hashchange', null, ['string'], [h]);
        }
    });
});

EM_JS(void, ktui_js_router_set_hash, (const char* loc_ptr, int replace_mode), {
    var loc = UTF8ToString(loc_ptr);
    var target = '#' + loc;
    if (window.location.hash === target) return;
    if (replace_mode && window.history && window.history.replaceState) {
        window.history.replaceState(null, "", target);
    } else {
        window.location.hash = target;
    }
});
#endif

// ==============================================================================
// Router 实现
// ==============================================================================

Router::~Router() {
    if (m_alive) *m_alive = false;
#ifdef __EMSCRIPTEN__
    if (g_web_hash_router == this) {
        g_web_hash_router = nullptr;
    }
#endif
}

void Router::init_initial(std::string initial_location) {
    if (initial_location.empty()) initial_location = "/";
    if (initial_location[0] != '/') initial_location = "/" + initial_location;
    m_history.clear();
    m_history.push_back(std::move(initial_location));
    m_cursor = 0;
    refresh_current_match(false, RouteDirection::Replace);
}

std::string Router::normalize_path(std::string p) {
    if (p.empty()) return "/";
    if (p[0] != '/') p = "/" + p;
    while (p.size() > 1 && p.back() == '/') {
        p.pop_back();
    }
    return p;
}

void Router::split_location(const std::string& location,
                            std::string& out_path,
                            std::vector<std::pair<std::string, std::string>>& out_query) {
    out_query.clear();
    const size_t qpos = location.find('?');
    if (qpos == std::string::npos) {
        out_path = normalize_path(location);
        return;
    }
    out_path = normalize_path(location.substr(0, qpos));
    const std::string qs = location.substr(qpos + 1);
    size_t pos = 0;
    while (pos < qs.size()) {
        size_t amp = qs.find('&', pos);
        if (amp == std::string::npos) amp = qs.size();
        const std::string pair = qs.substr(pos, amp - pos);
        if (!pair.empty()) {
            const size_t eq = pair.find('=');
            if (eq == std::string::npos) {
                out_query.emplace_back(pair, "");
            } else {
                out_query.emplace_back(pair.substr(0, eq), pair.substr(eq + 1));
            }
        }
        pos = amp + 1;
    }
}

namespace {
std::vector<std::string> split_segments(const std::string& path) {
    std::vector<std::string> segs;
    size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && path[i] == '/') ++i;
        if (i >= path.size()) break;
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        segs.push_back(path.substr(i, j - i));
        i = j;
    }
    return segs;
}
} // namespace

bool Router::match_pattern(const std::string& pattern,
                           const std::string& path,
                           std::vector<std::pair<std::string, std::string>>& out_params) {
    out_params.clear();
    const auto psegs = split_segments(pattern);
    const auto tsegs = split_segments(path);

    size_t pi = 0;
    size_t ti = 0;
    while (pi < psegs.size() && ti < tsegs.size()) {
        const std::string& ps = psegs[pi];
        if (ps == "*") {
            std::string rest;
            for (size_t k = ti; k < tsegs.size(); ++k) {
                if (k > ti) rest += '/';
                rest += tsegs[k];
            }
            out_params.emplace_back("*", std::move(rest));
            return true;
        }
        if (!ps.empty() && ps[0] == ':') {
            out_params.emplace_back(ps.substr(1), tsegs[ti]);
            ++pi;
            ++ti;
            continue;
        }
        if (ps != tsegs[ti]) {
            out_params.clear();
            return false;
        }
        ++pi;
        ++ti;
    }
    if (pi == psegs.size() && ti == tsegs.size()) {
        return true;
    }
    if (pi + 1 == psegs.size() && psegs[pi] == "*") {
        out_params.emplace_back("*", "");
        return true;
    }
    out_params.clear();
    return false;
}

RouteMatch Router::resolve(const std::string& location) const {
    RouteMatch m;
    m.location = location.empty() ? "/" : location;
    split_location(m.location, m.path, m.query);

    for (const auto& entry : m_routes) {
        std::vector<std::pair<std::string, std::string>> params;
        if (match_pattern(entry.pattern, m.path, params)) {
            m.matched = true;
            m.pattern = entry.pattern;
            m.title = entry.title.empty() ? m.path : entry.title;
            m.nav_id = entry.nav_id;
            m.params = std::move(params);
            return m;
        }
    }
    m.matched = false;
    m.title = m.path;
    return m;
}

WidgetPtr Router::build_current_page() const {
    for (const auto& entry : m_routes) {
        std::vector<std::pair<std::string, std::string>> params;
        if (match_pattern(entry.pattern, m_current_match.path, params)) {
            if (entry.builder) {
                return entry.builder(m_current_match);
            }
        }
    }
    if (m_not_found_builder) {
        return m_not_found_builder(m_current_match);
    }
    return Center { Text("404 — Route not found: " + m_current_match.path) };
}

bool Router::push(const std::string& location) {
    const std::string target = location.empty() ? "/" : (location[0] == '/' ? location : "/" + location);
    if (!m_history.empty() && m_history[m_cursor] == target) {
        return false;
    }
    if (!m_history.empty() && m_cursor + 1 < m_history.size()) {
        m_history.resize(m_cursor + 1);
    }
    m_history.push_back(target);
    m_cursor = m_history.size() - 1;
    refresh_current_match(true, RouteDirection::Forward);
    sync_web_hash(false);
    return true;
}

bool Router::replace(const std::string& location) {
    const std::string target = location.empty() ? "/" : (location[0] == '/' ? location : "/" + location);
    if (m_history.empty()) {
        m_history.push_back(target);
        m_cursor = 0;
    } else {
        m_history[m_cursor] = target;
    }
    refresh_current_match(true, RouteDirection::Replace);
    sync_web_hash(true);
    return true;
}

bool Router::back() {
    return go(-1);
}

bool Router::forward() {
    return go(1);
}

bool Router::go(int delta) {
    if (m_history.empty() || delta == 0) return false;
    const int64_t next_idx = static_cast<int64_t>(m_cursor) + static_cast<int64_t>(delta);
    if (next_idx < 0 || next_idx >= static_cast<int64_t>(m_history.size())) {
        return false;
    }
    m_cursor = static_cast<size_t>(next_idx);
    const RouteDirection dir = (delta < 0) ? RouteDirection::Backward : RouteDirection::Forward;
    refresh_current_match(true, dir);
    sync_web_hash(true);
    return true;
}

bool Router::navigate_by_nav_id(const std::string& nav_id) {
    for (const auto& entry : m_routes) {
        if (!entry.nav_id.empty() && entry.nav_id == nav_id) {
            return push(entry.pattern);
        }
    }
    return push("/" + nav_id);
}

void Router::refresh_current_match(bool notify_listeners, RouteDirection dir) {
    const std::string loc = m_history.empty() ? "/" : m_history[m_cursor];
    m_current_match = resolve(loc);
    m_current_transition = RouteTransition::Fade;
    for (const auto& entry : m_routes) {
        std::vector<std::pair<std::string, std::string>> tmp;
        if (match_pattern(entry.pattern, m_current_match.path, tmp)) {
            m_current_transition = entry.transition;
            break;
        }
    }
    m_last_direction = dir;
    sync_states();
    if (notify_listeners) {
        notify(dir);
    }
}

void Router::sync_states() {
    current_path_state.set(m_current_match.path);
    current_nav_id_state.set(m_current_match.nav_id);
    can_go_back_state.set(can_go_back());
    can_go_forward_state.set(can_go_forward());
}

void Router::sync_web_hash(bool replace_mode) {
#ifdef __EMSCRIPTEN__
    if (m_web_hash_sync && !m_suppress_web_push) {
        ktui_js_router_set_hash(m_current_match.location.c_str(), replace_mode ? 1 : 0);
    }
#else
    (void)replace_mode;
#endif
}

void Router::enable_web_hash_sync(bool enabled) {
    m_web_hash_sync = enabled;
#ifdef __EMSCRIPTEN__
    if (enabled) {
        g_web_hash_router = this;
        ktui_js_router_install_hash_listener();
        sync_web_hash(true);
    } else if (g_web_hash_router == this) {
        g_web_hash_router = nullptr;
    }
#endif
}

void Router::handle_external_hash_change(const std::string& hash_location) {
    m_suppress_web_push = true;
    push(hash_location);
    m_suppress_web_push = false;
}

void Router::attach_window(Window& win) {
    std::weak_ptr<Router> weak = shared_from_this();
    win.set_on_system_back([weak](SystemBackPhase phase, float) -> bool {
        auto self = weak.lock();
        if (!self || !self->can_go_back()) return false;
        if (phase == SystemBackPhase::Commit) {
            self->back();
        }
        return true;
    });
    enable_web_hash_sync(true);
}

std::vector<BreadcrumbItem> Router::build_breadcrumbs() const {
    std::vector<BreadcrumbItem> items;
    const auto segs = split_segments(m_current_match.path);
    if (segs.empty()) {
        const auto root_m = resolve("/");
        items.push_back(BreadcrumbItem(root_m.title.empty() ? "Home" : root_m.title).id("/"));
        return items;
    }
    std::string acc;
    for (const auto& seg : segs) {
        acc += "/" + seg;
        const auto m = resolve(acc);
        const std::string lbl = (m.matched && !m.title.empty()) ? m.title : seg;
        items.push_back(BreadcrumbItem(lbl).id(acc));
    }
    return items;
}

std::vector<TabViewItem> Router::build_tab_items(const std::vector<std::string>& locations) const {
    std::vector<TabViewItem> tabs;
    tabs.reserve(locations.size());
    for (const auto& loc : locations) {
        const auto m = resolve(loc);
        const std::string lbl = m.title.empty() ? m.path : m.title;
        tabs.push_back(TabViewItem(lbl).id(loc));
    }
    return tabs;
}

uint64_t Router::subscribe(Listener listener) {
    const uint64_t id = ++m_next_listener_id;
    m_listeners.push_back({id, std::move(listener)});
    return id;
}

void Router::unsubscribe(uint64_t id) {
    auto it = std::remove_if(m_listeners.begin(), m_listeners.end(),
                             [id](const ListenerEntry& e) { return e.id == id; });
    m_listeners.erase(it, m_listeners.end());
}

void Router::notify(RouteDirection dir) {
    auto snapshot = m_listeners;
    for (auto& entry : snapshot) {
        const bool still_live = std::any_of(m_listeners.begin(), m_listeners.end(),
                                            [&](const ListenerEntry& cur) { return cur.id == entry.id; });
        if (still_live && entry.fn) {
            entry.fn(m_current_match, dir);
        }
    }
}

// ==============================================================================
// RenderRouterView 实现
// ==============================================================================

void RenderRouterView::detach_router() {
    if (m_router && m_sub_id != 0) {
        m_router->unsubscribe(m_sub_id);
        m_sub_id = 0;
    }
    m_router.reset();
}

void RenderRouterView::set_router(std::shared_ptr<Router> router) {
    if (m_router == router) return;
    detach_router();
    m_router = std::move(router);
    if (m_router) {
        auto alive = alive_token();
        m_sub_id = m_router->subscribe([this, alive](const RouteMatch&, RouteDirection dir) {
            if (auto g = alive.lock(); g && *g) {
                rebuild_page(dir, true);
            }
        });
        rebuild_page(RouteDirection::Replace, false);
    }
}

void RenderRouterView::rebuild_page(RouteDirection dir, bool animate) {
    if (!m_router) return;

    if (m_outgoing_page && m_outgoing_page->parent() == this) {
        remove_child(m_outgoing_page.get());
    }
    if (m_current_page && m_current_page->parent() == this) {
        remove_child(m_current_page.get());
    }
    m_outgoing_page = animate ? m_current_page : nullptr;
    if (m_outgoing_page) {
        append_child(m_outgoing_page.get());
    }
    m_current_widget = m_router->build_current_page();
    if (m_current_widget) {
        m_current_page = m_current_widget->create_render_node();
        if (m_current_page) {
            m_current_widget->set_render_node(m_current_page);
            append_child(m_current_page.get());
        }
    } else {
        m_current_page.reset();
    }

    const RouteTransition tr = m_has_transition_override ? m_transition_override : m_router->current_transition();
    m_active_transition = tr;
    m_active_direction = dir;

    if (animate && MotionSettings::animations_enabled() && tr != RouteTransition::None && m_transition_duration > 0.005f) {
        m_anim.set_duration(m_transition_duration);
        m_anim.reset();
        m_anim.forward(0.0f);
        m_transition_active = true;
        m_last_tick = std::chrono::steady_clock::now();
    } else {
        m_transition_active = false;
        m_outgoing_page.reset();
    }

    mark_needs_layout();
    mark_needs_paint();
}

InputMessageResult RenderRouterView::handle_input_message(const InputMessage& msg) {
    switch (msg.kind) {
        case InputMessageKind::Pointer:    return route_pointer_input(msg);
        case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
        case InputMessageKind::TextInput:  return route_text_input(msg);
        case InputMessageKind::Focus:      return route_focus_input(msg);
        case InputMessageKind::Semantics:  return route_semantics_input(msg);
        case InputMessageKind::SystemBack: return route_system_back_input(msg);
        case InputMessageKind::DragDrop:   return route_drag_drop_input(msg);
    }
    return InputMessageResult::Ignored;
}

void RenderRouterView::perform_layout() {
    const Vec2 sz = m_constraints.constrain({m_constraints.max_width, m_constraints.max_height});
    set_size(sz);
    const BoxConstraints child_cs = BoxConstraints::tight(sz);
    if (m_current_page) {
        m_current_page->layout(child_cs);
        m_current_page->set_offset({0.0f, 0.0f});
    }
    if (m_outgoing_page) {
        m_outgoing_page->layout(child_cs);
        m_outgoing_page->set_offset({0.0f, 0.0f});
    }
}

bool RenderRouterView::hit_test(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;
    if (m_current_page) {
        const PointF local{position.x - m_current_page->offset().x, position.y - m_current_page->offset().y};
        if (m_current_page->hit_test(result, local)) {
            result.add(this, position);
            return true;
        }
    }
    return false;
}

bool RenderRouterView::hit_test_touch(HitTestResult& result, PointF position) {
    if (!bounds().contains(position)) return false;
    if (m_current_page) {
        const PointF local{position.x - m_current_page->offset().x, position.y - m_current_page->offset().y};
        if (m_current_page->hit_test_touch(result, local)) {
            result.add(this, position);
            return true;
        }
    }
    return false;
}

void RenderRouterView::paint(PaintContext& ctx) {
    if (!m_current_page && !m_outgoing_page) return;

    float t = 1.0f;
    if (m_transition_active) {
        const auto now = std::chrono::steady_clock::now();
        const float dt = std::clamp(std::chrono::duration<float>(now - m_last_tick).count(), 0.0f, 0.05f);
        m_last_tick = now;
        m_anim.update(dt);
        const float raw = std::clamp(m_anim.value(), 0.0f, 1.0f);
        const float inv = 1.0f - raw;
        t = 1.0f - inv * inv * inv;
        if (m_anim.value() >= 0.999f) {
            m_transition_active = false;
            if (m_outgoing_page && m_outgoing_page->parent() == this) {
                remove_child(m_outgoing_page.get());
            }
            m_outgoing_page.reset();
            t = 1.0f;
        } else {
            mark_needs_paint();
        }
    }

    if (!m_transition_active) {
        if (m_current_page) m_current_page->paint(ctx);
        return;
    }

    ctx.push_clip(bounds(), 0.0f);
    if (m_active_transition == RouteTransition::Fade) {
        if (m_outgoing_page) {
            PaintContext::OpacityScope op(ctx, 1.0f - t);
            m_outgoing_page->paint(ctx);
        }
        if (m_current_page) {
            PaintContext::OpacityScope op(ctx, t);
            m_current_page->paint(ctx);
        }
    } else if (m_active_transition == RouteTransition::SlideHorizontal) {
        const float sign = (m_active_direction == RouteDirection::Backward) ? -1.0f : 1.0f;
        const float dist = std::min(size().x * 0.14f, 48.0f);
        if (m_outgoing_page) {
            PaintContext::OpacityScope op(ctx, 1.0f - t);
            PaintContext::OffsetScope off(ctx, Vec2{-sign * dist * t, 0.0f});
            m_outgoing_page->paint(ctx);
        }
        if (m_current_page) {
            PaintContext::OpacityScope op(ctx, t);
            PaintContext::OffsetScope off(ctx, Vec2{sign * dist * (1.0f - t), 0.0f});
            m_current_page->paint(ctx);
        }
    } else if (m_current_page) {
        m_current_page->paint(ctx);
    }
    ctx.pop_clip();
}

} // namespace ktui
