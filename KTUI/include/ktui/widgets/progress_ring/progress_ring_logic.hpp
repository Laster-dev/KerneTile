#pragma once

#include "progress_ring_data.hpp"
#include "progress_ring_style.hpp"
#include <ktui/binding/binding.hpp>
#include <ktui/tree/render_box.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/widgets/widget.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace ktui {

// 环形加载圈渲染盒 (RenderProgressRing - Logic Layer)
// 像素级对齐 Windows 11 WinUI 3 官方 ProgressRing (流动伸缩高亮弧 + 圆润 Round Cap 端点)
class RenderProgressRing : public RenderBox {
public:
    RenderProgressRing() noexcept {
        setup_behavior();
    }

    ~RenderProgressRing() override = default;

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    [[nodiscard]] float value() const noexcept { return m_data.value; }
    [[nodiscard]] bool indeterminate() const noexcept { return m_data.indeterminate; }
    [[nodiscard]] bool disabled() const noexcept { return m_state.is_disabled; }
    [[nodiscard]] const ProgressRingData& data() const noexcept { return m_data; }

    void set_value(float val, bool animate = true);

    void set_indeterminate(bool ind) {
        if (m_data.indeterminate != ind) {
            m_data.indeterminate = ind;
            m_last_anim_time = std::chrono::steady_clock::now();
            mark_needs_paint();
        }
    }

    void set_ring_size(float sz) {
        if (sz > 0.0f && std::abs(m_data.size - sz) > 0.0001f) {
            m_data.size = sz;
            mark_needs_layout();
        }
    }

    void set_stroke_width(float sw) {
        if (std::abs(m_data.stroke_width - sw) > 0.0001f) {
            m_data.stroke_width = sw;
            mark_needs_paint();
        }
    }

    void set_show_track(bool st) {
        if (m_data.show_track != st) {
            m_data.show_track = st;
            mark_needs_paint();
        }
    }

    void set_disabled(bool disabled) {
        if (m_state.is_disabled != disabled) {
            m_state.is_disabled = disabled;
            m_data.disabled = disabled;
            if (disabled) {
                m_last_anim_time = {};
            } else {
                m_last_anim_time = std::chrono::steady_clock::now();
            }
            mark_needs_paint();
        }
    }

    void perform_layout() override {
        float d = m_constraints.constrain_width(m_data.size > 0.0f ? m_data.size : 32.0f);
        d = m_constraints.constrain_height(d);
        set_size(Vec2{d, d});
    }

    void paint(PaintContext& ctx) override;

private:
    void setup_behavior() {
        m_displayed_val = m_data.value;
        static std::atomic<uint64_t> s_next_ring_id{1};
        const uint64_t id = s_next_ring_id.fetch_add(1, std::memory_order_relaxed);
        m_ring_cache_key = 0xB7069107ULL ^ (id * 0x9E3779B97F4A7C15ULL);
    }

    void update_animations();

    struct CachedRingKey {
        uint32_t box_px{0};
        float scale{0.0f};
        float radius{0.0f};
        float stroke_width{0.0f};
        bool show_track{false};
        Color track_color{};
        bool has_arc{false};
        Color indicator_color{};
        float start_ang{0.0f};
        float span{0.0f};
    };

    ProgressRingData m_data;
    ProgressRingInteractiveState m_state;
    float m_displayed_val{0.0f};
    float m_time{0.0f};
    std::chrono::steady_clock::time_point m_last_anim_time;
    uint64_t m_ring_cache_key{0};
    uint32_t m_ring_rev{1};
    uint32_t m_ring_cap_px{0};
    std::vector<uint8_t> m_ring_rgba;
    CachedRingKey m_cached_key{};
    bool m_ring_valid{false};
};

struct ProgressRingProps {
    float value{0.0f};
    bool indeterminate{true};
    float size{32.0f};
    float stroke_width{-1.0f};
    bool show_track{false};
    bool disabled{false};
};

// SwiftUI / Flutter 风格流式链式环形加载圈控件 (ProgressRing)
class ProgressRing : public FluentMixin<ProgressRing, RenderProgressRing> {
public:
    ProgressRing() = default;
    explicit ProgressRing(float value) noexcept {
        m_props.value = value;
        m_props.indeterminate = false;
        m_props.show_track = true;
    }

    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.value, value, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.indeterminate, indeterminate, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.size, size, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.stroke_width, stroke_width, float)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.show_track, show_track, bool)
    KTUI_FLUENT_PROP_NOEXCEPT(ProgressRing, m_props.disabled, disabled, bool)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    ProgressRingProps m_props;
};

class ProgressRingWidget : public Widget {
public:
    explicit ProgressRingWidget(const ProgressRingProps& desc) : m_desc(desc) {}
    explicit ProgressRingWidget(ProgressRingProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~ProgressRingWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderProgressRing>();
        apply_desc_to_node(node);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto pr = std::static_pointer_cast<RenderProgressRing>(node)) {
            apply_desc_to_node(pr);
        }
        apply_bindings(node);
    }

private:
    void apply_desc_to_node(const std::shared_ptr<RenderProgressRing>& node) {
        node->set_value(m_desc.value, false);
        node->set_indeterminate(m_desc.indeterminate);
        node->set_ring_size(m_desc.size);
        node->set_stroke_width(m_desc.stroke_width);
        node->set_show_track(m_desc.show_track);
        node->set_disabled(m_desc.disabled);
    }

    ProgressRingProps m_desc;
};

inline ProgressRing::operator WidgetPtr() const& {
    return finalize_widget(make_widget<ProgressRingWidget>(m_props));
}
inline ProgressRing::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<ProgressRingWidget>(std::move(m_props)));
}

} // namespace ktui
