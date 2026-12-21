#include <gtest/gtest.h>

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

} // namespace haylen::platform
