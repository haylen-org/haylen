#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

class Shaders3D;

// The ready materials of the engine. A preset is a start: the options of a material, a surface shader of the engine where the look needs one, and the values that the shader starts with, and an app changes any option and any value of it afterwards.
class MaterialPresets3D final {
  public:
    enum class Preset : std::uint8_t {
        Brick,
        Checker,
        ColorMap,
        Cut,
        Dissolve,
        FlakedPaint,
        Foliage,
        FrostedGlass,
        Hologram,
        Ice,
        Lava,
        Marble,
        SeeThrough,
        Shield,
        Silhouette,
        Water,
        Wet,
        Wood,
    };

    // An option of the standard surface that no surface shader reads, with what it sets and the value of each surface shader of the presets that sets the same, empty where the shader has none.
    struct UnreadOption {
        std::string_view name;
        std::string_view subject;
        std::string_view effects;
        std::string_view energy;
        std::string_view foliage;
        std::string_view water;
    };

    static constexpr std::array<UnreadOption, 8> kUnreadOptions{{
        {.name = "baseColor", .subject = "color", .effects = "surface_color", .energy = "energy_color", .foliage = "foliage_color", .water = "water_color"},
        {.name = "baseColorTexture", .subject = "texture", .effects = "surface_texture", .energy = "", .foliage = "foliage_texture", .water = ""},
        {.name = "metallic", .subject = "metallic share", .effects = "surface_metallic", .energy = "", .foliage = "", .water = ""},
        {.name = "roughness", .subject = "roughness", .effects = "surface_roughness", .energy = "", .foliage = "foliage_settings", .water = "water_surface"},
        {.name = "metallicRoughnessTexture", .subject = "roughness", .effects = "", .energy = "", .foliage = "", .water = ""},
        {.name = "emissiveColor", .subject = "light", .effects = "surface_emission", .energy = "energy_color", .foliage = "", .water = ""},
        {.name = "emissiveTexture", .subject = "light", .effects = "", .energy = "", .foliage = "", .water = ""},
        {.name = "emissiveStrength", .subject = "light", .effects = "surface_emission", .energy = "energy_color", .foliage = "", .water = ""},
    }};

    // A value of a shader, as many of the numbers as its uniform holds.
    struct Value {
        std::string_view name;
        std::array<float, 4> numbers;
        std::size_t count = 1;

        [[nodiscard]] std::span<const float> getNumbers() const noexcept {
            return std::span(numbers).first(count);
        }
    };

    // The options of a preset, without its shader.
    [[nodiscard]] static Material3D::Options getOptions(Preset preset);

    // The surface shader of a preset by the name that `Shaders3D::getSurface` takes, or an empty name for a preset of the standard surface.
    [[nodiscard]] static std::string_view getSurface(Preset preset) noexcept;

    // The values that a surface shader of the engine, by the name that `Shaders3D::getSurface` takes, gives every material that draws with it and does not set them: those of the preset of its name, and none for a shader without such a preset.
    [[nodiscard]] static std::span<const Value> getDefaults(std::string_view surface) noexcept;

    // Writes the values that the shader of a preset starts with into a material that draws with that shader. A preset of the standard surface has none.
    static void writeValues(Preset preset, Material3D& material);

    // Refuses an option that a material names beside its preset when the shader of the preset never reads it. Throws `std::invalid_argument` with the sentence that names the value to set instead, in the table `values` of the material, or in the one that `textures` names for a texture.
    static void checkOption(Preset preset, std::string_view option, std::string_view textures = "values");

    // Makes the material of a preset as it starts. Throws as `Shaders3D::getSurface` does for a shader that the features of 3D of the app leave out.
    [[nodiscard]] static Material3D create(Preset preset, const Shaders3D& shaders);

  private:
    // The patterns by the numbers that the shader of the ready materials knows them by.
    enum class Pattern : std::uint8_t {
        None,
        Checker,
        Wood,
        Marble,
        Brick,
        Lava,
        ColorMap,
    };

    static constexpr std::array<Value, 3> kFoliage{{
        {.name = "foliage_color", .numbers = {0.13F, 0.3F, 0.05F, 1.0F}, .count = 4},
        {.name = "foliage_settings", .numbers = {0.8F, 1.0F, 0.0F, 0.0F}, .count = 4},
        {.name = "foliage_bend", .numbers = {1.0F, 1.0F, 1.0F, 1.0F}, .count = 4},
    }};
    static constexpr std::array<Value, 4> kWater{{
        {.name = "water_color", .numbers = {0.02F, 0.12F, 0.16F, 0.85F}, .count = 4},
        {.name = "water_foam", .numbers = {0.9F, 0.95F, 1.0F, 0.3F}, .count = 4},
        {.name = "water_surface", .numbers = {0.05F, 0.2F, 2.0F, 0.5F}, .count = 4},
        {.name = "water_transmission", .numbers = {0.0F, 1.0F, 4.0F, 0.0F}, .count = 4},
    }};

    static void write(Material3D& material, std::span<const Value> values);
    static void writeEffects(Preset preset, Material3D& material);
    static void writePattern(Preset preset, Material3D& material);
    static void writeEnergy(Preset preset, Material3D& material);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::MaterialPresets3D::Preset> : EnumTable<haylen::graphics3d::MaterialPresets3D::Preset> {
    static constexpr std::array<Entry, 18> kNames{{{"brick", Value::Brick}, {"checker", Value::Checker}, {"colorMap", Value::ColorMap}, {"cut", Value::Cut}, {"dissolve", Value::Dissolve}, {"flakedPaint", Value::FlakedPaint}, {"foliage", Value::Foliage}, {"frostedGlass", Value::FrostedGlass}, {"hologram", Value::Hologram}, {"ice", Value::Ice}, {"lava", Value::Lava}, {"marble", Value::Marble}, {"seeThrough", Value::SeeThrough}, {"shield", Value::Shield}, {"silhouette", Value::Silhouette}, {"water", Value::Water}, {"wet", Value::Wet}, {"wood", Value::Wood}}};
};

} // namespace haylen::core
