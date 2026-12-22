#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include "ui/components/collections/CollectionPlacement.hpp"

namespace haylen::ui {

class SizeCache;

// Places each item in the lane across the axis that ends first, at the end of that lane, so items of different lengths fill the lanes without holes, as a staggered grid does. An item whose type spans more than one lane takes the whole line below the longest lane, as a section header does. Items join the lanes in their order, so their starts never go back and the start of an item and the farthest end of the items up to it each find an offset by a binary search, while the order in which a reader and the focus move stays the order of the items.
class StaggeredPlacement final : public CollectionPlacement {
  public:
    explicit StaggeredPlacement(SizeCache& cache);

    void arrange(const CollectionLayout::Input& input) override;
    void arrangeFrom(const CollectionLayout::Input& input, std::size_t firstChanged) override;

    // A length that changed moves the items from that item on, which `settle` places again once for every length that a frame measured.
    void measure(std::size_t index, float length) override;
    void settle() override;

    [[nodiscard]] double getOffset(std::size_t index) const override;
    [[nodiscard]] float getExtent(std::size_t index) const override;
    [[nodiscard]] CollectionLayout::Slot getSlot(std::size_t index) const override;
    [[nodiscard]] double getTotal() const override;
    [[nodiscard]] Range findRange(double start, double end) const override;
    [[nodiscard]] Range widen(const Range& range) const override;
    [[nodiscard]] std::size_t findFirstFrom(double offset, double settle) const override;
    [[nodiscard]] Place findPlace(double offset) const override;
    [[nodiscard]] std::optional<double> findNextStart(double offset) const override;
    [[nodiscard]] std::size_t findItemAt(double offset, float cross) const override;

  private:
    // The lane of an item that takes the whole line.
    static constexpr std::uint16_t kWholeLine = std::numeric_limits<std::uint16_t>::max();
    static constexpr std::size_t kSettled = std::numeric_limits<std::size_t>::max();

    void take(const CollectionLayout::Input& input);
    void placeFrom(std::size_t first);

    // Sets the end of every lane, the gap after it included, to where the items before an item left it.
    void restoreLanes(std::size_t index);
    [[nodiscard]] std::size_t findLane(float cross) const noexcept;

    SizeCache& sizes;
    std::size_t count = 0;
    std::size_t lanes = 1;
    float crossLength = 0.0F;
    float gap = 0.0F;
    float laneLength = 0.0F;

    // For every item its lane, its start and the farthest end of the items up to it, and the end of every lane while the items are placed.
    std::vector<std::uint16_t> itemLanes;
    std::vector<double> starts;
    std::vector<double> reach;
    std::vector<double> laneEnds;
    std::vector<bool> wholeLine;
    std::size_t moved = kSettled;
};

} // namespace haylen::ui
