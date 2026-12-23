#include <gtest/gtest.h>

#include <cstdint>

#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// Finds the sun and the moon of a sky among the directional lights of a world.
class SkyBodies3DTest : public ::testing::Test {
  protected:
    using Light3D = lighting3d::Light3D;

    // Adds a light that shines straight down, whose intensity tells it from the others.
    LightInstance3D add(float intensity, Light3D::SkyBody body = Light3D::SkyBody::Auto) {
        return world.addLight({.intensity = intensity, .direction = {0.0F, -1.0F, 0.0F}, .skyBody = body});
    }

    // The intensity of the light that a body takes its light from, or 0 without one.
    [[nodiscard]] float read(const SkyBodies3D::Body& body) const {
        return body.shines() ? world.getLights()[body.place].intensity : 0.0F;
    }

    RenderWorld3D world;
};

TEST_F(SkyBodies3DTest, TakesTheBrightestLightThatNoNameLeavesOut) {
    add(2.0F);
    add(5.0F);
    add(9.0F, Light3D::SkyBody::None);
    add(8.0F, Light3D::SkyBody::Moon);
    static_cast<void>(world.addLight({.type = Light3D::Type::Point, .intensity = 100.0F}));
    static_cast<void>(world.addLight({.intensity = 50.0F, .visible = false}));

    SkyBodies3D bodies = SkyBodies3D::find(world);
    EXPECT_EQ(read(bodies.sun), 5.0F);
    EXPECT_EQ(read(bodies.moon), 8.0F);
    EXPECT_EQ(bodies.sun.toward.y, 1.0F);

    // A light that names itself the sun wins over a brighter one that does not.
    add(1.0F, Light3D::SkyBody::Sun);
    bodies = SkyBodies3D::find(world);
    EXPECT_EQ(read(bodies.sun), 1.0F);
}

// Two lights of one strength never trade places when another light of the world goes, which moves the lights after it.
TEST_F(SkyBodies3DTest, KeepsTheSameSunAmongEqualLightsAsOtherLightsGo) {
    const LightInstance3D first = world.addLight({.type = Light3D::Type::Point});
    const LightInstance3D sun = world.addLight({.color = math::Color::fromHex(0xFFFFFFFFU), .direction = {0.0F, -1.0F, 0.0F}, .sourceAngle = 0.01F});
    static_cast<void>(world.addLight({.color = math::Color::fromHex(0xFFFFFFFFU), .direction = {-1.0F, 0.0F, 0.0F}, .sourceAngle = 0.02F}));
    ASSERT_EQ(SkyBodies3D::find(world).sun.toward.y, 1.0F);

    world.removeLight(first);
    EXPECT_TRUE(world.containsLight(sun));
    EXPECT_EQ(SkyBodies3D::find(world).sun.toward.y, 1.0F);
}

} // namespace haylen::graphics3d
