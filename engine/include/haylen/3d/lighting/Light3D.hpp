#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <limits>
#include <optional>

#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// A light in physical units, whatever the exposure of the cameras, which casts shadows when it asks: in the standard unit of its type, the intensity of a directional, ambient or hemisphere light is the illuminance it gives a surface that faces it, in lux, that of a point or spot light its luminous intensity, in candela, which fades with the square of the distance and reaches 0 at its range, in meters, and that of a rectangle or disk light the luminance of every point of its lit side, in nits, a rectangle of its size in meters around its position, or the ellipse that touches the sides of that rectangle, that faces its direction, with its width along its width axis, whose light reaches 0 at its range from its position. A rectangle or disk light casts no shadows. A light with a position also takes its intensity in lumens, the light that it sends out in all. An intensity below 0 takes light away from the surfaces that it reaches, which never go darker than black. The direction is where the light travels, and the cone of a spot light runs from its inner angle, where it starts to fade, to its outer angle, where it ends, both measured from its direction in radians. The colors are sRGB, the temperature tints the color as a glowing body of that many kelvin beside the white of 6500 kelvin, at the same luminance, and the ground color lights only the side of a hemisphere light that faces away from the sky. A directional, spot or point light casts the shadows of the instances that cast shadows by its shadow method, through stencil volumes, flattened onto its shadow plane, whose front side faces the light, or through shadow maps: a directional light through cascades of shadow maps that cover the view up to the shadow distance in meters, a spot light through one shadow map of its cone, which then stays below a right angle, and a point light through six shadow maps, the faces of a cube around it. The biases move each point toward the light, in texels of the shadow map, and along the normal of its surface, as a share of the reach of the filter of the shadows that grows as the surface turns away from the light, so a surface never shadows itself. The shadow filter softens the edges of the shadows: the percentage-closer filters widen them away from where a caster meets a surface by the source of the light, a sphere of `sourceRadius` meters around a spot or point light or a disk that covers `sourceAngle` radians of the sky for a directional light, which casts hard shadows at a size of 0 and widens the highlights of smooth surfaces by the same size, and the variance filters blur the moments of the depth over `shadowBlur` texels. The shadow intensity says how much light its shadows hold back, from 0, which casts none, to 1, which holds back all the light that a caster blocks, so a softer value lets some of the light through, as the light of a cloudy sky or the fill of a stage does. A directional, spot or point light that asks for contact shadows takes the short shadows that the effect `contactShadows` of a view finds where surfaces meet, for the first three such lights of the view. A directional, spot or point light that asks for a lens flare shows the flare that the effect `lensFlares` of a view draws, and one that asks for light shafts casts the shafts that the effect `lightShafts` of a view draws. A point light with a profile shines by it, its intensity the one of the brightest direction of the profile, which every other direction takes its share of, with the vertical angles of the profile measured from its direction and its horizontal angles from its width axis toward the cross product of its direction and its width axis. A light lights the instances that share a layer with it, while the shadows it casts come from every instance that casts them. The specular share scales the highlights it gives without its diffuse light, and the fog intensity the light that a volumetric fog scatters of it, without what it gives the surfaces. A light with a position fades over the last `fadeDistance` meters before its center lies `maxDistance` meters from the camera and lights nothing past them. The cookie of a directional, point or spot light shapes and colors its light as a slide does.
struct Light3D {
    // A directional light shines from far away along its direction, as the sun does. A point light shines from its position into every direction, and a spot light into a cone around its direction. An ambient light lights every surface alike from every side, and a hemisphere light lights the surfaces that face against its direction with its color and those that face along it with its ground color, as the sky and the ground do. A rectangle or disk light shines from every point of one side of a flat area.
    enum class Type : std::uint8_t {
        Directional,
        Point,
        Spot,
        Ambient,
        Hemisphere,
        Rectangle,
        Disk,
    };

    // The unit of the intensity of a light: the standard unit of its type, lux, candela or nits, or the lumens that a light with a position sends out in all, which a spot light spreads over its cone, a rectangle or disk light over the half of space it faces, and a light with a profile by the shares of its profile.
    enum class IntensityUnit : std::uint8_t {
        Standard,
        Lumens,
    };

    // How a light that casts shadows softens their edges. The percentage-closer filter keeps an edge about 1.4 texels wide where an object meets the ground and blends the comparisons of the depths around a point into a penumbra of up to a few texels as the size of the source of the light and the distance from what casts the shadow to what takes it widen it. The percentage-closer soft shadows keep widening that penumbra past a few texels, as wide as the source of the light casts it. The variance and exponential variance filters keep the moments of the depth in an image of their own, blurred, which the GPU filters like any texture, for broad soft edges at the cost of one lookup.
    enum class ShadowFilter : std::uint8_t {
        Pcf,
        Pcss,
        Vsm,
        Evsm,
    };

    // How a light casts its shadows. Shadow maps hold the depth of the casters as the light sees them and fall on every surface, soft by their filter. Stencil volumes extrude the silhouettes of the casters away from the light, through the meshes that keep a shadow volume, into hard shadows exact to the pixel on every surface, out to the range of a spot or point light or the shadow distance of a directional one. Planar shadows flatten the casters onto the shadow plane, into hard shadows that fall only on the surfaces that lie on that plane, such as a floor, the cheapest of the three. Volumes and planar shadows hold back the direct light of the light through a channel of the occlusion image of the view, which they share with contact shadows, so a view gives them to its first three lights that take such a channel.
    enum class ShadowMethod : std::uint8_t {
        Map,
        Volume,
        Planar,
    };

    // The body that a directional light shows as in the sky of an environment of a gradient, an atmosphere or a shader: the sun, the moon or none. With `Auto` the brightest directional light is the sun of the world unless a light names itself the sun, by the light that the app gave it. A disk as wide as the source angle of the light shows there, and the light of the body is the light of the sky.
    enum class SkyBody : std::uint8_t {
        Auto,
        Sun,
        Moon,
        None,
    };

    // The channel of the shadow mask of a material that holds the baked shadows of the light, or none for a light without them.
    enum class ShadowMask : std::uint8_t {
        None,
        Red,
        Green,
        Blue,
        Alpha,
    };

    // The most cascades of the shadows of a directional light.
    static constexpr int kMaxShadowCascades = 4;

    // The texels on a side of a shadow map, a power of 2 between these.
    static constexpr int kMinShadowMapSize = 256;
    static constexpr int kMaxShadowMapSize = 2048;

    // The widest blur of the moments of the shadows of a light, in texels, and the widest angle that the source of a directional light covers, in radians.
    static constexpr float kMaxShadowBlur = 8.0F;
    static constexpr float kMaxSourceAngle = 0.5F;

    // The strongest cut of the light that leaks through the shadows of the variance filters.
    static constexpr float kMaxShadowLeakReduction = 3.0F;

    // The coolest and the warmest temperature of a glowing body that a light takes, in kelvin, and the temperature of the white that leaves its color as it is.
    static constexpr float kMinTemperature = 1000.0F;
    static constexpr float kMaxTemperature = 40000.0F;
    static constexpr float kWhiteTemperature = 6500.0F;
    static constexpr float kMaxFogIntensity = 100.0F;

    Type type = Type::Directional;
    math::Color color = math::Color::white();
    math::Color groundColor = math::Color::black();
    float temperature = kWhiteTemperature;
    float intensity = 1.0F;
    IntensityUnit intensityUnit = IntensityUnit::Standard;
    float specular = 1.0F;
    float fogIntensity = 1.0F;
    std::uint32_t layers = std::numeric_limits<std::uint32_t>::max();
    math::Vec3 position{};
    math::Vec3 direction{0.0F, -1.0F, 0.0F};
    float range = 10.0F;
    float maxDistance = std::numeric_limits<float>::infinity();
    float fadeDistance = 1.0F;
    float innerConeAngle = 0.0F;
    float outerConeAngle = math::Math::kPi / 4.0F;
    bool castsShadows = false;
    ShadowMethod shadowMethod = ShadowMethod::Map;
    math::Plane3D shadowPlane{};

    // The texels on a side of the shadow maps, each cascade of a directional light, the most that the map of a spot light takes and twice the most that a face of a point light takes, or none for the value that the quality of the renderer gives.
    std::optional<int> shadowMapSize{};

    // The cascades of the shadow maps of a directional light, from 1 to `kMaxShadowCascades`, and how far from the camera its shadows reach in meters, each none for the value that the quality of the renderer gives.
    std::optional<int> shadowCascades{};
    std::optional<float> shadowDistance{};

    // How the cascades of a directional light share its shadow distance, from 0 for parts of the same length to 1 for parts that each grow by the same factor, the last share of each cascade that blends into the next one, and the last share of the shadow distance over which the shadows fade out, each from 0 to 1.
    float shadowCascadeSplit = 0.75F;
    float shadowCascadeBlend = 0.1F;
    float shadowDistanceFade = 0.1F;
    float shadowBias = 1.0F;
    float shadowNormalBias = 1.0F;

    // How the edges of the shadows soften, or none for the filter that the quality of the renderer gives.
    std::optional<ShadowFilter> shadowFilter{};
    float sourceRadius = 0.05F;
    float sourceAngle = 0.0093F;
    SkyBody skyBody = SkyBody::Auto;
    float shadowBlur = 2.0F;

    // How strongly the variance filters cut the thin light that leaks into a shadow where casters lie behind one another, from 0, which leaves it, to `kMaxShadowLeakReduction`, which also darkens the soft edges.
    float shadowLeakReduction = 1.0F;
    float shadowIntensity = 1.0F;

    // The shadow mask that `haylen app bake lightmaps` gives a mixed light, which lights each frame while the shadows that the still surfaces cast on each other come from their materials: past the end of its shadow maps, and everywhere for a light without them. Lights that reach the same surface take channels of their own.
    ShadowMask shadowMask = ShadowMask::None;
    bool contactShadows = false;
    bool lensFlare = false;
    bool lightShafts = false;
    math::Vec2 size{1.0F, 1.0F};
    math::Vec3 widthAxis{1.0F, 0.0F, 0.0F};
    std::optional<LightProfile3D> profile{};

    // The picture that a directional, point or spot light shines through, whose colors multiply its light, as seen from the light with its right side along the width axis. It covers the cone of a spot light, wraps around a point light with its bottom along the direction, and repeats across a directional light in tiles of the size, one of them around the position.
    graphics::Texture cookie{};
    bool visible = true;

    // A light as a world keeps it, with its direction at a length of 1, or a `std::invalid_argument` whose sentence says what no light takes.
    [[nodiscard]] static Light3D check(const Light3D& value);

    // Whether a shadow map takes the count of texels on a side: a power of 2 from `kMinShadowMapSize` to `kMaxShadowMapSize`.
    [[nodiscard]] static constexpr bool isShadowMapSize(int size) noexcept {
        return size >= kMinShadowMapSize && size <= kMaxShadowMapSize && std::has_single_bit(static_cast<unsigned>(size));
    }

    // Whether the light shines from a place of the world out to its range, as point, spot, rectangle and disk lights do.
    [[nodiscard]] bool isPositional() const noexcept;

    // Whether the light shines from a flat area, as rectangle and disk lights do.
    [[nodiscard]] bool isArea() const noexcept;

    // Whether the type of the light casts shadows, as directional, point and spot lights do.
    [[nodiscard]] bool canCastShadows() const noexcept;

    // The lit area of a rectangle or disk light in square meters.
    [[nodiscard]] float getArea() const noexcept;

    // The intensity in the standard unit of the type of the light, whatever the unit it is given in.
    [[nodiscard]] float getStandardIntensity() const noexcept;

    // The share of its light that a light with a position keeps at a distance in meters from the camera, by its largest distance and its fade.
    [[nodiscard]] float getDistanceShare(float distance) const noexcept;

    // The color in linear light with the tint of the temperature, which the intensity scales.
    [[nodiscard]] math::Color getLinearColor() const noexcept;

    friend bool operator==(const Light3D&, const Light3D&) = default;

  private:
    // The factors of linear red, green and blue that take white to the color of a glowing body of the temperature, at a luminance of 1.
    [[nodiscard]] static math::Vec3 getTemperatureTint(float kelvin) noexcept;
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::Light3D::ShadowMethod> : EnumTable<haylen::lighting3d::Light3D::ShadowMethod> {
    static constexpr std::array<Entry, 3> kNames{{{"map", Value::Map}, {"volume", Value::Volume}, {"planar", Value::Planar}}};
};

template <> struct EnumNames<haylen::lighting3d::Light3D::ShadowFilter> : EnumTable<haylen::lighting3d::Light3D::ShadowFilter> {
    static constexpr std::array<Entry, 4> kNames{{{"pcf", Value::Pcf}, {"pcss", Value::Pcss}, {"vsm", Value::Vsm}, {"evsm", Value::Evsm}}};
};

template <> struct EnumNames<haylen::lighting3d::Light3D::Type> : EnumTable<haylen::lighting3d::Light3D::Type> {
    static constexpr std::array<Entry, 7> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}, {"ambient", Value::Ambient}, {"hemisphere", Value::Hemisphere}, {"rectangle", Value::Rectangle}, {"disk", Value::Disk}}};
};

template <> struct EnumNames<haylen::lighting3d::Light3D::SkyBody> : EnumTable<haylen::lighting3d::Light3D::SkyBody> {
    static constexpr std::array<Entry, 4> kNames{{{"auto", Value::Auto}, {"sun", Value::Sun}, {"moon", Value::Moon}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::lighting3d::Light3D::ShadowMask> : EnumTable<haylen::lighting3d::Light3D::ShadowMask> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"red", Value::Red}, {"green", Value::Green}, {"blue", Value::Blue}, {"alpha", Value::Alpha}}};
};

template <> struct EnumNames<haylen::lighting3d::Light3D::IntensityUnit> : EnumTable<haylen::lighting3d::Light3D::IntensityUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"standard", Value::Standard}, {"lumens", Value::Lumens}}};
};

} // namespace haylen::core
