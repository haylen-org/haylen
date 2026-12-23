#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "3d/graphics/SplatKeys3D.hpp"
#include "3d/graphics/SplatOrder3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Orders the splats of a cloud for an eye by the keys that the CPU and the GPU share: from the farthest to the nearest, without the splats outside the view.
class SplatOrder3DTest : public ::testing::Test {
  protected:
    static constexpr math::Box3D kBounds{{-10.0F, -10.0F, -10.0F}, {10.0F, 10.0F, 10.0F}};

    // The eye at 5 meters along `z` looks along negative `z` with a field of view of 60 degrees.
    [[nodiscard]] static SplatKeys3D::Sight getSight() {
        const math::Vec3 eye{0.0F, 0.0F, 5.0F};
        const math::Mat4 view = math::Mat4::lookAt(eye, {0.0F, 0.0F, 0.0F});
        const math::Mat4 projection = math::Mat4::perspective({.nearPlane = 0.1F, .farPlane = 100.0F});
        return {.viewProjection = projection * view, .eye = eye};
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    SplatOrder3D sorter;
};

// The splats draw from the farthest to the nearest whatever order the cloud holds them in, the splat behind the eye stays out, and the places past the splats in sight name none.
TEST_F(SplatOrder3DTest, OrdersTheSplatsFromTheFarthest) {
    const std::array<math::Vec4, 4> centers{{{0.0F, 0.0F, 1.5F, 0.1F}, {0.0F, 0.0F, -3.0F, 0.1F}, {0.0F, 0.0F, 9.0F, 0.1F}, {0.5F, 0.0F, -1.0F, 0.1F}}};
    std::array<float, 6> order{};

    const std::size_t seen = sorter.sort(jobs, centers, SplatKeys3D(getSight(), kBounds), order);
    ASSERT_EQ(seen, 3U) << "The splat behind the eye lies outside the view.";
    EXPECT_EQ(order, (std::array<float, 6>{1.0F, 3.0F, 0.0F, -1.0F, -1.0F, -1.0F}));
}

// The model of a sight moves the cloud before the keys measure it, so a cloud turned around draws its splats in the other order.
TEST_F(SplatOrder3DTest, MeasuresTheSplatsWhereTheModelPlacesThem) {
    const std::array<math::Vec4, 2> centers{{{0.0F, 0.0F, 1.0F, 0.1F}, {0.0F, 0.0F, -1.0F, 0.1F}}};
    std::array<float, 2> order{};
    SplatKeys3D::Sight turned = getSight();
    turned.model = math::Mat4::compose({0.0F, 0.0F, 0.0F}, math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi), {1.0F, 1.0F, 1.0F});

    ASSERT_EQ(sorter.sort(jobs, centers, SplatKeys3D(turned, kBounds), order), 2U);
    EXPECT_EQ(order[0], 0.0F);
    EXPECT_EQ(order[1], 1.0F);
}

// The key of the farthest corner of the bounds is 0, two splats a centimeter apart in front of the eye take keys of their own, a splat whose cutoff reaches into the view keeps a key, and one wholly outside takes the last.
TEST_F(SplatOrder3DTest, KeepsTheFinestStepsNearTheEye) {
    const SplatKeys3D keys(getSight(), kBounds);
    const std::uint16_t close = keys.measure({0.0F, 0.0F, 4.0F, 0.1F});
    const std::uint16_t closer = keys.measure({0.0F, 0.0F, 4.01F, 0.1F});
    EXPECT_GT(closer, close);
    EXPECT_LT(close, SplatKeys3D::kHidden);
    EXPECT_LT(keys.measure({0.0F, 0.0F, -10.0F, 0.1F}), keys.measure({0.0F, 0.0F, -9.0F, 0.1F}));
    EXPECT_LT(keys.measure({9.0F, 0.0F, 0.0F, 8.0F}), SplatKeys3D::kHidden) << "The cutoff of the splat reaches into the view.";
    EXPECT_EQ(keys.measure({9.0F, 0.0F, 0.0F, 0.1F}), SplatKeys3D::kHidden);
}

// A view without perspective orders the splats by their distance along its direction, so a splat far to the side of the eye draws before a nearer layer only when it lies behind that layer.
TEST_F(SplatOrder3DTest, OrdersAViewWithoutPerspectiveAlongItsDirection) {
    const math::Vec3 eye{0.0F, 0.0F, 5.0F};
    const math::Mat4 view = math::Mat4::lookAt(eye, {0.0F, 0.0F, 0.0F});
    const math::Mat4 projection = math::Mat4::orthographic({.left = -10.0F, .right = 10.0F, .bottom = -10.0F, .top = 10.0F, .nearPlane = 0.1F, .farPlane = 100.0F});
    const SplatKeys3D::Sight sight{.viewProjection = projection * view, .eye = eye, .along = math::Vec3{0.0F, 0.0F, -1.0F}};
    const std::array<math::Vec4, 2> centers{{{0.0F, 0.0F, 0.0F, 0.1F}, {9.0F, 0.0F, 1.0F, 0.1F}}};
    std::array<float, 2> order{};

    ASSERT_EQ(sorter.sort(jobs, centers, SplatKeys3D(sight, kBounds), order), 2U);
    EXPECT_EQ(order[0], 0.0F) << "The splat at the side stands farther from the eye but nearer along the view.";
    EXPECT_EQ(order[1], 1.0F);
}

// An order refuses fewer places than there are splats.
TEST_F(SplatOrder3DTest, RefusesFewerPlacesThanSplats) {
    const std::array<math::Vec4, 2> centers{{{0.0F, 0.0F, 0.0F, 0.1F}, {0.0F, 0.0F, -1.0F, 0.1F}}};
    std::array<float, 1> order{};
    EXPECT_THROW(static_cast<void>(sorter.sort(jobs, centers, SplatKeys3D(getSight(), kBounds), order)), std::invalid_argument);
}

} // namespace haylen::graphics3d
