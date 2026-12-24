#include <gtest/gtest.h>

#include <optional>

#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"

namespace haylen::gltf {

class GltfAnimationPointer3DTest : public ::testing::Test {};

// A pointer names the property of an object by the keys of the file, a texture transform after the path of its texture, and the index of its object without leading zeros.
TEST_F(GltfAnimationPointer3DTest, ParsesThePropertiesThatPointersName) {
    using Object = GltfAnimationPointer3D::Object;
    using Property = GltfAnimationPointer3D::Property;
    using GltfTexture3D = GltfAnimationPointer3D::Texture;

    const std::optional<GltfAnimationPointer3D> rotation = GltfAnimationPointer3D::parse("/nodes/12/rotation");
    ASSERT_TRUE(rotation.has_value());
    EXPECT_EQ(rotation->object, Object::Node);
    EXPECT_EQ(rotation->index, 12U);
    EXPECT_EQ(rotation->property, Property::Rotation);
    EXPECT_EQ(rotation->getType(), GltfAccessor3D::Type::Vec4);

    const std::optional<GltfAnimationPointer3D> visible = GltfAnimationPointer3D::parse("/nodes/0/extensions/KHR_node_visibility/visible");
    ASSERT_TRUE(visible.has_value());
    EXPECT_TRUE(visible->isBoolean());
    EXPECT_EQ(visible->getType(), GltfAccessor3D::Type::Scalar);

    const std::optional<GltfAnimationPointer3D> cone = GltfAnimationPointer3D::parse("/extensions/KHR_lights_punctual/lights/3/spot/outerConeAngle");
    ASSERT_TRUE(cone.has_value());
    EXPECT_EQ(cone->object, Object::Light);
    EXPECT_EQ(cone->index, 3U);
    EXPECT_EQ(cone->property, Property::SpotOuterConeAngle);

    const std::optional<GltfAnimationPointer3D> sheen = GltfAnimationPointer3D::parse("/materials/1/extensions/KHR_materials_sheen/sheenColorFactor");
    ASSERT_TRUE(sheen.has_value());
    EXPECT_EQ(sheen->property, Property::SheenColorFactor);
    EXPECT_EQ(sheen->getType(), GltfAccessor3D::Type::Vec3);

    const std::optional<GltfAnimationPointer3D> offset = GltfAnimationPointer3D::parse("/materials/2/extensions/KHR_materials_clearcoat/clearcoatNormalTexture/extensions/KHR_texture_transform/offset");
    ASSERT_TRUE(offset.has_value());
    EXPECT_EQ(offset->texture, GltfTexture3D::ClearcoatNormal);
    EXPECT_EQ(offset->property, Property::TextureOffset);
    EXPECT_EQ(offset->getType(), GltfAccessor3D::Type::Vec2);

    const std::optional<GltfAnimationPointer3D> normalScale = GltfAnimationPointer3D::parse("/materials/0/extensions/KHR_materials_clearcoat/clearcoatNormalTexture/scale");
    ASSERT_TRUE(normalScale.has_value());
    EXPECT_EQ(normalScale->property, Property::ClearcoatNormalScale);
    EXPECT_EQ(normalScale->texture, GltfTexture3D::None);

    const std::optional<GltfAnimationPointer3D> loop = GltfAnimationPointer3D::parse("/textures/3/extensions/KHR_texture_video/loop");
    ASSERT_TRUE(loop.has_value());
    EXPECT_EQ(loop->object, Object::Texture);
    EXPECT_EQ(loop->property, Property::VideoLoop);
    EXPECT_TRUE(loop->isBoolean());

    EXPECT_EQ(GltfAnimationPointer3D::parse("/meshes/4/weights")->object, Object::Mesh);
    EXPECT_EQ(GltfAnimationPointer3D::parse("/cameras/0/orthographic/ymag")->property, Property::OrthographicYmag);
    EXPECT_FALSE(GltfAnimationPointer3D::parse("/nodes/01/translation"));
    EXPECT_FALSE(GltfAnimationPointer3D::parse("/nodes//translation"));
    EXPECT_FALSE(GltfAnimationPointer3D::parse("/nodes/0/weights/1"));
    EXPECT_FALSE(GltfAnimationPointer3D::parse("/materials/0/normalTexture/extensions/KHR_texture_transform/texCoord"));
    EXPECT_FALSE(GltfAnimationPointer3D::parse("/materials/0/extensions/VENDOR_materials_glow/glowFactor"));
    EXPECT_FALSE(GltfAnimationPointer3D::parse("nodes/0/translation"));
}

} // namespace haylen::gltf
