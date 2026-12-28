#include <gtest/gtest.h>

#include <array>
#include <string>
#include <string_view>

#include "haylen/core/SimilarName.hpp"

namespace haylen::core {

class SimilarNameTest : public ::testing::Test {
  protected:
    static constexpr std::array<std::string_view, 8> kNames{"addBody", "color", "gravity", "linearVelocity", "position", "visible", "x", "__index"};

    [[nodiscard]] static std::string ask(std::string_view name) {
        return SimilarName::ask(name, kNames);
    }
};

TEST_F(SimilarNameTest, FindsTheNameThatAPersonMeant) {
    EXPECT_EQ(ask("postion"), " Did you mean \"position\"?");
    EXPECT_EQ(ask("gravtiy"), " Did you mean \"gravity\"?");
    EXPECT_EQ(ask("colour"), " Did you mean \"color\"?");
    EXPECT_EQ(ask("linear_velocity"), " Did you mean \"linearVelocity\"?");
    EXPECT_EQ(ask("LinearVelocity"), " Did you mean \"linearVelocity\"?");
}

TEST_F(SimilarNameTest, KnowsTheVerbsThatOtherNamesBeginWith) {
    EXPECT_EQ(ask("setPosition"), " Did you mean \"position\"?");
    EXPECT_EQ(ask("isVisible"), " Did you mean \"visible\"?");
    EXPECT_EQ(ask("createBody"), " Did you mean \"addBody\"?");
    EXPECT_EQ(ask("getX"), " Did you mean \"x\"?");
}

TEST_F(SimilarNameTest, AsksNothingWhileNoNameIsClose) {
    EXPECT_EQ(ask("w"), "");
    EXPECT_EQ(ask("sails"), "");
    EXPECT_EQ(ask("index"), "");
    EXPECT_EQ(ask(""), "");
    EXPECT_EQ(ask(std::string(100000, 'x')), "");
}

} // namespace haylen::core
