#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"

namespace haylen::ui {

// The inputs of the pointer that the UI backend received and that no frame read yet, in the order they came. Each frame takes from the front the inputs that it reads by one rule, so a press and its release reach the components in two frames and the item under the mouse hovers before it takes a press.
class PointerQueue final {
  public:
    // Adds an input, which drops a position where the pointer already stands.
    void push(const PointerFrame::Input& input, const PointerFrame& frame);

    // Ends the frame that reads the inputs so far, so the next ones wait for the frame after it.
    void endFrame() {
        entries.emplace_back(std::nullopt);
    }

    // Takes the inputs of the frame from the front of the queue, without the positions where the pointer already stands, valid until the next take. A button that changes twice, a move after a button besides the press of a finger, the press of a mouse after a move and the release of a finger after one wait for the next frame.
    std::span<const PointerFrame::Input> take(const PointerFrame& frame);

    [[nodiscard]] bool empty() const noexcept {
        return entries.empty();
    }
    [[nodiscard]] bool hasButton() const noexcept;

    // The moment at which the system took the first press that waits for a later frame, in seconds of `platform::InputClock`, or nothing while no press with a moment waits.
    [[nodiscard]] std::optional<double> findPressTime() const noexcept;

    // The speed at which the last press of the left button that lets go in the waiting inputs lifts, as the pointer of the frame reads it once it took them, or nothing while no release waits.
    [[nodiscard]] std::optional<math::Vec2> findReleaseVelocity(PointerFrame frame) const noexcept;

    // The device of the latest input, which a position that the backend adds by itself keeps.
    [[nodiscard]] PointerEvent::Device getDevice() const noexcept {
        return latestDevice;
    }

  private:
    // Where the pointer stands and which buttons are down after the inputs read so far.
    struct State {
        std::optional<math::Vec2> position;
        std::array<bool, PointerFrame::kButtonCount> down{};
    };

    [[nodiscard]] static State readState(const PointerFrame& frame) noexcept;
    [[nodiscard]] State findLatest(const PointerFrame& frame) const noexcept;

    // The inputs, and an empty entry where a frame ends.
    std::vector<std::optional<PointerFrame::Input>> entries;
    std::vector<PointerFrame::Input> taken;
    PointerEvent::Device latestDevice = PointerEvent::Device::Mouse;
};

} // namespace haylen::ui
