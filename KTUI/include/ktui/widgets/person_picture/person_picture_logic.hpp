#pragma once

#include "person_picture_data.hpp"
#include "person_picture_style.hpp"
#include <ktui/presentation/paint_context.hpp>
#include <ktui/theme/style_registry.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <type_traits>

namespace ktui {

// WinUI 3 PersonPicture 用户头像渲染盒 (Pure Logic Layer)
class RenderPersonPicture : public RenderBox, public StyleHost {
public:
    RenderPersonPicture() noexcept
        : m_style(StyleRegistry::create<IPersonPictureStyle, FluentPersonPictureStyle>()) {}

    ~RenderPersonPicture() override = default;

    // StyleHost 接口实现
    void request_paint() override { mark_needs_paint(); }
    void request_layout() override { mark_needs_layout(); }

    void set_style(std::unique_ptr<IPersonPictureStyle> style) {
        m_style = style ? std::move(style) : StyleRegistry::create<IPersonPictureStyle, FluentPersonPictureStyle>();
        mark_needs_layout();
        mark_needs_paint();
    }

    [[nodiscard]] IPersonPictureStyle* style() const noexcept { return m_style.get(); }
    [[nodiscard]] const PersonPictureData& data() const noexcept { return m_data; }

    InputMessageResult handle_input_message(const InputMessage& msg) override;

    static std::string extract_initials(const std::string& display_name);

    void set_properties(std::string display_name,
                        std::string initials,
                        float diameter,
                        PersonPresence presence,
                        Color custom_bg,
                        std::shared_ptr<ImageBuffer> image = nullptr,
                        const std::string& image_path = "");

    void set_display_name(std::string display_name) {
        if (m_data.display_name != display_name) {
            m_data.display_name = std::move(display_name);
            if (!m_has_custom_initials) {
                m_data.initials = extract_initials(m_data.display_name);
            }
            mark_needs_paint();
        }
    }

    void set_initials(std::string initials) {
        m_has_custom_initials = !initials.empty();
        std::string next = m_has_custom_initials ? std::move(initials) : extract_initials(m_data.display_name);
        if (m_data.initials != next) {
            m_data.initials = std::move(next);
            mark_needs_paint();
        }
    }

    void set_diameter(float diameter) {
        const float clamped = std::clamp(diameter, 16.0f, 256.0f);
        if (std::abs(m_data.diameter - clamped) > 0.001f) {
            m_data.diameter = clamped;
            mark_needs_layout();
        }
    }

    void set_presence(PersonPresence presence) {
        if (m_data.presence != presence) {
            m_data.presence = presence;
            mark_needs_paint();
        }
    }

    void set_background_color(Color bg) {
        if (m_data.custom_bg != bg) {
            m_data.custom_bg = bg;
            mark_needs_paint();
        }
    }

    void describe_semantics(SemanticInfo& out) const override {
        out.role = A11yRole::Image;
        out.name = !m_data.display_name.empty() ? m_data.display_name : m_data.initials;
    }

    void set_image(std::shared_ptr<ImageBuffer> image) {
        if (m_data.image != image) {
            m_data.image = std::move(image);
            m_image_path.clear();
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& initials() const noexcept { return m_data.initials; }
    [[nodiscard]] bool has_image() const noexcept { return m_data.image && m_data.image->valid(); }

    void perform_layout() override {
        const Theme& theme = ThemeContext::current();
        if (m_style) {
            set_size(m_style->measure(m_data, m_constraints, theme));
        } else {
            set_size(m_constraints.constrain(Vec2{m_data.diameter, m_data.diameter}));
        }
    }

    void paint(PaintContext& ctx) override;

private:
    PersonPictureData m_data;
    bool m_has_custom_initials{false};
    std::string m_image_path;
    std::unique_ptr<IPersonPictureStyle> m_style;
};

struct PersonPictureProps {
    std::string display_name;
    std::string initials;
    float diameter{48.0f};
    PersonPresence presence{PersonPresence::None};
    Color background_color{Color::transparent()};
    std::shared_ptr<ImageBuffer> image{nullptr};
    std::string image_path;
    std::function<std::unique_ptr<IPersonPictureStyle>()> style_factory;
    uintptr_t style_tag{0};
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 PersonPicture
class PersonPicture : public FluentMixin<PersonPicture, RenderPersonPicture> {
public:
    PersonPicture() = default;
    explicit PersonPicture(std::string display_name) { m_props.display_name = std::move(display_name); }

    KTUI_FLUENT_PROP(PersonPicture, m_props.display_name, display_name, std::string) ///< 用户显示名称（用于生成头像首字母缩写）
    KTUI_FLUENT_PROP(PersonPicture, m_props.initials, initials, std::string) ///< 显式指定的头像首字母缩写
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.diameter, diameter, float) ///< 圆形头像直径（逻辑像素）
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.presence, presence, PersonPresence) ///< 用户在线状态角标枚举
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.background_color, background_color, Color) ///< 背景填充颜色
    KTUI_FLUENT_PROP(PersonPicture, m_props.image, image, std::shared_ptr<ImageBuffer>) ///< 已解码的内存图像缓冲区（ImageBuffer）
    KTUI_FLUENT_PROP(PersonPicture, m_props.image_path, image_path, std::string) ///< 图片文件路径

    // 方式 1: 按样式类型直接替换 (例如 PersonPicture("Jane").style<CustomPersonPictureStyle>())
    template<typename StyleT>
        requires std::derived_from<StyleT, IPersonPictureStyle>
    PersonPicture& style() & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        m_props.style_factory = []() -> std::unique_ptr<IPersonPictureStyle> {
            return std::make_unique<StyleT>();
        };
        m_props.style_tag = style_type_tag<StyleT>();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<StyleT, IPersonPictureStyle>
    PersonPicture&& style() && {
        return std::move(style<StyleT>());
    }

    // 方式 2: 传入带参数的自定义样式原型对象
    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPersonPictureStyle>
    PersonPicture& style(StyleT&& proto) & { ///< 为当前单控件注入自定义 I*Style 样式实现（最高优先级）
        auto shared_proto = std::make_shared<std::decay_t<StyleT>>(std::forward<StyleT>(proto));
        m_props.style_factory = [shared_proto]() -> std::unique_ptr<IPersonPictureStyle> {
            return shared_proto->clone();
        };
        m_props.style_tag = next_instance_style_tag();
        return *this;
    }

    template<typename StyleT>
        requires std::derived_from<std::decay_t<StyleT>, IPersonPictureStyle>
    PersonPicture&& style(StyleT&& proto) && {
        return std::move(style(std::forward<StyleT>(proto)));
    }

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    template<typename T>
    static uintptr_t style_type_tag() noexcept {
        static const char s_anchor = 0;
        return reinterpret_cast<uintptr_t>(&s_anchor);
    }

    static uintptr_t next_instance_style_tag() noexcept {
        static std::atomic<uintptr_t> s_counter{1};
        return (s_counter.fetch_add(1, std::memory_order_relaxed) << 1) | 1u;
    }

    PersonPictureProps m_props;
};

class PersonPictureWidget : public Widget {
public:
    explicit PersonPictureWidget(const PersonPictureProps& desc) : m_desc(desc) {}
    explicit PersonPictureWidget(PersonPictureProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~PersonPictureWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPersonPicture>();
        apply_style_to_node(node);
        node->set_properties(m_desc.display_name, m_desc.initials, m_desc.diameter,
                             m_desc.presence, m_desc.background_color,
                             m_desc.image, m_desc.image_path);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderPersonPicture>(node)) {
            apply_style_to_node(n);
            n->set_properties(m_desc.display_name, m_desc.initials, m_desc.diameter,
                              m_desc.presence, m_desc.background_color,
                              m_desc.image, m_desc.image_path);
        }
        apply_bindings(node);
    }

private:
    void apply_style_to_node(const std::shared_ptr<RenderPersonPicture>& node) {
        if (m_desc.style_factory && m_desc.style_tag != m_applied_style_tag) {
            node->set_style(m_desc.style_factory());
            m_applied_style_tag = m_desc.style_tag;
        }
    }

    PersonPictureProps m_desc;
    uintptr_t m_applied_style_tag{0};
};

inline PersonPicture::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PersonPictureWidget>(m_props));
}
inline PersonPicture::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PersonPictureWidget>(std::move(m_props)));
}

} // namespace ktui
