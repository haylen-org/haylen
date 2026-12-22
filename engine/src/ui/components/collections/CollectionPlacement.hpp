#pragma once

#include <cstddef>
#include <optional>

#include "ui/components/collections/CollectionLayout.hpp"

namespace haylen::ui {

// Places the items of a collection along its axis and across it: in lines that share their length, as lists and grids do, or in lanes that each item joins at its own offset, as a staggered grid does. Offsets count from the start of the first item, every query needs at least one item, and the collection asks only through this interface, so its window, its focus, its drags, its snapping and its sticky items follow the places that the placement gives.
class CollectionPlacement {
  public:
    // The first and last items of a stretch of the content.
    struct Range {
        std::size_t first = 0;
        std::size_t last = 0;
    };

    // A stretch of the content that snapping rests on: a line, or an item of a lane.
    struct Place {
        double start = 0.0;
        float length = 0.0F;
    };

    virtual ~CollectionPlacement() = default;

    virtual void arrange(const CollectionLayout::Input& input) = 0;

    // Places the items again from the first one that an insertion, a removal or a move changed, which keeps the items before it where they were.
    virtual void arrangeFrom(const CollectionLayout::Input& input, std::size_t firstChanged) = 0;

    // Records the length of an item that was laid out. The items it moves take their places now or once `settle` runs.
    virtual void measure(std::size_t index, float length) = 0;

    // Places the items that lengths measured since the last call moved, all at once after a frame measured its cells. Items or estimates that changed since the last arrangement leave every item to the next one.
    virtual void settle() = 0;

    [[nodiscard]] virtual double getOffset(std::size_t index) const = 0;

    // The length that the cell of an item takes along the axis: the length of its line, or its own.
    [[nodiscard]] virtual float getExtent(std::size_t index) const = 0;
    [[nodiscard]] virtual CollectionLayout::Slot getSlot(std::size_t index) const = 0;
    [[nodiscard]] virtual double getTotal() const = 0;

    // The first and last items whose places reach into the stretch from `start` to `end`, the first or last items for a stretch before or after them.
    [[nodiscard]] virtual Range findRange(double start, double end) const = 0;

    // Adds the next places on each side of a range, a line, or the next item of every lane, so the item next to every item in it in each direction is in the range too.
    [[nodiscard]] virtual Range widen(const Range& range) const = 0;

    // The first item that starts at or after an offset, within the distance that a place settles in.
    [[nodiscard]] virtual std::size_t findFirstFrom(double offset, double settle) const = 0;

    // The place at an offset, and the start of the place after it, or nothing after the last place.
    [[nodiscard]] virtual Place findPlace(double offset) const = 0;
    [[nodiscard]] virtual std::optional<double> findNextStart(double offset) const = 0;

    // The item under a point at an offset along the axis and a distance across it from the start of the cells, or the item nearest to it along its line or its lane.
    [[nodiscard]] virtual std::size_t findItemAt(double offset, float cross) const = 0;
};

} // namespace haylen::ui
