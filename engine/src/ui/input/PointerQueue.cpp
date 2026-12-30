#include "ui/input/PointerQueue.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace haylen::ui {

PointerQueue::State PointerQueue::readState(const PointerFrame& frame) noexcept {
    State state{.position = frame.getLatestPosition()};
    for (std::size_t index = 0; index < PointerFrame::kButtonCount; ++index) {
        state.down[index] = frame.isDown(static_cast<input::MouseButton>(index));
    }

    return state;
}

PointerQueue::State PointerQueue::findLatest(const PointerFrame& frame) const noexcept {
    State state = readState(frame);
    for (const std::optional<PointerFrame::Input>& input : entries) {
        if (input && (input->kind == PointerFrame::Input::Kind::Position || input->kind == PointerFrame::Input::Kind::Handover)) {
            state.position = input->position;
        }
    }

    return state;
}

void PointerQueue::push(const PointerFrame::Input& input, const PointerFrame& frame) {
    latestDevice = input.device;
    if (input.kind == PointerFrame::Input::Kind::Position && findLatest(frame).position == input.position) {
        return;
    }

    entries.push_back(input);
}

bool PointerQueue::hasButton() const noexcept {
    return std::ranges::any_of(entries, [](const std::optional<PointerFrame::Input>& input) { return input && input->kind == PointerFrame::Input::Kind::Button; });
}

std::optional<double> PointerQueue::findPressTime() const noexcept {
    const auto found = std::ranges::find_if(entries, [](const std::optional<PointerFrame::Input>& input) { return input && input->kind == PointerFrame::Input::Kind::Button && input->down && input->time > 0.0; });
    return found != entries.end() ? std::optional((*found)->time) : std::nullopt;
}

std::optional<math::Vec2> PointerQueue::findReleaseVelocity(PointerFrame frame) const noexcept {
    std::optional<math::Vec2> velocity;
    for (const std::optional<PointerFrame::Input>& input : entries) {
        if (!input) {
            continue;
        }

        frame.apply(*input);
        if (input->kind == PointerFrame::Input::Kind::Button && input->button == input::MouseButton::Left && !input->down) {
            velocity = input->cancelled ? math::Vec2{} : frame.getVelocity();
        }
    }

    return velocity;
}

std::span<const PointerFrame::Input> PointerQueue::take(const PointerFrame& frame) {
    taken.clear();
    State latest = readState(frame);
    std::uint32_t buttons = 0;
    bool moved = false;
    bool landed = false;
    std::size_t read = 0;
    for (; read < entries.size(); ++read) {
        if (!entries[read]) {
            ++read;
            break;
        }

        const PointerFrame::Input& input = *entries[read];
        const bool handsOver = input.kind == PointerFrame::Input::Kind::Handover;
        if (input.kind == PointerFrame::Input::Kind::Position || handsOver) {
            if (input.position == latest.position && !handsOver) {
                continue;
            }

            // The areas follow a finger that landed from its first frame on, while every other part of the UI hears its moves in the next one.
            if (buttons != 0 && !landed) {
                break;
            }

            moved = true;
            latest.position = input.position;
        } else if (input.kind == PointerFrame::Input::Kind::Button) {
            const std::size_t button = static_cast<std::size_t>(input.button);
            if (latest.down[button] == input.down) {
                continue;
            }

            // The press of a mouse waits for a frame after the pointer moved, so the item under the pointer hovers before it takes the press. A finger, or a pen that presses as one, hovers nothing, so it lands where it presses in one frame, and it lets go in the frame after it moved.
            const std::uint32_t bit = 1U << button;
            const bool fingerLike = PointerEvent::isFingerLike(input.device, input.hovering, input.precise);
            const bool waitsForMove = moved && fingerLike != input.down;
            if ((buttons & bit) != 0 || waitsForMove) {
                break;
            }

            buttons |= bit;
            landed = fingerLike && input.down && input.button == input::MouseButton::Left;
            latest.down[button] = input.down;
        }

        taken.push_back(input);
    }

    entries.erase(entries.begin(), std::next(entries.begin(), static_cast<std::ptrdiff_t>(read)));
    return taken;
}

} // namespace haylen::ui
