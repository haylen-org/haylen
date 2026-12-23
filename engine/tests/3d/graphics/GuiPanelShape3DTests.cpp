#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>

#include "3d/graphics/GuiPanelShape3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The shape of a panel of the world, flat or bent: where its points lie, where rays meet it, its mesh and the pixels that a view shows of it.
class GuiPanelShape3DTest : public ::testing::Test {
  protected:
    static constexpr math::Vec2 kSize{2.0F, 1.0F};
    static constexpr math::Vec2 kPixels{800.0F, 400.0F};

    // A view of a quarter turn from the top to the bottom, whose meter at a distance of 1 meter is 200 pixels tall.
    [[nodiscard]] static math::Mat4 makeClip(math::Vec3 panel, float turn = 0.0F) {
        const math::Mat4 placed = math::Mat4::compose(panel, math::Quat::fromAxisAngle(math::Vec3::up(), turn), {1.0F, 1.0F, 1.0F});
        return math::Mat4::perspective({.fieldOfView = math::Math::kPi * 0.5F, .aspect = 2.0F, .nearPlane = 0.1F, .farPlane = 100.0F}) * placed;
    }
};

// The points run from the top left corner, to the right and down, and the width of a bent panel runs along its arc.
TEST_F(GuiPanelShape3DTest, PlacesItsPointsAlongItsCurve) {
    const GuiPanelShape3D flat(kSize, 0.0F);
    EXPECT_EQ(flat.getPoint({0.0F, 0.0F}), (math::Vec3{-1.0F, 0.5F, 0.0F}));
    EXPECT_EQ(flat.getPoint({2.0F, 1.0F}), (math::Vec3{1.0F, -0.5F, 0.0F}));

    for (const float radius : {2.0F, -2.0F}) {
        const GuiPanelShape3D bent(kSize, radius);
        const math::Vec3 edge = bent.getPoint({2.0F, 0.0F});
        EXPECT_NEAR(edge.x, 2.0F * std::sin(0.5F), 1e-5F);
        EXPECT_NEAR(edge.z, radius * (1.0F - std::cos(0.5F)), 1e-5F);
        EXPECT_EQ(bent.getPoint({1.0F, 0.5F}), (math::Vec3{0.0F, 0.0F, 0.0F}));
        EXPECT_LT(bent.getNormal({2.0F, 0.0F}).x * radius, 0.0F);
    }
}

// A ray toward a point of the front finds that point, whatever the length of its direction, and a ray from behind, one past an edge and one that leaves find none.
TEST_F(GuiPanelShape3DTest, FindsWhereRaysMeetItsFront) {
    const math::Vec3 viewer{0.1F, 0.2F, 1.0F};
    for (const float radius : {0.0F, 3.0F, -3.0F}) {
        const GuiPanelShape3D shape(kSize, radius);
        for (const math::Vec2 place : {math::Vec2{0.1F, 0.1F}, math::Vec2{1.0F, 0.5F}, math::Vec2{1.9F, 0.8F}}) {
            SCOPED_TRACE(::testing::Message() << "radius " << radius << ", place " << place.x);
            const math::Vec3 toward = shape.getPoint(place) - viewer;
            for (const float length : {0.5F, 4.0F}) {
                const std::optional<math::Vec2> found = shape.findPlace({viewer, toward * length}, false);
                ASSERT_TRUE(found.has_value());
                EXPECT_NEAR(found->x, place.x, 1e-4F);
                EXPECT_NEAR(found->y, place.y, 1e-4F);
            }

            EXPECT_FALSE(shape.findPlace({viewer, toward * -1.0F}, false).has_value());
        }

        const math::Vec3 behind{0.0F, 0.0F, -1.0F};
        EXPECT_FALSE(shape.findPlace({behind, {0.0F, 0.0F, 1.0F}}, false).has_value());
    }
}

// A pointer that dragged off the panel goes on along its plane or its curve.
TEST_F(GuiPanelShape3DTest, GoesOnPastItsEdgesOnceUnbounded) {
    const math::Ray3D above{{0.0F, 0.9F, 1.0F}, {0.0F, 0.0F, -1.0F}};
    for (const float radius : {0.0F, 3.0F}) {
        const GuiPanelShape3D shape(kSize, radius);
        EXPECT_FALSE(shape.findPlace(above, false).has_value());
        const std::optional<math::Vec2> past = shape.findPlace(above, true);
        ASSERT_TRUE(past.has_value());
        EXPECT_NEAR(past->x, 1.0F, 1e-4F);
        EXPECT_NEAR(past->y, -0.4F, 1e-4F);
    }
}

// The triangles of the mesh face the viewer, and its texture coordinates cover the whole picture.
TEST_F(GuiPanelShape3DTest, MakesAMeshThatFacesTheViewer) {
    for (const float radius : {0.0F, 1.0F, -1.0F}) {
        const MeshData3D mesh = GuiPanelShape3D(kSize, radius).makeMesh();
        EXPECT_EQ(mesh.indices.size(), radius == 0.0F ? 6U : 240U);
        EXPECT_EQ(mesh.uv0.front(), (math::Vec2{0.0F, 0.0F}));
        EXPECT_EQ(mesh.uv0.back(), (math::Vec2{1.0F, 1.0F}));
        for (std::size_t index = 0; index < mesh.indices.size(); index += 3) {
            const std::uint32_t first = mesh.indices[index];
            const math::Vec3 one = mesh.positions[mesh.indices[index + 1]] - mesh.positions[first];
            const math::Vec3 two = mesh.positions[mesh.indices[index + 2]] - mesh.positions[first];
            EXPECT_GT(math::Vec3::dot(math::Vec3::cross(one, two), mesh.normals[first]), 0.0F);
        }
    }
}

// The pixels of a meter fall with the distance, count the nearest part of the panel that the view shows, keep their number for a panel that turns away, and a panel out of sight has none.
TEST_F(GuiPanelShape3DTest, MeasuresThePixelsThatAViewShows) {
    const GuiPanelShape3D flat(kSize, 0.0F);
    const std::optional<float> close = flat.measure(makeClip({0.0F, 0.0F, -2.0F}), kPixels, 0.1F);
    const std::optional<float> distant = flat.measure(makeClip({0.0F, 0.0F, -8.0F}), kPixels, 0.1F);
    ASSERT_TRUE(close.has_value() && distant.has_value());
    EXPECT_NEAR(*close, 100.0F, 0.01F);
    EXPECT_NEAR(*distant, 25.0F, 0.01F);

    const std::optional<float> turned = flat.measure(makeClip({0.0F, 0.0F, -8.0F}, 1.3F), kPixels, 0.1F);
    ASSERT_TRUE(turned.has_value());
    EXPECT_GT(*turned, *distant);

    const std::optional<float> bent = GuiPanelShape3D(kSize, 1.0F).measure(makeClip({0.0F, 0.0F, -2.0F}), kPixels, 0.1F);
    ASSERT_TRUE(bent.has_value());
    EXPECT_GT(*bent, *close);

    EXPECT_FALSE(flat.measure(makeClip({0.0F, 0.0F, 2.0F}), kPixels, 0.1F).has_value());
    EXPECT_FALSE(flat.measure(makeClip({9.0F, 0.0F, -2.0F}), kPixels, 0.1F).has_value());
}

TEST_F(GuiPanelShape3DTest, RefusesASizeWithoutAreaAndACurveThatClosesOnItself) {
    EXPECT_THROW(GuiPanelShape3D::check({0.0F, 1.0F}, 0.0F), std::invalid_argument);
    EXPECT_THROW(GuiPanelShape3D::check({1.0F, std::numeric_limits<float>::infinity()}, 0.0F), std::invalid_argument);
    EXPECT_THROW(GuiPanelShape3D::check({7.0F, 1.0F}, 1.0F), std::invalid_argument);
    EXPECT_THROW(GuiPanelShape3D::check({1.0F, 1.0F}, std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    EXPECT_NO_THROW(GuiPanelShape3D::check({6.0F, 1.0F}, -1.0F));
}

} // namespace haylen::graphics3d
