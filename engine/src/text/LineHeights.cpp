#include "haylen/text/LineHeights.hpp"

#include <algorithm>
#include <bit>
#include <format>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <tuple>

namespace haylen::text {

LineHeights::LineHeights(float estimatedHeight, std::size_t lineCount) {
    setEstimate(estimatedHeight);
    splice(0, 0, lineCount);
}

std::size_t LineHeights::size() const noexcept {
    return lines;
}

double LineHeights::getTotal() const noexcept {
    return sumBefore(chunks.size());
}

float LineHeights::getEstimate() const noexcept {
    return estimate;
}

void LineHeights::setEstimate(float value) {
    if (!(value >= 0.0F) || value > std::numeric_limits<float>::max()) {
        throw std::invalid_argument("The estimated height of a line must be zero or more.");
    }

    estimate = value;
    for (Chunk& chunk : chunks) {
        chunk.sum = 0.0;
        for (std::size_t index = 0; index < chunk.heights.size(); ++index) {
            if (!chunk.measured[index]) {
                chunk.heights[index] = estimate;
            }

            chunk.sum += chunk.heights[index];
        }
    }

    rebuild();
}

float LineHeights::get(std::size_t line) const {
    requireLine(line);
    const auto [chunk, index] = locate(line);
    return chunks[chunk].heights[index];
}

bool LineHeights::isMeasured(std::size_t line) const {
    requireLine(line);
    const auto [chunk, index] = locate(line);
    return chunks[chunk].measured[index];
}

void LineHeights::set(std::size_t line, float height) {
    requireLine(line);
    if (!(height >= 0.0F) || height > std::numeric_limits<float>::max()) {
        throw std::invalid_argument(std::format("The height of line {} must be zero or more.", line));
    }

    const auto [chunk, index] = locate(line);
    Chunk& target = chunks[chunk];
    const double delta = static_cast<double>(height) - target.heights[index];
    target.heights[index] = height;
    target.measured[index] = true;
    target.sum += delta;
    addToTree(chunk, delta);
}

double LineHeights::getTop(std::size_t line) const {
    if (line == lines) {
        return getTotal();
    }

    requireLine(line);
    const auto [chunk, index] = locate(line);
    double top = sumBefore(chunk);
    for (std::size_t before = 0; before < index; ++before) {
        top += chunks[chunk].heights[before];
    }

    return top;
}

// The tree of sums finds the chunk that holds the height by descending its powers of two, and the chunk finds the line by adding its heights.
std::size_t LineHeights::findLine(double top) const {
    if (lines == 0) {
        throw std::out_of_range("A view without lines has no line at any height.");
    }

    std::size_t chunk = 0;
    double remaining = top;
    std::size_t step = std::bit_floor(tree.size());
    while (step > 0) {
        const std::size_t next = chunk + step;
        if (next <= tree.size() && tree[next - 1] <= remaining) {
            chunk = next;
            remaining -= tree[next - 1];
        }

        step /= 2;
    }

    if (chunk == chunks.size()) {
        return lines - 1;
    }

    const std::vector<float>& heights = chunks[chunk].heights;
    for (std::size_t index = 0; index < heights.size(); ++index) {
        if (remaining < heights[index]) {
            return firstLines[chunk] + index;
        }

        remaining -= heights[index];
    }

    return std::min(firstLines[chunk] + heights.size(), lines - 1);
}

// The lines go away from the chunk of the line onward, the new lines join that chunk, and a chunk that grew too long splits.
void LineHeights::splice(std::size_t line, std::size_t removed, std::size_t added) {
    if (line > lines || removed > lines - line) {
        throw std::out_of_range(std::format("The lines from {} to {} lie outside the {} lines of the view.", line, line + removed, lines));
    }

    if (chunks.empty()) {
        chunks.emplace_back();
    }

    std::size_t first = chunks.size() - 1;
    std::size_t offset = chunks.back().heights.size();
    if (line < lines) {
        std::tie(first, offset) = locate(line);
    }

    std::size_t remaining = removed;
    std::size_t chunk = first;
    std::size_t start = offset;
    while (remaining > 0) {
        Chunk& target = chunks[chunk];
        const std::size_t taken = std::min(remaining, target.heights.size() - start);
        const auto begin = static_cast<std::ptrdiff_t>(start);
        const auto end = static_cast<std::ptrdiff_t>(start + taken);
        target.heights.erase(target.heights.begin() + begin, target.heights.begin() + end);
        target.measured.erase(target.measured.begin() + begin, target.measured.begin() + end);
        remaining -= taken;
        ++chunk;
        start = 0;
    }

    Chunk& target = chunks[first];
    target.heights.insert(target.heights.begin() + static_cast<std::ptrdiff_t>(offset), added, estimate);
    target.measured.insert(target.measured.begin() + static_cast<std::ptrdiff_t>(offset), added, false);
    lines = lines - removed + added;

    std::vector<Chunk> pieces;
    while (target.heights.size() > kChunkSize) {
        const auto cut = static_cast<std::ptrdiff_t>(target.heights.size() - kChunkSize);
        Chunk piece{.heights = {target.heights.begin() + cut, target.heights.end()}, .measured = {target.measured.begin() + cut, target.measured.end()}};
        target.heights.erase(target.heights.begin() + cut, target.heights.end());
        target.measured.erase(target.measured.begin() + cut, target.measured.end());
        pieces.push_back(std::move(piece));
    }

    std::ranges::reverse(pieces);
    chunks.insert(chunks.begin() + static_cast<std::ptrdiff_t>(first) + 1, std::make_move_iterator(pieces.begin()), std::make_move_iterator(pieces.end()));
    const std::size_t touched = std::max(chunk, first + 1) + pieces.size();
    for (std::size_t index = first; index < std::min(touched, chunks.size()); ++index) {
        Chunk& measuredChunk = chunks[index];
        measuredChunk.sum = 0.0;
        for (const float height : measuredChunk.heights) {
            measuredChunk.sum += height;
        }
    }

    std::erase_if(chunks, [](const Chunk& candidate) { return candidate.heights.empty(); });
    rebuild();
}

std::pair<std::size_t, std::size_t> LineHeights::locate(std::size_t line) const {
    const auto after = std::ranges::upper_bound(firstLines, line);
    const auto chunk = static_cast<std::size_t>(std::distance(firstLines.begin(), after)) - 1;
    return {chunk, line - firstLines[chunk]};
}

void LineHeights::requireLine(std::size_t line) const {
    if (line >= lines) {
        throw std::out_of_range(std::format("Line {} lies outside the {} lines of the view.", line, lines));
    }
}

// Builds the first line of every chunk and the tree of sums, where each node holds the sum of the chunks of its lowest bit.
void LineHeights::rebuild() {
    firstLines.resize(chunks.size());
    tree.assign(chunks.size(), 0.0);
    std::size_t first = 0;
    for (std::size_t index = 0; index < chunks.size(); ++index) {
        firstLines[index] = first;
        first += chunks[index].heights.size();
        tree[index] += chunks[index].sum;
        const std::size_t parent = index | (index + 1);
        if (parent < tree.size()) {
            tree[parent] += tree[index];
        }
    }
}

void LineHeights::addToTree(std::size_t chunk, double delta) noexcept {
    for (std::size_t index = chunk; index < tree.size(); index |= index + 1) {
        tree[index] += delta;
    }
}

double LineHeights::sumBefore(std::size_t chunk) const noexcept {
    double sum = 0.0;
    for (std::size_t end = chunk; end > 0; end &= end - 1) {
        sum += tree[end - 1];
    }

    return sum;
}

} // namespace haylen::text
