#include "ui/input/PointerQueue.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>

#include <imgui_internal.h>

namespace haylen::ui {

// Follows how ImGui reads its queue at the start of a frame, which it spreads over frames: a key that changes twice waits, a key that changes after a button waits, text waits once the pointer moved or a button changed, and while a field edits, a key that types no character waits after text and text waits after such a key.
PointerQueue::Trickle PointerQueue::readImGui(const ImGuiContext& state) {
    const ImGuiIO& io = state.IO;
    const bool interleaved = io.ConfigInputTrickleEventQueue && state.WantTextInputNextFrame == 1;
    Trickle trickle{.superClicksRight = io.ConfigMacOSXBehaviors, .superDown = io.KeySuper};
    std::bitset<ImGuiKey_NamedKey_COUNT> down;
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
        down[static_cast<std::size_t>(key - ImGuiKey_NamedKey_BEGIN)] = io.KeysData[key - ImGuiKey_NamedKey_BEGIN].Down;
    }

    std::bitset<ImGuiKey_NamedKey_COUNT> changed;
    bool typesNothing = false;
    for (const ImGuiInputEvent& event : state.InputEventsQueue) {
        if (event.Type == ImGuiInputEventType_Key && event.Key.Key == ImGuiMod_Super) {
            trickle.superDown = event.Key.Down;
        }

        if (trickle.stopped) {
            continue;
        }

        switch (event.Type) {
        case ImGuiInputEventType_MousePos:
            trickle.stopped = trickle.buttons != 0 || trickle.wheeled || trickle.keyChanged || trickle.textInput;
            trickle.moved = !trickle.stopped;
            break;
        case ImGuiInputEventType_MouseButton: {
            const std::uint32_t bit = 1U << static_cast<std::uint32_t>(event.MouseButton.Button);
            const bool touch = event.MouseButton.MouseSource == ImGuiMouseSource_TouchScreen;
            trickle.stopped = (trickle.buttons & bit) != 0 || trickle.wheeled || (touch && trickle.moved);
            trickle.buttons |= trickle.stopped ? 0U : bit;
            break;
        }
        case ImGuiInputEventType_MouseWheel:
            trickle.stopped = trickle.moved || trickle.buttons != 0;
            trickle.wheeled = !trickle.stopped;
            break;
        case ImGuiInputEventType_Key: {
            const std::size_t index = indexOf(event.Key.Key);
            const bool differs = down[index] != event.Key.Down;
            const bool character = isCharacterKey(state, event.Key.Key, down);
            if ((differs && (changed[index] || trickle.buttons != 0)) || (interleaved && trickle.textInput && !character)) {
                trickle.stopped = true;
                break;
            }

            const bool changes = differs && !event.Key.Repeat;
            typesNothing = typesNothing || (interleaved && !character && (event.Key.Repeat || changes));
            trickle.keyChanged = trickle.keyChanged || changes;
            changed[index] = changed[index] || changes;
            down[index] = event.Key.Repeat ? down[index] : event.Key.Down;
            break;
        }
        case ImGuiInputEventType_Text:
            trickle.stopped = trickle.buttons != 0 || trickle.moved || trickle.wheeled || (interleaved && typesNothing);
            trickle.textInput = trickle.textInput || (interleaved && !trickle.stopped);
            break;
        case ImGuiInputEventType_Focus:
            trickle.focusLost = !event.AppFocused.Focused;
            break;
        default:
            break;
        }
    }

    return trickle;
}

bool PointerQueue::isCharacterKey(const ImGuiContext& state, ImGuiKey key, const std::bitset<ImGuiKey_NamedKey_COUNT>& down) {
    const bool control = down[indexOf(ImGuiMod_Ctrl)];
    const bool alt = down[indexOf(ImGuiMod_Alt)];
    if ((control && !alt) || (state.IO.ConfigMacOSXBehaviors && control) || (key & ImGuiMod_Mask_) != 0) {
        return false;
    }

    return state.KeysMayBeCharInput.TestBit(key);
}

// A modifier reaches ImGui as its flag, whose state ImGui keeps in a key of its own.
std::size_t PointerQueue::indexOf(ImGuiKey key) {
    const ImGuiKey named = (key & ImGuiMod_Mask_) != 0 ? ImGui::ConvertSingleModFlagToKey(key) : key;
    return static_cast<std::size_t>(named - ImGuiKey_NamedKey_BEGIN);
}

PointerQueue::State PointerQueue::readState(const PointerFrame& frame) noexcept {
    State state{.position = frame.getPosition()};
    for (std::size_t index = 0; index < PointerFrame::kButtonCount; ++index) {
        state.down[index] = frame.isDown(static_cast<input::MouseButton>(index));
    }

    return state;
}

PointerQueue::State PointerQueue::findLatest(const PointerFrame& frame) const noexcept {
    State state = readState(frame);
    for (const Entry& entry : entries) {
        const PointerFrame::Input& input = entry.input;
        if (input.kind == PointerFrame::Input::Kind::Position) {
            state.position = input.position;
        }
    }

    return state;
}

void PointerQueue::push(const Entry& entry, const PointerFrame& frame) {
    latestDevice = entry.input.device;
    Entry added = entry;
    std::optional<math::Vec2>& position = added.input.position;
    if (added.input.kind == PointerFrame::Input::Kind::Position) {
        if (position) {
            position = math::Vec2{std::floor(position->x), std::floor(position->y)};
        }

        if (findLatest(frame).position == position) {
            return;
        }
    }

    entries.push_back(added);
}

bool PointerQueue::hasButton() const noexcept {
    return std::ranges::any_of(entries, [](const Entry& entry) { return entry.input.kind == PointerFrame::Input::Kind::Button; });
}

std::span<const PointerQueue::Entry> PointerQueue::take(Trickle trickle, const PointerFrame& frame) {
    taken.clear();
    State latest = readState(frame);
    std::size_t read = 0;
    for (; read < entries.size() && !trickle.stopped; ++read) {
        Entry entry = entries[read];
        PointerFrame::Input& input = entry.input;
        if (input.kind == PointerFrame::Input::Kind::Position) {
            if (input.position == latest.position) {
                continue;
            }

            if (trickle.buttons != 0 || trickle.wheeled || trickle.keyChanged || trickle.textInput) {
                break;
            }

            trickle.moved = true;
            latest.position = input.position;
        } else if (input.kind == PointerFrame::Input::Kind::Button) {
            // ImGui reads a left press while Super is held as a right press, and the release of that press as a right release.
            bool superHeld = superClick;
            if (input.button == input::MouseButton::Left && superClick) {
                input.button = input::MouseButton::Right;
                superHeld = input.down;
            }

            const bool repeated = latest.down[static_cast<std::size_t>(input.button)] == input.down;
            if (!repeated && input.button == input::MouseButton::Left && input.down && trickle.superClicksRight && trickle.superDown) {
                input.button = input::MouseButton::Right;
                superHeld = true;
            }

            const std::size_t button = static_cast<std::size_t>(input.button);
            if (repeated || latest.down[button] == input.down) {
                superClick = superHeld;
                continue;
            }

            // A press waits for a frame after the pointer moved, so the item under the pointer hovers before it takes the press, and ImGui holds every button of a finger after a move.
            const std::uint32_t bit = 1U << button;
            const bool waitsForMove = trickle.moved && (input.device == PointerEvent::Device::Touch || input.down);
            if ((trickle.buttons & bit) != 0 || trickle.wheeled || waitsForMove) {
                break;
            }

            superClick = superHeld;
            trickle.buttons |= bit;
            latest.down[button] = input.down;
        } else {
            if (trickle.moved || trickle.buttons != 0) {
                break;
            }

            trickle.wheeled = true;
        }

        taken.push_back(entry);
    }

    entries.erase(entries.begin(), std::next(entries.begin(), static_cast<std::ptrdiff_t>(read)));
    return taken;
}

} // namespace haylen::ui
