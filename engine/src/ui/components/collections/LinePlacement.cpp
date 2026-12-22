#include "ui/components/collections/LinePlacement.hpp"

#include <algorithm>
#include <utility>

#include "ui/components/collections/SizeCache.hpp"

namespace haylen::ui {

LinePlacement::LinePlacement(std::unique_ptr<CollectionLayout> lines, SizeCache& cache) : layout(std::move(lines)), sizes(cache) {}

void LinePlacement::arrange(const CollectionLayout::Input& input) {
    layout->arrange(input, 0);
    sizes.arrange(*layout, input.gap);
}

void LinePlacement::arrangeFrom(const CollectionLayout::Input& input, std::size_t firstChanged) {
    layout->arrange(input, firstChanged);
    sizes.arrangeFrom(*layout, input.gap, layout->getLine(std::min(firstChanged, input.count - 1)));
}

void LinePlacement::measure(std::size_t index, float length) {
    sizes.measure(index, length);
}

double LinePlacement::getOffset(std::size_t index) const {
    return sizes.getLineOffset(layout->getLine(index));
}

float LinePlacement::getExtent(std::size_t index) const {
    return sizes.getLineLength(layout->getLine(index));
}

CollectionLayout::Slot LinePlacement::getSlot(std::size_t index) const {
    return layout->getSlot(index);
}

double LinePlacement::getTotal() const {
    return sizes.getTotal();
}

CollectionPlacement::Range LinePlacement::findRange(double start, double end) const {
    const std::size_t firstLine = sizes.findLine(start);
    const std::size_t lastLine = sizes.findLine(end);
    return {.first = layout->getFirstIndex(firstLine), .last = layout->getFirstIndex(lastLine + 1) - 1};
}

CollectionPlacement::Range LinePlacement::widen(const Range& range) const {
    const std::size_t firstLine = layout->getLine(range.first);
    const std::size_t lastLine = layout->getLine(range.last);
    const std::size_t lines = sizes.getLineCount();
    return {.first = layout->getFirstIndex(firstLine > 0 ? firstLine - 1 : 0), .last = layout->getFirstIndex(std::min(lastLine + 2, lines)) - 1};
}

std::size_t LinePlacement::findFirstFrom(double offset, double settle) const {
    std::size_t line = sizes.findLine(offset);
    if (sizes.getLineOffset(line) < offset - settle && line + 1 < sizes.getLineCount()) {
        ++line;
    }

    return layout->getFirstIndex(line);
}

CollectionPlacement::Place LinePlacement::findPlace(double offset) const {
    const std::size_t line = sizes.findLine(offset);
    return {.start = sizes.getLineOffset(line), .length = sizes.getLineLength(line)};
}

std::optional<double> LinePlacement::findNextStart(double offset) const {
    const std::size_t line = sizes.findLine(offset);
    if (line + 1 >= sizes.getLineCount()) {
        return std::nullopt;
    }

    return sizes.getLineOffset(line + 1);
}

// The item of the line whose slot the point lies before across the axis, or the last item of the line.
std::size_t LinePlacement::findItemAt(double offset, float cross) const {
    const std::size_t line = sizes.findLine(offset);
    const std::size_t first = layout->getFirstIndex(line);
    const std::size_t last = layout->getFirstIndex(line + 1) - 1;
    for (std::size_t index = first; index < last; ++index) {
        const CollectionLayout::Slot slot = layout->getSlot(index);
        if (cross < slot.crossStart + slot.crossLength) {
            return index;
        }
    }

    return last;
}

} // namespace haylen::ui
