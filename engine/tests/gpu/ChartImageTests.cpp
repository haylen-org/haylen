#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/GpuUiTest.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

class GpuChartTest : public test::GpuUiTest {};

// An area of profits and losses paints the room between its line and zero on both sides of zero, and nothing on the other side of either.
TEST_P(GpuChartTest, FillsProfitsAndLossesOnTheirSideOfZero) {
    constexpr std::array<float, 5> kValues{3.0F, -3.0F, 3.0F, 0.0F, 3.0F};
    constexpr int kColumns = 80;
    constexpr int kRows = 40;
    const std::shared_ptr<Gui> gui = app->mount(R"({"kind": "column", "padding": 100, "style": {"background": "#FFFFFF"}, "children": [{"kind": "chart", "id": "chart", "width": 400, "height": 200, "series": [{"id": "profit", "type": "area", "color": "#FF101010", "values": [3, -3, 3, 0, 3]}]}]})");
    app->frames(60);
    std::optional<graphics::Image> image;
    ASSERT_NO_FATAL_FAILURE(readScreen(image));

    // The plot of a chart without axes keeps half a row padding from its edges, and 3 and -3 lie on the edges of the plot.
    const float inset = app->getMetric(Theme::Metric::RowPadding) * 0.5F;
    const math::Rect2D chart = app->getBounds(*gui, "chart");
    const math::Rect2D plot{chart.x + inset, chart.y + inset, chart.width - inset * 2.0F, chart.height - inset * 2.0F};
    const float zero = plot.getCenter().y;
    int filled = 0;
    int empty = 0;
    for (int column = 0; column < kColumns; ++column) {
        const float place = (static_cast<float>(column) + 0.5F) / static_cast<float>(kColumns) * static_cast<float>(kValues.size() - 1);
        const auto before = static_cast<std::size_t>(place);
        const float value = std::lerp(kValues[before], kValues[before + 1], place - static_cast<float>(before));
        const float line = zero - value / 3.0F * plot.height * 0.5F;
        for (int row = 0; row < kRows; ++row) {
            const math::Vec2 point{plot.x + plot.width * (static_cast<float>(column) + 0.5F) / static_cast<float>(kColumns), plot.y + plot.height * (static_cast<float>(row) + 0.5F) / static_cast<float>(kRows)};

            // The stroke of the line and the soft edges of the fill belong to neither side. The line is steep, so its stroke reaches further up and down than its width.
            if (std::fabs(point.y - line) < 12.0F || std::fabs(point.y - zero) < 3.0F) {
                continue;
            }

            const bool inside = point.y > std::min(line, zero) && point.y < std::max(line, zero);
            const float shade = getShade(*image, point);
            EXPECT_EQ(shade > 4.0F, inside) << "The column " << column << " and the row " << row << " are " << shade << " darker than the page.";
            ++(inside ? filled : empty);
        }
    }

    EXPECT_GT(filled, 300);
    EXPECT_GT(empty, 800);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuChartTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuChartTest);

} // namespace haylen::ui
