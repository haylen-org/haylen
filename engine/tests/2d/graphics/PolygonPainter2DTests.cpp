#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics2d {

// Draws shapes, boxes and glass in the form of a rounded polygon and reads what the renderer sent to the device.
class PolygonPainter2DTest : public ::testing::Test {
  protected:
    using Kind = math::RoundedPolygon2D::Kind;

    static constexpr math::Rect2D kArea{100.0F, 100.0F, 200.0F, 160.0F};

    // Renders one frame of a screen canvas that the function draws into.
    [[nodiscard]] Renderer2D::Stats render(const std::function<void(Renderer2D&)>& draw) {
        // clang-format off
        const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&draw](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginScreen();
            draw(renderer);
        });
        // clang-format on
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        return stats;
    }

    [[nodiscard]] Renderer2D::Stats renderBox(const Box2D& box) {
        return render([&box](Renderer2D& renderer) { renderer.drawBox(kArea, box); });
    }

    // Returns a white box in the form of the polygon.
    [[nodiscard]] Box2D makeBox() const {
        Box2D box;
        box.background.color = math::Color::white();
        box.polygon = star;
        return box;
    }

    test::EngineFixture fixture;
    std::shared_ptr<PolygonShape2D> star = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D({.kind = Kind::Star, .points = 8, .innerRadius = 0.7F, .rounding = 0.1F}));
};

// A polygon with a fill and a solid border is one mesh, and a texture draws the fill apart from the border over it.
TEST_F(PolygonPainter2DTest, DrawsTheFillAndTheBorderOfAPolygonAtOnce) {
    const Renderer2D::Stats plain = render([this](Renderer2D& renderer) { renderer.drawShape({.bounds = kArea, .polygon = star, .borderWidth = 4.0F, .borderColor = math::Color::black()}); });
    EXPECT_EQ(plain.drawCalls, 1U);
    EXPECT_EQ(plain.passes, 0U);
    EXPECT_GT(plain.vertices, 0U);

    Box2D box = makeBox();
    box.setBorder(4.0F, math::Color::black());
    const Renderer2D::Stats boxed = renderBox(box);
    EXPECT_EQ(boxed.drawCalls, 1U);
    EXPECT_EQ(boxed.vertices, plain.vertices);

    // Shapes of polygons share their texture, so any number of them is one draw.
    // clang-format off
    const Renderer2D::Stats many = render([this](Renderer2D& renderer) {
        for (int index = 0; index < 10; ++index) {
            renderer.drawShape({.bounds = kArea.translated({static_cast<float>(index) * 4.0F, 0.0F}), .polygon = star, .rotation = static_cast<float>(index)});
        }
    });
    // clang-format on
    EXPECT_EQ(many.drawCalls, 1U);
}

// A gradient shows through the mask of the polygon, and a shadow with a blur draws through a group that blurs it, while a shadow without one needs no image.
TEST_F(PolygonPainter2DTest, TakesImagesOnlyForGradientsAndBlurs) {
    EXPECT_EQ(renderBox(makeBox()).passes, 0U);

    Box2D cast = makeBox();
    cast.shadows = {{.offset = {4.0F, 4.0F}, .color = math::Color::black()}};
    EXPECT_EQ(renderBox(cast).passes, 0U);

    cast.shadows.front().blur = 12.0F;
    const std::size_t blurred = renderBox(cast).passes;
    EXPECT_GT(blurred, 0U);

    cast.shadows.front().inset = true;
    EXPECT_GT(renderBox(cast).passes, 0U);

    Box2D colored = makeBox();
    colored.background.gradient = graphics::Gradient::fromColors(std::vector{math::Color::white(), math::Color::black()});
    EXPECT_GT(renderBox(colored).passes, 0U);

    Box2D dashed = makeBox();
    dashed.setBorder(3.0F, math::Color::black());
    dashed.border.style = Box2D::BorderStyle::Dashed;
    dashed.outline = {.width = 2.0F, .color = math::Color::white(), .style = Box2D::BorderStyle::Dotted, .offset = 3.0F};
    EXPECT_EQ(renderBox(dashed).passes, 0U);
}

// The shadows of a grid of cards blur alike, so they share one image and its blur, while a shadow with another blur takes passes of its own.
TEST_F(PolygonPainter2DTest, BlursEqualShadowsAtOnce) {
    Box2D card = makeBox();
    card.shadows = {{.offset = {0.0F, 4.0F}, .blur = 12.0F, .color = math::Color::black()}};
    // clang-format off
    const auto renderCards = [&](int count) {
        return render([&card, count](Renderer2D& renderer) {
            for (int index = 0; index < count; ++index) {
                renderer.drawBox({20.0F + static_cast<float>(index % 10) * 60.0F, 20.0F + static_cast<float>(index / 10) * 60.0F, 40.0F, 40.0F}, card);
            }
        });
    };
    // clang-format on
    const std::size_t alone = renderCards(1).passes;
    EXPECT_EQ(alone, 6U);
    EXPECT_EQ(renderCards(50).passes, alone);
    EXPECT_LE(fixture.device().getGpu().getLastFrame().passes.size(), 8U);

    // A list that scrolls under a clip shares them all, and one that runs past both ends of the screen draws the two cards that the screen cuts in images of their own.
    // clang-format off
    const auto renderList = [&](math::Rect2D area) {
        return render([&card, area](Renderer2D& renderer) {
            renderer.pushClip(area);
            const float step = area.height / 6.0F;
            for (int index = 0; index <= 6; ++index) {
                renderer.drawBox({area.x + 40.0F, area.y + step * static_cast<float>(index) - 20.0F, 40.0F, 40.0F}, card);
            }
            renderer.popClip();
        });
    };
    // clang-format on
    const math::Vec2 screen = fixture.engine().getService<graphics::Viewport>().getDesignSize();
    EXPECT_EQ(renderList({100.0F, 100.0F, 300.0F, 400.0F}).passes, alone);
    EXPECT_EQ(renderList({0.0F, 0.0F, screen.x, screen.y}).passes, alone * 3U);

    // clang-format off
    const Renderer2D::Stats mixed = render([&card](Renderer2D& renderer) {
        renderer.drawBox(kArea, card);
        Box2D other = card;
        other.shadows.front().blur = 14.0F;
        renderer.drawBox(kArea.translated({80.0F, 0.0F}), other);
    });
    // clang-format on
    EXPECT_GT(mixed.passes, alone);
}

// The glass of a polygon takes the passes of any other glass.
TEST_F(PolygonPainter2DTest, DrawsGlassInTheFormOfAPolygon) {
    const Glass2D glass{.blur = 12.0F, .rim = 0.5F, .refraction = 6.0F};
    const Renderer2D::Stats plain = render([&glass](Renderer2D& renderer) { renderer.drawGlass({.bounds = kArea}, glass); });
    const Renderer2D::Stats shaped = render([&](Renderer2D& renderer) { renderer.drawGlass({.bounds = kArea, .polygon = star}, glass); });
    EXPECT_EQ(shaped.passes, plain.passes);
    EXPECT_EQ(shaped.drawCalls, plain.drawCalls);
}

// A morph that moves in every frame builds its triangles in the storage it has, in a shape, a box with its shadows and a glass.
TEST_F(PolygonPainter2DTest, MorphsWithoutAllocating) {
    const auto morph = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D({.kind = Kind::Star, .points = 9, .innerRadius = 0.75F, .rounding = 0.2F}), math::RoundedPolygon2D({.kind = Kind::Pill}));
    Box2D box = makeBox();
    box.polygon = morph;
    box.setBorder(3.0F, math::Color::black());
    box.shadows = {{.offset = {0.0F, 4.0F}, .blur = 8.0F, .color = math::Color::black()}, {.offset = {0.0F, 2.0F}, .blur = 4.0F, .color = math::Color::black(), .inset = true}};
    int frame = 0;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        morph->setProgress(static_cast<float>(frame++ % 30) / 29.0F);
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.drawShape({.bounds = kArea, .polygon = morph});
        renderer.drawBox(kArea.translated({220.0F, 0.0F}), box);
        renderer.drawGlass({.bounds = kArea.translated({0.0F, 180.0F}), .polygon = morph}, {.blur = 8.0F});
    }));
    // clang-format on
    fixture.frames(65);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(PolygonPainter2DTest, RefusesASectorAndAMaterialOfAGlass) {
    const Material2D material(graphics::Shader::parse(test::MaterialShaders::tint()));
    // clang-format off
    static_cast<void>(render([&](Renderer2D& renderer) {
        EXPECT_THROW(renderer.drawShape({.bounds = kArea, .polygon = star, .sweep = 1.0F}), std::invalid_argument);
        EXPECT_THROW(renderer.drawGlass({.bounds = kArea, .polygon = star, .sweep = 1.0F}, {}), std::invalid_argument);
        EXPECT_THROW(renderer.drawGlass({.bounds = kArea, .polygon = star}, {}, {.material = material}), std::invalid_argument);
        renderer.drawShape({.bounds = {}, .polygon = star});
    }));
    // clang-format on
}

} // namespace haylen::graphics2d
