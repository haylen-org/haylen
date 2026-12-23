#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::graphics3d {

// How much the 3D renderer spends on light and shadow and what the cameras of the app start from, as plain values that an app takes from a preset, sets one by one or both. The key `quality` of the `graphics3d` section of `haylen.json` gives the quality that the app starts with, and `Renderer3D::setQuality` changes it while the app runs. A value that a light or a reflection probe sets itself always wins over the one of the quality.
struct Quality3D {
    // The presets: `low` for modest devices draws fewer pixels without antialiasing and shadows of two cascades at half the texels on a side, `medium` smooths the edges that one frame shows and draws three cascades, and `high` gathers samples over the frames and draws four.
    enum class Preset : std::uint8_t {
        Low,
        Medium,
        High,
    };

    // The shadow maps of the lights that leave these values to the quality: the texels on a side of a map, a power of 2 from `Light3D::kMinShadowMapSize` to `Light3D::kMaxShadowMapSize`, the cascades and the reach in meters of a directional light, and the filter of the edges.
    struct Shadows {
        static constexpr std::array<std::string_view, 4> kKeys{"mapSize", "cascades", "distance", "filter"};

        int mapSize = 1024;
        int cascades = lighting3d::Light3D::kMaxShadowCascades;
        float distance = 50.0F;
        lighting3d::Light3D::ShadowFilter filter = lighting3d::Light3D::ShadowFilter::Pcf;

        // The values that a light casts its shadows with: its own, and those of the quality for the ones it leaves empty.
        [[nodiscard]] Shadows resolve(const lighting3d::Light3D& light) const noexcept;

        friend bool operator==(const Shadows&, const Shadows&) = default;
    };

    // The captures of the reflection probes that leave these values to the quality: the faces that a frame draws, from 1 to 6.
    struct ReflectionProbes {
        static constexpr std::array<std::string_view, 1> kKeys{"facesPerFrame"};

        int facesPerFrame = 1;

        friend bool operator==(const ReflectionProbes&, const ReflectionProbes&) = default;
    };

    static constexpr std::array<std::string_view, 7> kKeys{"preset", "shadows", "lights", "reflectionProbes", "antialiasing", "samples", "resolutionScale"};

    Shadows shadows{};

    // The most lights that one view takes, those without a position first and then those that shine strongest at the camera, or none for all that the key `lights` of the section makes room for, which the quality never passes.
    std::optional<std::uint32_t> lights{};
    ReflectionProbes reflectionProbes{};

    // What a new camera starts from: the name of its antialiasing, empty for none, its samples, 0 for the count that suits the device, and its resolution scale. A camera that an app made keeps its own values when the quality changes.
    std::string antialiasing{};
    int samples = 0;
    float resolutionScale = 1.0F;

    // The values of a preset.
    [[nodiscard]] static Quality3D getPreset(Preset preset);

    // Reads the name of a preset, or an object that starts from its `preset`, or from the given values without one, and sets the values it names. Throws `std::invalid_argument` with the key for an unknown key, a wrong value and more lights than the budget.
    [[nodiscard]] static Quality3D read(const core::JsonReader& reader, const Quality3D& start, std::uint32_t budget);

    // Reads one of the values that a camera starts from, which the keys of the section and those of the quality share.
    [[nodiscard]] static int readSamples(const core::JsonReader& reader);
    [[nodiscard]] static float readResolutionScale(const core::JsonReader& reader);

    // Throws `std::invalid_argument` with the sentence that says what is wrong for a value out of its range, more lights than the budget and a filter that needs a feature of 3D that the app leaves out.
    void check(const Features3D& features, std::uint32_t budget) const;

    // Gives a camera the values that it starts from.
    void applyTo(Camera3D& camera) const;

    friend bool operator==(const Quality3D&, const Quality3D&) = default;

  private:
    void readShadows(const core::JsonReader& reader);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Quality3D::Preset> : EnumTable<haylen::graphics3d::Quality3D::Preset> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"medium", Value::Medium}, {"high", Value::High}}};
};

} // namespace haylen::core
