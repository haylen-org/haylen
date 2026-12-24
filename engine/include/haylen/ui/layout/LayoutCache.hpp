#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class LayoutContext;

// What a node keeps of its layout, inside the node and without the heap: its last measures, each with the constraints it answered, and the rectangle it was last arranged in. A request finds a measure that answered the same constraints on the pixel grid, or an exact request a measure whose size it equals, while an earlier measure at other room never answers, since a node may take whatever room it is offered.
class LayoutCache final {
  public:
    static constexpr std::size_t kMeasures = 4;

    struct Measure {
        Constraints constraints;
        math::Vec2 size;
        std::optional<float> baseline;
        std::uint64_t revision = 0;
    };

    // Returns a measure that answers the constraints under the revision of the layout, or nothing.
    [[nodiscard]] const Measure* find(const LayoutContext& layout, const Constraints& constraints) const noexcept;

    // Keeps a measure, which takes the place of the oldest one once the ring is full.
    void store(const LayoutContext& layout, const Constraints& constraints, math::Vec2 size, std::optional<float> baseline) noexcept;

    // The measure the node worked out last, or null until it measures after a change, which tells the tools the room it was offered and the size it took.
    [[nodiscard]] const Measure* getLast() const noexcept {
        return count == 0 ? nullptr : &measures[(next + kMeasures - 1) % kMeasures];
    }

    // Forgets every measure and asks for the next arrange, as a change in the node or in a node inside it does.
    void invalidate() noexcept;

    // Whether the node waits for an arrange since it or a node inside it changed, or since it was made.
    [[nodiscard]] bool needsArrange() const noexcept {
        return arrangePending;
    }

    // Whether the last arrange placed the node in the rectangle under the revision of the layout, and nothing asked for the next one since.
    [[nodiscard]] bool isArranged(const LayoutContext& layout, const math::Rect2D& rect) const noexcept;

    // The rectangle of the last arrange, margin included, and whether one happened.
    [[nodiscard]] const std::optional<math::Rect2D>& getArranged() const noexcept {
        return arranged;
    }
    void setArranged(const LayoutContext& layout, const math::Rect2D& rect) noexcept;

  private:
    [[nodiscard]] static bool matches(const LayoutContext& layout, const Constraints& request, const Measure& measure) noexcept;

    std::array<Measure, kMeasures> measures{};
    std::uint8_t count = 0;
    std::uint8_t next = 0;
    std::optional<math::Rect2D> arranged;
    std::uint64_t arrangedRevision = 0;
    bool arrangePending = true;
};

} // namespace haylen::ui
