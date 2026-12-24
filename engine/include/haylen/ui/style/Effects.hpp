#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Style.hpp"
#include "haylen/ui/style/Paint.hpp"

namespace haylen::ui {

// What changes the look of a node and every node inside it together: the opacity from 0 to 1 and the tint, a color or a theme color role that multiplies their colors, the transform, a move in UI units and a scale around the center of the node, which changes only how they look and never where the layout places them or where they take the pointer, the filter, the backdrop behind the box of the node, the blend mode that mixes the node with what lies below it, the mask and the clip.
struct Effects {
    // One function of a filter, with the color of a drop shadow as a color or a theme color role, and the picture of the package that holds the map of its blur when the kind of the map is an image.
    struct FilterFunction {
        graphics2d::Filter2D::Function function;
        std::optional<Style::Color> shadowColor{};
        std::string blurImage{};

        friend bool operator==(const FilterFunction&, const FilterFunction&) = default;
    };

    // What the backdrop shows behind the box of the node: glass, with the tint of the glass as a color or a theme color role, or what lies behind graded and blurred by the functions of a filter. The map of the blur of the glass takes its picture of the package from `blurImage`.
    struct Backdrop {
        std::optional<graphics2d::Glass2D> glass{};
        std::optional<Style::Color> tint{};
        std::vector<FilterFunction> filter{};
        std::string blurImage{};

        friend bool operator==(const Backdrop&, const Backdrop&) = default;
    };

    // A mask over the box of the node: a gradient, or a picture of the package stretched over the box, whose alpha shows the node inside it, or outside it.
    struct Mask {
        std::optional<Paint::Gradient> gradient;
        std::string image;
        graphics2d::Renderer2D::MaskMode mode = graphics2d::Renderer2D::MaskMode::Inside;

        friend bool operator==(const Mask&, const Mask&) = default;
    };

    // What the node and every node inside it draw within: anywhere, the box of the node, or the box with the radii and shapes of its corners.
    enum class Clip : std::uint8_t {
        None,
        Bounds,
        Shape,
    };

    std::optional<float> opacity;
    std::optional<Style::Color> tint;
    std::optional<math::Vec2> translate;
    std::optional<math::Vec2> scale;
    std::optional<std::vector<FilterFunction>> filter;
    std::optional<Backdrop> backdrop;
    std::optional<graphics::BlendMode::Type> blendMode;
    std::optional<Mask> mask;
    std::optional<Clip> clip;

    // Sets every value that the other effects set.
    void apply(const Effects& over) {
        if (over.opacity) {
            opacity = over.opacity;
        }

        if (over.tint) {
            tint = over.tint;
        }

        if (over.translate) {
            translate = over.translate;
        }

        if (over.scale) {
            scale = over.scale;
        }

        if (over.filter) {
            filter = over.filter;
        }

        if (over.backdrop) {
            backdrop = over.backdrop;
        }

        if (over.blendMode) {
            blendMode = over.blendMode;
        }

        if (over.mask) {
            mask = over.mask;
        }

        if (over.clip) {
            clip = over.clip;
        }
    }
    [[nodiscard]] bool isEmpty() const noexcept {
        return !opacity && !tint && !translate && !scale && !filter && !backdrop && !blendMode && !mask && !clip;
    }

    static void describe(core::TypeBuilder<Effects>& type) {
        type.name("Effects");
        type.field<&Effects::opacity>("opacity", {.flags = {.inspect = true}});
    }

    friend bool operator==(const Effects&, const Effects&) = default;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::Effects::Clip> : EnumTable<haylen::ui::Effects::Clip> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"bounds", Value::Bounds}, {"shape", Value::Shape}}};
};

} // namespace haylen::core
