#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Shared handle to how a surface of a mesh draws: its base color, multiplied by its base color texture and the colors of the vertices, how light reflects from it, the light it gives off, and how its alpha draws, which also picks the queue it draws in, unless it draws over everything in the overlay queue. Every handle sees the changes of the others from the next frame.
class Material3D final {
  public:
    // A lit surface reflects the lights of its world by the metallic and roughness model of glTF, and an unlit one shows its color as it is, whatever lights its world holds.
    enum class Model : std::uint8_t {
        Lit,
        Unlit,
    };

    // An opaque surface ignores its alpha, a masked one draws only where its alpha reaches the cutoff, as leaves and fences do, with the edges of its cut turned into the share of the samples of each pixel that it covers in a view with several samples, a hashed one draws each point where its alpha passes a threshold of noise that stays on the surface, so the share of the points it covers follows its alpha, as hair and fading leaves do, and a blended one draws over what lies behind it, sorted from back to front.
    enum class AlphaMode : std::uint8_t {
        Opaque,
        Mask,
        Hashed,
        Blend,
    };

    // Whether a surface writes its depth: by its alpha mode, where every surface does but a blended one, always, never, or for a blended surface first in a pass of depth of its own, so its color draws only on its nearest layer, as a solid object that fades does.
    enum class DepthWrite : std::uint8_t {
        Auto,
        Always,
        Never,
        Prepass,
    };

    // The metallic share runs from 0 for a dielectric, such as plastic, wood or skin, whose base color is the color it scatters, to 1 for a metal, whose base color tints its reflections. The roughness runs from 0 for a mirror to 1 for a matte surface. The textures follow glTF and the first texture coordinates of the mesh: the base color and emissive textures hold colors and the others hold linear values, the metallic and roughness texture scales the metallic share by its blue channel and the roughness by its green one, the normal texture tilts the normal of the surface in the space of its tangents, by its scale, the occlusion texture darkens the light that comes from every side by its red channel, as much as its strength says, and the emissive texture multiplies the emissive color. The emissive color is sRGB, and the surface gives off that color times its strength in candela per square meter, whatever lights it.
    struct Options {
        Model model = Model::Lit;
        math::Color baseColor = math::Color::white();
        graphics::Texture baseColorTexture{};
        float metallic = 0.0F;
        float roughness = 0.5F;
        graphics::Texture metallicRoughnessTexture{};
        graphics::Texture normalTexture{};
        float normalScale = 1.0F;
        graphics::Texture occlusionTexture{};
        float occlusionStrength = 1.0F;
        math::Color emissiveColor = math::Color::black();
        graphics::Texture emissiveTexture{};
        float emissiveStrength = 1.0F;
        AlphaMode alphaMode = AlphaMode::Opaque;
        float alphaCutoff = 0.5F;
        DepthWrite depthWrite = DepthWrite::Auto;

        // The light that passes through a lit surface, as glass, water and gems let it, by the transmission of glTF: the share of the light behind the surface that passes, from 0 to 1, which takes the place of the light that the surface scatters, tinted by its base color and bent by its index of refraction, which also sets how much a dielectric reflects, and the thickness in meters, along the scale of its instance, of the volume behind each point that the light crosses, 0 for a thin wall that bends nothing, inside which the light takes the attenuation color after the attenuation distance in meters. A transmissive surface draws after every opaque and masked surface and the sky, which it shows behind it, blurred by its roughness, and draws in the blended queue whatever its alpha mode.
        float transmission = 0.0F;
        float ior = 1.5F;
        float thickness = 0.0F;
        math::Color attenuationColor = math::Color::white();
        float attenuationDistance = std::numeric_limits<float>::infinity();

        // Whether the back faces draw too, which a surface seen from both sides, such as a leaf, needs. A blended surface of a view that sorts its blended surfaces draws its back faces before its front faces, so its far side shows through its near side.
        bool doubleSided = false;

        // Whether the surface draws in the overlay queue, after every other surface of its view, sorted from back to front and over whatever lies in front of it, as gizmos, markers and outlines that show through walls do. It still draws as its alpha mode says, and casts no shadow and takes no effect of the screen.
        bool overlay = false;
    };

    // Makes a material of the options. Throws `std::invalid_argument` for a cutoff, a metallic share, a roughness, an occlusion strength or a transmission outside 0 to 1, an index of refraction below 1, a thickness below 0, an attenuation distance that is not above 0, a transmission above 0 for an unlit surface or a masked or hashed one, a color, a normal scale or an emissive strength that is not finite, an emissive strength below 0, a texture that is not flat, or a metallic and roughness, normal or occlusion texture whose color space is not `Linear`.
    [[nodiscard]] static Material3D create(const Options& options);
    [[nodiscard]] static Material3D create();

    Material3D() = default;

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Changes the options, checked as `create` checks them.
    void setOptions(const Options& value);

    // A number that no other material of the process takes, which sorts the draws of one material together.
    [[nodiscard]] std::uint32_t getId() const noexcept;

    // Grows with every change of the options.
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    // Whether the material has a texture besides its base color texture, which a lit surface reads.
    [[nodiscard]] bool hasSurfaceTextures() const noexcept;

    [[nodiscard]] bool operator==(const Material3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

    explicit Material3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void check(const Options& options);
    static void checkTexture(const graphics::Texture& texture, std::string_view role);
    static void checkData(const graphics::Texture& texture, std::string_view role);
    [[nodiscard]] static bool isFinite(math::Color color) noexcept;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Material3D::Model> {
    using Value = haylen::graphics3d::Material3D::Model;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"lit", Value::Lit}, {"unlit", Value::Unlit}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Material3D::AlphaMode> {
    using Value = haylen::graphics3d::Material3D::AlphaMode;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"hashed", Value::Hashed}, {"blend", Value::Blend}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Material3D::DepthWrite> {
    using Value = haylen::graphics3d::Material3D::DepthWrite;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"auto", Value::Auto}, {"always", Value::Always}, {"never", Value::Never}, {"prepass", Value::Prepass}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
