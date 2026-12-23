#include <gtest/gtest.h>

#include <optional>
#include <string_view>

#include "haylen/3d/nodes/BehaviorReference3D.hpp"

namespace haylen::nodes3d {

class BehaviorReference3DTest : public ::testing::Test {
  protected:
    using Kind = BehaviorReference3D::Kind;
};

TEST_F(BehaviorReference3DTest, ReadsThePointersThatItWrites) {
    for (const BehaviorReference3D& reference : {BehaviorReference3D{.kind = Kind::Node, .id = 3}, BehaviorReference3D{.kind = Kind::Light, .id = 0}, BehaviorReference3D{.kind = Kind::Animation, .id = 12}, BehaviorReference3D::fromPrimitive(2, 5), BehaviorReference3D{}}) {
        EXPECT_EQ(BehaviorReference3D::fromText(reference.toText()), std::optional(reference)) << reference.toText();
    }

    EXPECT_EQ(BehaviorReference3D::fromText("/meshes/2/primitives/5"), std::optional(BehaviorReference3D::fromPrimitive(2, 5)));
    EXPECT_EQ(BehaviorReference3D::fromText(""), std::optional(BehaviorReference3D{}));
}

TEST_F(BehaviorReference3DTest, RefusesATextThatNamesNoObject) {
    for (const std::string_view text : {"node", "/nodes", "/nodes/", "/nodes/x", "/nodes/03", "/nodes/-1", "/nodes/1/translation", "/trees/1", "/meshes/x/primitives/0", "/meshes/4294967296/primitives/0", "/nodes/99999999999999999999"}) {
        EXPECT_FALSE(BehaviorReference3D::fromText(text).has_value()) << text;
    }
}

} // namespace haylen::nodes3d
