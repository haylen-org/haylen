#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "ui/tools/FuzzyMatch.hpp"

namespace haylen::ui {

// Ranks the texts that hold the characters of a query in order by how well the query fits them.
class FuzzyMatchTest : public ::testing::Test {
  protected:
    static int rank(std::string_view query, std::string_view text) {
        return FuzzyMatch::score(query, text).value_or(-1);
    }
};

TEST_F(FuzzyMatchTest, MatchesTheCharactersOfTheQueryInOrderWithoutRegardToCase) {
    EXPECT_TRUE(FuzzyMatch::score("opr", "Open project"));
    EXPECT_TRUE(FuzzyMatch::score("ÄRGER", "ärger"));
    EXPECT_FALSE(FuzzyMatch::score("rpo", "Open project"));
    EXPECT_FALSE(FuzzyMatch::score("x", "Open project"));
    EXPECT_EQ(FuzzyMatch::score("", "Open project"), 0);
}

// The starts of words, characters that follow each other and the start of the text rank first.
TEST_F(FuzzyMatchTest, RanksWordStartsAndRunsAboveScatteredCharacters) {
    EXPECT_GT(rank("op", "Open project"), rank("op", "Stop"));
    EXPECT_GT(rank("tw", "Toggle word wrap"), rank("tw", "Itwas"));
    EXPECT_GT(rank("save", "Save all"), rank("save", "Show a visible editor"));
    EXPECT_GT(rank("fs", "findSymbol"), rank("fs", "fast"));
    EXPECT_GT(rank("go", "Go to line"), rank("go", "Toggle output"));
}

// The best way the query fits wins over the first one, so a later word start beats an early letter inside a word.
TEST_F(FuzzyMatchTest, FindsTheBestPlaceForEachCharacter) {
    EXPECT_GT(rank("rl", "Reload layout"), rank("rl", "Reload"));
    EXPECT_GT(rank("ml", "Format multiple lines"), rank("ml", "Format mailbox"));
}

// The places of the best fit lead back from its last character, so a list shows the characters that the query matched.
TEST_F(FuzzyMatchTest, TellsTheCharactersThatTheQueryMatched) {
    FuzzyMatch::Matched matched;
    ASSERT_TRUE(FuzzyMatch::score("fs", "findSymbol", matched));
    ASSERT_EQ(matched.count, 2U);
    EXPECT_EQ(matched.places[0], 0U);
    EXPECT_EQ(matched.places[1], 4U);

    ASSERT_TRUE(FuzzyMatch::score("op", "Open project", matched));
    ASSERT_EQ(matched.count, 2U);
    EXPECT_EQ(matched.places[1], 1U);

    EXPECT_FALSE(FuzzyMatch::score("x", "Open project", matched));
    EXPECT_EQ(matched.count, 0U);
}

TEST_F(FuzzyMatchTest, MatchesNoTextForAQueryPastItsBound) {
    const std::string query(FuzzyMatch::kMaxQuery + 1, 'a');
    EXPECT_FALSE(FuzzyMatch::score(query, std::string(400, 'a')));
    EXPECT_TRUE(FuzzyMatch::score(std::string(FuzzyMatch::kMaxQuery, 'a'), std::string(400, 'a')));
}

TEST_F(FuzzyMatchTest, SearchesOnlyTheStartOfATextUpToItsBound) {
    const std::string filler(FuzzyMatch::kMaxText - 1, '.');
    EXPECT_TRUE(FuzzyMatch::score("z", filler + "z"));
    EXPECT_FALSE(FuzzyMatch::score("z", filler + ".z"));
}

} // namespace haylen::ui
