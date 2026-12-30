#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/input/Controls.hpp"

namespace haylen::platform::android {

// Where the buttons, the sticks and the triggers of one controller lie among what Android reports of it, as a line of SDL_GameControllerDB tells them, such as `a:b1,leftx:a0,righttrigger:a5`. It compiles on every platform, so the tests of every host check it.
class GamepadMapping final {
  public:
    // The numbers that the list gives the keys of Android: the 15 buttons that Android names, then L2, R2, C and Z, and the 16 buttons without a name from 20 on.
    static constexpr std::size_t kButtons = 36;
    static constexpr std::size_t kDpadUp = 11;
    static constexpr std::size_t kDpadDown = 12;
    static constexpr std::size_t kDpadLeft = 13;
    static constexpr std::size_t kDpadRight = 14;

    // What a controller reports: its keys by those numbers, with the directions of a hat among them, and each of its axes from -1 to 1 in the order of the list.
    struct Report {
        std::bitset<kButtons> buttons;
        std::vector<float> axes;
    };

    // What the engine reads of it.
    struct State {
        std::bitset<input::Controls::kGamepadButtonCount> buttons;
        std::array<float, input::Controls::kGamepadAxisCount> axes{};
    };

    // Reads the fields of a line that follow the name of its controller. A target that the engine has no control for, such as a paddle, is left out.
    [[nodiscard]] static GamepadMapping read(std::string_view fields);

    [[nodiscard]] State apply(const Report& report) const;

  private:
    // A way of an axis from one end to the other, such as the upper half of a stick from 0 to 1.
    struct Way {
        float from = 0.0F;
        float to = 1.0F;
    };

    struct Binding {
        bool fromAxis = false;
        std::size_t source = 0;
        Way sourceWay;
        bool toAxis = false;
        std::size_t target = 0;
        Way targetWay;
    };

    [[nodiscard]] static bool readTarget(std::string_view text, Binding& binding);
    [[nodiscard]] static bool readSource(std::string_view text, Binding& binding);
    [[nodiscard]] static bool readNumber(std::string_view text, std::size_t& number);
    // Answers how far the source of a binding went along its way from 0 to 1.
    [[nodiscard]] static float measure(const Binding& binding, const Report& report);

    std::vector<Binding> bindings;
};

} // namespace haylen::platform::android
