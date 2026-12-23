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

    // The options of a preset, without its shader.
    [[nodiscard]] static Material3D::Options getOptions(Preset preset);

    // The surface shader of a preset by the name that `Shaders3D::getSurface` takes, or an empty name for a preset of the standard surface.
    [[nodiscard]] static std::string_view getSurface(Preset preset) noexcept;

    // Writes the values that the shader of a preset starts with into a material that draws with that shader. A preset of the standard surface has none.
    static void writeValues(Preset preset, Material3D& material);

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

    // A value of a shader, as many of the numbers as its uniform holds.
    struct Value {
        std::string_view name;
        std::array<float, 4> numbers;
        std::size_t count = 1;
    };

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
