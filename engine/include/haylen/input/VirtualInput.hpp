#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// Named buttons and sticks written by on-screen controls and read by the action map.
class VirtualInput final {
  public:
    static constexpr std::string_view kService = "haylen.input.VirtualInput";

    void setButton(std::string_view name, bool down);
    void setStick(std::string_view name, math::Vec2 value);
    void clear() noexcept;

    // Hands the presses and the releases since the last call to the frame that begins, which the engine calls before the action maps read the controls.
    void beginFrame() noexcept;

    [[nodiscard]] bool isButtonDown(std::string_view name) const noexcept;

    // Whether the button went down or was let go before the frame. Both hold for a tap that began and ended between two frames and for a button that was let go and pressed again.
    [[nodiscard]] bool isButtonPressed(std::string_view name) const noexcept;
    [[nodiscard]] bool isButtonReleased(std::string_view name) const noexcept;
    [[nodiscard]] math::Vec2 getStick(std::string_view name) const noexcept;

  private:
    struct Button {
        bool down = false;
        bool pressed = false;
        bool released = false;
        bool nextPressed = false;
        bool nextReleased = false;
    };

    // Hashes names as views, so the action map looks them up every frame without building strings.
    struct NameHash {
        using is_transparent = void;

        [[nodiscard]] std::size_t operator()(std::string_view name) const noexcept {
            return std::hash<std::string_view>{}(name);
        }
    };

    // The control of the name. One that stays held is written every frame, so only a new name builds a string.
    template <typename Value> [[nodiscard]] static Value& findOrAdd(std::unordered_map<std::string, Value, NameHash, std::equal_to<>>& controls, std::string_view name);

    std::unordered_map<std::string, Button, NameHash, std::equal_to<>> buttons;
    std::unordered_map<std::string, math::Vec2, NameHash, std::equal_to<>> sticks;
};

} // namespace haylen::input
