#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ChartTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The color of the bars of the tests, which no part of the theme paints.
    static constexpr const char* kBarColor = "#FF2E7D32";

    std::shared_ptr<Gui> mountChart(const std::string& properties, const std::string& direction = "leftToRight") {
        auto gui = mount(R"({"kind": "column", "direction": ")" + direction + R"(", "children": [{"kind": "chart", "id": "chart", "width": 400, "height": 200, )" + properties + "}]}");
        frames(2);
        return gui;
    }

    [[nodiscard]] std::vector<math::Rect> getBars() {
        const std::optional<math::Color> color = math::Color::parse(kBarColor);
        if (!color) {
            throw std::logic_error("The color of the bars does not parse.");
        }

        std::vector<math::Rect> bars;
        for (const graphics2d::Shape& shape : inspect(getUi()).shapes) {
            if (shape.color == *color) {
                bars.push_back(shape.bounds);
            }
        }

        return bars;
    }

    [[nodiscard]] std::string problem(const std::string& properties) {
        try {
            (void)getUi().createGui(core::Json::parse(R"({"kind": "chart", )" + properties + "}"));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

TEST_F(ChartTest, DrawsEachLineAsOneStrokeAcrossThePlot) {
    auto gui = mountChart(R"("lineWidth": 3, "series": [{"id": "visits", "values": [0, 5, 10]}])");
    const std::vector<DrawList::Polyline> lines = inspect(getUi()).polylines;
    ASSERT_EQ(lines.size(), 1U);
    const DrawList::Polyline& line = lines.front();
    ASSERT_EQ(line.points.size(), 3U);
    EXPECT_FLOAT_EQ(line.width, 3.0F);

    // The plot keeps half a row padding from the edges of the chart, and a higher value lies higher.
    const float inset = getMetric(Theme::Metric::RowPadding) * 0.5F;
    const math::Rect chart = getBounds(*gui, "chart");
    EXPECT_NEAR(line.points.front().x, chart.x + inset, 0.5F);
    EXPECT_NEAR(line.points.back().x, chart.getRight() - inset, 0.5F);
    EXPECT_NEAR(line.points.front().y, chart.getBottom() - inset, 0.5F);
    EXPECT_NEAR(line.points.back().y, chart.y + inset, 0.5F);
}

TEST_F(ChartTest, RunsTheValuesFromTheRightInARightToLeftUi) {
    mountChart(R"("series": [{"id": "visits", "values": [0, 5, 10]}])", "rightToLeft");
    const std::vector<DrawList::Polyline> lines = inspect(getUi()).polylines;
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_GT(lines.front().points.front().x, lines.front().points.back().x);
}

TEST_F(ChartTest, StandsTheBarsOnTheBaselineOfZero) {
    mountChart(R"("series": [{"id": "balance", "type": "bar", "color": ")" + std::string(kBarColor) + R"(", "values": [2, -2]}])");
    const std::vector<math::Rect> bars = getBars();
    ASSERT_EQ(bars.size(), 2U);
    EXPECT_NEAR(bars[0].getBottom(), bars[1].y, 0.5F);
    EXPECT_NEAR(bars[0].height, bars[1].height, 0.5F);
    EXPECT_LT(bars[0].x, bars[1].x);
}

TEST_F(ChartTest, DrawsNoLineOfASingleValue) {
    mountChart(R"("series": [{"id": "visits", "values": [4]}])");
    EXPECT_TRUE(inspect(getUi()).polylines.empty());
}

TEST_F(ChartTest, AllocatesNothingWhileIdle) {
    // clang-format off
    const auto measure = [this] {
        frames(10);
        const test::AllocationTracker tracker;
        frames(30);
        return tracker.getTotal();
    };
    // clang-format on
    auto plain = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 200}]})");
    const std::size_t without = measure();
    getUi().unmount(*plain);

    auto gui = mountChart(R"("series": [{"id": "visits", "values": [0, 5, 10, 3, 8]}, {"id": "sales", "type": "bar", "values": [4, 2, 6, 1, 7]}])");
    EXPECT_EQ(measure(), without);
}

TEST_F(ChartTest, ReportsProblemsOfTheSeriesAndTheRange) {
    EXPECT_EQ(problem(R"("series": [{"values": [1]}])"), "The property \"series\" of a \"chart\" must hold objects with an id and a list of values.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": []}, {"id": "a", "values": []}])"), "The property \"series\" of a \"chart\" uses the series id \"a\" more than once.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "type": "pie", "values": []}])"), "The property \"series\" of a \"chart\" has a \"type\" other than \"line\" or \"bar\".");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": ["one"]}])"), "The property \"series\" of a \"chart\" gives the series \"a\" a value that is not a number from -1e30 to 1e30.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": [], "color": "green"}])"), "The property \"series\" of a \"chart\" gives the series \"a\" a color that is not a color such as \"#FF2E7D32\".");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": [], "width": 2}])"), "Unknown key \"width\" in \"chart.series\".");
    EXPECT_EQ(problem(R"("minimum": 5, "maximum": 5)"), "The property \"maximum\" of a \"chart\" must leave \"maximum\" greater than \"minimum\".");
}

} // namespace haylen::ui
