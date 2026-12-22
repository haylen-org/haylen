#pragma once

#include <array>
#include <cstdint>
#include <memory>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lighting3d {

// The surroundings of a 3D world, which a world or a camera takes: the sky that lies around everything, the ambient light that the sky gives every surface, the reflection of the sky in the surfaces, and the background that a view shows behind its surfaces. The sky is one color, a panorama, a cube, a procedural sky of a sun, a studio of soft area lights for products, or a cube of one color for each face to tell the directions apart. The renderer bakes the sky of an environment into a cube, its reflection filtered by roughness and its ambient light as spherical harmonics, once for each change of its sky or its ambient light, so an unchanged environment costs nothing and a change of its rotation, its intensities or its background costs no bake. Environments are values that share their state, so a change through one copy reaches every world and camera that holds it.
class Environment3D final {
  public:
    // Where the sky comes from: one color, a panorama around the whole sphere in a flat texture, a cube texture, six flat textures of the faces of a cube as a camera at its middle sees them, such as the faces that a capture of the scene draws, a procedural sky of a sun over a ground, a studio of soft area lights around a turntable, or a cube of one color for each face in the order of the faces of a cube.
    enum class Sky : std::uint8_t {
        Color,
        Panorama,
        Cube,
        Faces,
        Procedural,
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

    // A procedural sky: the direction the light of the sun travels, its angular radius in radians and its light, and the colors of the zenith, the horizon and the ground in sRGB, which blend by the height of each direction.
    struct ProceduralSky {
        math::Vec3 sunDirection{-0.3F, -0.6F, -0.74F};
        float sunRadius = 0.0047F;
        float sunIntensity = 64.0F;
        math::Color zenithColor = math::Color::fromHex(0x3A6FB4FF);
        math::Color horizonColor = math::Color::fromHex(0xC9DCEBFF);
        math::Color groundColor = math::Color::fromHex(0x5A5148FF);

        friend bool operator==(const ProceduralSky&, const ProceduralSky&) = default;
    };

    // What a view whose camera clears to the environment shows behind its surfaces: the sky itself, blurred from 0, sharp, to 1, as blurred as the roughest reflection, with an intensity and a rotation of its own after the rotation of the sky, so a blurred background keeps a product apart from a sharp sky.
    struct Background {
        float blur = 0.0F;
        float intensity = 1.0F;
        math::Quat rotation = math::Quat::identity();

        friend bool operator==(const Background&, const Background&) = default;
    };

    // The options of an environment. The color, the texture, the faces and the procedural sky are the sources of the skies that read them, and the intensity scales the light of every source, in the units the exposure of a view takes, nits under a physical camera. The faces of a sky of faces, in the order +X, -X, +Y, -Y, +Z and -Z, are square flat textures of one size, each the view of a camera at the middle of the cube that looks along the axis of its face with a field of view of 90 degrees and its up along +Y for the faces of x and z, along -Z for +Y and along +Z for -Y. The rotation, a quaternion of length one, turns the sky as the views read it, so a direction of the sky without its rotation lies along the rotated direction in the world, and turns its ambient light and its reflections with it. The ambient color and the ground color are sRGB, the ambient harmonics are the nine spherical harmonics of the radiance of the ambient light in linear light, in the order of their bands and the units of the sky, and the ambient intensity and the reflection intensity scale the light that the sky gives the surfaces, apart from the background. The resolution is the side in pixels of the faces of the cube that the sky bakes into, a power of 2 from 16 to 2048.
    struct Options {
        Sky sky = Sky::Color;
        math::Color color = math::Color::fromHex(0x8C9AA8FF);
        graphics::Texture texture{};
        std::array<graphics::Texture, 6> faces{};
        ProceduralSky procedural{};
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

    // Takes new options, which the next frame bakes. Throws `std::invalid_argument` for a panorama without a flat texture, a cube without a cube texture, a sky of faces without six square flat textures of one size, a texture in another color space than linear or sRGB, an intensity or a blur that is not a finite number in its range, a rotation that is no quaternion of length one, a sun direction without a length, ambient harmonics that are not finite, or a resolution that is no power of 2 from 16 to 2048, with a sentence that names the option.
    void setOptions(const Options& value);
    [[nodiscard]] const Options& getOptions() const noexcept;

    // A number that no other environment of the process takes, and the version, which grows with every change of the options.
    [[nodiscard]] std::uint32_t getId() const noexcept;
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    // The sides in pixels of the faces of the cube of the sky that an environment takes.
    static constexpr int kMinResolution = 16;
    static constexpr int kMaxResolution = 2048;

    // How far the length of a rotation may stray from one.
    static constexpr float kRotationTolerance = 1e-3F;

    // The color of the debug sky for each face, in the order +X, -X, +Y, -Y, +Z and -Z.
    static constexpr std::array<std::uint32_t, 6> kDebugColors{0xE05A4FFF, 0x5AB8C9FF, 0x7CC35BFF, 0xB25BC9FF, 0x5B78E0FF, 0xE0C25AFF};

    [[nodiscard]] bool operator==(const Environment3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

    explicit Environment3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void check(const Options& options);
    static void checkFaces(const std::array<graphics::Texture, 6>& faces);

    std::shared_ptr<State> state;
};

} // namespace haylen::lighting3d

namespace haylen::core {

template <> struct EnumNames<haylen::lighting3d::Environment3D::Sky> : EnumTable<haylen::lighting3d::Environment3D::Sky> {
    static constexpr std::array<Entry, 7> kNames{{{"color", Value::Color}, {"panorama", Value::Panorama}, {"cube", Value::Cube}, {"faces", Value::Faces}, {"procedural", Value::Procedural}, {"studio", Value::Studio}, {"debug", Value::Debug}}};
};

template <> struct EnumNames<haylen::lighting3d::Environment3D::Ambient> : EnumTable<haylen::lighting3d::Environment3D::Ambient> {
    static constexpr std::array<Entry, 4> kNames{{{"sky", Value::Sky}, {"color", Value::Color}, {"hemisphere", Value::Hemisphere}, {"harmonics", Value::Harmonics}}};
};

} // namespace haylen::core
