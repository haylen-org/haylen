#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/text/Document.hpp"
#include "haylen/text/Search.hpp"

namespace haylen::text {

class SearchTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<Search::Match> findAll(const Document& document, std::string_view query, Search::Options options) {
        std::vector<Search::Match> found;
        Search::findAll(document, query, options, found);
        return found;
    }
};

TEST_F(SearchTest, FoldsTheCaseOfEveryScript) {
    const Document document("Ärger, ärger, ΣΟΦΙΑ σοφια");
    EXPECT_EQ(findAll(document, "ärger", {}).size(), 2U);
    EXPECT_EQ(findAll(document, "ärger", {.matchCase = true}).size(), 1U);
    ASSERT_EQ(findAll(document, "σοφια", {}).size(), 2U);
    EXPECT_EQ(findAll(document, "σοφια", {}).front(), (Search::Match{.from = 16, .to = 26}));
}

TEST_F(SearchTest, FindsWholeWordsWithoutOverlaps) {
    const Document document("cat concat cat_ cat. aaaa");
    EXPECT_EQ(findAll(document, "cat", {}).size(), 4U);
    EXPECT_EQ(findAll(document, "cat", {.wholeWord = true}), (std::vector<Search::Match>{{.from = 0, .to = 3}, {.from = 16, .to = 19}}));
    EXPECT_EQ(findAll(document, "aa", {}).size(), 2U);
}

// A text longer than one chunk of the document finds a match that spans two chunks.
TEST_F(SearchTest, FindsMatchesAcrossChunksAndWraps) {
    const std::string text = std::string(5000, '.') + "needle" + std::string(5000, '.');
    const Document document(text);
    ASSERT_EQ(findAll(document, "NEEDLE", {}).size(), 1U);
    EXPECT_EQ(Search::findNext(document, "needle", 7000, {}), (Search::Match{.from = 5000, .to = 5006}));
    EXPECT_EQ(Search::findNext(document, "needle", 7000, {}, false), std::nullopt);
    EXPECT_EQ(Search::findPrevious(document, "needle", 100, {}), (Search::Match{.from = 5000, .to = 5006}));

    std::vector<Search::Match> limited;
    EXPECT_TRUE(Search::findAll(Document("ababab"), "ab", {}, limited, 0, 6, 2));
    EXPECT_EQ(limited.size(), 2U);
    EXPECT_THROW((void)Search::findNext(document, "", 0, {}), std::invalid_argument);
}

} // namespace haylen::text
