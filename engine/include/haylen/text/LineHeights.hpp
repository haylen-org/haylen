#pragma once

#include <cstddef>
#include <utility>
#include <vector>

namespace haylen::text {

// The heights of the lines of a view, measured for the lines that were laid out and estimated for the others, so a view of a long text finds the line at a height and the top of a line in logarithmic time without laying out every line. Lines count from zero, and the heights live in chunks whose sums a tree of sums adds up.
class LineHeights final {
  public:
    explicit LineHeights(float estimatedHeight = 0.0F, std::size_t lineCount = 0);

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] double getTotal() const noexcept;
    [[nodiscard]] float getEstimate() const noexcept;

    // Changes the estimate, and the height of every line that was never measured with it.
    void setEstimate(float value);

    [[nodiscard]] float get(std::size_t line) const;
    [[nodiscard]] bool isMeasured(std::size_t line) const;

    // Sets the measured height of a line.
    void set(std::size_t line, float height);

    // The distance from the top of the first line to the top of a line, where the line after the last one is the total.
    [[nodiscard]] double getTop(std::size_t line) const;

    // The line that holds a distance from the top, the first line above it and the last line below it.
    [[nodiscard]] std::size_t findLine(double top) const;

    // Replaces `removed` lines from a line with `added` lines of the estimated height, as an edit that joins or splits lines does.
    void splice(std::size_t line, std::size_t removed, std::size_t added);

  private:
    struct Chunk {
        std::vector<float> heights;
        std::vector<bool> measured;
        double sum = 0.0;
    };

    static constexpr std::size_t kChunkSize = 512;

    [[nodiscard]] std::pair<std::size_t, std::size_t> locate(std::size_t line) const;
    void requireLine(std::size_t line) const;
    void rebuild();
    void addToTree(std::size_t chunk, double delta) noexcept;
    [[nodiscard]] double sumBefore(std::size_t chunk) const noexcept;

    float estimate = 0.0F;
    std::size_t lines = 0;
    std::vector<Chunk> chunks;
    std::vector<std::size_t> firstLines;
    std::vector<double> tree;
};

} // namespace haylen::text
