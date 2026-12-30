#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <variant>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// Replays a 2D draw list through the batch entry of the renderer: the frame it draws matches the same draws made one by one, its marks draw nothing, and its ranges replay in parts.
class DrawList2DTest : public ::testing::Test {
  protected:
    // What the GPU device did in the last frame, pass by pass, which two frames that draw the same compare.
    struct Recorded {
        std::vector<int> draws{};
        std::vector<int> instances{};
        Renderer2D::Stats stats;
    };

    [[nodiscard]] Recorded record(const Renderer2D::Stats& stats) {
        Recorded recorded{.stats = stats};
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            recorded.draws.push_back(pass.draws);
            recorded.instances.push_back(pass.instances);
        }

        return recorded;
    }

    // Records into the list what `drawOneByOne` draws, whose lines have the round joins and caps of a list, with a mark between the parts that draws nothing.
    void recordList(DrawList2D& list) {
        list.clear();
        list.add<DrawList2D::Shape>().shape = shape;
        DrawList2D::PushClip& clip = list.add<DrawList2D::PushClip>();
        clip.rect = area;
        clip.radius = 4.0F;
        DrawList2D::Box& box = list.add<DrawList2D::Box>();
        box.rect = area;
        box.box.background.color = math::Color::white();
        DrawList2D::Polygon& polygon = list.add<DrawList2D::Polygon>();
        polygon.points.assign(triangle.begin(), triangle.end());
        polygon.color = math::Color::black();
        static_cast<void>(list.add<DrawList2D::PopClip>());
        list.add<DrawList2D::Mark>().value = 7;
        DrawList2D::PushFade& fade = list.add<DrawList2D::PushFade>();
        fade.rect = area;
        fade.fade = edges;
        DrawList2D::Polyline& line = list.add<DrawList2D::Polyline>();
        line.points.assign(triangle.begin(), triangle.end());
        line.width = 2.0F;
        line.color = math::Color::white();
        static_cast<void>(list.add<DrawList2D::PopFade>());
        list.add<DrawList2D::PushFilter>().colors = grade;
        DrawList2D::Image& image = list.add<DrawList2D::Image>();
        image.texture = texture;
        image.area = area;
        image.source = {0.0F, 0.0F, 4.0F, 4.0F};
        static_cast<void>(list.add<DrawList2D::PopFilter>());
    }

    void drawOneByOne(Renderer2D& renderer) const {
        renderer.drawShape(shape);
        renderer.pushClip(area, 4.0F);
        Box2D box;
        box.background.color = math::Color::white();
        renderer.drawBox(area, box);
        renderer.drawPolygon(triangle, math::Color::black());
        renderer.popClip();
        renderer.pushFade(area, edges);
        renderer.drawStroke(triangle, {.width = 2.0F, .color = math::Color::white(), .join = Stroke2D::Join::Round, .cap = Stroke2D::Cap::Round});
        renderer.popFade();
        renderer.beginGroup({.filter = {.colors = grade}});
        renderer.draw(Sprite2D{.texture = texture, .source = {0.0F, 0.0F, 4.0F, 4.0F}, .position = area.getMin(), .size = area.getSize(), .pivot = {}});
        renderer.endGroup();
    }

    test::EngineFixture fixture;
    graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    math::Rect2D area{10.0F, 10.0F, 64.0F, 48.0F};
    Shape2D shape{.bounds = {0.0F, 0.0F, 32.0F, 32.0F}, .radii = {16.0F, 16.0F, 16.0F, 16.0F}, .color = math::Color::white()};
    std::array<math::Vec2, 3> triangle{math::Vec2{12.0F, 12.0F}, math::Vec2{60.0F, 20.0F}, math::Vec2{30.0F, 50.0F}};
    Renderer2D::Fade edges{.length = 8.0F, .left = 1.0F, .right = 1.0F};
    Filter2D::ColorMatrix grade{.values = {0.3F, 0.6F, 0.1F, 0.0F, 0.0F, 0.3F, 0.6F, 0.1F, 0.0F, 0.0F, 0.3F, 0.6F, 0.1F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
};

TEST_F(DrawList2DTest, DrawsTheSameFrameAsTheDrawsMadeOneByOne) {
    // clang-format off
    const Recorded single = record(test::FrameRenderer::renderOnce(fixture, [this](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        drawOneByOne(renderer);
    }));
    // clang-format on

    DrawList2D list;
    recordList(list);
    // clang-format off
    const Recorded batched = record(test::FrameRenderer::renderOnce(fixture, [&list](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.drawList(list);
    }));
    // clang-format on

    EXPECT_EQ(batched.draws, single.draws);
    EXPECT_EQ(batched.instances, single.instances);
    EXPECT_EQ(batched.stats.drawCalls, single.stats.drawCalls);
    EXPECT_EQ(batched.stats.passes, single.stats.passes);
    EXPECT_EQ(batched.stats.vertices, single.stats.vertices);
    EXPECT_EQ(batched.stats.indices, single.stats.indices);
}

// A list replayed in the parts between its marks draws what the whole list draws, though a clip opens in one part and closes in another.
TEST_F(DrawList2DTest, ReplaysTheRangesBetweenItsMarks) {
    DrawList2D list;
    recordList(list);
    const std::size_t clipOpen = 2;
    const auto found = std::ranges::find_if(list.getCommands(), [](const DrawList2D::Command& command) { return std::holds_alternative<DrawList2D::Mark>(command); });
    ASSERT_NE(found, list.getCommands().end());
    const auto mark = static_cast<std::size_t>(found - list.getCommands().begin());
    ASSERT_LT(clipOpen, mark);

    // clang-format off
    const Recorded whole = record(test::FrameRenderer::renderOnce(fixture, [&list](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.drawList(list);
    }));
    const Recorded parts = record(test::FrameRenderer::renderOnce(fixture, [&list, mark](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.drawList(list, 0, clipOpen);
        renderer.drawList(list, clipOpen, mark);
        renderer.drawList(list, mark + 1, list.size());
        EXPECT_THROW(renderer.drawList(list, mark, list.size() + 1), std::out_of_range);
    }));
    // clang-format on

    EXPECT_EQ(parts.draws, whole.draws);
    EXPECT_EQ(parts.stats.drawCalls, whole.stats.drawCalls);
}

// A polygon and a line work out their triangles in the first frame that draws them and again once their points change, and a copy of the list keeps triangles of its own.
TEST_F(DrawList2DTest, KeepsTheTrianglesOfAPolygonAndALineWhileTheirPointsStay) {
    DrawList2D list;
    const std::array<math::Vec2, 3> wide{math::Vec2{12.0F, 12.0F}, math::Vec2{90.0F, 20.0F}, math::Vec2{30.0F, 50.0F}};
    // clang-format off
    const auto fill = [&list](std::span<const math::Vec2> points) {
        list.clear();
        DrawList2D::Polygon& polygon = list.add<DrawList2D::Polygon>();
        polygon.points.assign(points.begin(), points.end());
        polygon.color = math::Color::white();
        DrawList2D::Polyline& line = list.add<DrawList2D::Polyline>();
        line.points.assign(points.begin(), points.end());
        line.width = 4.0F;
        line.color = math::Color::white();
    };
    const auto countBuilds = [this](const DrawList2D& drawn) {
        return record(test::FrameRenderer::renderOnce(fixture, [&drawn](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginScreen();
            renderer.drawList(drawn);
        })).stats.pathBuilds;
    };
    // clang-format on

    fill(triangle);
    EXPECT_EQ(countBuilds(list), 2U);
    EXPECT_EQ(countBuilds(list), 0U);
    fill(triangle);
    EXPECT_EQ(countBuilds(list), 0U);

    const DrawList2D copy = list;
    fill(wide);
    EXPECT_EQ(countBuilds(list), 2U);
    EXPECT_EQ(countBuilds(copy), 2U);
    EXPECT_EQ(countBuilds(list), 0U);
}

// The bounds of a list hold its paths where their transforms place them, a stroke by half its width around the path, and leave out a path without an outline.
TEST_F(DrawList2DTest, MeasuresThePathsWhereTheyDraw) {
    const auto path = std::make_shared<Path2D>();
    path->moveTo({0.0F, 0.0F});
    path->lineTo({30.0F, 10.0F});
    DrawList2D list;
    list.add<DrawList2D::PathFill>() = {.path = path, .transform = math::Transform2D::translation({100.0F, 50.0F})};
    EXPECT_EQ(list.getBounds(), math::Rect2D(100.0F, 50.0F, 30.0F, 10.0F));

    list.clear();
    list.add<DrawList2D::PathStroke>() = {.path = path, .stroke = {.width = 4.0F}, .transform = math::Transform2D::scaling({2.0F, 2.0F})};
    list.add<DrawList2D::PathStroke>() = {.path = std::make_shared<Path2D>(), .stroke = {.width = 400.0F}};
    EXPECT_EQ(list.getBounds(), math::Rect2D(-4.0F, -4.0F, 68.0F, 28.0F));
}

} // namespace haylen::graphics2d
