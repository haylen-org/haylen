#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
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

    // The plot inside the padding of its part, which keeps half a row padding from the edges of a chart without axes or a legend.
    [[nodiscard]] math::Rect2D getPlot(const Gui& gui) {
        const float inset = getMetric(Theme::Metric::RowPadding) * 0.5F;
        const math::Rect2D chart = getBounds(gui, "chart");
        return {chart.x + inset, chart.y + inset, chart.width - inset * 2.0F, chart.height - inset * 2.0F};
    }

    [[nodiscard]] std::vector<math::Rect2D> getBars() {
        const std::optional<math::Color> color = math::Color::parse(kBarColor);
        if (!color) {
            throw std::logic_error("The color of the bars does not parse.");
        }

        std::vector<math::Rect2D> bars;
        for (const graphics2d::Shape2D& shape : inspect(getUi()).shapes) {
            if (shape.color == *color) {
                bars.push_back(shape.bounds);
            }
        }

        return bars;
    }

    [[nodiscard]] std::string problem(const std::string& properties) {
        try {
            static_cast<void>(getUi().createGui(core::Json::parse(R"({"kind": "chart", )" + properties + "}")));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

// The labels at both ends of the axis show whole inside the chart, in both directions, while the line keeps running through the middle of each label.
TEST_F(ChartTest, KeepsTheLabelsAtTheEndsOfItsAxisInside) {
    for (const std::string direction : {"leftToRight", "rightToLeft"}) {
        auto gui = mountChart(R"("axes": true, "labels": ["January", "February", "December"], "series": [{"id": "visits", "values": [0, 5, 10]}])", direction);
        const math::Rect2D chart = getBounds(*gui, "chart");
        const std::vector<graphics2d::DrawList2D::Polyline> lines = inspect(getUi()).polylines;
        ASSERT_EQ(lines.size(), 1U);
        for (const auto& [name, place] : {std::pair{"January", 0}, std::pair{"December", 2}}) {
            const DrawListPlayer::DrawnText label = findDrawnText(getUi(), name);
            const float width = label.family->layout(label.content, label.style)->size.x;
            EXPECT_GE(label.origin.x, chart.x) << direction << ' ' << name;
            EXPECT_LE(label.origin.x + width, chart.getRight()) << direction << ' ' << name;
            EXPECT_NEAR(label.origin.x + width * 0.5F, lines.front().points[static_cast<std::size_t>(place)].x, 1.0F) << direction << ' ' << name;
        }

        getUi().unmount(*gui);
    }
}

TEST_F(ChartTest, DrawsEachLineAsOneStrokeAcrossThePlot) {
    auto gui = mountChart(R"("lineWidth": 3, "series": [{"id": "visits", "values": [0, 5, 10]}])");
    const std::vector<graphics2d::DrawList2D::Polyline> lines = inspect(getUi()).polylines;
    ASSERT_EQ(lines.size(), 1U);
    const graphics2d::DrawList2D::Polyline& line = lines.front();
    ASSERT_EQ(line.points.size(), 3U);
    EXPECT_FLOAT_EQ(line.width, 3.0F);

    // The plot keeps half a row padding from the edges of the chart, and a higher value lies higher.
    const float inset = getMetric(Theme::Metric::RowPadding) * 0.5F;
    const math::Rect2D chart = getBounds(*gui, "chart");
    EXPECT_NEAR(line.points.front().x, chart.x + inset, 0.5F);
    EXPECT_NEAR(line.points.back().x, chart.getRight() - inset, 0.5F);
    EXPECT_NEAR(line.points.front().y, chart.getBottom() - inset, 0.5F);
    EXPECT_NEAR(line.points.back().y, chart.y + inset, 0.5F);
}

TEST_F(ChartTest, RunsTheValuesFromTheRightInARightToLeftUi) {
    mountChart(R"("series": [{"id": "visits", "values": [0, 5, 10]}])", "rightToLeft");
    const std::vector<graphics2d::DrawList2D::Polyline> lines = inspect(getUi()).polylines;
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_GT(lines.front().points.front().x, lines.front().points.back().x);
}

TEST_F(ChartTest, StandsTheBarsOnTheBaselineOfZero) {
    auto gui = mountChart(R"("series": [{"id": "balance", "type": "bar", "color": ")" + std::string(kBarColor) + R"(", "values": [2, -2]}])");
    const std::vector<math::Rect2D> bars = getBars();
    ASSERT_EQ(bars.size(), 2U);
    const math::Rect2D plot = getPlot(*gui);
    EXPECT_NEAR(bars[0].y, plot.y, 0.5F);
    EXPECT_NEAR(bars[0].getBottom(), plot.getCenter().y, 0.5F);
    EXPECT_NEAR(bars[1].y, plot.getCenter().y, 0.5F);
    EXPECT_NEAR(bars[1].getBottom(), plot.getBottom(), 0.5F);
    EXPECT_LT(bars[0].x, bars[1].x);
}

// A bar whose sides fall between two pixels shows blurred beside a sharp one, so every side lies on a pixel at any scale of the UI and every bar takes the same width.
TEST_F(ChartTest, StandsTheBarsOnWholePixelsAtAFractionalScale) {
    getUi().setScaling({.mode = Scaling::Mode::Design, .factor = 1.37F});
    mountChart(R"("series": [{"id": "energy", "type": "bar", "color": ")" + std::string(kBarColor) + R"(", "values": [19, 23.2, 17.4, 21.1, 25.7, 21.7, 13]}])");
    const std::vector<math::Rect2D> bars = getBars();
    ASSERT_EQ(bars.size(), 7U);
    const math::Vec2 density = getUi().getBackend().getDensity();
    for (const math::Rect2D& bar : bars) {
        for (const float edge : {bar.x * density.x, bar.getRight() * density.x, bar.y * density.y, bar.getBottom() * density.y}) {
            EXPECT_NEAR(edge, std::round(edge), 0.02F);
        }

        EXPECT_NEAR(bar.width, bars.front().width, 0.01F);
    }
}

TEST_F(ChartTest, FillsAnAreaFromTheBaselineOfZero) {
    // A line keeps its lowest value at the bottom of the plot, while an area holds zero in its range, so the same values stand higher.
    auto line = mountChart(R"("series": [{"id": "visits", "values": [2, 4]}])");
    const math::Rect2D plot = getPlot(*line);
    ASSERT_EQ(inspect(getUi()).polylines.size(), 1U);
    EXPECT_NEAR(inspect(getUi()).polylines.front().points.front().y, plot.getBottom(), 0.5F);
    getUi().unmount(*line);

    auto area = mountChart(R"("series": [{"id": "visits", "type": "area", "values": [2, 4]}])");
    const std::vector<graphics2d::DrawList2D::Polyline> edges = inspect(getUi()).polylines;
    ASSERT_EQ(edges.size(), 1U);
    EXPECT_NEAR(edges.front().points.front().y, plot.getBottom() - plot.height * 0.5F, 0.5F);
    EXPECT_NEAR(edges.front().points.back().y, plot.y, 0.5F);
}

// An area of profits and losses closes one outline at each crossing of zero, so every outline lies on one side of it and holds the whole room between the line and zero.
TEST_F(ChartTest, FillsAnAreaOnBothSidesOfZero) {
    auto gui = mountChart(R"("series": [{"id": "profit", "type": "area", "values": [3, -3, 3, 0, 3]}])");
    const math::Rect2D plot = getPlot(*gui);
    const float zeroLine = plot.getCenter().y;
    const std::vector<graphics2d::DrawList2D::Polygon> areas = inspect(getUi()).polygons;
    ASSERT_EQ(areas.size(), 3U);

    float covered = 0.0F;
    for (std::size_t index = 0; index < areas.size(); ++index) {
        const std::vector<math::Vec2>& outline = areas[index].points;
        const float side = index == 1 ? 1.0F : -1.0F;
        float doubled = 0.0F;
        for (std::size_t at = 0; at < outline.size(); ++at) {
            const math::Vec2 next = outline[(at + 1) % outline.size()];
            EXPECT_GE((outline[at].y - zeroLine) * side, -0.5F) << "The outline " << index << " crosses zero.";
            doubled += outline[at].x * next.y - next.x * outline[at].y;
        }

        covered += std::fabs(doubled) * 0.5F;
    }

    // The five values stand a quarter of the plot apart, and every triangle under them is as high as half of it.
    EXPECT_NEAR(covered, plot.width * plot.height * 0.25F, plot.width * plot.height * 0.01F);
}

TEST_F(ChartTest, CountsTheSamplesOfAHistogramIntoBinsOfEqualWidth) {
    auto gui = mountChart(R"("bins": 3, "series": [{"id": "ages", "type": "histogram", "color": ")" + std::string(kBarColor) + R"(", "values": [1, 2, 2, 3, 3, 3]}])");
    const std::vector<math::Rect2D> bars = getBars();
    ASSERT_EQ(bars.size(), 3U);
    const float tallest = getPlot(*gui).height;
    EXPECT_NEAR(bars[0].height, tallest / 3.0F, 0.5F);
    EXPECT_NEAR(bars[1].height, tallest * 2.0F / 3.0F, 0.5F);
    EXPECT_NEAR(bars[2].height, tallest, 0.5F);
    EXPECT_NEAR(bars[0].width, bars[2].width, 0.01F);
    EXPECT_LT(bars[0].x, bars[1].x);
}

TEST_F(ChartTest, PlacesPointsAtTheirOwnCoordinates) {
    auto gui = mountChart(R"("series": [{"id": "trips", "type": "scatter", "color": ")" + std::string(kBarColor) + R"(", "points": [{"x": 0, "y": 0}, {"x": 10, "y": 5}, {"x": 20, "y": 10}]}])");
    const math::Rect2D plot = getPlot(*gui);
    const std::vector<math::Rect2D> points = getBars();
    ASSERT_EQ(points.size(), 3U);
    EXPECT_NEAR(points[0].getCenter().x, plot.x, 0.5F);
    EXPECT_NEAR(points[0].getCenter().y, plot.getBottom(), 0.5F);
    EXPECT_NEAR(points[1].getCenter().x, plot.getCenter().x, 0.5F);
    EXPECT_NEAR(points[2].getCenter().x, plot.getRight(), 0.5F);
    EXPECT_NEAR(points[2].getCenter().y, plot.y, 0.5F);
}

TEST_F(ChartTest, ShowsTheValuesOfTheSlotUnderTheMouseAndStepsWithTheArrows) {
    auto gui = mountChart(R"("labels": ["Jan", "Feb", "Mar"], "series": [{"id": "visits", "values": [0, 5, 10]}, {"id": "sales", "type": "bar", "values": [1, 2.5, 3]}])");
    const math::Rect2D plot = getPlot(*gui);
    pointer(platform::Event::Type::MouseMove, {plot.getRight() - 2.0F, plot.getCenter().y});
    frames(2);
    static_cast<void>(findDrawnText(getUi(), "Mar"));
    static_cast<void>(findDrawnText(getUi(), "visits: 10"));
    static_cast<void>(findDrawnText(getUi(), "sales: 3"));

    // Once focused, the first arrow only shows the ring of the focus, and the next ones step through the slots, which stay shown once the mouse leaves.
    pointer(platform::Event::Type::MouseMove, {plot.x, plot.getBottom() + 100.0F});
    gui->command(getUi().getContext(), "chart", "focus", core::Json::object());
    frames(3);
    key(input::Key::Right);
    key(input::Key::Right);
    key(input::Key::Right);
    frames(2);
    static_cast<void>(findDrawnText(getUi(), "Feb"));
    static_cast<void>(findDrawnText(getUi(), "sales: 2.5"));
}

// A chart between other controls is no trap for a gamepad or a remote: a press past its first value moves the focus on.
TEST_F(ChartTest, LetsTheFocusLeavePastTheEndsOfItsValues) {
    auto gui = mount(R"({"kind": "row", "gap": 20, "children": [{"kind": "button", "id": "day", "text": "Day"}, {"kind": "chart", "id": "chart", "width": 400, "height": 200, "series": [{"id": "visits", "values": [0, 5, 10]}]}]})");
    gui->command(getUi().getContext(), "chart", "focus", core::Json::object());
    frames(3);
    button(input::GamepadButton::DpadRight);
    button(input::GamepadButton::DpadRight);
    ASSERT_TRUE(isFocused(*gui, "chart"));
    static_cast<void>(findDrawnText(getUi(), "visits: 0"));

    button(input::GamepadButton::DpadLeft);
    EXPECT_TRUE(isFocused(*gui, "day"));
}

TEST_F(ChartTest, ZoomsAroundThePointerWithTheTrackpadAndPansSideways) {
    auto gui = mountChart(R"("series": [{"id": "visits", "values": [0, 1, 2, 3, 4, 5, 6, 7, 8]}])");
    const math::Rect2D plot = getPlot(*gui);

    // Scrolling up by the distance that doubles the zoom shows half the plot in the whole width, around the middle under the pointer.
    wheel(plot.getCenter(), 120.0F, 0.0F, true);
    frames(2);
    EXPECT_NEAR(findLastEvent("zoom").value.at("zoom").get<double>(), 2.0, 0.01);
    const std::vector<graphics2d::DrawList2D::Polyline> zoomed = inspect(getUi()).polylines;
    ASSERT_EQ(zoomed.size(), 1U);
    EXPECT_LT(zoomed.front().points.front().x, plot.x);
    EXPECT_GT(zoomed.front().points.back().x, plot.getRight());

    // The horizontal trackpad moves the plot along its length.
    const float before = zoomed.front().points.front().x;
    wheel(plot.getCenter(), 0.0F, -50.0F, true);
    frames(2);
    const std::vector<graphics2d::DrawList2D::Polyline> panned = inspect(getUi()).polylines;
    ASSERT_EQ(panned.size(), 1U);
    EXPECT_LT(panned.front().points.front().x, before);
}

TEST_F(ChartTest, DrawsNoLineOfASingleValue) {
    mountChart(R"("series": [{"id": "visits", "values": [4]}])");
    EXPECT_TRUE(inspect(getUi()).polylines.empty());
}

TEST_F(ChartTest, ReportsProblemsOfTheSeriesAndTheRange) {
    EXPECT_EQ(problem(R"("series": [{"values": [1]}])"), "The property \"series\" of a \"chart\" must hold objects with an id and a list of values.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": []}, {"id": "a", "values": []}])"), "The property \"series\" of a \"chart\" uses the series id \"a\" more than once.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "type": "pie", "values": []}])"), "The property \"series\" of a \"chart\" has a \"type\" other than \"line\", \"area\", \"bar\", \"scatter\" or \"histogram\".");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "type": "scatter"}])"), "The property \"series\" of a \"chart\" gives the series of points \"a\" no list of points.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "type": "histogram", "values": [1]}, {"id": "b", "values": [1]}])"), "The property \"series\" of a \"chart\" mixes series of the type \"histogram\" with series of other types.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": ["one"]}])"), "The property \"series\" of a \"chart\" gives the series \"a\" a value that is not a number from -1e30 to 1e30.");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": [], "color": "green"}])"), "The property \"series\" of a \"chart\" gives the series \"a\" a color that is not a color such as \"#FF2E7D32\".");
    EXPECT_EQ(problem(R"("series": [{"id": "a", "values": [], "width": 2}])"), "Unknown key \"width\" in \"chart.series\".");
    EXPECT_EQ(problem(R"("minimum": 5, "maximum": 5)"), "The property \"maximum\" of a \"chart\" must leave \"maximum\" greater than \"minimum\".");
}

} // namespace haylen::ui
