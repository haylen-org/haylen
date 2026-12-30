#pragma once

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lighting2d {

// A light of a lit canvas. Point lights shine around their position up to their radius through their texture, the engine's radial falloff when it has none, spot lights shine the same way inside a cone, and directional lights cover the whole canvas from their direction. Draws take the light when their light mask shares a bit with its item mask and their layer lies in its layer range, and occluders whose mask shares a bit with its shadow mask cast its shadows.
struct Light2D {
    enum class Type : std::uint8_t {
        Point,
        Spot,
        Directional,
    };

    // Added lights brighten the light map, subtracted lights darken it, mixed lights replace it by their strength, and maximum lights keep the brighter of each channel, so overlapping lights never light a spot more than the brightest of them.
    enum class Blend : std::uint8_t {
        Add,
        Subtract,
        Mix,
        Max,
    };

    // The edge of a shadow fades over a window of 1, 5 or 13 texels of the shadow map, widened by the smoothness, and never over less than a pixel.
    enum class ShadowFilter : std::uint8_t {
        None,
        Pcf5,
        Pcf13,
    };

    // Lit canvases tell layers apart from the lowest to the highest of these, and count layers beyond them as the nearest one.
    static constexpr int kLowestLayer = -128;
    static constexpr int kHighestLayer = 127;

    // Spot cones whose inner and outer angles match still fade over this difference of cosines, which keeps their edge defined.
    static constexpr float kConeEdge = 0.0001F;

    Type type = Type::Point;
    math::Vec2 position{};
    float radius = 160.0F;
    math::Color color = math::Color::white();

    // Multiplies the color like its alpha does, and values above 1 brighten the scene beyond its unlit colors where the light map is in floating point.
    float intensity = 1.0F;

    // Turns the texture of point lights and points spot and directional lights, where 0 points right and a quarter turn points down.
    float rotation = 0.0F;
    math::Vec2 scale{1.0F, 1.0F};
    graphics::Texture texture{};

    // The angles of the cone of spot lights from the direction they point in, half of what the cone spans, which shine fully inside the inner angle and fade out at the outer angle, as those of `lighting3d::Light3D`.
    float innerConeAngle = 0.25F;
    float outerConeAngle = 0.5F;

    // Height of the light above the canvas, which sets the angle light reaches normal-mapped draws at.
    float height = 0.0F;
    bool visible = true;
    Blend blend = Blend::Add;
    std::uint8_t itemMask = 1;
    int layerMin = std::numeric_limits<int>::min();
    int layerMax = std::numeric_limits<int>::max();

    bool castsShadows = false;
    ShadowFilter shadowFilter = ShadowFilter::None;

    // Light that shadowed pixels still receive, where the alpha sets how dark the shadow is.
    math::Color shadowColor = math::Color::black();

    // Widens the window of the shadow filter by this many times its width more.
    float shadowSmoothness = 0.0F;
    std::uint32_t shadowMask = 1;

    // The radial falloff of lights without a texture, 1 at the center and 0 at the radius, for a distance given as a fraction of the radius.
    [[nodiscard]] static float falloff(float distance) noexcept;

    // Which draws a query of the light map stands for, those with the light mask and the layer, and the occluders that cast shadows on its point.
    struct Query {
        std::span<const Occluder2D> occluders{};
        std::uint8_t lightMask = 1;
        int layer = 0;
    };

    // Returns the light map value at a point of the canvas plane that the ambient color and the lights leave, in order and without normal maps, as the light pass computes it. Textured lights count with the radial falloff, and the occluders of the query block the lights that cast shadows as `isShadowedAt` tells, which leaves the light of their shadow color. Throws `std::invalid_argument` when an occluder has too few points.
    [[nodiscard]] static math::Color illuminate(math::Color ambient, std::span<const Light2D> lights, math::Vec2 point, const Query& query = kDefaultQuery);

    // Throws `std::invalid_argument` when a value is out of its range, such as a number that is not finite, a negative intensity, a spot cone whose inner angle exceeds its outer angle or a layer range that is empty.
    void validate() const;

    // Tells whether the light reaches draws with the light mask and the layer.
    [[nodiscard]] bool affects(std::uint8_t lightMask, int layer) const noexcept;

    // Returns how strongly the light reaches a point, from 0 to 1, through the falloff and the cone of point and spot lights. Directional lights reach every point fully.
    [[nodiscard]] float getStrengthAt(math::Vec2 point) const noexcept;

    // Whether an occluder stands between the light and the point that it draws over.
    struct ApplyOptions {
        bool shadowed = false;
    };

    // Returns the light map value after the light draws over the value below at a point, with its blend mode, where a point in its shadow receives its shadow color by the alpha of that color, and a mixed light mixes in that much less.
    [[nodiscard]] math::Color apply(math::Color below, math::Vec2 point) const noexcept {
        return apply(below, point, ApplyOptions{});
    }
    [[nodiscard]] math::Color apply(math::Color below, math::Vec2 point, const ApplyOptions& options) const noexcept;

    // Tells whether an occluder whose mask shares a bit with the shadow mask stands between the light and a point, following the cull mode of each occluder the way the shadow map does. Lights without shadows never shadow a point. Throws `std::invalid_argument` when an occluder has too few points.
    [[nodiscard]] bool isShadowedAt(math::Vec2 point, std::span<const Occluder2D> occluders) const;

  private:
    static const Query kDefaultQuery;
};

} // namespace haylen::lighting2d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting2d::Light2D::Type> : EnumTable<haylen::lighting2d::Light2D::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"point", Value::Point}, {"spot", Value::Spot}, {"directional", Value::Directional}}};
};

template <> struct EnumNames<haylen::lighting2d::Light2D::Blend> : EnumTable<haylen::lighting2d::Light2D::Blend> {
    static constexpr std::array<Entry, 4> kNames{{{"add", Value::Add}, {"subtract", Value::Subtract}, {"mix", Value::Mix}, {"max", Value::Max}}};
};

template <> struct EnumNames<haylen::lighting2d::Light2D::ShadowFilter> : EnumTable<haylen::lighting2d::Light2D::ShadowFilter> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"pcf5", Value::Pcf5}, {"pcf13", Value::Pcf13}}};
};

} // namespace haylen::core
