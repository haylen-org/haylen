#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/StyleProperty.hpp"

namespace haylen::ui {

// The look of a node and of each of its parts for one set of states and conditions, resolved from every layer of its style into plain values, so painting reads members and never a table. The node comes first and its parts follow in the order its kind names them.
class ResolvedStyle final {
  public:
    // The mask of a part with the gradient its colors resolve to, or the path of its picture.
    struct Mask {
        std::optional<graphics::Gradient> gradient;
        std::string image;
        graphics2d::Renderer2D::MaskMode mode = graphics2d::Renderer2D::MaskMode::Inside;
    };

    struct Part {
        // The box with its background color and gradient, border, corner shapes, shadows and outline, whose corners take their radii from `radius` once the size of the box is known.
        graphics2d::Box2D box;
        Corners radius;

        // The morph between the polygons of two looks that the part moves between, which the box draws, and how far that look stands on its way.
        std::shared_ptr<graphics2d::PolygonShape2D> morph;
        float morphProgress = 0.0F;

        // The framed image of the theme surface that the background names, drawn in the background color when the image colors itself, and the color that paints over the image inside the corners of the box.
        const Theme::Image* image = nullptr;
        math::Color imageCover = math::Color::transparent();
        std::optional<math::Insets> padding;
        std::optional<math::Insets> margin;
        std::optional<float> width;
        std::optional<float> height;
        std::optional<float> minWidth;
        std::optional<float> maxWidth;
        std::optional<float> minHeight;
        std::optional<float> maxHeight;

        // The color of the text of the part, which a part without one takes from the node, and a node without one from the theme roles around it.
        std::optional<math::Color> textColor;
        float opacity = 1.0F;
        math::Color tint = math::Color::white();

        // The move and the scale around the center of the part that change only how it looks.
        math::Vec2 translate{};
        math::Vec2 scale{1.0F, 1.0F};

        // The transition of each property as a place in the transitions of the style counted from 1, where 0 changes the property at once.
        std::array<std::uint8_t, Transition::kPropertyCount> transitions{};

        // The effects that draw the node and every node inside it as one group: the filter folded from its functions, the blend mode and the mask. The clip lies around the group, and the glass of the backdrop draws behind the box. The maps of their blurs take their pictures of the package as they draw.
        graphics2d::Filter2D filter;
        std::string filterBlurImage;
        graphics::BlendMode::Type blendMode = graphics::BlendMode::Type::Alpha;
        std::optional<Mask> mask;
        Effects::Clip clip = Effects::Clip::None;
        std::optional<graphics2d::Glass2D> backdrop;
        std::string backdropBlurImage;

        // The values of the style properties of the kind, in the order the kind declares them, with the transition of each as a place in the transitions of the style counted from 1, where 0 changes the property at once.
        std::vector<StyleProperty::Resolved> properties;
        std::vector<std::uint8_t> propertyTransitions;

        // Whether the box fills with a color, a gradient or an image.
        [[nodiscard]] bool hasBackground() const noexcept;

        // Whether the box paints anything, without its backdrop or with it.
        [[nodiscard]] bool isBoxPainted() const noexcept;
        [[nodiscard]] bool isPainted() const noexcept;

        // Whether the effects of the part draw its subtree as a group whatever its children, which a filter, a blend mode other than plain transparency or a mask does.
        [[nodiscard]] bool isGrouped() const noexcept {
            return !filter.isEmpty() || blendMode != graphics::BlendMode::Type::Alpha || mask.has_value();
        }
    };

    ResolvedStyle() : parts(1) {}

    [[nodiscard]] const Part& getNode() const noexcept {
        return parts.front();
    }

    // The part at an index of the parts of the kind, or the node for an index the style does not hold.
    [[nodiscard]] const Part& getPart(std::size_t index) const noexcept {
        return index + 1 < parts.size() ? parts[index + 1] : parts.front();
    }
    [[nodiscard]] std::vector<Part>& getParts() noexcept {
        return parts;
    }
    [[nodiscard]] const std::vector<Part>& getParts() const noexcept {
        return parts;
    }

    // How a property of a part moves when the style changes to this one, or null when it changes at once.
    [[nodiscard]] const Transition* findTransition(const Part& part, Transition::Property property) const noexcept {
        const std::uint8_t place = part.transitions[static_cast<std::size_t>(property)];
        return place != 0 ? &transitions[place - 1U] : nullptr;
    }

    // How a style property of the kind moves in a part when the style changes to this one, by its place among the style properties of the kind, or null when it changes at once.
    [[nodiscard]] const Transition* findPropertyTransition(const Part& part, std::size_t styleProperty) const noexcept {
        const std::uint8_t place = styleProperty < part.propertyTransitions.size() ? part.propertyTransitions[styleProperty] : 0U;
        return place != 0 ? &transitions[place - 1U] : nullptr;
    }

    // Whether any property of the node or of a part moves when the style changes to this one.
    [[nodiscard]] bool hasTransitions() const noexcept {
        return !transitions.empty();
    }

    // Gives a property of a part a transition, which the parts that move alike share.
    void setTransition(Part& part, Transition::Property property, const Transition& transition);
    void setPropertyTransition(Part& part, std::size_t styleProperty, const Transition& transition);
    void clearTransitions() noexcept {
        transitions.clear();
    }

    // The theme roles the node and every node inside it read their text from, which hold the text values of the node, or null when the node sets none.
    [[nodiscard]] const std::shared_ptr<const Style>& getTextRoles() const noexcept {
        return textRoles;
    }
    void setTextRoles(std::shared_ptr<const Style> value) noexcept {
        textRoles = std::move(value);
    }

  private:
    [[nodiscard]] std::uint8_t addTransition(const Transition& transition);

    std::vector<Part> parts;
    std::vector<Transition> transitions;
    std::shared_ptr<const Style> textRoles;
};

} // namespace haylen::ui
