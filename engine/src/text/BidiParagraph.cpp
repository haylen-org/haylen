#include "haylen/text/BidiParagraph.hpp"

#include <stdexcept>

#include <SheenBidi/SheenBidi.h>

namespace haylen::text {

// SheenBidi reads the text in place, so the paragraph keeps its analysis objects alive together.
struct BidiParagraph::Analysis {
    std::unique_ptr<const _SBAlgorithm, decltype(&SBAlgorithmRelease)> algorithm{nullptr, &SBAlgorithmRelease};
    std::unique_ptr<const _SBParagraph, decltype(&SBParagraphRelease)> paragraph{nullptr, &SBParagraphRelease};
    bool rightToLeft = false;
};

BidiParagraph::BidiParagraph() : analysis(std::make_unique<Analysis>()) {}

BidiParagraph::BidiParagraph(std::u32string_view text, Direction direction) : BidiParagraph() {
    analyze(text, direction);
}

// An empty paragraph reads in the direction it was given, and left to right when that is automatic.
void BidiParagraph::analyze(std::u32string_view text, Direction direction) {
    analysis->paragraph.reset();
    analysis->algorithm.reset();
    analysis->rightToLeft = direction == Direction::RightToLeft;

    if (text.empty()) {
        return;
    }

    const SBCodepointSequence sequence{SBStringEncodingUTF32, text.data(), text.size()};
    analysis->algorithm.reset(SBAlgorithmCreate(&sequence));
    SBLevel base = SBLevelDefaultLTR;
    if (direction == Direction::RightToLeft) {
        base = 1;
    } else if (direction == Direction::LeftToRight) {
        base = 0;
    }

    analysis->paragraph.reset(SBAlgorithmCreateParagraph(analysis->algorithm.get(), 0, text.size(), base));

    if (SBParagraphGetLength(analysis->paragraph.get()) != text.size()) {
        analysis->paragraph.reset();
        throw std::invalid_argument("Text laid out as one paragraph cannot hold a paragraph separator before its end.");
    }

    analysis->rightToLeft = SBParagraphGetBaseLevel(analysis->paragraph.get()) % 2 != 0;
}

BidiParagraph::~BidiParagraph() = default;

bool BidiParagraph::isRightToLeft() const noexcept {
    return analysis->rightToLeft;
}

std::uint8_t BidiParagraph::getLevel(std::size_t index) const noexcept {
    return analysis->paragraph ? SBParagraphGetLevelsPtr(analysis->paragraph.get())[index] : 0;
}

void BidiParagraph::findVisualRuns(std::size_t begin, std::size_t end, std::vector<Run>& runs) const {
    runs.clear();
    if (!analysis->paragraph || begin >= end) {
        return;
    }

    const std::unique_ptr<const _SBLine, decltype(&SBLineRelease)> line(SBParagraphCreateLine(analysis->paragraph.get(), begin, end - begin), &SBLineRelease);
    const SBRun* found = SBLineGetRunsPtr(line.get());
    const SBUInteger count = SBLineGetRunCount(line.get());
    for (SBUInteger index = 0; index < count; ++index) {
        runs.push_back({.begin = found[index].offset, .end = found[index].offset + found[index].length, .level = found[index].level});
    }
}

} // namespace haylen::text
