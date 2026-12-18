#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include <imgui.h>

#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerFrame.hpp"

namespace haylen::ui {

// The inputs of the pointer that the UI backend received and that no frame read yet, in the order they came. Each frame takes from the front the inputs that Dear ImGui reads in one frame by its rule, so the pointer frame of the UI and the items of ImGui read the same press, drag and release.
class PointerQueue final {
  public:
    // An input with what the backend keeps of it until a frame takes it: whether the release of a finger taps, which a finger that travelled past the slop or shared the screen never does, and whether ImGui hears it, which it does not for a pointer that a GUI took.
    struct Entry {
        PointerFrame::Input input;
        bool tap = false;
        bool imgui = true;
    };

    // What the inputs that ImGui reads before the queue in the frame changed, which holds back the inputs of the queue by the same rule, and whether ImGui reads a left press as a right press while Super is held, as it does on macOS.
    struct Trickle {
        std::uint32_t buttons = 0;
        bool moved = false;
        bool wheeled = false;
        bool keyChanged = false;
        bool textInput = false;
        bool stopped = false;
        bool focusLost = false;
        bool superClicksRight = false;
        bool superDown = false;
    };

    // Walks the queue of ImGui, which holds the keys, the text and the focus of the window that came since the last frame, by the rule that ImGui reads it with, and returns what the walk changed, which the inputs of the pointer that follow it in the frame read on from.
    [[nodiscard]] static Trickle readImGui(const ImGuiContext& state);

    // Adds an input, which drops a position where the pointer already stands, as ImGui drops it. A position keeps whole units, as ImGui keeps it.
    void push(const Entry& entry, const PointerFrame& frame);

    // Takes the inputs of the frame from the front of the queue, without the duplicates that ImGui drops and with the button that ImGui reads, valid until the next take.
    std::span<const Entry> take(Trickle trickle, const PointerFrame& frame);

    [[nodiscard]] bool empty() const noexcept {
        return entries.empty();
    }
    [[nodiscard]] bool hasButton() const noexcept;

    // The device of the latest input, which a position that the backend adds by itself keeps.
    [[nodiscard]] PointerEvent::Device getDevice() const noexcept {
        return latestDevice;
    }

  private:
    // The keys of ImGui that may type a character, which ImGui reads apart from text while a field edits, unless a modifier that never types is held.
    [[nodiscard]] static bool isCharacterKey(const ImGuiContext& state, ImGuiKey key, const std::bitset<ImGuiKey_NamedKey_COUNT>& down);
    [[nodiscard]] static std::size_t indexOf(ImGuiKey key);

    // Where the pointer stands and which buttons are down after the inputs read so far.
    struct State {
        std::optional<math::Vec2> position;
        std::array<bool, PointerFrame::kButtonCount> down{};
    };

    [[nodiscard]] static State readState(const PointerFrame& frame) noexcept;
    [[nodiscard]] State findLatest(const PointerFrame& frame) const noexcept;

    std::vector<Entry> entries;
    std::vector<Entry> taken;
    PointerEvent::Device latestDevice = PointerEvent::Device::Mouse;

    // A left press that ImGui read as a right press lets go as a right press too.
    bool superClick = false;
};

} // namespace haylen::ui
