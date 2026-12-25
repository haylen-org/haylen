#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The panes that the GUIs paint into in a frame, which stack the paint of the UI, clip it and tell which part of the screen takes the pointer. A pane is the GUIs of a layer, the GUIs under a modal presentation, a sheet that is not modal, an overlay such as a popup or a tooltip, a floating window, a message or the flight of a shared element. A pane that begins while another is open lies inside it: it takes its group and its input, and it draws where its stack places it. Each pane keeps its paint in the order the GUIs recorded it, with the clip at that point, and a frame replays the panes of a group in the order they stack. The storage of the panes and their commands is reused by the next frames, so a frame that paints what the frame before painted allocates nothing.
class Panes final {
  public:
    using Id = std::uint32_t;

    // Where a pane stacks among the panes of its group: the panes of the GUIs at the bottom in the order they begin, the floating windows over them by their rank, and the overlays, such as popups, messages and flights, on top in the order they begin.
    enum class Stack : std::uint8_t {
        Base,
        Floating,
        Front,
    };

    // A pane takes the pointer in its area unless it takes no input, and its paint is cut to its clip, or to its area without one. An inert pane and every pane inside it take no input, such as the GUIs under a modal presentation and their popups. The rank orders the panes of one stack, the higher on top. A pane that names another one in `over` draws right over it, under every pane that lies over that one, such as the edit menu of a field over the window that holds the field. A pane of a group draws only when that group replays, such as the GUIs of a view that leaves, which draw into the image of their view, and the panes without a group draw with the frame.
    struct Options {
        Id id = 0;
        math::Rect2D area{};
        std::optional<math::Rect2D> clip{};
        bool input = true;
        bool inert = false;
        Stack stack = Stack::Base;
        std::uint64_t rank = 0;
        const void* group = nullptr;
        std::optional<Id> over{};
    };

    // A command of the paint of a pane: a segment of a draw list to replay, a fade or a group of what follows until its pop, or the clip of an effect, with the place of its segment, fade or effect among those of the frame and the clip of the paint where it was recorded, in UI coordinates.
    struct Command {
        enum class Kind : std::uint8_t {
            Segment,
            PushFade,
            PopFade,
            PushGroup,
            PopGroup,
            PushEffectClip,
            PopEffectClip,
        };

        Kind kind = Kind::Segment;
        std::size_t index = 0;
        math::Rect2D clip{};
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

        // The pane that this one draws right over, or the pane itself, and its place among the panes over that one, which is 0 for the pane itself.
        Id base = 0;
        std::size_t raised = 0;
        bool drawn = false;
        std::vector<Command> commands;

        // The commands that the last draw of the pane replays, which a pane that opens again after it drew only adds to.
        std::size_t first = 0;
        std::size_t last = 0;
    };

    // The id of a pane named by a word and a key, such as the pane of the overlay of a node, which stays the same in every frame. The id hashes the name and then the key in two halves with FNV-1a.
    [[nodiscard]] static constexpr Id makeId(std::string_view name, std::uint64_t key = 0) noexcept {
        core::Fnv1a<Id> hash;
        hash.mix(name);
        hash.mix(static_cast<Id>(key));
        hash.mix(static_cast<Id>(key >> 32U));
        return hash.getValue();
    }

    // Keeps the panes that the last frame drew, which the pointer finds while the next frame builds, and forgets their paint. The display is the clip outside every pane, in UI coordinates.
    void beginFrame(const math::Rect2D& display);

    // Closes the panes that a frame which failed while it drew left open.
    void recover() noexcept;

    // Begins a pane, or opens again a pane that began in this frame and adds to its paint, which draws next over what the pane drew before when it drew already, such as the GUIs over a loading view, and ends the pane that began last.
    void begin(const Options& options);
    void end();

    [[nodiscard]] bool isOpen() const noexcept {
        return !open.empty();
    }

    // The pane that the GUIs paint into, or nothing outside every pane.
    [[nodiscard]] std::optional<Id> getCurrent() const noexcept;

    // Adds a command to the pane that is open.
    void record(const Command& command);

    // Clips what the GUIs paint from here until `popClip` to an area in UI coordinates within the clip around it. A pane clips its paint to its own clip, or to its area without one, whatever clips the paint around it.
    void pushClip(const math::Rect2D& area);
    void popClip();

    // The clip of the paint at this point, which is the display outside every pane.
    [[nodiscard]] math::Rect2D getClip() const noexcept {
        return clips.empty() ? display : clips.back();
    }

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

    // Takes the panes of a group with paint that has not drawn yet in the order they stack, whose paint then counts as drawn.
    void takeGroup(const void* group, std::vector<const Pane*>& taken);

    // The pane that takes the pointer at a point, the topmost pane with input that drew there in the last frame that drew, or in the frame being built once it drew.
    [[nodiscard]] std::optional<Id> findAt(math::Vec2 point, bool frameActive) const noexcept;

    // The pane that a pane which `findAt` found draws right over, or the pane itself.
    [[nodiscard]] Id findBase(Id id, bool frameActive) const noexcept;

  private:
    struct Shown {
        Id id = 0;
        Id base = 0;
        math::Rect2D area{};
        bool input = true;
    };

    std::vector<Pane> panes;
    std::size_t used = 0;
    std::vector<std::size_t> open;
    std::vector<math::Rect2D> clips;
    math::Rect2D display;
    std::uint64_t lastRank = 0;

    // The panes in the order they drew in the frame being built and in the last frame, from the bottom.
    std::vector<Shown> drawing;
    std::vector<Shown> shown;
};

} // namespace haylen::ui
