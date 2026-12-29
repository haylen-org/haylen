#pragma once

#include <cstdint>
#include <optional>
#include <utility>

namespace haylen::particles {

// Pauses the particles of a node while no view shows them, for the rectangles of 2D and the boxes of 3D as the `Area`. Particles that leave every view first run on until they took their whole room once, which tells where they would show, and then hold still until a view reaches that room around their node.
template <typename Area> class OffscreenPause final {
  public:
    // A view shows the particles.
    void see() noexcept {
        seen = true;
    }

    // Starts an update of the seconds and tells whether the particles run in it, which they always do unless they `may` pause. They take their whole room in the seconds that they `settle` in, and a count of the bursts that code asked for that changed keeps them running for as long.
    [[nodiscard]] bool advance(float deltaSeconds, bool may, float settle, std::uint64_t asked) noexcept {
        const bool wanted = std::exchange(seen, false) || !may || asked != bursts;
        bursts = asked;
        if (wanted) {
            unseen = 0.0F;
            room.reset();
            paused = false;
            return true;
        }

        paused = unseen >= settle;
        unseen += paused ? 0.0F : deltaSeconds;
        return !paused;
    }

    // Whether the particles run unseen, so the areas that they take belong to their room.
    [[nodiscard]] bool isSettling() const noexcept {
        return !paused && unseen > 0.0F;
    }

    // Adds an area that the particles take, relative to their node.
    void take(const Area& area) noexcept {
        room = room ? room->merged(area) : area;
    }

    // Drops the room, for particles that nobody knows the area of.
    void forgetRoom() noexcept {
        room.reset();
    }

    [[nodiscard]] bool isPaused() const noexcept {
        return paused;
    }

    // The room of the particles around their node, or nothing for particles that showed nothing yet.
    [[nodiscard]] const std::optional<Area>& getRoom() const noexcept {
        return room;
    }

  private:
    std::optional<Area> room;
    std::uint64_t bursts = 0;
    float unseen = 0.0F;
    bool seen = false;
    bool paused = false;
};

} // namespace haylen::particles
