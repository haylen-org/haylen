#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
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

    // An opaque surface ignores its alpha, a masked one draws only where its alpha reaches the cutoff, as leaves and fences do, and a blended one draws over what lies behind it, sorted from back to front.
    enum class AlphaMode : std::uint8_t {
        Opaque,
        Mask,
        Blend,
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

        // Whether the back faces draw too, which a surface seen from both sides, such as a leaf, needs.
        bool doubleSided = false;

        // Whether the surface draws in the overlay queue, after every other surface of its view, sorted from back to front and over whatever lies in front of it, as gizmos, markers and outlines that show through walls do. It still draws as its alpha mode says, and casts no shadow and takes no effect of the screen.
        bool overlay = false;
    };

    // Makes a material of the options. Throws `std::invalid_argument` for a cutoff, a metallic share, a roughness or an occlusion strength outside 0 to 1, a color, a normal scale or an emissive strength that is not finite, an emissive strength below 0, a texture that is not flat, or a metallic and roughness, normal or occlusion texture whose color space is not `Linear`.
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

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"blend", Value::Blend}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
