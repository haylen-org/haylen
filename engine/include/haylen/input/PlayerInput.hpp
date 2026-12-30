#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/platform/Event.hpp"

namespace haylen::input {

// The input of the player of an engine, which the engine hands every event of the window as it arrives and ends at the end of every frame. The built-in plugin `haylen.input` provides it, and a plugin that replaces the input of the engine provides it in its place, while an engine without a provider takes no input of the player.
class PlayerInput {
  public:
    static constexpr std::string_view kService = "haylen.input.PlayerInput";

    virtual ~PlayerInput() = default;
    PlayerInput(const PlayerInput&) = delete;
    PlayerInput& operator=(const PlayerInput&) = delete;
    PlayerInput(PlayerInput&&) = delete;
    PlayerInput& operator=(PlayerInput&&) = delete;

    // Turns an event of the window into the events the app takes, such as several for one event that the emulation of the mouse and the fingers repeats. The events last until the next call.
    [[nodiscard]] virtual std::span<const platform::Event> convert(const platform::Event& event) = 0;

    // Returns the events that waited for the frame that begins, such as the moves of a finger that it shows, in their order. The frame belongs to a refresh of the display in nanoseconds of `platform::InputClock`, or to 0 where the platform tells none. The events last until the next call.
    [[nodiscard]] virtual std::span<const platform::Event> takeWaiting(std::uint64_t) {
        return {};
    }

    // Takes an event of the window as it arrives, which updates the state of the input.
    virtual void receive(const platform::Event& event) = 0;

    // Ends the presses, releases, scrolls and text of the frame, which the engine does at the end of every frame, also one that draws nothing.
    virtual void endFrame() = 0;

  protected:
    PlayerInput() = default;
};

} // namespace haylen::input
