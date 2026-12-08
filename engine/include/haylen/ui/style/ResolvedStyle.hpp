#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/style/Corners.hpp"

namespace haylen::ui {

// The look of a node and of each of its parts for one set of states and conditions, resolved from every layer of its style into plain values, so painting reads members and never a table. The node comes first and its parts follow in the order its kind names them.
class ResolvedStyle final {
  public:
    struct Part {
        // The box with its background color and gradient, border, corner shapes, shadows and outline, whose corners take their radii from `radius` once the size of the box is known.
        graphics2d::Box2D box;
        Corners radius;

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

        // Whether the box paints anything.
        [[nodiscard]] bool isPainted() const noexcept;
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

    // Whether any property of the node or of a part moves when the style changes to this one.
    [[nodiscard]] bool hasTransitions() const noexcept {
        return !transitions.empty();
    }

    // Gives a property of a part a transition, which the parts that move alike share.
    void setTransition(Part& part, Transition::Property property, const Transition& transition);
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
    std::vector<Part> parts;
    std::vector<Transition> transitions;
    std::shared_ptr<const Style> textRoles;
};

} // namespace haylen::ui
