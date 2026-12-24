#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"

namespace haylen::graphics {
class Viewport;
}

namespace haylen::input {

class Input;

// Makes the mouse act as a finger and a finger act as the mouse when the app asks for it, so an app made for touch screens runs with a mouse and one that reads the mouse runs on a touch screen.
class PointerEmulation final {
  public:
    static constexpr std::string_view kService = "haylen.input.PointerEmulation";

    // The touch id of the finger the left mouse button becomes, which no platform gives a real finger and Lua holds exactly.
    static constexpr std::uint64_t kMouseTouchId = (1ULL << 53U) - 1U;

    // Reads the touch controls of an input and the settings that owners add to it, and the input outlives it.
    explicit PointerEmulation(const Input& source) noexcept : input(source) {}

    // Whether the mouse acts as a finger now, as the app sets it or as an owner that added settings to the input asks.
    [[nodiscard]] bool isMouseAsTouch() const;
    void setMouseAsTouch(bool value) noexcept;

    // Whether a finger acts as the mouse now, as the app sets it or as an owner that added settings to the input asks.
    [[nodiscard]] bool isTouchAsMouse() const;
    void setTouchAsMouse(bool value) noexcept;

    // The finger that drives the mouse of the app while it is down, or nothing.
    [[nodiscard]] std::optional<std::uint64_t> getMouseFinger() const noexcept {
        return mouseFinger;
    }

    // Forgets the press of the mouse or the finger that the emulation follows, for when the engine releases everything held, such as when the window loses the focus.
    void releaseAll() noexcept;

    // Returns the events that take the place of a platform event, in order: the event itself when nothing changes it, the finger the left mouse button becomes, or the mouse events a finger drives followed by the touch event. A press keeps the device it started as until it ends, and a finger that lands on a touch control of the input never drives the mouse.
    [[nodiscard]] std::span<const platform::Event> convert(const platform::Event& event, const graphics::Viewport& viewport);

  private:
    [[nodiscard]] std::span<const platform::Event> convertMouse(const platform::Event& event);
    [[nodiscard]] std::span<const platform::Event> convertTouch(const platform::Event& event, const graphics::Viewport& viewport);
    void addMouse(platform::Event::Type type, math::Vec2 position);

    const Input& input;
    std::array<platform::Event, 4> converted{};
    std::size_t count = 0;
    bool mouseAsTouch = false;
    bool touchAsMouse = false;
    bool mouseFingerDown = false;

    // The finger that drives the mouse, which is the first finger of the app down while no other drives it.
    std::optional<std::uint64_t> mouseFinger;
};

} // namespace haylen::input
