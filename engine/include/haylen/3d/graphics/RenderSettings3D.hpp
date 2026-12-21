#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::graphics3d {

// The settings of the `graphics3d` section of `haylen.json`, which the 3D graphics plugin reads before any Lua runs: the features of 3D that the app draws with, the most lights that one view takes, and the camera that every camera of `graphics3d.newCamera` starts from, whose antialiasing, samples and resolution scale `quality` picks and whose keys `antialiasing`, `samples`, `toneMapping` and `resolutionScale` set one by one.
class RenderSettings3D final {
  public:
    // The default quality of the views of the app: `low` draws fewer pixels without antialiasing, for modest devices, `medium` smooths the edges that one frame shows, and `high` gathers samples over the frames.
    enum class Quality : std::uint8_t {
        Low,
        Medium,
        High,
    };

    static constexpr std::array<std::string_view, 7> kKeys{"features", "lights", "quality", "antialiasing", "samples", "toneMapping", "resolutionScale"};
    static constexpr std::uint32_t kDefaultLights = 1024;
    static constexpr std::uint32_t kMaxLights = 2048;

    Features3D features{};
    // The most lights that one view takes, nearest first, past which the lights of the view are cut.
    std::uint32_t lights = kDefaultLights;
    Camera3D camera{};

    // Reads the section. Throws `std::invalid_argument` with the key as `haylen.json` writes it for an unknown key or a wrong value.
    [[nodiscard]] static RenderSettings3D readSection(const core::JsonReader& section);

    // The camera that a quality starts from, before the keys of the section change it.
    [[nodiscard]] static Camera3D getQualityCamera(Quality quality);

  private:
    static void readCamera(const core::JsonReader& section, Camera3D& camera);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::RenderSettings3D::Quality> : EnumTable<haylen::graphics3d::RenderSettings3D::Quality> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"medium", Value::Medium}, {"high", Value::High}}};
};

} // namespace haylen::core
