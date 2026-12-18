#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Shared handle to how a surface of a mesh draws: its base color, multiplied by its base color texture and the colors of the vertices, how light reflects from it, the light it gives off, and how its alpha draws, which also picks the queue it draws in, unless it draws over everything in the overlay queue. A material with a surface shader of its own draws through it in place of the standard surface, with the values of its uniforms and textures. Every handle sees the changes of the others from the next frame.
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

    // How the light bends through the volume of a transmissive surface: a thin wall lets the light behind it through straight, as a window, a bubble or a leaf does, a sphere bends it in and again out of a round body as wide as its thickness, so the view behind turns over, as a glass ball, a drop or a lens does, and a planar slab bends it into a flat body as deep as its thickness and out again parallel, so the view behind shifts, as a pane of thick glass, an ice block or the surface of water does.
    enum class Refraction : std::uint8_t {
        Thin,
        Sphere,
        Planar,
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

        // The light that passes through a lit surface, as glass, water and gems let it, by the transmission of glTF: the share of the light behind the surface that passes, from 0 to 1, which takes the place of the light that the surface scatters, tinted by its base color and bent by its index of refraction, which also sets how much a dielectric reflects, the refraction that says the shape of the volume the light crosses, thin by default, and the thickness in meters of that volume, along the scale of its instance, inside which the light takes the attenuation color after the attenuation distance in meters. A thin wall, or a thickness of 0 whatever the refraction, bends and tints nothing, as the thin-walled surfaces of glTF do. A transmissive surface draws after every opaque and masked surface and the sky, which it shows behind it, blurred by its roughness, and draws in the blended queue whatever its alpha mode.
        float transmission = 0.0F;
        float ior = 1.5F;
        Refraction refraction = Refraction::Thin;
        float thickness = 0.0F;
        math::Color attenuationColor = math::Color::white();
        float attenuationDistance = std::numeric_limits<float>::infinity();

        // Whether the back faces draw too, which a surface seen from both sides, such as a leaf, needs. A blended surface of a view that sorts its blended surfaces draws its back faces before its front faces, so its far side shows through its near side.
        bool doubleSided = false;

        // Whether the surface draws in the overlay queue, after every other surface of its view, sorted from back to front and over whatever lies in front of it, as gizmos, markers and outlines that show through walls do. It still draws as its alpha mode says, and casts no shadow and takes no effect of the screen.
        bool overlay = false;

        // The distance in meters over which a blended surface of a surface shader fades where it meets the opaque surfaces behind it, so its edge never cuts through them, as soft particles, smoke and fog do, and 0 for a hard edge. A soft surface makes its view draw a G-buffer, whose depth it reads.
        float softDistance = 0.0F;

        // A shader of the app or a plugin, a `.shader` package compiled from a source that includes `haylen/surface3d.glsl`, a surface shader, which gives each point of the surface its color, alpha, normal and the rest of the model of glTF in place of the standard surface and may move each vertex, or from a source that includes `haylen/raw3d.glsl` and declares the program `raw3d`, a raw shader, which writes its own vertex and fragment stages and draws its color as it is, unlit. Its uniforms and textures take their values through `set` and `setTexture`, while the options keep the model, the alpha mode with its cutoff, the depth write, the faces and the overlay queue. The textures and factors of the standard surface stay unread, and a transmission above 0 draws a surface shader in the transmissive pass, whose share the shader gives.
        graphics::Shader shader{};

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The program that every surface shader holds, with a variant for each pass, mesh and material that `haylen/surface3d.glsl` declares, and the program of every raw shader, whose variants `haylen/raw3d.glsl` declares unless the source declares its own.
    static constexpr std::string_view kSurfaceProgram = "surface3d";
    static constexpr std::string_view kRawProgram = "raw3d";

    // Makes a material of the options. Throws `std::invalid_argument` for a shader that is neither a surface shader nor a raw shader or that declares a multisampled texture, a raw shader of a lit material or with a soft distance, a cutoff, a metallic share, a roughness, an occlusion strength or a transmission outside 0 to 1, an index of refraction below 1, a thickness below 0, an attenuation distance that is not above 0, a transmission above 0 for an unlit surface or a masked or hashed one, a color, a normal scale or an emissive strength that is not finite, an emissive strength below 0, a soft distance that is not a finite number of 0 or more or that a material without a surface shader or with transmission asks for, a texture that is not flat, or a metallic and roughness, normal or occlusion texture whose color space is not `Linear`.
    [[nodiscard]] static Material3D create(const Options& options);
    [[nodiscard]] static Material3D create();

    Material3D() = default;

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Changes the options, checked as `create` checks them. Options equal to those the material holds change nothing, so a view where the app sets them in every frame holds still.
    void setOptions(const Options& value);

    // A number that no other material of the process takes, which sorts the draws of one material together.
    [[nodiscard]] std::uint32_t getId() const noexcept;

    // Grows with every change of the options, of a value or of a texture of the surface shader.
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    // Whether the material has a texture besides its base color texture, which a lit surface reads.
    [[nodiscard]] bool hasSurfaceTextures() const noexcept;

    [[nodiscard]] bool hasShader() const noexcept;

    // Sets a uniform of the surface shader by name: a number fills a `float` or `int`, a vector fills a `vec2` or `vec3`, a color fills a `vec3` with its red, green and blue or a `vec4` with all four, and a matrix fills a `mat4`. Every number of a uniform at once fills an array or a matrix in column order. Throws `std::logic_error` for a material without a shader and `std::invalid_argument` when the shader has no such uniform or the value does not fit its type.
    void set(std::string_view name, float value);
    void set(std::string_view name, math::Vec2 value);
    void set(std::string_view name, math::Vec3 value);
    void set(std::string_view name, math::Color value);
    void set(std::string_view name, const math::Mat4& value);
    void set(std::string_view name, std::span<const float> values);

    // Sets a texture of the surface shader by name, or takes it away with an empty texture, which leaves a white texel in its place. Throws as `set` does for a shader without such a texture, and `std::invalid_argument` for a texture of another kind than the shader declares.
    void setTexture(std::string_view name, graphics::Texture texture);

    // The numbers of a uniform, zero until it is set, and the texture set by a name, or an empty texture. Both throw as `set` and `setTexture` do.
    [[nodiscard]] std::vector<float> get(std::string_view name) const;
    [[nodiscard]] graphics::Texture getTexture(std::string_view name) const;

    // The surface shader whose uniforms and textures the material sets. Throws `std::logic_error` for a material without a surface shader.
    [[nodiscard]] const graphics::Shader& getValuedShader() const;

    // The bytes of the uniform blocks of the surface shader, one after another in the order of `Shader::getBlocks`, each at its size, with the values that fit their uniforms and zeros elsewhere, which the renderer hands each block of a draw. The bytes stay until the values or the shader change.
    [[nodiscard]] std::span<const std::byte> getUniformBytes() const;

    // The texture set for a texture slot of the surface shader, or an empty texture.
    [[nodiscard]] graphics::Texture getTextureAt(int slot) const;

    [[nodiscard]] bool operator==(const Material3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

    explicit Material3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void check(const Options& options);
    static void checkShader(const graphics::Shader& shader);
    static void checkRaw(const Options& options);
    [[nodiscard]] static bool isRawShader(const graphics::Shader& shader);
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

template <> struct EnumNames<haylen::graphics3d::Material3D::Refraction> {
    using Value = haylen::graphics3d::Material3D::Refraction;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"thin", Value::Thin}, {"sphere", Value::Sphere}, {"planar", Value::Planar}}};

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
