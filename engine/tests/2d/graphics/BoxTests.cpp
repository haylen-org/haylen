#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/BoxInstance2D.hpp"
#include "2d/graphics/Canvas2D.hpp"
#include "2d/graphics/GpuInstance2D.hpp"
#include "2d/graphics/GradientRamps2D.hpp"
#include "2d/graphics/RendererState2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// Records the boxes of one canvas into a renderer state of its own and reads the records they pack at the offsets the vertex layout of the box program gives them.
class Box2DTest : public ::testing::Test {
  protected:
    // Opens a world canvas of one unit to a pixel.
    void SetUp() override {
        state.pixelRect = {0.0F, 0.0F, 400.0F, 300.0F};
        state.visibleRect = {0.0F, 0.0F, 400.0F, 300.0F};
        state.openCanvas({.kind = Canvas2D::Kind::World, .viewSize = {400.0F, 300.0F}, .view = math::Transform2D{}});
    }

    void TearDown() override {
        state.closeCanvas();
        state.resetFrame();
    }

    template <typename T> [[nodiscard]] static T at(const GpuInstance2D& packed, std::size_t offset) {
        const auto bytes = std::bit_cast<std::array<std::uint8_t, sizeof(GpuInstance2D)>>(packed);
        T value{};
        std::memcpy(&value, bytes.data() + offset, sizeof(T));
        return value;
    }

    [[nodiscard]] static float share(const GpuInstance2D& packed, std::size_t offset) {
        return static_cast<float>(at<std::uint16_t>(packed, offset)) / 65535.0F;
    }

    // Reads a half float of zero or more, which the vertex layout reads as a float.
    [[nodiscard]] static float half(const GpuInstance2D& packed, std::size_t offset) {
        const std::uint16_t bits = at<std::uint16_t>(packed, offset);
        const int exponent = (bits >> 10U) & 0x1F;
        const float mantissa = static_cast<float>(bits & 0x3FFU);
        return exponent == 0 ? std::ldexp(mantissa, -24) : std::ldexp(1.0F + mantissa / 1024.0F, exponent - 15);
    }

    // Runs the call and records the message of what it throws, or an empty message when it throws nothing.
    static void record(std::vector<std::string>& errors, const std::function<void()>& call) {
        try {
            call();
            errors.emplace_back();
        } catch (const std::exception& error) {
            errors.emplace_back(error.what());
        }
    }

    // Returns the gradient of the colors, a different ramp for every seed.
    [[nodiscard]] static graphics::Gradient seeded(int seed) {
        const std::array<math::Color, 2> colors{math::Color(static_cast<float>(seed) / 255.0F, 0.0F, 0.0F, 1.0F), math::Color::white()};
        return graphics::Gradient::fromColors(colors);
    }

    // Records the box alone and returns the draw it made.
    [[nodiscard]] const DrawItem2D& drawAlone(const math::Rect2D& rect, const Box2D& box) {
        state.items.clear();
        state.instances.clear();
        state.addBox(rect, box, {});
        return state.items.back();
    }

    test::EngineFixture fixture;
    RendererState2D state{fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getFrameComposer(), fixture.engine().getService<haylen::graphics2d::Renderer2D>()};
};

// A box that only rounds its corners alike and draws one solid border records the very instance that the same shape records, in the call of the shapes.
TEST_F(Box2DTest, DrawsAPlainRoundedBoxAsTheShapeItIs) {
    Box2D box;
    box.background.color = math::Color::fromHex(0xFF4FA3E0U);
    box.setRadius(12.0F);
    box.setBorder(2.0F, math::Color::fromHex(0xFFF2F2F2U));
    state.addBox({10.0F, 20.0F, 120.0F, 40.0F}, box, {});
    ASSERT_EQ(state.items.size(), 1U);
    ASSERT_EQ(state.instances.size(), 1U);
    EXPECT_EQ(state.items[0].program, Program2D::Shape);
    EXPECT_EQ(state.items[0].features, 0U);

    state.addShape({.bounds = {10.0F, 20.0F, 120.0F, 40.0F}, .radii = {12.0F, 12.0F, 12.0F, 12.0F}, .color = box.background.color, .borderWidth = 2.0F, .borderColor = math::Color::fromHex(0xFFF2F2F2U)}, {});
    ASSERT_EQ(state.instances.size(), 2U);
    using Bytes = std::array<std::uint8_t, sizeof(GpuInstance2D)>;
    EXPECT_EQ(std::bit_cast<Bytes>(state.instances[0]), std::bit_cast<Bytes>(state.instances[1]));

    // A plain outline is a shape too, and a box with no fill and no border draws only what shows.
    Box2D outlined;
    outlined.outline = {.width = 2.0F, .color = math::Color::white(), .offset = 2.0F};
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 40.0F, 40.0F}, outlined).program, Program2D::Shape);
    EXPECT_EQ(state.items.size(), 1U);
}

// Each feature that a box shows picks the variant of the box program that adds its work alone, while radii that differ between the axes, or widths that differ between the sides in one color, need no feature at all.
TEST_F(Box2DTest, PicksTheVariantOfEveryFeature) {
    Box2D elliptical;
    elliptical.background.color = math::Color::white();
    for (Box2D::Corner& corner : elliptical.corners) {
        corner.radius = {20.0F, 8.0F};
    }

    const DrawItem2D& plain = drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, elliptical);
    EXPECT_EQ(plain.program, Program2D::Box);
    EXPECT_EQ(plain.features, 0U);
    EXPECT_EQ(state.instances.size(), 2U);

    Box2D uneven;
    uneven.border.sides = {{{.width = 1.0F}, {.width = 4.0F}, {.width = 1.0F}, {.width = 4.0F}}};
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, uneven).features, 0U);

    Box2D cut;
    cut.background.color = math::Color::white();
    for (Box2D::Corner& corner : cut.corners) {
        corner = {.radius = {8.0F, 8.0F}, .shape = Box2D::CornerShape::Cut};
    }

    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, cut).features, BoxInstance2D::kShapeFeature);

    Box2D sides;
    sides.setBorder(2.0F, math::Color::white());
    sides.border.sides[2].color = math::Color::black();
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, sides).features, BoxInstance2D::kSidesFeature);

    Box2D dashed;
    dashed.setBorder(2.0F, math::Color::white());
    dashed.border.style = Box2D::BorderStyle::Dotted;
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, dashed).features, BoxInstance2D::kDashedFeature);

    Box2D gradient;
    gradient.background.gradient = seeded(1);
    const DrawItem2D& painted = drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, gradient);
    EXPECT_EQ(painted.features, BoxInstance2D::kGradientFeature);
    EXPECT_EQ(state.instances.size(), 3U);
    EXPECT_EQ(painted.texture, state.ramps.getTexture().getResource().get());

    // A gradient over the border paints every side, so the colors of the sides pick no variant of their own.
    Box2D everything = cut;
    everything.setBorder(3.0F, math::Color::white());
    everything.border.sides[0].color = math::Color::black();
    everything.border.style = Box2D::BorderStyle::Dashed;
    everything.background.gradient = seeded(2);
    const auto all = static_cast<std::uint8_t>(BoxInstance2D::kShapeFeature | BoxInstance2D::kSidesFeature | BoxInstance2D::kDashedFeature | BoxInstance2D::kGradientFeature);
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, everything).features, all);
    everything.border.gradient = seeded(3);
    EXPECT_EQ(drawAlone({0.0F, 0.0F, 100.0F, 40.0F}, everything).features, all & ~BoxInstance2D::kSidesFeature);

    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, 0), "box");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, BoxInstance2D::kShapeFeature), "box_shape");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, BoxInstance2D::kSidesFeature), "box_sides");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, BoxInstance2D::kDashedFeature), "box_dashed");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, BoxInstance2D::kGradientFeature), "box_gradient");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::Offscreen, all), "box_shape_sides_dashed_gradient");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::LitScene, all), "box_shape_sides_dashed_gradient_lit");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::BoxShadow, PassTarget2D::Offscreen, 0), "box_shadow");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::BoxShadow, PassTarget2D::Offscreen, BoxInstance2D::kShapeFeature), "box_shape_shadow");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::BoxShadow, PassTarget2D::LitScene, BoxInstance2D::kShapeFeature), "box_shape_shadow_lit");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::Box, PassTarget2D::LitColors, all), "box_shape_sides_dashed_gradient_litcolors");
    EXPECT_EQ(RendererState2D::getProgramName(Program2D::BoxShadow, PassTarget2D::LitColors, BoxInstance2D::kShapeFeature), "box_shape_shadow_litcolors");
}

// Outer shadows draw below the body from the last to the first, inner shadows over the background inside the border, and the outline last, every part standing where the body stands.
TEST_F(Box2DTest, DrawsShadowsBodyAndOutlineInOrder) {
    Box2D box;
    box.background.color = math::Color::white();
    box.setRadius(6.0F);
    box.setBorder(2.0F, math::Color::black());
    box.shadows = {{.offset = {0.0F, 2.0F}, .blur = 4.0F}, {.blur = 6.0F, .inset = true}, {.offset = {0.0F, 8.0F}, .blur = 16.0F}, {.blur = 2.0F, .color = math::Color::transparent()}};
    box.outline = {.width = 2.0F, .color = math::Color::white(), .style = Box2D::BorderStyle::Dashed, .offset = 2.0F};
    state.addBox({20.0F, 20.0F, 100.0F, 60.0F}, box, {});

    ASSERT_EQ(state.items.size(), 5U);
    EXPECT_EQ(state.items[0].program, Program2D::BoxShadow);
    EXPECT_EQ(state.items[1].program, Program2D::BoxShadow);
    EXPECT_EQ(state.items[2].program, Program2D::Shape);
    EXPECT_EQ(state.items[3].program, Program2D::BoxShadow);
    EXPECT_EQ(state.items[4].program, Program2D::Box);
    EXPECT_EQ(state.items[4].features, BoxInstance2D::kDashedFeature);
    for (const DrawItem2D& item : state.items) {
        EXPECT_EQ(item.key, state.items[0].key);
    }

    // The last outer shadow draws first, and the inner shadow falls on the box inside the border, which its flag marks.
    EXPECT_FLOAT_EQ(at<float>(state.instances[state.items[0].first + 1], 20), 8.0F);
    const GpuInstance2D& inner = state.instances[state.items[3].first];
    EXPECT_FLOAT_EQ(at<float>(inner, 8), 48.0F);
    EXPECT_FLOAT_EQ(at<float>(inner, 12), 28.0F);
    EXPECT_FLOAT_EQ(at<float>(inner, 20), 1.0F);
}

// The border lies inside the rectangle, across its edge or outside it, and the round corners grow with it, while radii that do not fit a side shrink together by one share.
TEST_F(Box2DTest, LaysTheBorderOutByItsAlignment) {
    Box2D box;
    box.setBorder(4.0F, math::Color::white());
    box.setRadius(10.0F);
    const math::Rect2D rect{10.0F, 10.0F, 100.0F, 50.0F};

    const BoxInstance2D::Part inside = BoxInstance2D::layOut(rect, box);
    EXPECT_EQ(inside.frame, rect);
    EXPECT_FLOAT_EQ(inside.radii[0].x, 10.0F);

    box.border.align = Box2D::BorderAlign::Center;
    const BoxInstance2D::Part center = BoxInstance2D::layOut(rect, box);
    EXPECT_EQ(center.frame, (math::Rect2D{8.0F, 8.0F, 104.0F, 54.0F}));
    EXPECT_FLOAT_EQ(center.radii[2].y, 12.0F);

    box.border.align = Box2D::BorderAlign::Outside;
    const BoxInstance2D::Part outside = BoxInstance2D::layOut(rect, box);
    EXPECT_EQ(outside.frame, (math::Rect2D{6.0F, 6.0F, 108.0F, 58.0F}));
    EXPECT_FLOAT_EQ(outside.radii[1].x, 14.0F);
    EXPECT_EQ(outside.area, rect);

    // Two corners of 40 on a side of 50 shrink every radius to 50 / 80 of itself.
    Box2D crowded;
    crowded.setRadius(40.0F);
    crowded.corners[3].radius = {10.0F, 0.0F};
    const BoxInstance2D::Part fitted = BoxInstance2D::layOut(rect, crowded);
    EXPECT_FLOAT_EQ(fitted.radii[0].x, 40.0F * 50.0F / 80.0F);
    EXPECT_FLOAT_EQ(fitted.radii[1].y, 40.0F * 50.0F / 80.0F);
    EXPECT_EQ(fitted.radii[3], (math::Vec2{}));

    // A continuous corner reaches further along its sides than its radius, and dashes and gaps follow the widest side unless the border names them.
    Box2D smooth;
    smooth.corners[0] = {.radius = {10.0F, 10.0F}, .shape = Box2D::CornerShape::Continuous};
    smooth.setBorder(2.0F, math::Color::white());
    smooth.border.sides[1].width = 5.0F;
    const BoxInstance2D::Part continuous = BoxInstance2D::layOut(rect, smooth);
    EXPECT_FLOAT_EQ(continuous.radii[0].x, 10.0F * BoxInstance2D::kContinuousExtent);
    EXPECT_FLOAT_EQ(continuous.exponents[0], BoxInstance2D::kContinuousExponent);
    EXPECT_FLOAT_EQ(continuous.dash, 15.0F);
    EXPECT_FLOAT_EQ(continuous.gap, 10.0F);
    smooth.border.style = Box2D::BorderStyle::Dotted;
    EXPECT_FLOAT_EQ(BoxInstance2D::layOut(rect, smooth).gap, 5.0F);
}

// The outline runs at its offset around the body with corners that keep their center, and the padding that inner shadows fall into lies inside every side.
TEST_F(Box2DTest, LaysTheOutlineAndThePaddingAroundTheBody) {
    Box2D box;
    box.setRadius(8.0F);
    box.border.sides = {{{.width = 2.0F}, {.width = 4.0F}, {.width = 6.0F}, {.width = 8.0F}}};
    const BoxInstance2D::Part body = BoxInstance2D::layOut({0.0F, 0.0F, 100.0F, 60.0F}, box);

    EXPECT_FALSE(BoxInstance2D::layOutOutline(body, {}).has_value());
    const std::optional<BoxInstance2D::Part> outline = BoxInstance2D::layOutOutline(body, {.width = 2.0F, .offset = 3.0F});
    ASSERT_TRUE(outline.has_value());
    EXPECT_EQ(outline->frame, (math::Rect2D{-5.0F, -5.0F, 110.0F, 70.0F}));
    EXPECT_FLOAT_EQ(outline->radii[0].x, 13.0F);
    EXPECT_FLOAT_EQ(outline->widths[3], 2.0F);
    EXPECT_FALSE(BoxInstance2D::layOutOutline(body, {.width = 2.0F, .offset = -40.0F}).has_value());

    const BoxInstance2D::Part padding = BoxInstance2D::getPadding(body);
    EXPECT_EQ(padding.frame, (math::Rect2D{8.0F, 2.0F, 88.0F, 52.0F}));
    EXPECT_EQ(padding.radii[0], (math::Vec2{}));
    EXPECT_EQ(padding.radii[1], (math::Vec2{4.0F, 6.0F}));
    EXPECT_EQ(padding.radii[2], (math::Vec2{4.0F, 2.0F}));
}

// The first record holds the center and half size, the margin, the fill and the color of the widest side, the widths and the horizontal radii as shares, and the second the vertical radii, the exponents, the color of each side and the dashes.
TEST_F(Box2DTest, PacksTheRecordsTheBoxProgramReads) {
    Box2D box;
    box.background.color = math::Color::fromHex(0xC0FF8040U);
    box.border.sides = {{
        {.width = 2.0F, .color = math::Color::fromHex(0xFF102030U)},
        {.width = 4.0F, .color = math::Color::fromHex(0xFF405060U)},
        {.width = 2.0F, .color = math::Color::fromHex(0xFF708090U)},
        {.width = 1.0F, .color = math::Color::fromHex(0xFFA0B0C0U)},
    }};
    box.border.style = Box2D::BorderStyle::Dotted;
    box.corners = {{{.radius = {20.0F, 10.0F}}, {.radius = {8.0F, 8.0F}, .shape = Box2D::CornerShape::Superellipse, .exponent = 6.0F}, {}, {.radius = {4.0F, 4.0F}, .shape = Box2D::CornerShape::Cut}}};
    const BoxInstance2D::Part part = BoxInstance2D::layOut({10.0F, 20.0F, 80.0F, 40.0F}, box);
    const std::uint8_t features = BoxInstance2D::getFeatures(part);
    EXPECT_EQ(features, BoxInstance2D::kShapeFeature | BoxInstance2D::kSidesFeature | BoxInstance2D::kDashedFeature);

    std::array<GpuInstance2D, 2> records{};
    BoxInstance2D::pack(records, part, features, 1.5F, {});
    EXPECT_FLOAT_EQ(at<float>(records[0], 0), 50.0F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 4), 40.0F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 8), 40.0F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 12), 20.0F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 16), 1.5F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 20), 0.0F);
    EXPECT_EQ(at<std::uint32_t>(records[0], 24), box.background.color.toRgba8());
    EXPECT_EQ(at<std::uint32_t>(records[0], 28), box.border.sides[1].color.toRgba8());
    EXPECT_NEAR(share(records[0], 32), 2.0F / 40.0F, 0.0001F);
    EXPECT_NEAR(share(records[0], 34), 4.0F / 80.0F, 0.0001F);
    EXPECT_NEAR(share(records[0], 38), 1.0F / 80.0F, 0.0001F);
    EXPECT_NEAR(share(records[0], 40), 20.0F / 80.0F, 0.0001F);
    EXPECT_NEAR(share(records[0], 44), 0.0F, 0.0001F);

    EXPECT_NEAR(share(records[1], 0), 10.0F / 40.0F, 0.0001F);
    EXPECT_NEAR(share(records[1], 6), 4.0F / 40.0F, 0.0001F);
    EXPECT_FLOAT_EQ(half(records[1], 8), 2.0F);
    EXPECT_FLOAT_EQ(half(records[1], 10), 6.0F);
    EXPECT_FLOAT_EQ(half(records[1], 14), 1.0F);
    for (std::size_t side = 0; side < 4; ++side) {
        EXPECT_EQ(at<std::uint32_t>(records[1], 16 + side * 4), box.border.sides[side].color.toRgba8()) << side;
    }

    EXPECT_FLOAT_EQ(at<float>(records[1], 32), 12.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 36), 4.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 40), 1.0F);
    EXPECT_EQ(BoxInstance2D::getBounds(records, false), (math::Rect2D{8.5F, 18.5F, 83.0F, 43.0F}));
}

// A gradient lies over the rectangle of the box and reads the row of its ramp, and a box of the same gradient in the next frame reads the same row.
TEST_F(Box2DTest, PacksTheGradientsOnTheirRows) {
    Box2D box;
    box.background.gradient = seeded(7);
    box.background.gradient->setAngle(0.0F);
    box.setBorder(2.0F, math::Color::white());
    box.border.gradient = graphics::Gradient::fromColors(std::array{math::Color::black(), math::Color::white()}, graphics::Gradient::Kind::Radial);
    box.border.align = Box2D::BorderAlign::Outside;
    const BoxInstance2D::Part part = BoxInstance2D::layOut({0.0F, 0.0F, 100.0F, 50.0F}, box);
    const std::uint8_t features = BoxInstance2D::getFeatures(part);
    ASSERT_EQ(BoxInstance2D::getRecordCount(features), 3U);

    std::array<GpuInstance2D, 3> records{};
    BoxInstance2D::pack(records, part, features, 1.0F, {.fill = 0.25F, .border = 0.75F});
    EXPECT_FLOAT_EQ(at<float>(records[2], 0), 1.0F / 100.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 4), 0.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 8), 0.5F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 16), 0.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 20), 0.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 24), 1.0F / 50.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 28), 1.0F / 25.0F);

    // Gradients dither unless they turn it off, which adds 4 to their kind.
    EXPECT_FLOAT_EQ(at<float>(records[2], 32), 5.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 36), 0.25F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 40), 6.0F);
    EXPECT_FLOAT_EQ(at<float>(records[2], 44), 0.75F);
}

// An outer shadow reaches three deviations of its blur past the box that its offset moves and its spread grows, and an inner one covers the box it falls into.
TEST_F(Box2DTest, BoundsTheQuadOfEveryShadow) {
    Box2D box;
    const BoxInstance2D::Part body = BoxInstance2D::layOut({0.0F, 0.0F, 40.0F, 20.0F}, box);
    std::array<GpuInstance2D, BoxInstance2D::kShadowRecords> records{};

    BoxInstance2D::packShadow(records, body, {.offset = {4.0F, 6.0F}, .blur = 8.0F, .spread = 2.0F, .color = math::Color::fromHex(0x80000000U)}, 1.0F);
    EXPECT_EQ(at<std::uint32_t>(records[0], 24), math::Color::fromHex(0x80000000U).toRgba8());
    EXPECT_FLOAT_EQ(at<float>(records[1], 16), 4.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 20), 6.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 24), 4.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 28), 2.0F);
    EXPECT_EQ(BoxInstance2D::getBounds(records, true), (math::Rect2D{-2.0F - 13.0F + 4.0F, -2.0F - 13.0F + 6.0F, 44.0F + 26.0F, 24.0F + 26.0F}));

    // A sharp shadow still fades over one pixel, and an inner shadow takes its spread inward.
    BoxInstance2D::packShadow(records, body, {.spread = 3.0F, .inset = true}, 2.0F);
    EXPECT_FLOAT_EQ(at<float>(records[0], 20), 1.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 24), 1.0F);
    EXPECT_FLOAT_EQ(at<float>(records[1], 28), -3.0F);
    EXPECT_EQ(BoxInstance2D::getBounds(records, true), (math::Rect2D{-2.0F, -2.0F, 44.0F, 24.0F}));
}

TEST_F(Box2DTest, RejectsWhatABoxCannotDraw) {
    std::vector<std::string> errors;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        Box2D box;
        box.corners[1].radius = {-1.0F, 2.0F};
        record(errors, [&renderer, &box] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, box); });
        box = {};
        box.corners[0] = {.radius = {2.0F, 2.0F}, .shape = Box2D::CornerShape::Superellipse, .exponent = 40.0F};
        record(errors, [&renderer, &box] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, box); });
        box = {};
        box.border.gap = -1.0F;
        record(errors, [&renderer, &box] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, box); });
        box = {};
        box.shadows = {{.blur = -2.0F}};
        record(errors, [&renderer, &box] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, box); });
        box = {};
        box.outline.offset = std::nanf("");
        record(errors, [&renderer, &box] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, box); });
        record(errors, [&renderer] { renderer.drawBox({0.0F, 0.0F, 8.0F, 8.0F}, {}, {.distortion = 0.5F}); });
        record(errors, [&renderer] { renderer.drawBox({0.0F, 0.0F, 0.0F, 8.0F}, {}); });
    });
    // clang-format on
    ASSERT_EQ(errors.size(), 7U);
    EXPECT_EQ(errors[0], "A box needs corner radii of zero or more.");
    EXPECT_EQ(errors[1], "A superellipse corner of a box needs an exponent from 1 to 32.");
    EXPECT_EQ(errors[2], "A box needs border widths, a dash and a gap of zero or more.");
    EXPECT_EQ(errors[3], "A shadow of a box needs a blur of zero or more and a finite offset and spread.");
    EXPECT_EQ(errors[4], "The outline of a box needs a width, a dash and a gap of zero or more and a finite offset.");
    EXPECT_EQ(errors[5], "A box draws no distortion. Draw a shape with the distortion instead.");
    EXPECT_EQ(errors[6], "");
}

// Every variant of the box program and of its shadows makes its pipeline and draws on a plain and a lit canvas, and boxes of one variant merge into one call.
TEST_F(Box2DTest, DrawsEveryVariantOnPlainAndLitCanvases) {
    std::vector<Box2D> boxes;
    for (unsigned features = 0; features < 16; ++features) {
        Box2D box;
        box.background.color = math::Color::fromHex(0xFF4FA3E0U);
        for (Box2D::Corner& corner : box.corners) {
            corner = {.radius = {12.0F, 6.0F}, .shape = (features & 1U) != 0 ? Box2D::CornerShape::Superellipse : Box2D::CornerShape::Round};
        }

        box.setBorder(3.0F, math::Color::white());
        if ((features & 2U) != 0) {
            box.border.sides[1].color = math::Color::black();
        }

        if ((features & 4U) != 0) {
            box.border.style = Box2D::BorderStyle::Dashed;
        }

        if ((features & 8U) != 0) {
            box.background.gradient = seeded(static_cast<int>(features));
        }

        box.shadows = {{.offset = {0.0F, 4.0F}, .blur = 8.0F, .color = math::Color::fromHex(0x60000000U)}, {.blur = 4.0F, .color = math::Color::fromHex(0x40000000U), .inset = true}};
        boxes.push_back(std::move(box));
    }

    Camera2D camera;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&boxes, &camera](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        for (std::size_t index = 0; index < boxes.size(); ++index) {
            renderer.drawBox({static_cast<float>(index % 4) * 60.0F, static_cast<float>(index / 4) * 40.0F, 50.0F, 30.0F}, boxes[index], {.layer = static_cast<int>(index)});
        }

        renderer.beginWorld(camera, {.ambientLight = math::Color(0.5F, 0.5F, 0.5F, 1.0F)});
        for (std::size_t index = 0; index < boxes.size(); ++index) {
            renderer.drawBox({static_cast<float>(index % 4) * 60.0F, static_cast<float>(index / 4) * 40.0F, 50.0F, 30.0F}, boxes[index], {.layer = static_cast<int>(index)});
        }
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    Box2D elliptical;
    elliptical.background.color = math::Color::white();
    for (Box2D::Corner& corner : elliptical.corners) {
        corner.radius = {12.0F, 6.0F};
    }

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&elliptical](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        for (int index = 0; index < 3; ++index) {
            renderer.drawBox({static_cast<float>(index) * 60.0F, 0.0F, 50.0F, 30.0F}, elliptical);
        }
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(stats.drawCalls, 1U);
    EXPECT_EQ(stats.sprites, 0U);
}

TEST_F(Box2DTest, DrawsTheSameBoxesEveryFrameWithoutAllocating) {
    std::vector<Box2D> boxes(100);
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        Box2D& box = boxes[index];
        box.background.color = math::Color::fromHex(0xFF4FA3E0U);
        box.setRadius(static_cast<float>(index % 12));
        box.setBorder(static_cast<float>(index % 3), math::Color::white());
        if (index % 4 == 1) {
            box.corners[0] = {.radius = {10.0F, 10.0F}, .shape = Box2D::CornerShape::Continuous};
            box.border.style = Box2D::BorderStyle::Dashed;
        }

        if (index % 5 == 2) {
            box.background.gradient = seeded(static_cast<int>(index % 7));
        }

        if (index % 3 == 0) {
            box.shadows = {{.offset = {0.0F, 2.0F}, .blur = 6.0F, .color = math::Color::fromHex(0x60000000U)}};
        }

        box.outline = {.width = index % 6 == 0 ? 1.0F : 0.0F, .color = math::Color::white(), .offset = 1.0F};
    }

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&boxes](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginScreen();
        for (std::size_t index = 0; index < boxes.size(); ++index) {
            renderer.drawBox({static_cast<float>(index % 10) * 40.0F, static_cast<float>(index / 10) * 30.0F, 36.0F, 26.0F}, boxes[index]);
        }
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const test::AllocationTracker tracker;
    fixture.frames(2);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A gradient keeps its row while it draws, a frame that takes more gradients than the rows fails with a sentence, and a row that no draw of the frame took goes to the next new gradient.
TEST_F(Box2DTest, KeepsARowForEveryGradientOfTheFrame) {
    GradientRamps2D ramps(fixture.engine().getGraphics());
    const int first = ramps.find(seeded(0), 1);
    EXPECT_EQ(ramps.find(seeded(0), 1), first);
    EXPECT_NE(ramps.find(seeded(1), 1), first);
    EXPECT_TRUE(ramps.getTexture().isValid());
    EXPECT_FLOAT_EQ(GradientRamps2D::getRowCenter(0), 0.5F / static_cast<float>(GradientRamps2D::kRows));

    for (int seed = 2; seed < GradientRamps2D::kRows; ++seed) {
        static_cast<void>(ramps.find(seeded(seed), 1));
    }

    EXPECT_THROW(static_cast<void>(ramps.find(seeded(200), 1)), std::length_error);
    EXPECT_EQ(ramps.find(seeded(0), 2), first);
    const int reused = ramps.find(seeded(200), 2);
    EXPECT_NE(reused, first);
    EXPECT_EQ(ramps.find(seeded(200), 3), reused);
    ramps.stage();
}

} // namespace haylen::graphics2d
