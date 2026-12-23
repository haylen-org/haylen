#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "haylen/3d/procedural/SurfaceScatter3D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

// Scatters over a floor of 20 by 20 meters that meets a wall of the same width and height, and over grids of heights.
class SurfaceScatter3DTest : public ::testing::Test {
  protected:
    using Instances = std::vector<SurfaceScatter3D::Instance>;

    [[nodiscard]] SurfaceScatter3D::Surface getFloorAndWall() const {
        return SurfaceScatter3D::Surface::fromTriangles(positions, {}, indices);
    }

    [[nodiscard]] static Instances generate(const SurfaceScatter3D::Surface& surface, const SurfaceScatter3D::Options& options, std::uint64_t seed = 5) {
        math::Random random(seed);
        return SurfaceScatter3D::generate(surface, options, random);
    }

    // The heights of a ramp that climbs along `x` by the share of its length.
    [[nodiscard]] static std::vector<float> getRamp(int side, float climb) {
        std::vector<float> heights;
        for (int z = 0; z < side; ++z) {
            for (int x = 0; x < side; ++x) {
                heights.push_back(static_cast<float>(x) * climb);
            }
        }

        return heights;
    }

    // The floor is one small triangle next to a large one, so points that ignore the area of the triangles crowd the small one.
    const std::vector<math::Vec3> positions{{-10.0F, 0.0F, -10.0F}, {-10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, -10.0F}, {-8.0F, 0.0F, -10.0F}, {-10.0F, 20.0F, -10.0F}, {10.0F, 20.0F, -10.0F}};
    const std::vector<std::uint32_t> indices{0, 1, 4, 4, 1, 2, 4, 2, 3, 0, 3, 6, 0, 6, 5};
    const std::vector<std::uint32_t> positionsPastTheEnd{0, 1, 9};
};

// The density counts instances for each square meter, however the triangles split the surface, and a slope limit keeps grass off the wall.
TEST_F(SurfaceScatter3DTest, SpreadsEvenlyOverTheAreaThatIsFlatEnough) {
    const Instances everywhere = generate(getFloorAndWall(), {.density = 10.0F});
    EXPECT_EQ(everywhere.size(), 8000U);
    const Instances grass = generate(getFloorAndWall(), {.density = 10.0F, .maxSlope = 0.5F});
    EXPECT_NEAR(static_cast<double>(grass.size()), 4000.0, 250.0);
    EXPECT_TRUE(std::ranges::all_of(grass, [](const SurfaceScatter3D::Instance& blade) { return std::fabs(blade.position.y) < 1e-4F; }));

    for (const float corner : {-10.0F, -5.0F, 0.0F, 5.0F}) {
        const auto count = std::ranges::count_if(grass, [corner](const SurfaceScatter3D::Instance& blade) { return blade.position.x >= corner && blade.position.x < corner + 5.0F && blade.position.z >= corner && blade.position.z < corner + 5.0F; });
        EXPECT_NEAR(static_cast<double>(count), 250.0, 65.0) << "The square from " << corner << " meters.";
    }
}

// Trees keep their distance even across the triangles, and no gap stays where another one fits.
TEST_F(SurfaceScatter3DTest, KeepsTheDistanceAndFillsTheSurface) {
    const std::vector<float> heights = getRamp(21, 0.5F);
    const auto ramp = SurfaceScatter3D::Surface::fromHeights(heights, 21, 21, 1.0F, {});
    const Instances trees = generate(ramp, {.method = SurfaceScatter3D::Method::Poisson, .spacing = 1.5F});
    // clang-format off
    const auto closest = [&trees](math::Vec3 place, const SurfaceScatter3D::Instance* self) {
        float nearest = 1000.0F;
        for (const SurfaceScatter3D::Instance& tree : trees) {
            nearest = &tree == self ? nearest : std::min(nearest, (tree.position - place).getLength());
        }
        return nearest;
    };
    // clang-format on
    for (const SurfaceScatter3D::Instance& tree : trees) {
        ASSERT_GE(closest(tree.position, &tree), 1.4999F);
        ASSERT_NEAR(tree.position.y, tree.position.x * 0.5F, 1e-3F);
    }

    int gaps = 0;
    for (const SurfaceScatter3D::Instance& place : generate(ramp, {.density = 4.0F}, 9)) {
        gaps += closest(place.position, nullptr) > 1.5F ? 1 : 0;
    }
    EXPECT_LT(gaps, 90) << "Of 1789 places on the ramp, at most one in 20 has room for another tree.";
}

// A path painted into the mask, a house and a density map all keep instances away, and a dense share brings them closer together.
TEST_F(SurfaceScatter3DTest, KeepsOutOfMasksAndZones) {
    const std::vector<float> heights(441, 0.0F);
    std::vector<float> mask(441, 1.0F);
    for (std::size_t vertex = 0; vertex < mask.size(); ++vertex) {
        mask[vertex] = vertex % 21 < 5 ? 0.0F : 1.0F;
    }

    const auto ground = SurfaceScatter3D::Surface::fromHeights(heights, 21, 21, 1.0F, {});
    SurfaceScatter3D::Options options{.density = 8.0F, .mask = mask, .exclusions = {math::Sphere3D{{10.0F, 0.0F, 10.0F}, 3.0F}, math::Box3D{{15.0F, -1.0F, 0.0F}, {20.0F, 1.0F, 5.0F}}}};
    const Instances instances = generate(ground, options);
    EXPECT_GT(instances.size(), 1000U);
    for (const SurfaceScatter3D::Instance& instance : instances) {
        ASSERT_GT(instance.position.x, 4.0F);
        ASSERT_GT((instance.position - math::Vec3{10.0F, 0.0F, 10.0F}).getLength(), 3.0F);
        ASSERT_FALSE(instance.position.x > 15.0F && instance.position.z < 5.0F);
    }

    options = {.method = SurfaceScatter3D::Method::Poisson, .spacing = 0.5F, .maximumSpacing = 2.0F};
    options.densityMap = [](math::Vec3 point) { return point.x < 10.0F ? 1.0F : 0.01F; };
    const Instances forest = generate(ground, options);
    const auto dense = std::ranges::count_if(forest, [](const SurfaceScatter3D::Instance& tree) { return tree.position.x < 10.0F; });
    EXPECT_GT(dense, 8 * (static_cast<std::ptrdiff_t>(forest.size()) - dense));
}

// Each height has the kinds of its layer, nothing grows above the last one, and what leans follows the slope while what stands stays upright.
TEST_F(SurfaceScatter3DTest, PicksKindsByHeightAndLeansWithTheSlope) {
    const std::vector<float> heights = getRamp(21, 0.5F);
    const auto ramp = SurfaceScatter3D::Surface::fromHeights(heights, 21, 21, 1.0F, {});
    SurfaceScatter3D::Options options{.density = 5.0F, .layers = {{0.0F, 4.0F, {1.0F}}, {4.0F, 8.0F, {0.0F, 1.0F, 1.0F}}}, .minScale = 0.5F, .maxScale = 2.0F, .alignToNormal = true, .offset = 1.0F};
    const math::Vec3 normal = math::Vec3{-0.5F, 1.0F, 0.0F}.getNormalized();
    const Instances leaning = generate(ramp, options);
    EXPECT_GT(leaning.size(), 1000U);
    for (const SurfaceScatter3D::Instance& instance : leaning) {
        const float ground = instance.position.y - normal.y;
        ASSERT_LE(ground, 8.001F);
        ASSERT_EQ(instance.type == 0U, ground <= 4.0F) << ground;
        ASSERT_NEAR(math::Vec3::dot(instance.rotation.rotate(math::Vec3::up()), normal), 1.0F, 1e-4F);
        ASSERT_TRUE(instance.scale >= 0.5F && instance.scale <= 2.0F);
    }

    options.alignToNormal = false;
    for (const SurfaceScatter3D::Instance& instance : generate(ramp, options)) {
        ASSERT_NEAR(instance.rotation.rotate(math::Vec3::up()).y, 1.0F, 1e-5F);
    }
}

// The renderer skips the regions out of sight, so every instance lies in the region of its batch, and no batch outgrows the limit.
TEST_F(SurfaceScatter3DTest, GroupsTheInstancesByRegionAndKind) {
    const Instances instances = generate(getFloorAndWall(), {.density = 5.0F, .weights = {1.0F, 1.0F}, .maxSlope = 0.5F});
    const std::vector<SurfaceScatter3D::Batch> batches = SurfaceScatter3D::group(instances, 10.0F, 200);
    std::size_t total = 0;
    for (const SurfaceScatter3D::Batch& batch : batches) {
        total += batch.transforms.size();
        ASSERT_LE(batch.transforms.size(), 200U);
        const math::Vec3 first = batch.transforms.front().getTranslation();
        for (const math::Mat4& transform : batch.transforms) {
            const math::Vec3 place = transform.getTranslation();
            ASSERT_EQ(std::floor(place.x / 10.0F), std::floor(first.x / 10.0F));
            ASSERT_EQ(std::floor(place.z / 10.0F), std::floor(first.z / 10.0F));
        }
    }
    EXPECT_EQ(total, instances.size());
    EXPECT_GE(batches.size(), 16U);
    EXPECT_EQ(SurfaceScatter3D::group(instances, 0.0F, instances.size()).size(), 2U);
}

TEST_F(SurfaceScatter3DTest, RefusesWhatHasNoSurface) {
    const std::vector<math::Vec3> line{{}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};
    const std::vector<std::uint32_t> triangle{0, 1, 2};
    EXPECT_THROW(static_cast<void>(generate(SurfaceScatter3D::Surface::fromTriangles(line, {}, triangle), {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate(getFloorAndWall(), {.density = 1e9F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(SurfaceScatter3D::Surface::fromTriangles(line, {}, positionsPastTheEnd)), std::invalid_argument);
}

} // namespace haylen::procedural3d
