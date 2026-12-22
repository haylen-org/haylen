#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/platform/Display.hpp"
#include "haylen/platform/WindowPlacement.hpp"
#include "support/DisplayLayout.hpp"

namespace haylen::platform {

TEST(WindowPlacementTest, AnchorsWindowsToTheAreaOfADisplay) {
    EXPECT_EQ(test::DisplayLayout::place(R"("center")"), (math::Rect2D{760.0F, 470.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottom"})"), (math::Rect2D{760.0F, 940.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottom", "area": "full"})"), (math::Rect2D{760.0F, 980.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "top"})"), (math::Rect2D{760.0F, 0.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "left"})"), (math::Rect2D{0.0F, 470.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "right"})"), (math::Rect2D{1520.0F, 470.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "topLeft", "offset": [16, 24]})"), (math::Rect2D{16.0F, 24.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "topRight"})"), (math::Rect2D{1520.0F, 0.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottomLeft"})"), (math::Rect2D{0.0F, 940.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottomRight", "offset": [-10, -10]})"), (math::Rect2D{1510.0F, 930.0F, 400.0F, 100.0F}));

    // Displays count from 1 or go by their ids, and a display past the last one or one that is not connected is the primary display.
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottom", "display": 2})"), (math::Rect2D{-920.0F, 1000.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottom", "display": "side-id"})"), (math::Rect2D{-920.0F, 1000.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "top", "display": 1})"), (math::Rect2D{760.0F, 0.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "top", "display": 3})"), (math::Rect2D{760.0F, 0.0F, 400.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "top", "display": "gone"})"), (math::Rect2D{760.0F, 0.0F, 400.0F, 100.0F}));

    // Without a primary display, the first display takes its place.
    std::vector<Display> unflagged = test::DisplayLayout::twoDisplays();
    unflagged.front().primary = false;
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "topLeft"})", unflagged), (math::Rect2D{0.0F, 0.0F, 400.0F, 100.0F}));
}

TEST(WindowPlacementTest, FillsAreasAndPlacesPoints) {
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "bottom", "fill": "width"})"), (math::Rect2D{0.0F, 940.0F, 1920.0F, 100.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"anchor": "right", "fill": "height"})"), (math::Rect2D{1520.0F, 0.0F, 400.0F, 1040.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"fill": "both", "area": "full", "display": 2})"), (math::Rect2D{-1440.0F, 200.0F, 1440.0F, 900.0F}));
    EXPECT_EQ(test::DisplayLayout::place(R"({"x": -300.5, "y": 250})"), (math::Rect2D{-300.5F, 250.0F, 400.0F, 100.0F}));

    // Anchored windows land on whole points, so their edges stay sharp.
    EXPECT_EQ(test::DisplayLayout::place(R"("center")", test::DisplayLayout::twoDisplays(), {401.0F, 101.0F}), (math::Rect2D{760.0F, 470.0F, 401.0F, 101.0F}));

    for (const char* position : {R"("center")", R"({"x": 12, "y": 34})", R"({"anchor": "bottomRight", "area": "full", "display": 2, "offset": [-4, 6], "fill": "height"})", R"({"anchor": "left", "display": "side-id"})"}) {
        const core::Json document = core::Json::parse(position);
        const WindowPlacement placement = WindowPlacement::fromJson(core::JsonReader(document, "position.json"));
        const core::Json written = placement.toJson();
        EXPECT_EQ(WindowPlacement::fromJson(core::JsonReader(written, "position.json")), placement) << position;
    }
}

// A wrong position names the key of the document that holds it and what the key needs.
TEST(WindowPlacementTest, NamesTheKeyOfAWrongPosition) {
    const core::Json document = core::Json::parse(R"({"word": "left", "anchored": {"anchor": "middle"}, "numbered": {"display": 0}, "point": {"x": 3}})");
    const core::JsonReader file(document, "haylen.json");

    // clang-format off
    const auto refusal = [&file](const char* key) {
        try {
            static_cast<void>(WindowPlacement::fromJson(file.at(key)));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(refusal("word"), R"(The key "word" of "haylen.json" needs "center", a point with "x" and "y" or an object with an "anchor", not "left".)");
    EXPECT_EQ(refusal("anchored"), R"(The key "anchored.anchor" of "haylen.json" needs "center", "top", "bottom", "left", "right", "topLeft", "topRight", "bottomLeft" or "bottomRight", not "middle".)");
    EXPECT_EQ(refusal("numbered"), R"(The key "numbered.display" of "haylen.json" needs "primary", the number of a display from 1 or the id of a display, not 0.)");
    EXPECT_EQ(refusal("point"), R"(The file "haylen.json" lacks the key "point.y".)");
}

} // namespace haylen::platform
