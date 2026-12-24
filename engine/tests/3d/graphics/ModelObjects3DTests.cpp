#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <string_view>

#include "3d/graphics/ModelObjects3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "support/BehaviorModel.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

class ModelObjects3DTest : public ::testing::Test {
  protected:
    using Value = nodes3d::BehaviorValue3D;
    using Kind = nodes3d::BehaviorReference3D::Kind;

    [[nodiscard]] std::optional<Value> find(std::string_view pointer) const {
        return ModelObjects3D::find(document, pointer);
    }

    [[nodiscard]] static Value refer(Kind kind, std::size_t index) {
        return Value::fromReference({.kind = kind, .id = index});
    }

    gltf::GltfDocument3D document = gltf::GltfReader3D::read(test::GltfFiles::glb(test::BehaviorModel::file()), "house.glb");
};

TEST_F(ModelObjects3DTest, FindsTheListsOfTheFileAndTheirObjects) {
    EXPECT_EQ(find("/nodes.length"), Value::fromInt(5));
    EXPECT_EQ(find("/meshes.length"), Value::fromInt(1));
    EXPECT_EQ(find("/skins.length"), Value::fromInt(0));
    EXPECT_EQ(find("/extensions/KHR_lights_punctual/lights.length"), Value::fromInt(1));
    EXPECT_EQ(find("/nodes/4"), refer(Kind::Node, 4));
    EXPECT_EQ(find("/animations/0"), refer(Kind::Animation, 0));
    EXPECT_EQ(find("/materials/0/doubleSided"), Value::fromBool(false));
}

TEST_F(ModelObjects3DTest, FollowsTheReferencesBetweenObjects) {
    EXPECT_EQ(find("/nodes/0/children.length"), Value::fromInt(3));
    EXPECT_EQ(find("/nodes/0/children/1"), refer(Kind::Node, 2));
    EXPECT_EQ(find("/nodes/1/parent"), refer(Kind::Node, 0));
    EXPECT_EQ(find("/nodes/1/mesh"), refer(Kind::Mesh, 0));
    EXPECT_EQ(find("/nodes/2/extensions/KHR_lights_punctual/light"), refer(Kind::Light, 0));
    EXPECT_EQ(find("/nodes/3/camera"), refer(Kind::Camera, 0));
    EXPECT_EQ(find("/meshes/0/primitives.length"), Value::fromInt(1));
    EXPECT_EQ(find("/meshes/0/primitives/0/material"), refer(Kind::Material, 0));
    EXPECT_EQ(find("/scene"), refer(Kind::Scene, 0));
    EXPECT_EQ(find("/scenes/0/nodes/1"), refer(Kind::Node, 4));
    EXPECT_EQ(find("/extensions/KHR_interactivity/asset/majorVersion"), Value::fromInt(2));
    EXPECT_EQ(find("/extensions/KHR_interactivity/asset/extensions/KHR_interactivity/enabled"), Value::fromBool(true));
}

// A pointer comes from a file that nobody checked, so every other text names nothing.
TEST_F(ModelObjects3DTest, FindsNothingForAPointerThatNamesNothing) {
    for (const std::string_view pointer : {"", "/", "nodes/0", "/nodes", "/nodes/", "/nodes/5", "/nodes/00", "/nodes/-1", "/nodes/1x", "/nodes/99999999999999999999999", "/nodes/0/children/3", "/nodes/0/parent", "/nodes/1/camera", "/nodes/1/mesh/", "/meshes/0/primitives/1", "/meshes/1/primitives.length", "/scenes/1/nodes/0", "/skins/0/skeleton", "/extensions/KHR_interactivity/asset/extensions//enabled", "/extensions/KHR_interactivity/asset/extensions/VENDOR_test/enabled"}) {
        EXPECT_FALSE(find(pointer).has_value()) << pointer;
    }
}

} // namespace haylen::graphics3d
