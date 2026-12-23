#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/paint/NodeEffect.hpp"
#include "haylen/ui/style/Effects.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class EffectsTest : public ::testing::Test, public test::UiFixture {
  protected:
    [[nodiscard]] static const ResolvedStyle::Part& getNode(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode();
    }

    // The effects that the last frame drew around nodes, whether they group or only clip.
    [[nodiscard]] std::vector<NodeEffect> getDrawnEffects() {
        std::vector<NodeEffect> drawn;
        for (const std::shared_ptr<const NodeEffect>& effect : getUi().getBackend().getEffects()) {
            drawn.push_back(*effect);
        }

        return drawn;
    }

    // Returns what the frames after the first few allocate.
    [[nodiscard]] std::size_t measureFrames() {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    }
};

TEST_F(EffectsTest, ResolvesTheFilterBlendModeMaskAndClipOfAStyle) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [
        {"kind": "column", "id": "photo", "width": 200, "height": 120, "style": {
            "radius": 16, "clip": "shape", "blendMode": "multiply",
            "filter": [{"brightness": 1.2}, {"grayscale": 1}, {"blur": 4}, {"dropShadow": {"y": 6, "blur": 10}}],
            "mask": {"gradient": "linear", "angle": 90, "stops": ["#FFFFFFFF", "#00FFFFFF"], "mode": "outside"}
        }}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);

    const ResolvedStyle::Part& photo = getNode(*gui, "photo");
    EXPECT_FLOAT_EQ(photo.filter.blur, 4.0F);
    EXPECT_FALSE(photo.filter.colors.isIdentity());
    ASSERT_TRUE(photo.filter.dropShadow.has_value());
    EXPECT_FLOAT_EQ(photo.filter.dropShadow->offset.y, 6.0F);
    EXPECT_FLOAT_EQ(photo.filter.dropShadow->blur, 10.0F);
    EXPECT_FLOAT_EQ(photo.filter.dropShadow->color.a, 0.4F);
    EXPECT_EQ(photo.blendMode, graphics::BlendMode::Type::Multiply);
    EXPECT_EQ(photo.clip, Effects::Clip::Shape);
    ASSERT_TRUE(photo.mask.has_value());
    EXPECT_TRUE(photo.mask->gradient.has_value());
    EXPECT_EQ(photo.mask->mode, graphics2d::Renderer2D::MaskMode::Outside);
    EXPECT_TRUE(photo.isGrouped());

    // A gray filter makes every color gray, so the folded matrix maps a red to equal channels.
    const math::Color gray = photo.filter.colors.apply(math::Color(1.0F, 0.0F, 0.0F, 1.0F));
    EXPECT_NEAR(gray.r, gray.g, 1.0e-5F);
    EXPECT_NEAR(gray.g, gray.b, 1.0e-5F);

    const std::vector<NodeEffect> drawn = getDrawnEffects();
    ASSERT_EQ(drawn.size(), 1U);
    EXPECT_TRUE(drawn.front().grouped);
    EXPECT_EQ(drawn.front().clip, Effects::Clip::Shape);
    EXPECT_EQ(drawn.front().group.order.blend, graphics::BlendMode::Type::Multiply);
    EXPECT_FLOAT_EQ(drawn.front().shape.corners.front().radius.x, 16.0F);
    ASSERT_TRUE(drawn.front().group.mask.has_value());
    EXPECT_EQ(drawn.front().group.mask->area, getBounds(*gui, "photo"));
}

// A backdrop of filter functions is a glass whose blur and colors they give, and the word glass takes the glass of the theme.
TEST_F(EffectsTest, ResolvesABackdropAsGlass) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "column", "id": "frosted", "width": 100, "height": 60, "style": {"backdrop": [{"blur": 12}, {"saturate": 1.5}]}},
        {"kind": "column", "id": "glass", "width": 100, "height": 60, "style": {"backdrop": "glass"}},
        {"kind": "column", "id": "tuned", "width": 100, "height": 60, "style": {"backdrop": {"blur": 20, "tint": "#40FFFFFF"}}}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);

    const ResolvedStyle::Part& frosted = getNode(*gui, "frosted");
    ASSERT_TRUE(frosted.backdrop.has_value());
    EXPECT_FLOAT_EQ(frosted.backdrop->blur, 12.0F);
    EXPECT_FALSE(frosted.backdrop->colors.isIdentity());
    EXPECT_TRUE(frosted.isPainted());
    EXPECT_FALSE(frosted.isBoxPainted());
    EXPECT_FALSE(frosted.isGrouped());

    EXPECT_TRUE(getNode(*gui, "glass").backdrop.has_value());
    const ResolvedStyle::Part& tuned = getNode(*gui, "tuned");
    ASSERT_TRUE(tuned.backdrop.has_value());
    EXPECT_FLOAT_EQ(tuned.backdrop->blur, 20.0F);
    EXPECT_NEAR(tuned.backdrop->tint.a, 0.25F, 0.01F);
}

// A blur whose radius changes over the node lies over its box, and its radii follow the scale of the UI as a plain radius does.
TEST_F(EffectsTest, ResolvesAProgressiveBlurOverTheBoxOfItsNode) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [
        {"kind": "column", "id": "photo", "width": 200, "height": 120, "style": {"background": "accent", "filter": [{"blur": {"kind": "radial", "edge": "bounded", "reach": 0.4, "stops": [[0.5, 0], [1, 12]]}}]}},
        {"kind": "column", "id": "header", "width": 200, "height": 60, "style": {"backdrop": {"blur": {"from": [0, 1], "to": [0, 0], "stops": [[0, 0], [1, 24]]}}}}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);

    const ResolvedStyle::Part& photo = getNode(*gui, "photo");
    ASSERT_TRUE(photo.filter.blurMap.has_value());
    EXPECT_EQ(photo.filter.blurMap->kind, graphics2d::BlurMap2D::Kind::Radial);
    EXPECT_EQ(photo.filter.blurMap->edge, graphics2d::BlurMap2D::Edge::Bounded);
    EXPECT_EQ(photo.filter.blurMap->reach, math::Vec2(0.4F, 0.4F));
    EXPECT_FLOAT_EQ(photo.filter.blurMap->getLargestRadius(), 12.0F);
    EXPECT_TRUE(photo.isGrouped());

    const ResolvedStyle::Part& header = getNode(*gui, "header");
    ASSERT_TRUE(header.backdrop.has_value() && header.backdrop->blurMap.has_value());
    EXPECT_FLOAT_EQ(header.backdrop->blurMap->getRadius(1.0F), 24.0F);
    EXPECT_FLOAT_EQ(header.backdrop->blur, 0.0F);

    const std::vector<NodeEffect> drawn = getDrawnEffects();
    ASSERT_EQ(drawn.size(), 1U);
    ASSERT_TRUE(drawn.front().group.filter.blurMap.has_value());
    EXPECT_EQ(drawn.front().group.filter.blurMap->area, getBounds(*gui, "photo"));
}

// A plain opacity multiplies the colors of each draw while nothing the node draws lies over something else it draws, and a group draws the node as one image once its draws overlap.
TEST_F(EffectsTest, GroupsAnOpacityOnlyWhereItsDrawsOverlap) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 20, "children": [
        {"kind": "column", "id": "apart", "gap": 10, "style": {"opacity": 0.5}, "children": [{"kind": "label", "text": "One"}, {"kind": "label", "text": "Two"}]},
        {"kind": "column", "id": "boxed", "padding": 10, "style": {"opacity": 0.5, "background": "#FF2E9E62"}, "children": [{"kind": "label", "text": "Over"}]},
        {"kind": "stack", "id": "stacked", "style": {"opacity": 0.5}, "children": [{"kind": "label", "text": "Under"}, {"kind": "label", "text": "Above"}]}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);

    const std::vector<NodeEffect> drawn = getDrawnEffects();
    ASSERT_EQ(drawn.size(), 2U);
    for (const NodeEffect& effect : drawn) {
        EXPECT_TRUE(effect.grouped);
        EXPECT_FLOAT_EQ(effect.group.opacity, 0.5F);
    }

    EXPECT_EQ(drawn[0].bounds, getBounds(*gui, "boxed"));
    EXPECT_EQ(drawn[1].bounds, getBounds(*gui, "stacked"));
}

// A clip without a group draws no image of its own, so a box clips its content alone.
TEST_F(EffectsTest, ClipsWithoutAGroup) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "column", "id": "clipped", "width": 80, "height": 40, "style": {"clip": "bounds"}, "children": [{"kind": "label", "text": "A label wider than its box"}]}
    ]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getEngine().getError(), nullptr);

    const std::vector<NodeEffect> drawn = getDrawnEffects();
    ASSERT_EQ(drawn.size(), 1U);
    EXPECT_FALSE(drawn.front().grouped);
    EXPECT_EQ(drawn.front().clip, Effects::Clip::Bounds);
    EXPECT_EQ(drawn.front().bounds, getBounds(*gui, "clipped"));
}

// The group of a node keeps its targets and its blur images, so frames that draw a blurred node allocate nothing more than frames without it.
TEST_F(EffectsTest, DrawsABlurredGroupEveryFrameWithoutAllocating) {
    const std::size_t empty = measureFrames();
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [
        {"kind": "column", "id": "blurred", "padding": 12, "style": {
            "background": "#FF2E9E62", "radius": 12, "clip": "shape",
            "filter": [{"blur": 6}, {"saturate": 0.5}, {"dropShadow": {"y": 4, "blur": 8}}],
            "mask": {"gradient": "linear", "stops": ["#FFFFFFFF", "#00FFFFFF"]}
        }, "children": [{"kind": "label", "text": "Blurred"}, {"kind": "label", "text": "Group"}]}
    ]})");
    // clang-format on
    EXPECT_EQ(measureFrames(), empty);
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(EffectsTest, ReportsTheProblemsOfEffects) {
    // clang-format off
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"({"filter": {"blur": 4}})", R"(The property "style.filter" of a "button" must be a list of filter functions, such as {{blur = 4}, {saturate = 0.5}}.)"},
        {R"({"filter": [{"blur": {"kind": "map", "stops": [[0, 4]]}}]})", R"(The property "style.filter" of a "button" must name a picture in "image" for a blur of the kind "map" alone.)"},
        {R"({"filter": [{"blur": {"stops": [[1, 4], [0, 0]]}}]})", R"(The property "style.filter" of a "button" must list from 1 to 8 stops of its blur, each an offset from 0 to 1 in order with its radius, such as {{0, 24}, {1, 0}}.)"},
        {R"({"backdrop": {"blur": {"kind": "square", "stops": [[0, 4]]}}})", R"(The property "style.backdrop" of a "button" must name the kind of its blur "linear", "radial" or "map".)"},
        {R"({"filter": [{"glow": 1}]})", R"(The property "style.filter" of a "button" must hold filter functions, each a table with one key that names it: "blur", "brightness", "contrast", "saturate", "grayscale", "hueRotate", "invert", "sepia", "dropShadow" or "colorMatrix".)"},
        {R"({"filter": [{"sepia": 2}]})", R"(The property "style.filter" of a "button" must give "sepia" an amount from 0 to 1.)"},
        {R"({"filter": [{"colorMatrix": [1, 0, 0]}]})", R"(The property "style.filter" of a "button" must give a color matrix as a list of 20 numbers, four rows of five.)"},
        {R"({"filter": [{"dropShadow": {"y": 2}}, {"dropShadow": {"y": 4}}]})", R"(The property "style.filter" of a "button" takes one drop shadow, so a node that needs another one wraps its content in a node with a filter of its own.)"},
        {R"({"backdrop": [{"dropShadow": {"y": 2}}]})", R"(The property "style.backdrop" of a "button" takes no drop shadow, since it shows what lies behind the node.)"},
        {R"({"blendMode": "loud"})", R"(The property "style.blendMode" of a "button" must be a blend mode such as "alpha", "multiply", "screen" or "overlay".)"},
        {R"({"mask": {"image": ""}})", R"(The property "style.mask" of a "button" must be a gradient such as {gradient = "linear", stops = {...}} or a picture such as {image = "images/fade.png"}, each with an optional "mode" of "inside" or "outside".)"},
    };
    // clang-format on

    for (const auto& [style, message] : cases) {
        core::Json node = core::Json::object();
        node["kind"] = "button";
        node["style"] = core::Json::parse(style);

        try {
            static_cast<void>(getUi().createGui(node));
            ADD_FAILURE() << style;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }
}

} // namespace haylen::ui
