#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/style/StyleWriter.hpp"

namespace haylen::ui {

class StyleWriterTest : public ::testing::Test {
  protected:
    [[nodiscard]] static ComponentStyle read(const core::Json& style) {
        return ComponentStyle::fromJson(style, "button.style");
    }

    // Writes the base of a style and reads what it wrote, which holds the same values once the writer writes every value the reader reads.
    [[nodiscard]] static StyleBlock readBack(const StyleBlock& block) {
        return read(StyleWriter::write(block)).getNode().getBase();
    }
};

TEST_F(StyleWriterTest, WritesEveryValueThatTheReaderReadsBack) {
    // clang-format off
    const core::Json source = core::Json::parse(R"({
        "background": [{"gradient": "radial", "center": {"x": 0.25, "y": 0.75}, "radius": 0.4, "stops": ["accent", {"color": "#80FF0000", "at": 0.6}, "palette.ocean"]}, {"surface": "card"}],
        "border": {"top": {"width": 2, "color": "danger"}, "start": 1, "style": "dashed", "dash": 6, "gap": 3},
        "borderAlign": "outside",
        "radius": {"topStart": 4, "topEnd": "radius.medium", "bottomEnd": "50%", "bottomStart": {"x": 3, "y": 6}},
        "cornerShape": {"shape": "superellipse", "exponent": 4},
        "polygon": {"start": {"kind": "star", "points": 9, "innerRadius": 0.8, "rounding": 0.2, "innerRounding": 0.1, "smoothing": 0.5, "rotation": 0.3}, "finish": {"kind": "custom", "rounding": 0.1, "vertices": [{"x": 0, "y": 0}, {"x": 1, "y": 0, "rounding": 0.4}, {"x": 0.5, "y": 1, "smoothing": 1}]}, "progress": 0.25},
        "shadows": [{"x": 1, "y": 2, "blur": 6, "spread": -1, "color": {"r": 0.1, "g": 0.2, "b": 0.3, "a": 0.4}, "inset": true}],
        "elevation": "elevation.2",
        "outline": {"width": 2, "color": "focus", "style": "dotted", "offset": 1},
        "padding": ["space.small", 12],
        "margin": {"top": 1, "left": -2, "right": 3},
        "width": 120, "height": "space.large", "minWidth": 10, "maxWidth": 400, "minHeight": 8, "maxHeight": 300,
        "color": "onAccent", "font": "title", "size": 18, "bold": true, "italic": false,
        "opacity": 0.5, "tint": "#FF102030",
        "transform": {"translateX": 4, "translateY": -2, "scaleX": 1.5, "scaleY": 0.5},
        "transition": {"spring": "motion.snappy", "delay": "motion.short", "motion": "essential"},
        "transitions": {"background": 0.2, "opacity": {"duration": "motion.long", "easing": [0.2, 0, 0.4, 1], "delay": 0.1}},
        "filter": [{"blur": 4}, {"hueRotate": -1.5}, {"dropShadow": {"x": 1, "y": 2, "blur": 3, "color": "shadow"}}],
        "backdrop": {"blur": 20, "saturation": 1.4, "rim": 0.5, "tint": "#40FFFFFF"},
        "blendMode": "multiply",
        "mask": {"image": "images/fade.png", "mode": "outside"},
        "clip": "shape"
    })");
    // clang-format on
    const StyleBlock block = read(source).getNode().getBase();

    EXPECT_EQ(readBack(block), block);
}

TEST_F(StyleWriterTest, WritesTheValuesOfABlockOfStates) {
    const core::Json source = core::Json::parse(R"({"hovered": {"padding": 4, "transition": "none", "backdrop": "glass", "polygon": "none", "filter": [{"colorMatrix": [1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0.5, 0]}]}})");
    const ComponentStyle style = read(source);
    const StyleBlock& block = style.getNode().getBlocks().front().second;

    EXPECT_EQ(readBack(block), block);
    EXPECT_EQ(StyleWriter::write(block).at("transition"), "none");
    EXPECT_EQ(StyleWriter::write(block).at("backdrop"), "glass");
    EXPECT_EQ(StyleWriter::write(block).at("polygon"), "none");
}

TEST_F(StyleWriterTest, KeepsTheNamesOfThemeColorsAndTokens) {
    const core::Json source = {{"background", "accent"}, {"padding", "space.medium"}, {"radius", "radius.small"}, {"color", "palette.ocean"}, {"transition", "motion.short"}};

    const core::Json written = StyleWriter::write(read(source).getNode().getBase());

    EXPECT_EQ(written.at("background"), "accent");
    EXPECT_EQ(written.at("padding"), "space.medium");
    EXPECT_EQ(written.at("radius"), "radius.small");
    EXPECT_EQ(written.at("color"), "palette.ocean");
    EXPECT_EQ(written.at("transition").at("duration"), "motion.short");
    EXPECT_EQ(written.at("transition").at("easing"), "motion.standard");
}

TEST_F(StyleWriterTest, WritesAColorThatEightBitsHoldAsHex) {
    const core::Json source = {{"background", "#FF2E7D32"}, {"tint", {{"r", 0.1}, {"g", 0.2}, {"b", 0.3}, {"a", 1}}}};

    const core::Json written = StyleWriter::write(read(source).getNode().getBase());

    EXPECT_EQ(written.at("background"), "#FF2E7D32");
    ASSERT_TRUE(written.at("tint").is_object());
    EXPECT_FLOAT_EQ(written.at("tint").at("g").get<float>(), 0.2F);
}

TEST_F(StyleWriterTest, LeavesOutTheValuesThatABlockDoesNotSet) {
    const core::Json source = {{"opacity", 0.5}};

    const core::Json written = StyleWriter::write(read(source).getNode().getBase());

    EXPECT_EQ(written, core::Json({{"opacity", 0.5}}));
}

TEST_F(StyleWriterTest, WritesTheAngleOfAGradientInTheRadiansThatItRead) {
    const core::Json source = {{"background", {{"gradient", "linear"}, {"angle", 1.5707964}, {"stops", core::Json::array({"accent", "danger"})}}}};

    const core::Json written = StyleWriter::write(read(source).getNode().getBase());

    EXPECT_EQ(written.at("background").at("angle").get<float>(), 1.5707964F);
}

} // namespace haylen::ui
