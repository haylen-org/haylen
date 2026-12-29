#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/LineDiff.hpp"
#include "text/HunkMapper.hpp"

namespace haylen::text {

class HunkMapperTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::string> getLines(const Document& document) {
        std::vector<std::string> lines;
        for (std::size_t line = 0; line < document.getLineCount(); ++line) {
            lines.push_back(document.getLine(line));
        }

        return lines;
    }

    // Builds the lines after from the lines before and the hunks, or nothing when the hunks overlap or run past the lines.
    [[nodiscard]] static std::vector<std::string> apply(const std::vector<std::string>& before, const std::vector<std::string>& after, const std::vector<LineDiff::Hunk>& hunks) {
        std::vector<std::string> built;
        std::size_t line = 0;
        for (const LineDiff::Hunk& hunk : hunks) {
            if (hunk.beforeFirst < line || hunk.beforeFirst + hunk.beforeCount > before.size() || hunk.afterFirst + hunk.afterCount > after.size()) {
                return {};
            }

            built.insert(built.end(), before.begin() + static_cast<std::ptrdiff_t>(line), before.begin() + static_cast<std::ptrdiff_t>(hunk.beforeFirst));
            const auto first = after.begin() + static_cast<std::ptrdiff_t>(hunk.afterFirst);
            built.insert(built.end(), first, first + static_cast<std::ptrdiff_t>(hunk.afterCount));
            line = hunk.beforeFirst + hunk.beforeCount;
        }

        built.insert(built.end(), before.begin() + static_cast<std::ptrdiff_t>(line), before.end());
        return built;
    }

    [[nodiscard]] static std::string makeText(std::mt19937& random, std::size_t lines) {
        std::string text;
        for (std::size_t line = 0; line < lines; ++line) {
            text += (line == 0 ? "" : "\n") + std::to_string(random() % 5);
        }

        return text;
    }
};

// Through edits of one range or of several, the hunks still turn the lines before into the edited lines.
TEST_F(HunkMapperTest, StillTurnsTheDocumentBeforeIntoTheEditedOne) {
    std::mt19937 random(11);
    for (int round = 0; round < 500; ++round) {
        const Document before(makeText(random, 12));
        Document after(makeText(random, 12));
        LineDiff diff;
        diff.setBefore(before);
        const std::span<const LineDiff::Hunk> found = diff.compare(after);
        std::vector<LineDiff::Hunk> hunks(found.begin(), found.end());
        for (int edit = 0; edit < 4; ++edit) {
            std::vector<ChangeSet::Change> list;
            std::size_t from = random() % 4;
            while (from < after.size() && list.size() < 3) {
                const std::size_t to = std::min(after.size(), from + random() % 6);
                list.push_back({.from = from, .to = to, .text = random() % 2 == 0 ? makeText(random, random() % 3) : "x\n"});
                from = to + 1 + random() % 8;
            }

            const ChangeSet changes(after.size(), list);
            HunkMapper::edit(hunks, changes, after);
            after = changes.apply(after);
            ASSERT_EQ(apply(getLines(before), getLines(after), hunks), getLines(after)) << "Round " << round;
        }
    }
}

} // namespace haylen::text
