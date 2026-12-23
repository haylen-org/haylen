#include <gtest/gtest.h>

#include <optional>

#include "haylen/3d/gltf/AnimationPointer.hpp"

namespace haylen::gltf {

class AnimationPointerTest : public ::testing::Test {};

// A pointer names the property of an object by the keys of the file, a texture transform after the path of its texture, and the index of its object without leading zeros.
TEST_F(AnimationPointerTest, ParsesThePropertiesThatPointersName) {
    using Object = AnimationPointer::Object;
    using Property = AnimationPointer::Property;
    using Texture = AnimationPointer::Texture;

    const std::optional<AnimationPointer> rotation = AnimationPointer::parse("/nodes/12/rotation");
    ASSERT_TRUE(rotation.has_value());
    EXPECT_EQ(rotation->object, Object::Node);
    EXPECT_EQ(rotation->index, 12U);
    EXPECT_EQ(rotation->property, Property::Rotation);
    EXPECT_EQ(rotation->getType(), Accessor::Type::Vec4);

    const std::optional<AnimationPointer> visible = AnimationPointer::parse("/nodes/0/extensions/KHR_node_visibility/visible");
    ASSERT_TRUE(visible.has_value());
    EXPECT_TRUE(visible->isBoolean());
    EXPECT_EQ(visible->getType(), Accessor::Type::Scalar);

    const std::optional<AnimationPointer> cone = AnimationPointer::parse("/extensions/KHR_lights_punctual/lights/3/spot/outerConeAngle");
    ASSERT_TRUE(cone.has_value());
    EXPECT_EQ(cone->object, Object::Light);
    EXPECT_EQ(cone->index, 3U);
    EXPECT_EQ(cone->property, Property::SpotOuterConeAngle);

    const std::optional<AnimationPointer> sheen = AnimationPointer::parse("/materials/1/extensions/KHR_materials_sheen/sheenColorFactor");
    ASSERT_TRUE(sheen.has_value());
    EXPECT_EQ(sheen->property, Property::SheenColorFactor);
    EXPECT_EQ(sheen->getType(), Accessor::Type::Vec3);

    const std::optional<AnimationPointer> offset = AnimationPointer::parse("/materials/2/extensions/KHR_materials_clearcoat/clearcoatNormalTexture/extensions/KHR_texture_transform/offset");
    ASSERT_TRUE(offset.has_value());
    EXPECT_EQ(offset->texture, Texture::ClearcoatNormal);
    EXPECT_EQ(offset->property, Property::TextureOffset);
    EXPECT_EQ(offset->getType(), Accessor::Type::Vec2);

    const std::optional<AnimationPointer> normalScale = AnimationPointer::parse("/materials/0/extensions/KHR_materials_clearcoat/clearcoatNormalTexture/scale");
    ASSERT_TRUE(normalScale.has_value());
    EXPECT_EQ(normalScale->property, Property::ClearcoatNormalScale);
    EXPECT_EQ(normalScale->texture, Texture::None);

    const std::optional<AnimationPointer> loop = AnimationPointer::parse("/textures/3/extensions/KHR_texture_video/loop");
    ASSERT_TRUE(loop.has_value());
    EXPECT_EQ(loop->object, Object::Texture);
    EXPECT_EQ(loop->property, Property::VideoLoop);
    EXPECT_TRUE(loop->isBoolean());

    EXPECT_EQ(AnimationPointer::parse("/meshes/4/weights")->object, Object::Mesh);
    EXPECT_EQ(AnimationPointer::parse("/cameras/0/orthographic/ymag")->property, Property::OrthographicYmag);
    EXPECT_FALSE(AnimationPointer::parse("/nodes/01/translation"));
    EXPECT_FALSE(AnimationPointer::parse("/nodes//translation"));
    EXPECT_FALSE(AnimationPointer::parse("/nodes/0/weights/1"));
    EXPECT_FALSE(AnimationPointer::parse("/materials/0/normalTexture/extensions/KHR_texture_transform/texCoord"));
    EXPECT_FALSE(AnimationPointer::parse("/materials/0/extensions/VENDOR_materials_glow/glowFactor"));
    EXPECT_FALSE(AnimationPointer::parse("nodes/0/translation"));
}

} // namespace haylen::gltf
