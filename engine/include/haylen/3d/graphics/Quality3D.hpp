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
#include "haylen/gpu/Device.hpp"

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

    // The grids of light probes that follow their world: the rays that all of them together trace in a frame, from `kMinRays` to `kMaxRays`, which they take in the order of their priority.
    struct LightProbes {
        static constexpr std::array<std::string_view, 1> kKeys{"raysPerFrame"};
        static constexpr int kMinRays = 1024;
        static constexpr int kMaxRays = 1048576;

        int raysPerFrame = 32768;

        friend bool operator==(const LightProbes&, const LightProbes&) = default;
    };

    // The volumes of voxels that the effects of the views read the light of the world from: the voxels along the width and the depth of each of their levels, a multiple of 16 from `kMinResolution` to `kMaxResolution`, whose height takes half as many, and the blocks of 8 voxels on a side with surfaces that a frame fills, from 1 to `kMaxBlocks`. A volume takes 11 MiB at 64 voxels, 35 MiB at 96 and 84 MiB at 128, and more blocks in a frame bring a change of the world into it sooner.
    struct Voxels {
        static constexpr std::array<std::string_view, 2> kKeys{"resolution", "blocksPerFrame"};
        static constexpr int kStep = 16;
        static constexpr int kMinResolution = 32;
        static constexpr int kMaxResolution = 128;
        static constexpr int kMaxBlocks = 64;

        int resolution = 96;
        int blocksPerFrame = 32;

        // Whether a volume takes the resolution.
        [[nodiscard]] static constexpr bool isResolution(int value) noexcept {
            return value >= kMinResolution && value <= kMaxResolution && value % kStep == 0;
        }

        friend bool operator==(const Voxels&, const Voxels&) = default;
    };

    // The grids that the views gather their volumetric fog in: the cells in each pixel of the area of a view along both of its sides, so the default gives each cell 16 by 16 pixels whatever the resolution scale of the view, and the slices of the distance that the fog reaches. A finer grid shows sharper shafts of light and takes the GPU more time and memory, which grow with the square of the resolution and with the slices.
    struct Fog {
        static constexpr std::array<std::string_view, 2> kKeys{"resolution", "slices"};
        static constexpr float kMinResolution = 0.03125F;
        static constexpr float kMaxResolution = 0.125F;
        static constexpr int kMinSlices = 32;
        static constexpr int kMaxSlices = 128;

        float resolution = 0.0625F;
        int slices = 64;

        friend bool operator==(const Fog&, const Fog&) = default;
    };

    // The clouds of an atmosphere whose layer has a `thickness`: whether they stand in the world with a body or show the flat form of their layer, the texels of their image in each pixel of a view along both of its sides, 1, 0.5 or 0.25, and the most steps along the ray of a texel and from each of them toward the sun and the moon. More steps show finer clouds and take the GPU more time.
    struct Clouds {
        static constexpr std::array<std::string_view, 4> kKeys{"volumes", "resolution", "steps", "lightSteps"};
        static constexpr int kMinSteps = 8;
        static constexpr int kMaxSteps = 256;
        static constexpr int kMaxLightSteps = 16;

        bool volumes = true;
        float resolution = 0.5F;
        int steps = 64;
        int lightSteps = 6;

        [[nodiscard]] static bool isResolution(float value) noexcept;

        friend bool operator==(const Clouds&, const Clouds&) = default;
    };

    // When a mesh whose levels of detail know their errors, as those that the build of an app makes, gives way to its next level: once its triangles cover fewer pixels each than `trianglePixels`, from `kMinPixels` to `kMaxPixels`, and only while the error of the next level hides within a pixel. A higher value draws fewer triangles, which modest devices draw faster, and the pixels are those that the view renders, after its resolution scale.
    struct Levels {
        static constexpr std::array<std::string_view, 1> kKeys{"trianglePixels"};
        static constexpr float kMinPixels = 1.0F;
        static constexpr float kMaxPixels = 256.0F;

        float trianglePixels = 8.0F;

        friend bool operator==(const Levels&, const Levels&) = default;
    };

    // How the renderer lowers the quality while the GPU takes longer for the frames than their budget, and gives it back once there is room. It takes a few steps in the order in which a person sees them least: views down to four fifths of their size on each side, half the steps through the clouds with a body, one face of the reflection probes in a frame, half the texels on a side of the shadows of spot and point lights and then of the directional light, and at last views down to the smallest scale. It never changes a value that a light or a probe sets itself, nor the filter of the shadows, and captures always draw the whole quality.
    struct Adaptive {
        static constexpr std::array<std::string_view, 8> kKeys{"budget", "minScale", "resolution", "clouds", "shadows", "probes", "thermal", "powerSaving"};

        // The seconds of the GPU that a frame may take, or none for nine tenths of the time between two frames, those of 60 in a second at the shortest unless the app asks the window for more.
        std::optional<float> budget{};

        // The smallest scale of the views, from 0.25 to 1, which multiplies the resolution scale of the cameras.
        float minScale = 0.5F;

        // Whether the steps of the size of the views, of the clouds, of the shadows and of the reflection probes are taken.
        bool resolution = true;
        bool clouds = true;
        bool shadows = true;
        bool probes = true;

        // Whether a hot device, and one that saves power, keep a smaller part of the budget.
        bool thermal = true;
        bool powerSaving = true;

        friend bool operator==(const Adaptive&, const Adaptive&) = default;
    };

    static constexpr std::array<std::string_view, 13> kKeys{"preset", "shadows", "lights", "reflectionProbes", "lightProbes", "voxels", "fog", "clouds", "levels", "antialiasing", "samples", "resolutionScale", "adaptive"};

    Shadows shadows{};

    // The most lights that one view takes, those without a position first and then those that shine strongest at the camera, or none for all that the key `lights` of the section makes room for, which the quality never passes.
    std::optional<std::uint32_t> lights{};
    ReflectionProbes reflectionProbes{};
    LightProbes lightProbes{};
    Voxels voxels{};
    Fog fog{};
    Clouds clouds{};
    Levels levels{};

    // What a new camera starts from: the name of its antialiasing, empty for none, and its resolution scale, which a camera that an app made keeps when the quality changes. The samples, or nothing for the count that suits the device, are those of every camera that names none, at every moment.
    std::string antialiasing{};
    std::optional<int> samples{};
    float resolutionScale = 1.0F;

    // How the quality follows the time of the GPU, or none to hold it. An app starts with it on, as `getDefault` gives it.
    std::optional<Adaptive> adaptive{};

    // The values of a preset, which says nothing of `adaptive`.
    [[nodiscard]] static Quality3D getPreset(Preset preset);

    // The values that an app without the key `quality` starts with on a device: those of `medium` on a mobile GPU of the modern tier, those of `low` on one of the portable tier, and on every other device those of this struct, which are the ones of `high` without its antialiasing, each with the adaptation on.
    [[nodiscard]] static Quality3D getDefault(const gpu::Device::Capabilities& device);

    // Reads the name of a preset, or an object that starts from its `preset`, or from the given values without one, and sets the values it names. A preset keeps the `adaptive` of the given values. Throws `std::invalid_argument` with the key for an unknown key, a wrong value and more lights than the budget.
    [[nodiscard]] static Quality3D read(const core::JsonReader& reader, const Quality3D& start, std::uint32_t budget);

    // Reads one of the values that a camera starts from, which the keys of the section and those of the quality share.
    [[nodiscard]] static int readSamples(const core::JsonReader& reader);
    [[nodiscard]] static float readResolutionScale(const core::JsonReader& reader);

    // Throws `std::invalid_argument` with the sentence that says what is wrong for a value out of its range, more lights than the budget and a filter that needs a feature of 3D that the app leaves out.
    void check(const Features3D& features, std::uint32_t budget) const;

    // Gives a camera the antialiasing and the resolution scale that it starts from.
    void applyTo(Camera3D& camera) const;

    friend bool operator==(const Quality3D&, const Quality3D&) = default;

  private:
    static constexpr float kMinAdaptiveScale = 0.25F;

    void readShadows(const core::JsonReader& reader);
    void readVoxels(const core::JsonReader& reader);
    void readFog(const core::JsonReader& reader);
    void readClouds(const core::JsonReader& reader);
    void readDetailLevels(const core::JsonReader& reader);
    void readAdaptive(const core::JsonReader& reader);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Quality3D::Preset> : EnumTable<haylen::graphics3d::Quality3D::Preset> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"medium", Value::Medium}, {"high", Value::High}}};
};

} // namespace haylen::core
