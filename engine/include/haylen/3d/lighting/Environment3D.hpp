#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// The surroundings of a 3D world, which a world or a camera takes: the sky that lies around everything, the ambient light that the sky gives every surface, the reflection of the sky in the surfaces, and the background that a view shows behind its surfaces. The sky is one color, a panorama, a cube, a gradient of three colors, the sky of an atmosphere that the sun and the moon of the world light, what a shader of the app draws, a studio of soft area lights for products, or a cube of one color for each face to tell the directions apart. The renderer bakes the sky of an environment into a cube, its reflection filtered by roughness and its ambient light as spherical harmonics, once for each change of its sky or its ambient light, so an unchanged environment costs nothing and a change of its rotation, the intensity of its ambient light or its reflection, its background or the intensity of an atmosphere costs no bake. Environments are values that share their state, so a change through one copy reaches every world and camera that holds it.
class Environment3D final {
  public:
    // Where the sky comes from: one color, a panorama around the whole sphere in a flat texture, a cube texture, six flat textures of the faces of a cube as a camera at its middle sees them, such as the faces that a capture of the scene draws, a gradient of three colors, an atmosphere whose air scatters the light of the sun and the moon, a shader of an app or a plugin, a studio of soft area lights around a turntable, or a cube of one color for each face in the order of the faces of a cube.
    enum class Sky : std::uint8_t {
        Color,
        Panorama,
        Cube,
        Faces,
        Gradient,
        Atmosphere,
        Shader,
        Studio,
        Debug,
    };

    // Where the ambient light comes from: the sky itself, through its spherical harmonics, one color from every side, a gradient from the ambient color above to the ground color below, or the nine spherical harmonics of the ambient harmonics, such as the light of a room that a runtime of augmented reality estimates.
    enum class Ambient : std::uint8_t {
        Sky,
        Color,
        Hemisphere,
        Harmonics,
    };

    // A sky of three colors in sRGB, those of the zenith, the horizon and the ground, which blend by the height of each direction. The sun and the moon of the world show in front of it with a glow around them, and its colors stay as they are wherever those stand.
    struct Gradient {
        math::Color zenithColor = math::Color::fromHex(0x3A6FB4FF);
        math::Color horizonColor = math::Color::fromHex(0xC9DCEBFF);
        math::Color groundColor = math::Color::fromHex(0x5A5148FF);

        friend bool operator==(const Gradient&, const Gradient&) = default;
    };

    // The air around a planet, which takes its light from the directional lights that the world shows as its sun and its moon, so the sky has no light of its own. The gas of the air scatters blue light the most, the haze of dust and drops glows around the sun, and the ozone high above keeps the zenith blue once the sun is low. Each has a factor of its amount, 1 for clear air on the Earth and 0 for none. The scattering and the absorption are the shares of linear red, green and blue that a meter takes at the sea level, or for the ozone where it is densest, and the heights are the meters over which gas and haze thin out to a share of 1 / e. Every length is in meters.
    struct Atmosphere {
        float airDensity = 1.0F;
        float hazeDensity = 1.0F;
        float ozoneDensity = 1.0F;
        math::Vec3 airScattering{5.802e-6F, 13.558e-6F, 33.1e-6F};
        float airHeight = 8000.0F;
        math::Vec3 hazeScattering{3.996e-6F, 3.996e-6F, 3.996e-6F};
        math::Vec3 hazeAbsorption{0.444e-6F, 0.444e-6F, 0.444e-6F};
        float hazeHeight = 1200.0F;

        // How much the haze throws the light on along its way, from 0 for every side alike toward 1 for a tight glow around the sun.
        float hazeAnisotropy = 0.8F;
        math::Vec3 ozoneAbsorption{0.650e-6F, 1.881e-6F, 0.085e-6F};

        // The color of the ground of the planet in sRGB, which shows under the horizon and gives light back to the air.
        math::Color groundColor = math::Color::fromHex(0x959595FF);
        float planetRadius = 6360000.0F;

        // The height above the sea level at which the air ends.
        float thickness = 100000.0F;

        // The height of the sea level along the up axis of the world, before its origin moved.
        double seaLevel = 0.0;

        // Whether the air takes light from the sun and the moon on their way to the surfaces of the world, so a low sun shines red and a sun under the horizon not at all.
        bool dimsLights = true;

        // Whether the sun of the world lights the moon from its side, so the moon shows its phase and gives the light of that phase. The light of the moon in the world is then the light of a full moon.
        bool moonPhases = true;

        // Whether the air between the eye and the surfaces of the world lies over them, so far hills turn pale and blue.
        bool aerialPerspective = true;

        friend bool operator==(const Atmosphere&, const Atmosphere&) = default;
    };

    // A layer of clouds of the sky of an atmosphere, a shell around the planet whose clouds the sun and the moon light through the air: the share of the sky that it covers from 0 to 1, how thick its clouds are as the optical depth of their thickest part, its height over the sea level and the width of one of its clouds, both in meters, the wind along the x and the z axis of the world in meters per second, which moves the clouds as the time of the world runs, the color that the clouds take on, and how much of the shadow of the clouds falls on the world under them, from 0 for none to 1. The first layer casts its shadow with the shape of its clouds, and the second one dims the light of the sun and the moon evenly.
    struct CloudLayer {
        float coverage = 0.45F;
        float density = 8.0F;
        float height = 2000.0F;
        float size = 2000.0F;
        math::Vec2 wind{};
        math::Color color = math::Color::white();
        float shadow = 1.0F;

        // The meters that the clouds rise from the height of the layer, or 0 for a flat layer, and how much the edges of clouds with a body fray, from 0 to 1. One layer of an environment has a body.
        float thickness = 0.0F;
        float erosion = 0.5F;

        friend bool operator==(const CloudLayer&, const CloudLayer&) = default;

        // Whether the layer has any cloud to show.
        [[nodiscard]] bool isVisible() const noexcept {
            return coverage > 0.0F && density > 0.0F;
        }

        // Whether the clouds of the layer have a body, which a view marches through.
        [[nodiscard]] bool isVolume() const noexcept {
            return thickness > 0.0F;
        }
    };

    static constexpr std::size_t kMaxCloudLayers = 2;

    // The ground that the lower half of a sky lies on, so objects stand in the place that a panorama shows: a flat disc around a point of the world, as far as the radius, under a dome of that radius that takes the rest of the sky. The picture lies there as it was seen from the height over the middle, so a camera at that place sees it as it is, and one that moves sees the ground pass under it. The middle counts from the start of the world, before its origin moved.
    struct Ground {
        math::DVec3 center{};
        float radius = 50.0F;
        float height = 1.6F;

        friend bool operator==(const Ground&, const Ground&) = default;
    };

    // What a view whose camera clears to the environment shows behind its surfaces: the sky itself, blurred from 0, sharp, to 1, as blurred as the roughest reflection, with an intensity and a rotation of its own after the rotation of the sky, so a blurred background keeps a product apart from a sharp sky, and the ground that the sky lies on, or none for a sky that is far away on every side.
    struct Background {
        float blur = 0.0F;
        float intensity = 1.0F;
        math::Quat rotation = math::Quat::identity();
        std::optional<Ground> ground{};

        friend bool operator==(const Background&, const Background&) = default;
    };

    // The options of an environment. The color, the texture, the faces, the gradient, the atmosphere and the shader with its values are the sources of the skies that read them, and the intensity scales the light of every source, in the units the exposure of a view takes, nits under a physical camera. The sky of an atmosphere stands still in its world, so its rotation turns its stars alone. The star intensity is the light of its brightest stars in the units of the sky, or 0 for a sky without stars, and the layers of clouds hide the stars, the sun and the moon behind them. The shader of a sky comes from a source that includes `haylen/3d/sky3d.glsl` and gives each direction its light, and the light interval is the shortest time in seconds of the world after which the environment takes the light of a shader that moves with the time again, or 0 for light that stands still until a value of the shader changes. The faces of a sky of faces, in the order +X, -X, +Y, -Y, +Z and -Z, are square flat textures of one size, each the view of a camera at the middle of the cube that looks along the axis of its face with a field of view of 90 degrees and its up along +Y for the faces of x and z, along -Z for +Y and along +Z for -Y. The rotation, a quaternion of length one, turns the sky as the views read it, so a direction of the sky without its rotation lies along the rotated direction in the world, and turns its ambient light and its reflections with it. The ambient color and the ground color are sRGB, the ambient harmonics are the nine spherical harmonics of the radiance of the ambient light in linear light, in the order of their bands and the units of the sky, and the ambient intensity and the reflection intensity scale the light that the sky gives the surfaces, apart from the background. The resolution is the side in pixels of the faces of the cube that the sky bakes into, a power of 2 from 16 to 2048.
    struct Options {
        Sky sky = Sky::Color;
        math::Color color = math::Color::fromHex(0x8C9AA8FF);
        graphics::Texture texture{};
        std::array<graphics::Texture, 6> faces{};
        Gradient gradient{};
        Atmosphere atmosphere{};
        std::array<std::optional<CloudLayer>, kMaxCloudLayers> clouds{};
        graphics::Shader shader{};
        graphics::ShaderValues values{};
        float lightInterval = 0.0F;
        float starIntensity = 1.0F;
        float intensity = 1.0F;
        math::Quat rotation = math::Quat::identity();
        Ambient ambient = Ambient::Sky;
        math::Color ambientColor = math::Color::white();
        math::Color groundColor = math::Color::black();
        std::array<math::Vec3, 9> ambientHarmonics{};
        float ambientIntensity = 1.0F;
        float reflectionIntensity = 1.0F;
        Background background{};
        int resolution = 256;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` with a sentence for options that `setOptions` refuses.
    [[nodiscard]] static Environment3D create(const Options& options);

    // Takes new options, which the next frame bakes, while options that it already holds change nothing. Throws `std::invalid_argument` for a panorama without a flat texture, a cube without a cube texture, a sky of faces without six square flat textures of one size, a texture in another color space than linear or sRGB, a color that is not finite, an intensity, a star intensity or a blur that is not a finite number in its range, a rotation that is no quaternion of length one, an atmosphere or a layer of clouds with numbers outside their ranges, a layer of clouds over another sky than an atmosphere, a sky of a shader without a shader for skies, values that do not fit it, a light interval that is not a finite number of at least 0, ambient harmonics that are not finite, or a resolution that is no power of 2 from 16 to 2048, with a sentence that names the option.
    void setOptions(const Options& value);
    [[nodiscard]] const Options& getOptions() const noexcept;

    // Sets a uniform or a texture of the shader of the sky by its name, as `graphics::ShaderValues` does. The background shows it in the next frame and the light of the environment follows it, while a value that it already holds changes nothing. Throws `std::invalid_argument` for an environment without a shader and what `graphics::ShaderValues` throws.
    void set(std::string_view name, std::span<const float> values);
    void set(std::string_view name, math::Color value);
    void setTexture(std::string_view name, graphics::Texture texture);

    // The shader of the sky. Throws `std::invalid_argument` for an environment without one.
    [[nodiscard]] const graphics::Shader& requireShader() const;

    // A number that no other environment of the process takes, and the version, which grows with every change of the options.
    [[nodiscard]] std::uint32_t getId() const noexcept;
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    // The sides in pixels of the faces of the cube of the sky that an environment takes.
    static constexpr int kMinResolution = 16;
    static constexpr int kMaxResolution = 2048;

    // The smallest planet and the thinnest air that an atmosphere takes, in meters.
    static constexpr float kMinPlanetRadius = 1000.0F;
    static constexpr float kMinThickness = 100.0F;

    // The strongest pull of the haze of an atmosphere along the way of the light, or against it below 0.
    static constexpr float kMaxAnisotropy = 0.95F;

    // How far the length of a rotation may stray from one.
    static constexpr float kRotationTolerance = 1e-3F;

    // The first binding of the uniform blocks that a sky shader declares of its own.
    static constexpr int kFirstShaderBlock = 2;

    // The color of the debug sky for each face, in the order +X, -X, +Y, -Y, +Z and -Z.
    static constexpr std::array<std::uint32_t, 6> kDebugColors{0xE05A4FFF, 0x5AB8C9FF, 0x7CC35BFF, 0xB25BC9FF, 0x5B78E0FF, 0xE0C25AFF};

    [[nodiscard]] bool operator==(const Environment3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

    explicit Environment3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void check(const Options& options);
    [[nodiscard]] static bool isFinite(const math::Color& color) noexcept;
    static void checkColors(const Options& options);
    static void checkAtmosphere(const Atmosphere& atmosphere);
    static void checkClouds(const Options& options);
    static void checkGround(const Options& options);
    static void checkFaces(const std::array<graphics::Texture, 6>& faces);
    static void checkShader(const Options& options);

    std::shared_ptr<State> state;
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::Environment3D::Sky> : EnumTable<haylen::lighting3d::Environment3D::Sky> {
    static constexpr std::array<Entry, 9> kNames{{{"color", Value::Color}, {"panorama", Value::Panorama}, {"cube", Value::Cube}, {"faces", Value::Faces}, {"gradient", Value::Gradient}, {"atmosphere", Value::Atmosphere}, {"shader", Value::Shader}, {"studio", Value::Studio}, {"debug", Value::Debug}}};
};

template <> struct EnumNames<haylen::lighting3d::Environment3D::Ambient> : EnumTable<haylen::lighting3d::Environment3D::Ambient> {
    static constexpr std::array<Entry, 4> kNames{{{"sky", Value::Sky}, {"color", Value::Color}, {"hemisphere", Value::Hemisphere}, {"harmonics", Value::Harmonics}}};
};

} // namespace haylen::core
