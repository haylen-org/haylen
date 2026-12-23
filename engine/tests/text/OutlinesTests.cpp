#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Outlines.hpp"
#include "haylen/text/Style.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::text {

// Turns text of the default font into outlines.
class OutlinesTest : public ::testing::Test {
  protected:
    using Shape = std::vector<std::vector<math::Vec2>>;

    [[nodiscard]] Shape make(std::string_view text, const Style& style) {
        return Outlines::make(*fixture.engine().getService<FontLibrary>().getDefaultFamily()->layout(text, style));
    }

    [[nodiscard]] static std::size_t countHoles(const Shape& shape) {
        return static_cast<std::size_t>(std::ranges::count_if(shape, [](const std::vector<math::Vec2>& outline) { return math::Geometry2D::signedArea(outline) < 0.0F; }));
    }

    [[nodiscard]] static math::Rect2D boundsOf(const Shape& shape) {
        std::vector<math::Vec2> points;
        for (const std::vector<math::Vec2>& outline : shape) {
            points.insert(points.end(), outline.begin(), outline.end());
        }

        return math::Geometry2D::bounds(points);
    }

    test::EngineFixture fixture;
};

TEST_F(OutlinesTest, OutlinesTheLettersWithTheirHolesWhereTheyAreLaidOut) {
    const Shape letters = make("Bi o", {.size = 100.0F});
    EXPECT_EQ(letters.size(), 7U);
    EXPECT_EQ(countHoles(letters), 3U);

    // The letters stand inside the block of their text, and twice the size covers four times the area.
    const math::Rect2D bounds = boundsOf(letters);
    const auto layout = fixture.engine().getService<FontLibrary>().getDefaultFamily()->layout("Bi o", {.size = 100.0F});
    EXPECT_GE(bounds.x, 0.0F);
    EXPECT_LE(bounds.x + bounds.width, layout->size.x);
    EXPECT_LE(bounds.y + bounds.height, layout->lines.front().baseline + 3.0F);
    EXPECT_NEAR(math::Polygon2D::getArea(make("Bi o", {.size = 200.0F})), math::Polygon2D::getArea(letters) * 4.0F, math::Polygon2D::getArea(letters) * 0.05F);
    EXPECT_TRUE(make("  ", {}).empty());
}

// The synthetic bold widens the strokes and keeps the holes open, the synthetic slant leans the top of a letter forward, and a line under the text joins its outlines.
TEST_F(OutlinesTest, FollowsTheStyleOfTheText) {
    const Shape plain = make("I", {.size = 100.0F});
    const Shape bold = make("I", {.size = 100.0F, .bold = true});
    EXPECT_GT(boundsOf(bold).width, boundsOf(plain).width + 1.0F);
    EXPECT_NEAR(boundsOf(bold).height, boundsOf(plain).height, 0.1F);
    EXPECT_EQ(countHoles(make("o", {.size = 100.0F, .bold = true})), 1U);

    const Shape slanted = make("I", {.size = 100.0F, .italic = true});
    EXPECT_GT(boundsOf(slanted).width, boundsOf(plain).width + 5.0F);
    EXPECT_NEAR(math::Polygon2D::getArea(slanted), math::Polygon2D::getArea(plain), 5.0F);
    EXPECT_EQ(make("I", {.size = 100.0F, .underline = true}).size(), 2U);
}

TEST_F(OutlinesTest, RefusesAToleranceThatIsNoLength) {
    const auto layout = fixture.engine().getService<FontLibrary>().getDefaultFamily()->layout("I", {});
    EXPECT_THROW(static_cast<void>(Outlines::make(*layout, -1.0F)), std::invalid_argument);
}

} // namespace haylen::text
