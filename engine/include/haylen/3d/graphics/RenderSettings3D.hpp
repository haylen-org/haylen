#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::graphics3d {

// The settings of the `graphics3d` section of `haylen.json`, which the 3D graphics plugin reads before any Lua runs: the features of 3D that the app draws with, the most lights that one view takes, the size of the textures of its decals, the quality of its light, its shadows and its cameras that the app starts with, the most points that the point clouds draw together, and the camera that every camera of `graphics3d.newCamera` starts from, whose antialiasing, samples and resolution scale come from the quality and from the keys `antialiasing`, `samples` and `resolutionScale`, which change it one by one.
class RenderSettings3D final {
  public:
    static constexpr std::array<std::string_view, 11> kKeys{"features", "lights", "decalTextureSize", "maxPoints", "quality", "antialiasing", "samples", "toneMapping", "resolutionScale", "upscaling", "sharpness"};
    static constexpr std::uint32_t kDefaultLights = 1024;
    static constexpr std::uint32_t kMaxLights = 2048;
    static constexpr int kDefaultDecalTextureSize = 512;
    static constexpr int kMinDecalTextureSize = 64;
    static constexpr int kMaxDecalTextureSize = 2048;
    static constexpr std::size_t kDefaultPointBudget = 1'000'000;
    static constexpr std::size_t kMinPointBudget = 10'000;
    static constexpr std::size_t kMaxPointBudget = 100'000'000;

    Features3D features{};
    // The most lights that one view takes, those without a position first and then those that shine strongest at the camera, past which the lights of the view are cut.
    std::uint32_t lights = kDefaultLights;

    // The side in pixels at which the renderer keeps each texture of a decal, a power of 2, whatever the size of the texture.
    int decalTextureSize = kDefaultDecalTextureSize;
    Quality3D quality{};

    // Whether the app names a preset or a `resolutionScale`, whose size its views then start with on every device.
    bool sizeNamed = false;

    // The most points that every `PointCloud3D` of the app draws together in a frame.
    std::size_t maxPoints = kDefaultPointBudget;
    Camera3D camera{};

    // Reads the section, whose quality starts from the given one, such as the default of the device. Throws `std::invalid_argument` with the key as `haylen.json` writes it for an unknown key or a wrong value.
    [[nodiscard]] static RenderSettings3D readSection(const core::JsonReader& section, const Quality3D& start = {});

    // Whether the renderer takes the size for the textures of its decals.
    [[nodiscard]] static constexpr bool isDecalTextureSize(int size) noexcept {
        return size >= kMinDecalTextureSize && size <= kMaxDecalTextureSize && (size & (size - 1)) == 0;
    }

  private:
    void readQuality(const core::JsonReader& section);
    void readCamera(const core::JsonReader& section);
};

} // namespace haylen::graphics3d
