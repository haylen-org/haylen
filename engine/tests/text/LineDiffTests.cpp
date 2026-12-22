#include <gtest/gtest.h>

#include <cstddef>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "haylen/text/Document.hpp"
#include "haylen/text/LineDiff.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::text {

class LineDiffTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::vector<LineDiff::Hunk> compare(const std::string& before, const std::string& after) {
        diff.setBefore(Document(before));
        const std::span<const LineDiff::Hunk> hunks = diff.compare(Document(after));
        return {hunks.begin(), hunks.end()};
    }

    // Builds the lines after from the lines before and the hunks: the lines between the hunks come from before and the lines of each hunk from after.
    [[nodiscard]] static std::vector<std::string> apply(const std::vector<std::string>& before, const std::vector<std::string>& after, const std::vector<LineDiff::Hunk>& hunks) {
        std::vector<std::string> built;
        std::size_t line = 0;
        for (const LineDiff::Hunk& hunk : hunks) {
            built.insert(built.end(), before.begin() + static_cast<std::ptrdiff_t>(line), before.begin() + static_cast<std::ptrdiff_t>(hunk.beforeFirst));
            const auto first = after.begin() + static_cast<std::ptrdiff_t>(hunk.afterFirst);
            built.insert(built.end(), first, first + static_cast<std::ptrdiff_t>(hunk.afterCount));
            line = hunk.beforeFirst + hunk.beforeCount;
        }

        built.insert(built.end(), before.begin() + static_cast<std::ptrdiff_t>(line), before.end());
        return built;
    }

    [[nodiscard]] static std::string join(const std::vector<std::string>& lines) {
        std::string text;
        for (std::size_t line = 0; line < lines.size(); ++line) {
            text += line == 0 ? lines[line] : "\n" + lines[line];
        }

        return text;
    }

    LineDiff diff;
};

// Equal documents differ in nothing, and a changed, a removed and an added line each make a hunk of their own.
TEST_F(LineDiffTest, FindsTheLinesThatChange) {
    EXPECT_TRUE(compare("a\nb\nc", "a\nb\nc").empty());
    EXPECT_EQ(compare("a\nb\nc", "a\nB\nc"), (std::vector<LineDiff::Hunk>{{.beforeFirst = 1, .beforeCount = 1, .afterFirst = 1, .afterCount = 1}}));
    EXPECT_EQ(compare("a\nb\nc\nd", "a\nc\nd\ne"), (std::vector<LineDiff::Hunk>{{.beforeFirst = 1, .beforeCount = 1, .afterFirst = 1, .afterCount = 0}, {.beforeFirst = 4, .beforeCount = 0, .afterFirst = 3, .afterCount = 1}}));
    EXPECT_EQ(compare("", "x\ny"), (std::vector<LineDiff::Hunk>{{.beforeFirst = 0, .beforeCount = 1, .afterFirst = 0, .afterCount = 2}}));
}

// The hunks of random edits turn the lines before into the lines after, with no more changes than the edits made.
TEST_F(LineDiffTest, TurnsTheDocumentBeforeIntoTheDocumentAfter) {
    std::mt19937 random(7);
    for (int round = 0; round < 200; ++round) {
        std::vector<std::string> before;
        for (int line = 0; line < 30; ++line) {
            before.push_back(std::to_string(random() % 6));
        }

        std::vector<std::string> after = before;
        const std::size_t edits = random() % 6;
        for (std::size_t edit = 0; edit < edits; ++edit) {
            const std::size_t at = random() % (after.size() + 1);
            if (random() % 2 == 0 && at < after.size()) {
                after.erase(after.begin() + static_cast<std::ptrdiff_t>(at));
            } else {
                after.insert(after.begin() + static_cast<std::ptrdiff_t>(at), "new" + std::to_string(edit));
            }
        }

        const std::vector<LineDiff::Hunk> hunks = compare(join(before), join(after));
        EXPECT_EQ(apply(before, after, hunks), after);
        std::size_t changed = 0;
        for (const LineDiff::Hunk& hunk : hunks) {
            changed += hunk.beforeCount + hunk.afterCount;
        }

        EXPECT_LE(changed, edits);
    }
}

// A middle that differs in more lines than the bound compares as one hunk.
TEST_F(LineDiffTest, BoundsTheSearch) {
    std::vector<std::string> before;
    std::vector<std::string> after;
    for (std::size_t line = 0; line < LineDiff::kMaxChanges; ++line) {
        before.push_back("old" + std::to_string(line));
        after.push_back("new" + std::to_string(line));
    }

    const std::size_t count = LineDiff::kMaxChanges;
    EXPECT_EQ(compare("top\n" + join(before) + "\nend", "top\n" + join(after) + "\nend"), (std::vector<LineDiff::Hunk>{{.beforeFirst = 1, .beforeCount = count, .afterFirst = 1, .afterCount = count}}));
}

// Comparing again after an edit that keeps the size of the documents reuses the storage of the last comparison.
TEST_F(LineDiffTest, ComparesAgainWithoutAllocating) {
    std::string text;
    for (int line = 0; line < 500; ++line) {
        text += "line " + std::to_string(line) + "\n";
    }

    const Document first(text);
    diff.setBefore(first);
    const Document edited = first.replace(100, 101, "X");
    const Document other = first.replace(2000, 2001, "Y");
    static_cast<void>(diff.compare(edited));

    const test::AllocationTracker tracker;
    const std::size_t hunks = diff.compare(other).size();
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(hunks, 1U);
}

} // namespace haylen::text
