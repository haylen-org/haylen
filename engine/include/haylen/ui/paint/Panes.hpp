#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/paint/WindowPaint.hpp"

namespace haylen::ui {

// The panes that the GUIs paint into in a frame, which stack the paint of the UI, clip it and tell which part of the screen takes the pointer, so no GUI needs a window of Dear ImGui of its own. A pane is the GUIs of a layer, the GUIs under a modal presentation, a sheet that is not modal, an overlay such as a popup or a tooltip, a floating window, a message or the flight of a shared element. A pane that begins while another is open lies inside it: it takes its group and its input, and it draws where its stack places it. Each pane keeps its paint in the order the GUIs recorded it, with the clip at that point, and a frame replays the panes of a group in the order they stack. The storage of the panes and their commands is reused by the next frames, so a frame that paints what the frame before painted allocates nothing.
class Panes final {
  public:
    using Id = std::uint32_t;

    // Where a pane stacks among the panes of its group: the panes of the GUIs at the bottom in the order they begin, the floating windows over them by their rank, and the overlays, such as popups, messages and flights, on top in the order they begin.
    enum class Stack : std::uint8_t {
        Base,
        Floating,
        Front,
    };

    // A pane takes the pointer in its area unless it takes no input, and its paint is cut to its clip, or to its area without one. An inert pane and every pane inside it take no input, such as the GUIs under a modal presentation and their popups. The rank orders the panes of one stack, the higher on top. A pane of a group draws only when that group replays, such as the GUIs of a view that leaves, which draw into the image of their view, and the panes without a group draw with the frame.
    struct Options {
        Id id = 0;
        math::Rect2D area{};
        std::optional<math::Rect2D> clip;
        bool input = true;
        bool inert = false;
        Stack stack = Stack::Base;
        std::uint64_t rank = 0;
        const void* group = nullptr;
    };

    struct Pane {
        Id id = 0;
        math::Rect2D area{};
        bool input = true;
        bool inert = false;
        Stack stack = Stack::Base;
        std::uint64_t rank = 0;
        const void* group = nullptr;
        std::size_t order = 0;
        bool drawn = false;
        std::vector<WindowPaint::Command> commands;
    };

    // The id of a pane named by a word and a key, such as the pane of the overlay of a node, which stays the same in every frame. The id hashes the name and then the key with FNV-1a.
    [[nodiscard]] static constexpr Id makeId(std::string_view name, std::uintptr_t key = 0) noexcept {
        Id hash = kHashBasis;
        for (const char letter : name) {
            hash = (hash ^ static_cast<std::uint8_t>(letter)) * kHashPrime;
        }

        for (std::size_t shift = 0; shift < sizeof(key) * 8; shift += 8) {
            hash = (hash ^ static_cast<std::uint8_t>(key >> shift)) * kHashPrime;
        }

        return hash;
    }

    // Keeps the panes that the last frame drew, which the pointer finds while the next frame builds, and forgets their paint.
    void beginFrame();

    // Closes the panes that a frame which failed while it drew left open.
    void recover() noexcept;

    // Begins a pane, or opens again a pane that began in this frame and adds to its paint, and ends the pane that began last.
    void begin(const Options& options);
    void end();

    [[nodiscard]] bool isOpen() const noexcept {
        return !open.empty();
    }

    // The pane that the GUIs paint into, or nothing outside every pane.
    [[nodiscard]] std::optional<Id> getCurrent() const noexcept;

    // Adds a command to the pane that is open.
    void record(const WindowPaint::Command& command);

    // The panes that began in this frame, in the order they began.
    [[nodiscard]] std::span<const Pane> getPanes() const noexcept {
        return {panes.data(), used};
    }

    // The pane of an id that began in this frame.
    [[nodiscard]] const Pane* find(Id id) const noexcept;

    // Takes the next rank of a floating pane, which places it above every floating pane that took one before.
    [[nodiscard]] std::uint64_t takeRank() noexcept {
        return ++lastRank;
    }

    // Takes the panes of a group that have not drawn yet in the order they stack, which then count as drawn.
    void takeGroup(const void* group, std::vector<const Pane*>& taken);

    // The pane that takes the pointer at a point, the topmost pane with input that drew there in the last frame that drew, or in the frame being built once it drew.
    [[nodiscard]] std::optional<Id> findAt(math::Vec2 point, bool frameActive) const noexcept;

  private:
    static constexpr Id kHashBasis = 2166136261U;
    static constexpr Id kHashPrime = 16777619U;

    struct Shown {
        Id id = 0;
        math::Rect2D area{};
        bool input = true;
    };

    std::vector<Pane> panes;
    std::size_t used = 0;
    std::vector<std::size_t> open;
    std::uint64_t lastRank = 0;

    // The panes in the order they drew in the frame being built and in the last frame, from the bottom.
    std::vector<Shown> drawing;
    std::vector<Shown> shown;
};

} // namespace haylen::ui
