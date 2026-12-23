#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>
#include <vector>

#include "2d/graphics/GpuVertex.hpp"
#include "2d/graphics/PathTessellation.hpp"
#include "2d/graphics/PolygonTessellation2D.hpp"
#include "haylen/2d/graphics/Path.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::graphics2d {

// Builds the triangles of rounded polygons and of the morphs between them and measures what they cover.
class PolygonShape2DTest : public ::testing::Test {
  protected:
    using Kind = math::RoundedPolygon2D::Kind;
    using Bands = PolygonTessellation2D::Bands;

    // The area that the triangles cover, and how much of it lies in triangles that fold back over others.
    struct Cover {
        float area = 0.0F;
        float folded = 0.0F;
    };

    static constexpr math::Vec2 kSize{120.0F, 80.0F};

    [[nodiscard]] static math::RoundedPolygon2D star(int points, float innerRadius, float rounding) {
        return math::RoundedPolygon2D({.kind = Kind::Star, .points = points, .innerRadius = innerRadius, .rounding = rounding});
    }

    // Returns the bands of a fill whose edge fades over the pixel.
    [[nodiscard]] static Bands fill(float pixel) {
        Bands bands;
        bands.add(pixel * 0.5F, math::Color::white().withAlpha(0.0F));
        bands.add(-pixel * 0.5F, math::Color::white());
        return bands;
    }

    // Returns the band of a line of the width inside the outline, without a fill.
    [[nodiscard]] static Bands line(float width) {
        Bands bands{.filled = false};
        bands.add(0.0F, math::Color::white());
        bands.add(-width, math::Color::white());
        return bands;
    }

    [[nodiscard]] static Cover measure(const PathTessellation::Triangles& triangles) {
        Cover cover;
        EXPECT_EQ(triangles.indices.size() % 3, 0U);
        for (std::size_t index = 0; index + 2 < triangles.indices.size(); index += 3) {
            std::array<math::Vec2, 3> corners;
            for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                const GpuVertex& vertex = triangles.vertices.at(triangles.indices[index + corner]);
                corners[corner] = {vertex.position[0], vertex.position[1]};
            }

            const float area = math::Vec2::cross(corners[1] - corners[0], corners[2] - corners[0]) * 0.5F;
            cover.area += area;
            cover.folded += std::max(-area, 0.0F);
        }

        return cover;
    }

    [[nodiscard]] static float getArea(std::span<const math::Vec2> outline) {
        float area = 0.0F;
        for (std::size_t index = 0; index < outline.size(); ++index) {
            area += math::Vec2::cross(outline[index], outline[(index + 1) % outline.size()]) * 0.5F;
        }

        return area;
    }
};

// The bands of an edge and the inside are one mesh that covers the outline once, at every progress of a morph and at every size of a pixel.
TEST_F(PolygonShape2DTest, CoversItsOutlineOnceWithoutFolds) {
    const std::vector<math::RoundedPolygon2D> polygons{star(5, 0.4F, 0.0F), star(12, 0.8F, 0.1F), math::RoundedPolygon2D({.kind = Kind::Circle}), math::RoundedPolygon2D({.kind = Kind::Pill}), math::RoundedPolygon2D({.points = 3, .rounding = 0.4F, .smoothing = 1.0F})};
    for (const math::RoundedPolygon2D& from : polygons) {
        for (const math::RoundedPolygon2D& to : polygons) {
            PolygonShape2D shape(from, to);
            for (const float progress : {0.0F, 0.3F, 0.7F, 1.0F}) {
                shape.setProgress(progress);
                for (const float pixel : {1.0F, 0.25F}) {
                    PolygonTessellation2D& tessellation = shape.getTessellation();
                    const Cover cover = measure(tessellation.getBands(shape, kSize, pixel, fill(pixel)));
                    const float outline = getArea(tessellation.getOutline(shape, kSize, pixel, pixel * 0.5F));
                    EXPECT_NEAR(cover.area, outline, outline * 0.002F);
                    EXPECT_LT(cover.folded, 0.05F) << "Progress " << progress;
                }
            }
        }
    }
}

// A line wider than half the polygon stops where the sides meet instead of crossing to the other side.
TEST_F(PolygonShape2DTest, StopsALineWhereThePolygonCloses) {
    const PolygonShape2D box(math::RoundedPolygon2D({.kind = Kind::Rectangle}));
    const Cover thin = measure(box.getTessellation().getBands(box, kSize, 1.0F, line(10.0F)));
    EXPECT_NEAR(thin.area, kSize.x * kSize.y - (kSize.x - 20.0F) * (kSize.y - 20.0F), 0.1F);

    const Cover thick = measure(box.getTessellation().getBands(box, kSize, 1.0F, line(500.0F)));
    EXPECT_NEAR(thick.area, kSize.x * kSize.y, 0.1F);
    EXPECT_LT(thick.folded, 0.05F);

    const PolygonShape2D sharp(star(5, 0.3F, 0.0F));
    const Cover whole = measure(sharp.getTessellation().getBands(sharp, {80.0F, 80.0F}, 1.0F, line(500.0F)));
    const float outline = getArea(sharp.getTessellation().getOutline(sharp, {80.0F, 80.0F}, 1.0F, 0.0F));
    EXPECT_LE(whole.area, outline + 0.1F);
    EXPECT_LT(whole.folded, 0.05F);
}

// A shape that draws again unchanged reads the triangles it kept, and one whose progress changes builds them in the storage it has.
TEST_F(PolygonShape2DTest, AllocatesNothingOnceItsStorageGrew) {
    PolygonShape2D shape(star(9, 0.7F, 0.2F), math::RoundedPolygon2D({.kind = Kind::Circle}));
    PolygonTessellation2D& tessellation = shape.getTessellation();
    for (int step = 0; step <= 20; ++step) {
        shape.setProgress(static_cast<float>(step) / 20.0F);
        static_cast<void>(tessellation.getBands(shape, kSize, 1.0F, fill(1.0F)));
    }

    const PathTessellation::Triangles* kept = &tessellation.getBands(shape, kSize, 1.0F, fill(1.0F));
    const test::AllocationTracker tracker;
    EXPECT_EQ(&tessellation.getBands(shape, kSize, 1.0F, fill(1.0F)), kept);
    for (int step = 0; step < 20; ++step) {
        shape.setProgress(0.03F + static_cast<float>(step) / 21.0F);
        static_cast<void>(tessellation.getBands(shape, kSize, 1.0F, fill(1.0F)));
    }

    EXPECT_EQ(tracker.getAllocations(), 0U);
}

// The glass reads from its triangles how deep each point lies inside the outline and which way the outline faces there.
TEST_F(PolygonShape2DTest, TellsTheGlassItsDepthAndTheWayOfItsEdge) {
    const PolygonShape2D shape(math::RoundedPolygon2D({.kind = Kind::Rectangle}));
    const PathTessellation::Triangles& triangles = shape.getTessellation().getGlass(shape, kSize, 1.0F, 2.0F, 12.0F);
    ASSERT_FALSE(triangles.vertices.empty());
    for (const GpuVertex& vertex : triangles.vertices) {
        const math::Vec2 position{vertex.position[0], vertex.position[1]};
        const float depth = std::min({position.x, position.y, kSize.x - position.x, kSize.y - position.y});
        EXPECT_NEAR(vertex.uv[0], depth, 0.01F);

        const float across = static_cast<float>(vertex.color & 0xFFU) / 255.0F * 2.0F - 1.0F;
        EXPECT_EQ(across > 0.0F, position.x > kSize.x * 0.5F);
    }
}

TEST_F(PolygonShape2DTest, FindsAPointInsideItsFormAtItsProgress) {
    const math::Rect2D area{100.0F, 50.0F, 80.0F, 80.0F};
    PolygonShape2D shape(star(4, 0.2F, 0.0F), math::RoundedPolygon2D({.kind = Kind::Rectangle}));
    EXPECT_TRUE(shape.contains(area, area.getCenter()));
    EXPECT_TRUE(shape.contains(area, {140.0F, 56.0F}));
    EXPECT_FALSE(shape.contains(area, {165.0F, 115.0F}));
    EXPECT_FALSE(shape.contains(area, {20.0F, 20.0F}));

    shape.setProgress(1.0F);
    EXPECT_TRUE(shape.contains(area, {165.0F, 115.0F}));
    EXPECT_FALSE(shape.contains({}, {0.0F, 0.0F}));
    EXPECT_THROW(shape.setProgress(std::numeric_limits<float>::infinity()), std::invalid_argument);
}

// A morph made in the middle of another one starts from the outline that shows there, in any area it draws in.
TEST_F(PolygonShape2DTest, GoesOnFromWhatAnotherMorphShows) {
    const math::Rect2D area{0.0F, 0.0F, 100.0F, 100.0F};
    PolygonShape2D first(star(6, 0.4F, 0.1F), math::RoundedPolygon2D({.kind = Kind::Circle}));
    first.setProgress(0.35F);
    static_cast<void>(first.contains(area, {50.0F, 50.0F}));

    PolygonShape2D second(first, PolygonShape2D(math::RoundedPolygon2D({.kind = Kind::Rectangle})));
    const float shown = getArea(first.getTessellation().getOutline(first, area.getSize(), 0.25F, 0.0F));
    EXPECT_NEAR(getArea(second.getTessellation().getOutline(second, area.getSize(), 0.25F, 0.0F)), shown, shown * 0.002F);
    for (float y = 2.5F; y < 100.0F; y += 5.0F) {
        for (float x = 2.5F; x < 100.0F; x += 5.0F) {
            EXPECT_EQ(second.contains(area, {x, y}), first.contains(area, {x, y})) << x << ", " << y;
        }
    }

    // A shape at an end of its morph hands its polygon over, which stays exact at any size.
    first.setProgress(1.0F);
    const PolygonShape2D third(first, first);
    EXPECT_TRUE(third.isSameForm(PolygonShape2D(math::RoundedPolygon2D({.kind = Kind::Circle}), math::RoundedPolygon2D({.kind = Kind::Circle}))));
}

TEST_F(PolygonShape2DTest, TellsShapesOfTheSameFormApartFromOthers) {
    const PolygonShape2D shape(star(5, 0.5F, 0.1F));
    EXPECT_TRUE(shape.isSameForm(PolygonShape2D(star(5, 0.5F, 0.1F))));
    EXPECT_FALSE(shape.isSameForm(PolygonShape2D(star(6, 0.5F, 0.1F))));

    PolygonShape2D morph(star(5, 0.5F, 0.1F), star(6, 0.5F, 0.1F));
    EXPECT_FALSE(shape.isSameForm(morph));
    PolygonShape2D other(star(5, 0.5F, 0.1F), star(6, 0.5F, 0.1F));
    EXPECT_TRUE(morph.isSameForm(other));
    other.setProgress(0.5F);
    EXPECT_FALSE(morph.isSameForm(other));
}

// The outline joins a path as one closed outline of curves that lies in the area.
TEST_F(PolygonShape2DTest, AddsItsOutlineToAPath) {
    const PolygonShape2D shape(math::RoundedPolygon2D({.kind = Kind::Pill}));
    Path path;
    shape.trace({10.0F, 20.0F, 100.0F, 40.0F}, path);
    const std::span<const math::Vec2> points = path.getPoints();
    ASSERT_GT(points.size(), 4U);
    EXPECT_EQ(std::ranges::count(path.getVerbs(), Path::Verb::Move), 1);
    EXPECT_EQ(std::ranges::count(path.getVerbs(), Path::Verb::Close), 1);
    const auto [left, right] = std::ranges::minmax(points, {}, &math::Vec2::x);
    const auto [top, bottom] = std::ranges::minmax(points, {}, &math::Vec2::y);
    EXPECT_NEAR(left.x, 10.0F, 0.01F);
    EXPECT_NEAR(right.x, 110.0F, 0.01F);
    EXPECT_NEAR(top.y, 20.0F, 0.01F);
    EXPECT_NEAR(bottom.y, 60.0F, 0.01F);
}

} // namespace haylen::graphics2d
