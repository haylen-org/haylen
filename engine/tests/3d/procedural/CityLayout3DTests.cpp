#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/3d/procedural/CityLayout3D.hpp"
#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

class CityLayout3DTest : public ::testing::Test {
  protected:
    static constexpr std::array<math::Vec2, 5> kOutline{{{-300.0F, -200.0F}, {250.0F, -260.0F}, {380.0F, 40.0F}, {120.0F, 290.0F}, {-280.0F, 210.0F}}};

    // The distance from a point to the nearest side of an outline.
    static float getDistance(const std::vector<math::Vec2>& outline, math::Vec2 point) {
        float nearest = 1.0e9F;
        for (std::size_t corner = 0; corner < outline.size(); ++corner) {
            nearest = std::min(nearest, math::Geometry2D::distanceToSegment({outline[corner], outline[(corner + 1) % outline.size()]}, point));
        }
        return nearest;
    }

    math::Random random{12};
};

// The streets and the blocks cover the city once, the lots cover the yards once, and somebody on the sidewalk reaches the front of every lot.
TEST_F(CityLayout3DTest, SharesTheGroundAmongStreetsBlocksAndLots) {
    const CityLayout3D city = CityLayout3D::plan({.outline = kOutline, .irregularity = 1.0F}, random);
    ASSERT_GT(city.streets.size(), 5U);
    ASSERT_EQ(city.blocks.size(), city.streets.size() + 1);

    float ground = 0.0F;
    for (const CityLayout3D::Street& street : city.streets) {
        ground += math::Geometry2D::signedArea(street.outline);
    }
    std::vector<float> yards;
    for (const CityLayout3D::Block& block : city.blocks) {
        ground += math::Geometry2D::signedArea(block.outline);
        yards.push_back(math::Geometry2D::signedArea(block.yard));
    }
    const float whole = math::Geometry2D::signedArea(kOutline);
    EXPECT_NEAR(ground / whole, 1.0F, 1.0e-3F);

    for (const CityLayout3D::Lot& lot : city.lots) {
        yards[lot.block] -= math::Geometry2D::signedArea(lot.outline);
        const math::Vec2 start = lot.outline[lot.front];
        const math::Vec2 end = lot.outline[(lot.front + 1) % lot.outline.size()];
        EXPECT_GE((end - start).getLength(), 10.0F);
        EXPECT_NEAR(getDistance(city.blocks[lot.block].outline, (start + end) * 0.5F), 3.0F, 0.05F);
    }
    for (const float left : yards) {
        EXPECT_NEAR(left, 0.0F, 1.0F);
    }
}

// Two triangles of the ground over the same place would flicker through each other.
TEST_F(CityLayout3DTest, BuildsTheGroundOnceWithAndWithoutSidewalks) {
    for (const float sidewalk : {0.0F, 3.0F}) {
        const Geometry3D ground = CityLayout3D::plan({.outline = kOutline, .sidewalk = sidewalk}, random).buildGround({});
        float area = 0.0F;
        for (std::size_t corner = 0; corner < ground.indices.size(); corner += 3) {
            const math::Vec3 start = ground.positions[ground.indices[corner]];
            area += math::Vec3::cross(ground.positions[ground.indices[corner + 1]] - start, ground.positions[ground.indices[corner + 2]] - start).y * 0.5F;
        }
        EXPECT_NEAR(area / math::Geometry2D::signedArea(kOutline), 1.0F, 1.0e-3F) << "Sidewalks of " << sidewalk << " meters.";
    }
}

TEST_F(CityLayout3DTest, RefusesAnOutlineThatIsNotConvex) {
    const std::vector<math::Vec2> corner{{0.0F, 0.0F}, {300.0F, 0.0F}, {300.0F, 100.0F}, {100.0F, 100.0F}, {100.0F, 300.0F}, {0.0F, 300.0F}};
    EXPECT_THROW(static_cast<void>(CityLayout3D::plan({.outline = corner}, random)), std::invalid_argument);
}

} // namespace haylen::procedural3d
