#pragma once

#include "auto_suggest_box_data.hpp"
#include "auto_suggest_box_style.hpp"
#include "../common/fluent_chrome.hpp"
#include "../common/fluent_icons.hpp"
#include "../scroll/scrollable_controller.hpp"
#include <ktui/app/window.hpp>
#include <ktui/event/event_types.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/overlay.hpp>
#include <ktui/tree/popup_handle.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cmath>

namespace ktui {


// WinUI 3 AutoSuggestBox 悬浮候选下拉列表
class RenderAutoSuggestPopup : public RenderBox {
public:
    RenderAutoSuggestPopup(std::vector<std::string> suggestions,
                           float width,
                           Fn<void(const std::string&)> on_pick)
        : m_suggestions(std::move(suggestions)),
          m_width(width),
          m_on_pick(std::move(on_pick)) {
        cursor_shape = CursorShape::Arrow;
        setup_behavior();
    }

    ~RenderAutoSuggestPopup() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override {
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

    void set_suggestions(std::vector<std::string> suggestions) {
        m_suggestions = std::move(suggestions);
        if (m_highlighted >= static_cast<int>(m_suggestions.size())) {
            m_highlighted = m_suggestions.empty() ? -1 : static_cast<int>(m_suggestions.size()) - 1;
        }
        m_hovered = -1;
        m_scroll.jump_to(0.0f);
        set_size(compute_ideal_size());
        mark_needs_paint();
    }

    void set_highlighted(int idx) {
        if (m_highlighted != idx) {
            m_highlighted = idx;
            ensure_highlighted_visible();
            mark_needs_paint();
        }
    }

    [[nodiscard]] int highlighted() const noexcept { return m_highlighted; }

    [[nodiscard]] Vec2 compute_ideal_size() const {
        const size_t count = std::max<size_t>(1, m_suggestions.size());
        float content_h = static_cast<float>(count) * kItemH + 8.0f;
        return Vec2{std::max(160.0f, m_width), std::min(content_h, kMaxPopupH)};
    }

    void perform_layout() override {
        set_size(compute_ideal_size());
    }

    void paint(PaintContext& ctx) override {
        if (m_scroll.update_frame()) mark_needs_paint();
        auto st = m_surface.tick();
        if (st.animating) mark_needs_paint();

        const Theme& theme = ThemeContext::current();
        const auto resolved_style = AutoSuggestBoxStyleResolver::resolve(theme);
        float anim_h = std::max(24.0f, size().y * (0.78f + 0.22f * st.ease));
        float alpha = st.alpha;

        FluentPopupSurface::paint_panel(ctx, theme, Rect::from_xywh(0.0f, 0.0f, size().x, anim_h), alpha);

        Color hov_bg = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.068f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.045f * alpha};
        Color hi_bg  = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.095f * alpha} : Color{0.0f, 0.0f, 0.0f, 0.065f * alpha};
        Color text_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.95f * alpha}  : Color{0.0f, 0.0f, 0.0f, 0.90f * alpha};
        Color mute_c = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.48f * alpha}  : Color{0.0f, 0.0f, 0.0f, 0.48f * alpha};

        if (m_suggestions.empty()) {
            const char* empty_lbl = FrameworkStrings::current().no_matching_results;
            Vec2 ts = TextMeasure::measure(empty_lbl, 13.0f);
            ctx.draw_text(empty_lbl, PointF{14.0f, std::round((anim_h - ts.y) * 0.5f)}, 13.0f, mute_c);
            return;
        }

        ctx.push_clip(Rect::from_xywh(1.0f, 4.0f, size().x - 2.0f, std::max(0.0f, anim_h - 8.0f)));
        float y = 4.0f - m_scroll.offset();
        for (size_t i = 0; i < m_suggestions.size(); ++i) {
            Rect row = Rect::from_xywh(4.0f, y, size().x - 8.0f, kItemH);
            if (row.max_y >= 0.0f && row.min_y <= anim_h) {
                if (static_cast<int>(i) == m_highlighted) {
                    ctx.draw_rect(row, hi_bg, 4.0f, 0.0f);
                    Color pill = resolved_style.accent;
                    pill.a *= alpha;
                    ctx.draw_rect(Rect::from_xywh(row.min_x + 2.0f, row.min_y + 8.0f, 3.0f, kItemH - 16.0f), pill, 1.5f, 0.0f);
                } else if (static_cast<int>(i) == m_hovered) {
                    ctx.draw_rect(row, hov_bg, 4.0f, 0.0f);
                }
                Vec2 ts = TextMeasure::measure(m_suggestions[i], 13.0f);
                ctx.draw_text(m_suggestions[i],
                              PointF{row.min_x + 12.0f, std::round(row.min_y + (kItemH - ts.y) * 0.5f)},
                              13.0f, text_c);
            }
            y += kItemH;
        }
        ctx.pop_clip();
        m_scroll.paint_scrollbar(ctx, theme);
    }

private:
    static constexpr float kItemH = 34.0f;
    static constexpr float kMaxPopupH = 212.0f;

    void ensure_highlighted_visible() {
        if (m_highlighted < 0) return;
        float item_top = static_cast<float>(m_highlighted) * kItemH;
        float item_bot = item_top + kItemH;
        float view_h = std::max(kItemH, size().y - 8.0f);
        float cur = m_scroll.offset();
        if (item_top < cur) m_scroll.jump_to(item_top);
        else if (item_bot > cur + view_h) m_scroll.jump_to(item_bot - view_h);
    }

    int hit_row(Vec2 local) const noexcept {
        if (local.x < 0.0f || local.x > size().x || local.y < 4.0f || local.y > size().y - 4.0f) return -1;
        int idx = static_cast<int>(std::floor((local.y - 4.0f + m_scroll.offset()) / kItemH));
        return (idx >= 0 && idx < static_cast<int>(m_suggestions.size())) ? idx : -1;
    }

    void setup_behavior() {
        m_scroll.attach(*this, ScrollableController::Config{
            .get_viewport = [this]() {
                return Rect::from_xywh(1.0f, 4.0f, std::max(0.0f, size().x - 2.0f), std::max(0.0f, size().y - 8.0f));
            },
            .get_content_height = [this]() { return static_cast<float>(m_suggestions.size()) * kItemH; },
            .on_scroll_changed = nullptr,
            .can_start_touch_drag = [this](const PointerEvent& e) {
                return e.local_position.y >= 4.0f && e.local_position.y <= size().y - 4.0f;
            },
            .line_step = 32.0f,
            .enable_touch_drag = true,
            .allow_touch_drag_without_overflow = false
        });

        m_row_tap.allow_pointer_predicate = [this](const PointerEvent& e) {
            if (e.button != PointerButton::Primary) return false;
            if (m_scroll.hit_test_scrollbar(e.local_position, e.device_kind)) return false;
            return hit_row(e.local_position) >= 0;
        };
        m_row_tap.on_tap_down = [this](const PointerEvent& e) {
            m_arena_tap_active = true;
            m_touch_down_row = hit_row(e.local_position);
        };
        m_row_tap.on_tap = [this](const PointerEvent& e) {
            m_arena_tap_active = false;
            int down_row = m_touch_down_row;
            m_touch_down_row = -1;
            if (e.is_touch()) m_hovered = -1;
            int row = hit_row(e.local_position);
            if (row >= 0 && row == down_row && row < static_cast<int>(m_suggestions.size())) {
                if (m_on_pick) m_on_pick(m_suggestions[static_cast<size_t>(row)]);
            }
        };
        m_row_tap.on_tap_cancel = [this]() {
            m_arena_tap_active = false;
            m_touch_down_row = -1;
        };
        add_recognizer(&m_row_tap);

        on_pointer_scroll = [this](PointerEvent& e) {
            m_scroll.handle_pointer_wheel(e);
        };
        on_pointer_hover = [this](PointerEvent& e) {
            bool sb_consumed = false;
            m_scroll.handle_pointer_hover(e, &sb_consumed);
            if (sb_consumed) return;
            int idx = hit_row(e.local_position);
            cursor_shape = (idx >= 0) ? CursorShape::PointingHand : CursorShape::Arrow;
            if (idx != m_hovered) { m_hovered = idx; mark_needs_paint(); }
        };
        on_pointer_move = [this](PointerEvent& e) {
            m_scroll.handle_pointer_move(e);
        };
        on_pointer_exit = [this](PointerEvent&) {
            m_scroll.handle_pointer_exit();
            if (m_hovered != -1) { m_hovered = -1; mark_needs_paint(); }
        };
        on_pointer_down = [this](PointerEvent& e) {
            if (e.button != PointerButton::Primary) return;
            if (m_scroll.handle_pointer_down(e)) return;
            if (m_arena_tap_active) return;
            int idx = hit_row(e.local_position);
            if (idx >= 0 && idx < static_cast<int>(m_suggestions.size())) {
                if (m_on_pick) m_on_pick(m_suggestions[static_cast<size_t>(idx)]);
            }
        };
        on_pointer_up = [this](PointerEvent& e) {
            m_scroll.handle_pointer_up(e, false);
        };
        on_pointer_cancel = [this](PointerEvent&) {
            m_arena_tap_active = false;
            m_touch_down_row = -1;
            m_scroll.handle_pointer_cancel();
            if (m_hovered != -1) { m_hovered = -1; mark_needs_paint(); }
        };
    }

    std::vector<std::string> m_suggestions;
    float m_width{260.0f};
    Fn<void(const std::string&)> m_on_pick;
    int m_hovered{-1};
    int m_highlighted{-1};
    ScrollableController m_scroll;
    TapGestureRecognizer m_row_tap{nullptr};
    bool m_arena_tap_active{false};
    int m_touch_down_row{-1};
    FluentPopupSurface m_surface;
};

// WinUI 3 AutoSuggestBox 自动补全搜索框渲染盒
// 直接组合复用真实 RenderTextBox 子节点，完整继承选区、撤销/重做、IME、水平滚动与 WinUI 3 右键菜单
class RenderAutoSuggestBox : public RenderBox {
public:
    RenderAutoSuggestBox() noexcept {
        m_input = make_render_node<RenderTextBox>();
        append_child(m_input.get());
        setup_input_bridge();
        sync_input_properties();
    }

    ~RenderAutoSuggestBox() override {
        close_popup();
        if (m_input) {
            m_input->remove_recognizer(&m_btn_tap);
            m_input->set_touch_tap_exclude_predicate(nullptr);
            if (m_input->parent() == this) {
                remove_child(m_input.get());
            }
        }
    }

    InputMessageResult handle_input_message(const InputMessage& msg) override {
        switch (msg.kind) {
            case InputMessageKind::Pointer:    return route_pointer_input(msg);
            case InputMessageKind::Keyboard:   return route_keyboard_input(msg);
            case InputMessageKind::TextInput:
                return m_input ? m_input->handle_input_message(msg) : route_text_input(msg);
            case InputMessageKind::Focus:      return route_focus_input(msg);
            case InputMessageKind::Semantics:  return route_semantics_input(msg);
            case InputMessageKind::SystemBack:
                if (msg.back_phase == SystemBackPhase::Commit && is_popup_open()) {
                    close_popup();
                    return InputMessageResult::Handled;
                }
                return route_system_back_input(msg);
            case InputMessageKind::DragDrop:
                return m_input ? m_input->handle_input_message(msg) : route_drag_drop_input(msg);
        }
        return InputMessageResult::Ignored;
    }

    void set_properties(const std::string& text,
                        const std::string& placeholder,
                        const std::string& header,
                        std::vector<std::string> items,
                        float width,
                        bool disabled,
                        Fn<void(const std::string&)> on_text_changed,
                        Fn<void(const std::string&)> on_suggestion_chosen,
                        Fn<void(const std::string&)> on_query_submitted) {
        bool text_changed = (m_text != text);
        if (text_changed) {
            m_text = text;
            rebuild_filtered();
        }
        if (m_placeholder != placeholder) m_placeholder = placeholder;
        if (m_header != header) { m_header = header; mark_needs_layout(); }
        if (m_items != items) {
            m_items = std::move(items);
            rebuild_filtered();
            if (m_popup) m_popup->set_suggestions(m_filtered);
        }
        if (std::abs(m_width - width) > 0.001f) { m_width = width; mark_needs_layout(); }
        if (m_disabled != disabled) {
            m_disabled = disabled;
            if (disabled) close_popup();
        }
        m_on_text_changed = std::move(on_text_changed);
        m_on_suggestion_chosen = std::move(on_suggestion_chosen);
        m_on_query_submitted = std::move(on_query_submitted);

        sync_input_properties();
        mark_needs_paint();
    }

    void set_text(const std::string& v) { set_text_value(v); }
    void set_text_value(const std::string& v) {
        if (m_text != v) {
            m_text = v;
            m_input->set_text(m_text);
            update_input_padding();
            rebuild_filtered();
            if (m_popup) m_popup->set_suggestions(m_filtered);
            mark_needs_paint();
        }
    }

    void set_items(const std::vector<std::string>& items) { set_items_value(items); }
    void set_items_value(const std::vector<std::string>& items) {
        if (m_items != items) {
            m_items = items;
            rebuild_filtered();
            if (m_popup) m_popup->set_suggestions(m_filtered);
        }
    }

    [[nodiscard]] const std::string& text() const noexcept { return m_text; }
    [[nodiscard]] const std::vector<std::string>& filtered_items() const noexcept { return m_filtered; }
    [[nodiscard]] bool is_popup_open() const noexcept { return m_popup_handle.is_open(); }
    [[nodiscard]] const std::shared_ptr<RenderTextBox>& input_box() const noexcept { return m_input; }
    void close_popup() {
        m_popup_handle.close();
        m_popup.reset();
    }

    void select_suggestion(size_t idx) {
        if (idx < m_filtered.size()) apply_chosen_suggestion(m_filtered[idx]);
    }

    void perform_layout() override {
        float header_h = m_header.empty() ? 0.0f : 22.0f;
        float w = (m_width > 0.0f) ? m_width : (std::isfinite(m_constraints.max_width) ? m_constraints.max_width : 280.0f);
        set_size(m_constraints.constrain(Vec2{w, header_h + 32.0f}));

        if (m_input) {
            float box_h = std::max(32.0f, size().y - header_h);
            m_input->layout(BoxConstraints::tight(Vec2{size().x, box_h}), false);
            m_input->set_offset(Vec2{0.0f, header_h});
        }
    }

    void paint(PaintContext& ctx) override {
        const Theme& theme = ThemeContext::current();

        if (!m_header.empty()) {
            Color text_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.36f : 0.96f}
                                           : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.36f : 0.92f};
            ctx.draw_text(m_header, PointF{0.0f, 2.0f}, 13.0f, text_col);
        }

        if (m_input) {
            PaintContext::OffsetScope scope(ctx, m_input->offset());
            m_input->paint(ctx);
        }

        // 在复用 TextBox 的右侧预留内边距区叠加 WinUI 3 清除 (×) 与搜索 (🔍) 图标按钮
        Rect search_r = search_btn_rect();
        Rect clear_r = clear_btn_rect();
        bool show_clear = (!m_text.empty() && !m_disabled);

        Color btn_hov = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, 0.08f} : Color{0.0f, 0.0f, 0.0f, 0.055f};
        Color icon_col = theme.is_dark ? Color{1.0f, 1.0f, 1.0f, m_disabled ? 0.30f : 0.78f}
                                       : Color{0.0f, 0.0f, 0.0f, m_disabled ? 0.30f : 0.72f};

        if (show_clear) {
            if (m_hover_clear) ctx.draw_rect(clear_r, btn_hov, 4.0f, 0.0f);
            fluent_icons::draw_centered(ctx, fluent_icons::kClose, clear_r, 12.0f, icon_col);
        }
        if (m_hover_search && !m_disabled) ctx.draw_rect(search_r, btn_hov, 4.0f, 0.0f);
        fluent_icons::draw_centered(ctx, fluent_icons::kSearch, search_r, 14.0f, icon_col);
    }

private:
    Rect box_rect() const noexcept {
        float top = m_header.empty() ? 0.0f : 22.0f;
        return Rect::from_xywh(0.0f, top, size().x, std::max(32.0f, size().y - top));
    }

    Rect search_btn_rect() const noexcept {
        Rect b = box_rect();
        return Rect::from_xywh(b.max_x - 30.0f, b.min_y + 3.0f, 26.0f, b.height() - 6.0f);
    }

    Rect clear_btn_rect() const noexcept {
        Rect s = search_btn_rect();
        return Rect::from_xywh(s.min_x - 26.0f, s.min_y, 24.0f, s.height());
    }

    Rect input_local_search_rect() const noexcept {
        Vec2 s = m_input ? m_input->size() : Vec2{size().x, 32.0f};
        return Rect::from_xywh(s.x - 30.0f, 3.0f, 26.0f, std::max(0.0f, s.y - 6.0f));
    }

    Rect input_local_clear_rect() const noexcept {
        Rect sr = input_local_search_rect();
        return Rect::from_xywh(sr.min_x - 26.0f, sr.min_y, 24.0f, sr.height());
    }

    void update_input_padding() {
        if (!m_input) return;
        float right_pad = (!m_text.empty() && !m_disabled) ? 58.0f : 32.0f;
        m_input->apply_custom_overrides(
            std::nullopt, std::nullopt, std::nullopt, std::nullopt, std::nullopt,
            32.0f, 4.0f, EdgeInsets{6.0f, right_pad, 6.0f, 10.0f}, 13.5f);
    }

    void sync_input_properties() {
        if (!m_input) return;
        m_input->set_properties(
            m_text, m_placeholder,
            32.0f, 4.0f,
            EdgeInsets{6.0f, (!m_text.empty() && !m_disabled) ? 58.0f : 32.0f, 6.0f, 10.0f},
            Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1},
            Color{-1, -1, -1, -1}, Color{-1, -1, -1, -1}, 13.5f,
            [this](const std::string& updated) {
                m_text = updated;
                update_input_padding();
                notify_text_edited();
            },
            [this](const std::string& submitted) {
                m_text = submitted;
                if (m_popup && m_popup->highlighted() >= 0 &&
                    m_popup->highlighted() < static_cast<int>(m_filtered.size())) {
                    apply_chosen_suggestion(m_filtered[static_cast<size_t>(m_popup->highlighted())]);
                } else {
                    close_popup();
                    if (m_on_query_submitted) m_on_query_submitted(m_text);
                }
            });
        m_input->set_disabled(m_disabled);
        TextInputConfiguration cfg;
        cfg.input_type = TextInputType::Text;
        cfg.input_action = TextInputAction::Search;
        m_input->set_text_input_configuration(cfg);
    }

    static std::string to_lower_ascii(const std::string& s) {
        std::string out = s;
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    }

    void rebuild_filtered() {
        m_filtered.clear();
        std::string q = to_lower_ascii(m_text);
        for (const auto& item : m_items) {
            if (q.empty() || to_lower_ascii(item).find(q) != std::string::npos) {
                m_filtered.push_back(item);
            }
        }
    }

    void open_or_update_popup() {
        Window* win = Window::active_window();
        if (!win || m_disabled) return;
        rebuild_filtered();

        if (m_popup_handle.is_open() && m_popup) {
            m_popup->set_suggestions(m_filtered);
            return;
        }

        auto token = std::make_shared<bool>(true);
        auto popup = make_render_node<RenderAutoSuggestPopup>(
            m_filtered, size().x,
            [this, token](const std::string& chosen) {
                if (*token) apply_chosen_suggestion(chosen);
            });

        Vec2 sz = popup->compute_ideal_size();
        OverlayEntry entry;
        entry.content = popup;
        entry.global_pos = FluentPopupSurface::compute_anchored_pos(*win, global_offset(), box_rect(), sz);
        entry.size = sz;
        entry.dismiss_on_outside_click = true;
        entry.is_modal = false;

        m_popup = popup;
        m_popup_handle.open(*win, std::move(entry), [this, token]() {
            *token = false;
            m_popup.reset();
        });
    }

    void apply_chosen_suggestion(const std::string& chosen) {
        m_text = chosen;
        if (m_input) {
            m_input->set_text(m_text);
            m_input->set_cursor_index(m_text.size());
        }
        update_input_padding();
        rebuild_filtered();
        close_popup();
        mark_needs_paint();
        if (m_on_text_changed) m_on_text_changed(m_text);
        if (m_on_suggestion_chosen) m_on_suggestion_chosen(m_text);
        if (m_on_query_submitted) m_on_query_submitted(m_text);
    }

    void notify_text_edited() {
        rebuild_filtered();
        if (m_input && m_input->state().is_focused) open_or_update_popup();
        mark_needs_paint();
        if (m_on_text_changed) m_on_text_changed(m_text);
    }

    void setup_input_bridge() {
        auto orig_hover = m_input->on_pointer_hover;
        auto orig_exit = m_input->on_pointer_exit;
        auto orig_down = m_input->on_pointer_down;
        auto orig_cancel = m_input->on_pointer_cancel;
        auto orig_focus = m_input->on_focus;
        auto orig_key = m_input->on_key_event;

        m_input->on_pointer_hover = [this, orig_hover](PointerEvent& e) {
            if (!m_disabled && !e.is_touch()) {
                bool hc = !m_text.empty() && input_local_clear_rect().contains(e.local_position);
                bool hs = input_local_search_rect().contains(e.local_position);
                m_input->cursor_shape = (hc || hs) ? CursorShape::PointingHand : CursorShape::IBeam;
                if (hc != m_hover_clear || hs != m_hover_search) {
                    m_hover_clear = hc;
                    m_hover_search = hs;
                    mark_needs_paint();
                }
            }
            if (orig_hover) orig_hover(e);
        };

        m_input->on_pointer_exit = [this, orig_exit](PointerEvent& e) {
            if (m_hover_clear || m_hover_search) {
                m_hover_clear = false;
                m_hover_search = false;
                mark_needs_paint();
            }
            if (orig_exit) orig_exit(e);
        };

        auto hit_action_btn = [this](const PointerEvent& e) -> int {
            if (m_disabled || e.button != PointerButton::Primary) return 0;
            Rect clear_hit = e.is_touch()
                ? touch::expand_hit_rect(input_local_clear_rect(), touch::kCompactTargetSize)
                : input_local_clear_rect();
            Rect search_hit = e.is_touch()
                ? touch::expand_hit_rect(input_local_search_rect(), touch::kCompactTargetSize)
                : input_local_search_rect();
            if (!m_text.empty() && clear_hit.contains(e.local_position)) return 1;
            if (search_hit.contains(e.local_position)) return 2;
            return 0;
        };

        m_input->set_touch_tap_exclude_predicate([hit_action_btn](const PointerEvent& e) {
            return hit_action_btn(e) != 0;
        });
        m_btn_tap.allow_pointer_predicate = [hit_action_btn](const PointerEvent& e) {
            return hit_action_btn(e) != 0;
        };
        m_btn_tap.on_tap_down = [this](const PointerEvent&) {
            m_arena_btn_active = true;
        };
        m_btn_tap.on_tap = [this, hit_action_btn](const PointerEvent& e) {
            m_arena_btn_active = false;
            int act = hit_action_btn(e);
            if (act == 1) {
                m_text.clear();
                m_input->set_text("");
                m_input->set_cursor_index(0);
                update_input_padding();
                notify_text_edited();
            } else if (act == 2) {
                close_popup();
                if (m_on_query_submitted) m_on_query_submitted(m_text);
            }
        };
        m_btn_tap.on_tap_cancel = [this]() {
            m_arena_btn_active = false;
        };
        m_input->add_recognizer(&m_btn_tap);

        m_input->on_pointer_cancel = [this, orig_cancel](PointerEvent& e) {
            m_arena_btn_active = false;
            if (m_hover_clear || m_hover_search) {
                m_hover_clear = false;
                m_hover_search = false;
                mark_needs_paint();
            }
            if (orig_cancel) orig_cancel(e);
        };

        m_input->on_pointer_down = [this, orig_down, hit_action_btn](PointerEvent& e) {
            if (m_disabled) return;
            if (m_arena_btn_active) return;
            if (e.button == PointerButton::Primary) {
                if (!e.is_touch()) {
                    int act = hit_action_btn(e);
                    if (act == 1) {
                        m_text.clear();
                        m_input->set_text("");
                        m_input->set_cursor_index(0);
                        update_input_padding();
                        notify_text_edited();
                        return;
                    }
                    if (act == 2) {
                        close_popup();
                        if (m_on_query_submitted) m_on_query_submitted(m_text);
                        return;
                    }
                }
                if (orig_down) orig_down(e);
                if (!e.is_touch()) {
                    open_or_update_popup();
                }
                return;
            }
            // 右键直接透传给内置 RenderTextBox 弹出 WinUI 3 标准文本上下文菜单
            if (orig_down) orig_down(e);
        };

        m_input->on_focus = [this, orig_focus](FocusEvent& e) {
            if (orig_focus) orig_focus(e);
            if (!m_disabled && e.gained_focus) {
                open_or_update_popup();
            } else if (!e.gained_focus) {
                close_popup();
            }
            mark_needs_paint();
        };

        m_input->on_key_event = [this, orig_key](const KeyEvent& e) -> KeyEventResult {
            if (m_disabled) return KeyEventResult::Ignored;
            if (e.is_down_or_repeat()) {
                if (e.logical_key == LogicalKey::tab) { // Tab 切走焦点前主动收起下拉列表
                    close_popup();
                    return KeyEventResult::Ignored;
                }
                if (e.logical_key == LogicalKey::arrow_down) {
                    if (!m_popup) open_or_update_popup();
                    if (m_popup && !m_filtered.empty()) {
                        m_popup->set_highlighted((m_popup->highlighted() + 1) % static_cast<int>(m_filtered.size()));
                    }
                    return KeyEventResult::Handled;
                }
                if (e.logical_key == LogicalKey::arrow_up) {
                    if (m_popup && !m_filtered.empty()) {
                        int n = static_cast<int>(m_filtered.size());
                        m_popup->set_highlighted((m_popup->highlighted() <= 0) ? (n - 1) : (m_popup->highlighted() - 1));
                    }
                    return KeyEventResult::Handled;
                }
                if (e.logical_key == LogicalKey::escape) {
                    close_popup();
                    return KeyEventResult::Handled;
                }
            }
            return orig_key ? orig_key(e) : KeyEventResult::Ignored;
        };
    }

    std::shared_ptr<RenderTextBox> m_input;
    TapGestureRecognizer m_btn_tap{nullptr};
    bool m_arena_btn_active{false};
    std::string m_text;
    std::string m_placeholder{FrameworkStrings::current().search_placeholder};
    std::string m_header;
    std::vector<std::string> m_items;
    std::vector<std::string> m_filtered;
    float m_width{280.0f};
    bool m_disabled{false};
    bool m_hover_clear{false};
    bool m_hover_search{false};

    PopupHandle m_popup_handle;
    std::shared_ptr<RenderAutoSuggestPopup> m_popup;

    Fn<void(const std::string&)> m_on_text_changed;
    Fn<void(const std::string&)> m_on_suggestion_chosen;
    Fn<void(const std::string&)> m_on_query_submitted;

public:
    void wrap_on_text_changed(Fn<void(const std::string&)> extra) {
        auto prev = std::move(m_on_text_changed);
        m_on_text_changed = [prev = std::move(prev), extra = std::move(extra)](const std::string& v) {
            if (extra) extra(v);
            if (prev) prev(v);
        };
    }
};

// C++20 指定初始化器声明式 WinUI 3 AutoSuggestBox
struct AutoSuggestBox : BindableMixin<AutoSuggestBox, RenderAutoSuggestBox> {
    std::string text{std::string{}};
    std::string placeholder{FrameworkStrings::current().search_placeholder};
    std::string header;
    std::vector<std::string> items{std::vector<std::string>{}};
    float width{280.0f};
    bool disabled{false};
    bool smooth_caret{true};
    Fn<void(const std::string&)> on_change{nullptr};
    Fn<void(const std::string&)> on_suggestion_chosen{nullptr};
    Fn<void(const std::string&)> on_query_submitted{nullptr};

    operator WidgetPtr() const&;

    operator WidgetPtr() &&;
};

inline void ktui_bind_two_way(const std::shared_ptr<RenderAutoSuggestBox>& node, Property<std::string>& prop, BindingGroup& bg) {
    auto guard = std::make_shared<bool>(false);
    node->set_text_value(prop.get());
    std::weak_ptr<RenderAutoSuggestBox> weak = node;
    bg.subscribe(prop, [weak, guard](const std::string& v) {
        if (!*guard) {
            if (auto n = weak.lock()) n->set_text_value(v);
        }
    });
    Property<std::string>* p = &prop;
    auto alive = prop.alive_token();
    node->wrap_on_text_changed([p, guard, alive](const std::string& v) {
        *guard = true;
        if (auto ag = alive.lock(); ag && *ag) { p->set(v); }
        *guard = false;
    });
}

class AutoSuggestBoxWidget : public Widget {
public:
    explicit AutoSuggestBoxWidget(const AutoSuggestBox& desc) : m_desc(desc) {}
    explicit AutoSuggestBoxWidget(AutoSuggestBox&& desc) noexcept : m_desc(std::move(desc)) {}
    ~AutoSuggestBoxWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderAutoSuggestBox>();
        apply(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderAutoSuggestBox>(node)) {
            apply(n);
        }
    }

private:
    void apply(const std::shared_ptr<RenderAutoSuggestBox>& node) {
        node->set_properties(
            m_desc.text, m_desc.placeholder, m_desc.header, m_desc.items,
            m_desc.width, m_desc.disabled,
            m_desc.on_change, m_desc.on_suggestion_chosen, m_desc.on_query_submitted);
        if (node->input_box()) node->input_box()->set_smooth_caret(m_desc.smooth_caret);
    }

    AutoSuggestBox m_desc;
};

inline AutoSuggestBox::operator WidgetPtr() const& {
    return make_widget<AutoSuggestBoxWidget>(*this);
}
inline AutoSuggestBox::operator WidgetPtr() && {
    return make_widget<AutoSuggestBoxWidget>(std::move(*this));
}
} // namespace ktui
 // namespace ktui
