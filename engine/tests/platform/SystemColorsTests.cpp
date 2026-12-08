#include <gtest/gtest.h>

#include "haylen/math/Color.hpp"
#include "haylen/platform/SystemColors.hpp"

namespace haylen::platform {

TEST(SystemColorsTest, NamesEveryRoleAsTheSystemColorsOfCss) {
    for (const auto& [name, role] : SystemColors::kRoleNames) {
        EXPECT_EQ(SystemColors::roleName(role), name);
        EXPECT_EQ(SystemColors::roleFromName(name), role);
    }

    EXPECT_EQ(SystemColors::roleFromName("canvasText"), SystemColors::Role::CanvasText);
    EXPECT_EQ(SystemColors::roleName(SystemColors::Role::ButtonFace), "buttonFace");
    EXPECT_FALSE(SystemColors::roleFromName("CanvasText").has_value());
}

TEST(SystemColorsTest, KeepsAColorForEachRole) {
    SystemColors colors;
    colors.set(SystemColors::Role::Highlight, math::Color::fromRgba8(26, 235, 255));
    EXPECT_EQ(colors.get(SystemColors::Role::Highlight), math::Color::fromRgba8(26, 235, 255));
    EXPECT_EQ(colors.get(SystemColors::Role::Canvas), math::Color{});
    EXPECT_NE(colors, SystemColors());
}

} // namespace haylen::platform
