#pragma once

#include "person_picture_data.hpp"
#include "person_picture_style.hpp"
#include <ktui/widgets/image/image_data.hpp>
#include <ktui/presentation/paint_context.hpp>
#include <ktui/presentation/text_measure.hpp>
#include <ktui/theme/theme_scope.hpp>
#include <ktui/tree/render_box.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>

namespace ktui {

// WinUI 3 PersonPicture 用户头像渲染盒
// 支持中英文姓名首字母自动提取、确定性 Fluent 配色、多尺寸规范与在线状态指示圆点
class RenderPersonPicture : public RenderBox {
public:
    RenderPersonPicture() noexcept = default;
    ~RenderPersonPicture() override = default;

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
        if (m_display_name != display_name) {
            m_display_name = std::move(display_name);
            if (!m_has_custom_initials) {
                m_initials = extract_initials(m_display_name);
            }
            mark_needs_paint();
        }
    }

    void set_initials(std::string initials) {
        m_has_custom_initials = !initials.empty();
        std::string next = m_has_custom_initials ? std::move(initials) : extract_initials(m_display_name);
        if (m_initials != next) {
            m_initials = std::move(next);
            mark_needs_paint();
        }
    }

    void set_diameter(float diameter) {
        const float clamped = std::clamp(diameter, 24.0f, 128.0f);
        if (std::abs(m_diameter - clamped) > 0.001f) {
            m_diameter = clamped;
            mark_needs_layout();
        }
    }

    void set_presence(PersonPresence presence) {
        if (m_presence != presence) {
            m_presence = presence;
            mark_needs_paint();
        }
    }

    void set_background_color(Color bg) {
        if (m_custom_bg != bg) {
            m_custom_bg = bg;
            mark_needs_paint();
        }
    }

    void set_image(std::shared_ptr<ImageBuffer> image) {
        if (m_image != image) {
            m_image = std::move(image);
            m_image_path.clear();
            mark_needs_paint();
        }
    }

    [[nodiscard]] const std::string& initials() const noexcept { return m_initials; }
    [[nodiscard]] bool has_image() const noexcept { return m_image && m_image->valid(); }

    void perform_layout() override {
        set_size(m_constraints.constrain(Vec2{m_diameter, m_diameter}));
    }

    void paint(PaintContext& ctx) override;

private:
    static Color pick_palette_color(const std::string& seed) noexcept;

    Color presence_color(const Theme& theme) const noexcept {
        switch (m_presence) {
            case PersonPresence::Available: return theme.colors.success;
            case PersonPresence::Busy:      return theme.colors.error;
            case PersonPresence::Away:      return theme.colors.warning;
            case PersonPresence::Offline:   return Color{0.55f, 0.55f, 0.58f, 1.0f};
            default:                        return Color::transparent();
        }
    }

    std::string m_display_name;
    std::string m_initials{"?"};
    bool m_has_custom_initials{false};
    float m_diameter{48.0f};
    PersonPresence m_presence{PersonPresence::None};
    Color m_custom_bg{Color::transparent()};
    std::shared_ptr<ImageBuffer> m_image;
    std::string m_image_path;
};

struct PersonPictureProps {
    std::string display_name;
    std::string initials;
    float diameter{48.0f};
    PersonPresence presence{PersonPresence::None};
    Color background_color{Color::transparent()};
    std::shared_ptr<ImageBuffer> image{nullptr};
    std::string image_path;
};

// SwiftUI / Flutter 风格流式链式 WinUI 3 PersonPicture
class PersonPicture : public FluentMixin<PersonPicture, RenderPersonPicture> {
public:
    PersonPicture() = default;
    explicit PersonPicture(std::string display_name) { m_props.display_name = std::move(display_name); }

    KTUI_FLUENT_PROP(PersonPicture, m_props.display_name, display_name, std::string)
    KTUI_FLUENT_PROP(PersonPicture, m_props.initials, initials, std::string)
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.diameter, diameter, float)
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.presence, presence, PersonPresence)
    KTUI_FLUENT_PROP_NOEXCEPT(PersonPicture, m_props.background_color, background_color, Color)
    KTUI_FLUENT_PROP(PersonPicture, m_props.image, image, std::shared_ptr<ImageBuffer>)
    KTUI_FLUENT_PROP(PersonPicture, m_props.image_path, image_path, std::string)

    operator WidgetPtr() const&;
    operator WidgetPtr() &&;

private:
    PersonPictureProps m_props;
};

class PersonPictureWidget : public Widget {
public:
    explicit PersonPictureWidget(const PersonPictureProps& desc) : m_desc(desc) {}
    explicit PersonPictureWidget(PersonPictureProps&& desc) noexcept : m_desc(std::move(desc)) {}
    ~PersonPictureWidget() override = default;

    std::shared_ptr<RenderBox> create_render_node() override {
        auto node = make_render_node<RenderPersonPicture>();
        node->set_properties(m_desc.display_name, m_desc.initials, m_desc.diameter,
                             m_desc.presence, m_desc.background_color,
                             m_desc.image, m_desc.image_path);
        apply_bindings(node);
        return node;
    }

    void update_render_node(std::shared_ptr<RenderBox> node) override {
        if (auto n = std::static_pointer_cast<RenderPersonPicture>(node)) {
            n->set_properties(m_desc.display_name, m_desc.initials, m_desc.diameter,
                              m_desc.presence, m_desc.background_color,
                              m_desc.image, m_desc.image_path);
        }
        apply_bindings(node);
    }

private:
    PersonPictureProps m_desc;
};

inline PersonPicture::operator WidgetPtr() const& {
    return finalize_widget(make_widget<PersonPictureWidget>(m_props));
}
inline PersonPicture::operator WidgetPtr() && {
    return std::move(*this).finalize_widget(make_widget<PersonPictureWidget>(std::move(m_props)));
}
} // namespace ktui
 // namespace ktui
