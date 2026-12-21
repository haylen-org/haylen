#include <gtest/gtest.h>

#include "haylen/platform/SystemColors.hpp"

namespace haylen::platform {

TEST(SystemColorsTest, NamesEveryRoleAsTheSystemColorsOfCss) {
    for (const auto& [name, role] : core::EnumNames<SystemColors::Role>::kNames) {
        EXPECT_EQ(core::EnumNames<SystemColors::Role>::name(role), name);
        EXPECT_EQ(core::EnumNames<SystemColors::Role>::fromName(name), role);
    }

    EXPECT_EQ(core::EnumNames<SystemColors::Role>::fromName("canvasText"), SystemColors::Role::CanvasText);
    EXPECT_EQ(core::EnumNames<SystemColors::Role>::name(SystemColors::Role::ButtonFace), "buttonFace");
    EXPECT_FALSE(core::EnumNames<SystemColors::Role>::fromName("CanvasText").has_value());
}

} // namespace haylen::platform
