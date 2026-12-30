#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/android/GamepadMapping.hpp"

namespace haylen::platform::android {

// The controllers of SDL_GameControllerDB that Android reports in other places than its own names say, by the ids of its maker and its model with the keys and the axes that it has, since one model reports other keys on other versions of Android. The lines of the list that name a controller by a text count its keys in another way, which nothing tells, so nobody reads them. It compiles on every platform, so the tests of every host check it.
class GamepadMappings final {
  public:
    // The way of one axis as Android reports it, by the number of the axis in `MotionEvent`.
    struct Axis {
        std::int32_t id = 0;
        float minimum = -1.0F;
        float maximum = 1.0F;

        // Answers a value of Android from -1 to 1 along that way.
        [[nodiscard]] float measure(float value) const noexcept;
    };

    struct Identity {
        std::uint16_t vendor = 0;
        std::uint16_t product = 0;

        // The keys that the controller has, one bit for each number of `GamepadMapping`.
        std::uint32_t keys = 0;
        std::vector<Axis> axes;
    };

    explicit GamepadMappings(std::span<const std::uint8_t> value) : list(reinterpret_cast<const char*>(value.data()), value.size()) {}

    // Answers the mapping of a controller, or nothing for one that the list does not know, whose keys and axes lie where Android names them.
    [[nodiscard]] std::optional<GamepadMapping> find(const Identity& identity) const;

    // Puts the axes of a controller into the order that the list counts them in, without the two of the hat.
    [[nodiscard]] static std::vector<Axis> order(std::vector<Axis> axes);

  private:
    [[nodiscard]] static std::uint16_t describeAxes(const std::vector<Axis>& axes);

    std::string_view list;
};

} // namespace haylen::platform::android
