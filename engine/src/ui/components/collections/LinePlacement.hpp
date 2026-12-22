#pragma once

#include <memory>

#include "ui/components/collections/CollectionPlacement.hpp"

namespace haylen::ui {

class SizeCache;

// Places the items in the lines of a layout, one item per line in a list or the cells of a row in a grid, where every item of a line takes the length of the line and the size cache keeps the offsets of the lines.
class LinePlacement final : public CollectionPlacement {
  public:
    LinePlacement(std::unique_ptr<CollectionLayout> lines, SizeCache& cache);

    void arrange(const CollectionLayout::Input& input) override;
    void arrangeFrom(const CollectionLayout::Input& input, std::size_t firstChanged) override;

    // A measured length moves the lines after it at once through the tree of the size cache.
    void measure(std::size_t index, float length) override;
    void settle() override {}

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
    std::unique_ptr<CollectionLayout> layout;
    SizeCache& sizes;
};

} // namespace haylen::ui
