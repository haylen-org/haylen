#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::platform {

// The input that an embedded app heard in every frame of a run, with the seconds that each frame advanced, which `EmbeddedRuntime::startRecording` makes and `EmbeddedRuntime::play` plays back: its keys, characters, presses, fingers, pens, wheels and edits of text fields, the focus it gained and lost, and its gamepads. An app that starts the same way and reads nothing else that changes from run to run, such as the time of the day, an answer of the network or random numbers without a seed, then plays the same frames. `encode` writes it as a JSON document, for the files of a test or a report of a defect.
class EmbeddedRecording final {
  public:
    // A gamepad of the app as the app read it in a frame, in the slot that it has in the app around it, with the buttons that are down and those that went down since the frame before, which a tap between two frames let go of already.
    struct Gamepad {
        std::size_t slot = 0;
        bool connected = false;
        std::string name{};
        platform::GamepadLabels labels = platform::GamepadLabels::Unknown;
        std::array<bool, input::Controls::kGamepadButtonCount> buttons{};
        std::array<bool, input::Controls::kGamepadButtonCount> pressed{};
        std::array<float, input::Controls::kGamepadAxisCount> axes{};

        [[nodiscard]] bool operator==(const Gamepad&) const = default;
    };

    // What the app heard in a frame: the seconds the frame advanced, the input in its order, the gamepads that changed since the frame before and the frames that the app around it asked for in a second, which tell how much of a long frame the app plays. The time of an event counts from `kStart`, the moment the recording started, so the speeds of fingers come out the same whenever it plays.
    struct Frame {
        double seconds = 0.0;
        std::vector<Event> events{};
        std::vector<Gamepad> gamepads{};
        std::optional<int> hostFrameRate{};
    };

    // The moment the recording started in the times of its events, an hour in nanoseconds, so input that the system took shortly before still has a time.
    static constexpr std::uint64_t kStart = 3'600'000'000'000U;

    static constexpr std::size_t kMaxFrames = std::size_t{1} << 21U;

    // A recording of an app whose surface has the size in pixels, which the positions of its input count in.
    EmbeddedRecording(int surfaceWidth, int surfaceHeight) noexcept : width(surfaceWidth), height(surfaceHeight) {}

    // Tells whether a recording keeps the event: input of the player and the focus that the app gains and loses. The size of the surface and the state of the system belong to the app around it.
    [[nodiscard]] static bool keeps(const Event& event) noexcept;

    // Throws `std::length_error` past `kMaxFrames`.
    void add(Frame frame);

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] std::span<const Frame> getFrames() const noexcept {
        return frames;
    }

    // The seconds that all the frames advanced.
    [[nodiscard]] double getDuration() const noexcept;

    [[nodiscard]] std::string encode() const;

    // Throws `std::invalid_argument` for bytes that are no recording, with the value that is wrong.
    [[nodiscard]] static EmbeddedRecording decode(std::string_view bytes);

  private:
    static constexpr std::string_view kSubject = "recording of an embedded app";
    static constexpr std::int64_t kVersion = 2;

    using Buttons = std::array<bool, input::Controls::kGamepadButtonCount>;

    [[nodiscard]] static core::Json writeButtons(const Buttons& buttons);
    [[nodiscard]] static Buttons readButtons(const core::JsonReader& reader);
    [[nodiscard]] static core::Json writeEvent(const Event& event);
    [[nodiscard]] static core::Json writeGamepad(const Gamepad& gamepad);
    [[nodiscard]] static core::Json writePen(const Pen& pen);
    [[nodiscard]] static core::Json writeTouches(const Event& event);
    [[nodiscard]] static core::Json writeEdit(const TextInput::Edit& edit);
    [[nodiscard]] static core::Json writeVec(math::Vec2 value);

    // Writes a flag that is set, a vector that is not zero, and leaves the others out.
    static void writeFlag(core::Json& object, std::string_view key, bool value);
    static void writeVec(core::Json& object, std::string_view key, math::Vec2 value);

    [[nodiscard]] static Event readEvent(const core::JsonReader& reader);
    [[nodiscard]] static Gamepad readGamepad(const core::JsonReader& reader);
    [[nodiscard]] static Pen readPen(const core::JsonReader& reader);
    [[nodiscard]] static TextInput::Edit readEdit(const core::JsonReader& reader);

    // The number of a finger or a field, which may take every bit of 64.
    [[nodiscard]] static std::uint64_t readIdentifier(const core::JsonReader& reader);
    static void readTouches(const core::JsonReader& reader, Event& event);

    int width;
    int height;
    std::vector<Frame> frames;
};

} // namespace haylen::platform
