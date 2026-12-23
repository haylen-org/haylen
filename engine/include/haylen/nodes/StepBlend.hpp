#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::nodes {

// The places of the nodes of a tree that draw between the fixed steps, which `nodes2d::NodeTree2D` and `nodes3d::NodeTree3D` each keep with the local placement of their dimension, a struct with `position`, `rotation`, `scale` and a static `lerp`. The local state of a node always holds what the last step gave it, and a frame draws the node between where the step found it and where the step left it, so the motion of the steps is smooth at any frame rate.
template <typename Placement> class StepBlend {
  public:
    // Joins the node at the slot, which draws where it stands until the next step begins. A node that joined already starts again.
    void add(std::uint32_t slot) {
        if (slot >= places.size()) {
            places.resize(std::size_t{slot} + 1, kAbsent);
        }

        if (places[slot] == kAbsent) {
            places[slot] = static_cast<std::uint32_t>(entries.size());
            entries.push_back({.slot = slot});
            return;
        }

        settle(slot);
    }

    void remove(std::uint32_t slot) {
        if (!holds(slot)) {
            return;
        }

        const std::uint32_t place = places[slot];
        entries[place] = entries.back();
        places[entries[place].slot] = place;
        places[slot] = kAbsent;
        entries.pop_back();
    }

    [[nodiscard]] bool holds(std::uint32_t slot) const noexcept {
        return slot < places.size() && places[slot] != kAbsent;
    }

    // Draws the node where it stands until the next step begins.
    void settle(std::uint32_t slot) noexcept {
        if (holds(slot)) {
            Entry& entry = entries[places[slot]];
            entry.settled = true;
            entry.blended = false;
        }
    }

    // Begins a step: every node stands where its local state places it while the step runs. The call `read` returns the placement of a slot, and `change` hears of the slots that no longer draw between two steps.
    template <typename Read, typename Change> void begin(Read read, Change change) {
        for (Entry& entry : entries) {
            if (entry.blended) {
                entry.blended = false;
                change(entry.slot);
            }

            entry.previous = read(entry.slot);
            entry.settled = false;
        }

        stepped = true;
    }

    // Places the nodes that the last step moved at the share of the way between its start and its end, and calls `change` with their slots. The first blend after a step reads where the step left the nodes.
    template <typename Read, typename Change> void blend(float share, Read read, Change change) {
        blending = 0;
        for (Entry& entry : entries) {
            if (stepped) {
                entry.next = read(entry.slot);
            }

            if (entry.settled || entry.previous == entry.next) {
                continue;
            }

            entry.shown = Placement::lerp(entry.previous, entry.next, share);
            entry.blended = true;
            ++blending;
            change(entry.slot);
        }

        stepped = false;
    }

    // Whether the last blend placed a node between two steps, so another frame has more of its way to draw.
    [[nodiscard]] bool isBlending() const noexcept {
        return blending != 0;
    }

    // Returns where the node at the slot draws. A part of the placement that changed since the step draws as it is, so a node that something moves between the steps shows it at once.
    [[nodiscard]] Placement getShown(std::uint32_t slot, const Placement& local) const noexcept {
        const Entry& entry = entries[places[slot]];
        if (!entry.blended) {
            return local;
        }

        return {
            .position = local.position == entry.next.position ? entry.shown.position : local.position,
            .rotation = local.rotation == entry.next.rotation ? entry.shown.rotation : local.rotation,
            .scale = local.scale == entry.next.scale ? entry.shown.scale : local.scale,
        };
    }

    // Moves the kept positions of the node, such as when the origin of its tree moves.
    template <typename Move> void movePositions(std::uint32_t slot, Move move) {
        if (holds(slot)) {
            Entry& entry = entries[places[slot]];
            entry.previous.position = move(entry.previous.position);
            entry.next.position = move(entry.next.position);
            entry.shown.position = move(entry.shown.position);
        }
    }

  private:
    static constexpr std::uint32_t kAbsent = UINT32_MAX;

    // Where the last step found a node, where it left it and where the node draws, whether the node draws where it stands until the next step and whether `shown` holds.
    struct Entry {
        std::uint32_t slot = 0;
        Placement previous{};
        Placement next{};
        Placement shown{};
        bool settled = true;
        bool blended = false;
    };

    std::vector<Entry> entries;

    // The place of the entry of each slot, or `kAbsent`.
    std::vector<std::uint32_t> places;
    std::size_t blending = 0;

    // Whether a step began since the last blend.
    bool stepped = false;
};

} // namespace haylen::nodes
