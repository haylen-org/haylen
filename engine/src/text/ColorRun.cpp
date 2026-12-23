#include "haylen/text/ColorRun.hpp"

#include <stdexcept>

namespace haylen::text {

void ColorRun::check(std::span<const ColorRun> runs) {
    for (std::size_t index = 0; index < runs.size(); ++index) {
        const bool ordered = runs[index].begin <= runs[index].end && (index == 0 || runs[index - 1].end <= runs[index].begin);
        if (!ordered) {
            throw std::invalid_argument("The colors of a text are ranges that each end after they begin and follow each other in the order of the text without overlapping.");
        }
    }
}

} // namespace haylen::text
