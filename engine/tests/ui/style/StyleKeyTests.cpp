#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string_view>

#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

class StyleKeyTest : public ::testing::Test {
  protected:
    [[nodiscard]] static StyleKey parse(std::string_view names) {
        const std::optional<StyleKey> key = StyleKey::parse(names);
        if (!key) {
            throw std::invalid_argument("The names do not form a key.");
        }

        return *key;
    }
};

TEST_F(StyleKeyTest, JoinsStatesAndConditionsWithDots) {
    const StyleKey key = parse("hovered.dark.selected");
    EXPECT_TRUE(key.has(InteractionState::State::Selected));
    EXPECT_TRUE(key.has(InteractionState::State::Hovered));
    EXPECT_TRUE(key.has(StyleKey::Condition::Dark));
    EXPECT_FALSE(key.has(InteractionState::State::Pressed));
    EXPECT_EQ(key.getName(), "dark.selected.hovered");
}

TEST_F(StyleKeyTest, RefusesUnknownRepeatedAndEmptyNames) {
    EXPECT_FALSE(StyleKey::parse("sideways"));
    EXPECT_FALSE(StyleKey::parse("hovered.hovered"));
    EXPECT_FALSE(StyleKey::parse("hovered."));
    EXPECT_FALSE(StyleKey::parse(""));
    EXPECT_FALSE(StyleKey::parse("Hovered"));
}

// Blocks without `disabled` apply first, then blocks of fewer names, then blocks by their first different name, so a press shows over a hover and over a selection.
TEST_F(StyleKeyTest, AppliesBlocksInAFixedOrder) {
    EXPECT_TRUE(StyleKey::appliesBefore(parse("hovered"), parse("pressed")));
    EXPECT_TRUE(StyleKey::appliesBefore(parse("selected"), parse("hovered")));
    EXPECT_TRUE(StyleKey::appliesBefore(parse("pressed"), parse("selected.hovered")));
    EXPECT_TRUE(StyleKey::appliesBefore(parse("selected.pressed"), parse("disabled")));
    EXPECT_TRUE(StyleKey::appliesBefore(parse("dark"), parse("hovered")));
    EXPECT_FALSE(StyleKey::appliesBefore(parse("pressed"), parse("pressed")));
}

TEST_F(StyleKeyTest, TellsTheWidthClassAndOrientationOfAnArea) {
    const StyleKey phone = StyleKey::forArea(390.0F, 844.0F);
    EXPECT_TRUE(phone.has(StyleKey::Condition::Compact));
    EXPECT_TRUE(phone.has(StyleKey::Condition::Portrait));

    const StyleKey desktop = StyleKey::forArea(1280.0F, 720.0F);
    EXPECT_TRUE(desktop.has(StyleKey::Condition::Regular));
    EXPECT_TRUE(desktop.has(StyleKey::Condition::Landscape));
}

TEST_F(StyleKeyTest, HoldsTheBlocksWhoseNamesItHasAll) {
    const StyleKey shown = parse("dark.selected.hovered");
    EXPECT_TRUE(shown.contains(parse("selected.hovered")));
    EXPECT_TRUE(shown.contains(parse("dark")));
    EXPECT_FALSE(shown.contains(parse("selected.pressed")));
    EXPECT_EQ(shown.intersect(parse("hovered.pressed")), parse("hovered"));
}

} // namespace haylen::ui
