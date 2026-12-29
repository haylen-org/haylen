#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "2d/graphics/RendererState2D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageOutline.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics2d {

// The transforms, tints and clips that the draws of a canvas take from the stacks of the renderer, as the null device records the draws of a frame.
class Renderer2DPlacementTest : public ::testing::Test {
  protected:
    // The slots of the uniform blocks of the 2D programs, whose vertex block opens with the view projection, whose draw block, which the small programs leave out, holds the tint after six vectors of the fade, where the vertex block holds it too, and whose fragment block of a distance field ends with its sizes, its light and its area.
    static constexpr int kVertexSlot = 0;
    static constexpr int kDrawSlot = 6;
    static constexpr int kFieldSlot = 1;
    static constexpr std::size_t kMatrixSize = 64;
    static constexpr std::size_t kTintOffset = 96;

    Renderer2DPlacementTest() {
        path.moveTo({0.0F, 0.0F});
        path.lineTo({8.0F, 0.0F});
        path.lineTo({4.0F, 6.0F});
        path.close();
        fixture.device().getGpu().setRecordingDraws(true);
    }

    ~Renderer2DPlacementTest() override {
        fixture.device().getGpu().setRecordingDraws(false);
    }

    Renderer2DPlacementTest(const Renderer2DPlacementTest&) = delete;
    Renderer2DPlacementTest& operator=(const Renderer2DPlacementTest&) = delete;

    [[nodiscard]] Renderer2D& renderer() {
        return fixture.engine().getService<haylen::graphics2d::Renderer2D>();
    }

    // Draws one frame with the function and returns the draws of 2D programs that the device recorded.
    [[nodiscard]] std::vector<gpu::NullDevice::DrawRecord> drawFrame(std::function<void(Renderer2D&)> draw) {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([draw = std::move(draw)](core::Engine& engine) {
            draw(engine.getService<haylen::graphics2d::Renderer2D>());
        }));
        // clang-format on
        fixture.frames(1);

        std::vector<gpu::NullDevice::DrawRecord> drawn;
        for (const gpu::NullDevice::DrawRecord& record : fixture.device().getGpu().getLastDraws()) {
            if (findBlock(record, kVertexSlot).size() >= kMatrixSize) {
                drawn.push_back(record);
            }
        }

        return drawn;
    }

    [[nodiscard]] static std::span<const std::byte> findBlock(const gpu::NullDevice::DrawRecord& record, int slot) {
        for (const auto& [applied, bytes] : record.uniforms) {
            if (applied == slot) {
                return bytes;
            }
        }

        return {};
    }

    // Returns where the view projection of a draw takes a point of the draw, in the coordinates of the clip space of the GPU.
    [[nodiscard]] static math::Vec2 project(const gpu::NullDevice::DrawRecord& record, math::Vec2 point) {
        const std::span<const std::byte> block = findBlock(record, kVertexSlot);
        std::array<float, 16> matrix{};
        EXPECT_GE(block.size(), sizeof(matrix));
        std::memcpy(matrix.data(), block.data(), sizeof(matrix));
        return {matrix[0] * point.x + matrix[4] * point.y + matrix[12], matrix[1] * point.x + matrix[5] * point.y + matrix[13]};
    }

    [[nodiscard]] static math::Color tintOf(const gpu::NullDevice::DrawRecord& record) {
        const std::span<const std::byte> drawn = findBlock(record, kDrawSlot);
        const std::span<const std::byte> block = drawn.empty() ? findBlock(record, kVertexSlot) : drawn;
        std::array<float, 4> tint{};
        EXPECT_GE(block.size(), kTintOffset + sizeof(tint));
        std::memcpy(tint.data(), block.data() + kTintOffset, sizeof(tint));
        return {tint[0], tint[1], tint[2], tint[3]};
    }

    // Returns where a screen canvas takes a point of design units, in the coordinates of the clip space of the GPU.
    [[nodiscard]] math::Vec2 projectScreen(math::Vec2 point) {
        const math::Rect2D visible = fixture.engine().getService<graphics::Viewport>().getVisibleRect();
        return {(point.x - visible.x) * 2.0F / visible.width - 1.0F, 1.0F - (point.y - visible.y) * 2.0F / visible.height};
    }

    // Draws one frame whose draws lie inside the clip from 100 to 200 on both axes and returns what it sent to the GPU.
    [[nodiscard]] Renderer2D::Stats drawClipped(const std::function<void(Renderer2D&)>& draw) {
        // clang-format off
        static_cast<void>(drawFrame([&draw](Renderer2D& drawing) {
            drawing.beginScreen();
            drawing.pushClip({100.0F, 100.0F, 100.0F, 100.0F});
            draw(drawing);
            drawing.popClip();
        }));
        // clang-format on
        return renderer().getStats();
    }

    // Draws one of every kind of draw that a transform places.
    void drawEveryKind(Renderer2D& drawing) {
        drawing.draw({.texture = texture, .position = {4.0F, 4.0F}, .size = {8.0F, 8.0F}});
        drawing.drawRect({0.0F, 0.0F, 6.0F, 6.0F}, math::Color::white());
        drawing.drawShape({.bounds = {0.0F, 0.0F, 10.0F, 6.0F}, .radii = {2.0F, 2.0F, 2.0F, 2.0F}, .color = math::Color::white()});
        drawing.drawText(*fixture.engine().getService<text::FontLibrary>().getDefaultFont(), "Placed", {0.0F, 0.0F}, {.size = 12.0F});
        drawing.drawMesh({}, std::vector<MeshVertex2D>{{{0.0F, 0.0F}}, {{8.0F, 0.0F}}, {{0.0F, 8.0F}}}, std::vector<std::uint32_t>{0, 1, 2});
        drawing.drawLine({0.0F, 0.0F}, {10.0F, 10.0F}, 2.0F, math::Color::white());
        drawing.drawNineSlice(NineSlice2D::fromBorders(texture, {}, math::Insets::uniform(2.0F)), {0.0F, 0.0F, 20.0F, 12.0F});
        drawing.fillPath(path);
    }

    test::EngineFixture fixture;
    graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(8, 8, math::Color::white()));
    Path2D path;
};

// Every kind of draw under a transform reaches the GPU with the transform folded into its view projection, nested transforms compose from the outermost, and a draw after the last pop takes the canvas alone.
TEST_F(Renderer2DPlacementTest, PlacesEveryKindOfDrawThroughTheTransform) {
    const math::Transform2D outer = math::Transform2D::compose({120.0F, 80.0F}, 0.5F, {2.0F, 3.0F});
    const math::Transform2D inner = math::Transform2D::compose({10.0F, -4.0F}, -0.25F, {0.5F, 1.5F});
    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.pushTransform(outer);
        drawing.pushTransform(inner);
        drawEveryKind(drawing);
        drawing.popTransform();
        drawing.popTransform();
        drawing.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white());
    });
    // clang-format on

    ASSERT_GE(drawn.size(), 2U);
    const math::Vec2 point{5.0F, 7.0F};
    const math::Vec2 placed = projectScreen((outer * inner).apply(point));
    for (std::size_t index = 0; index + 1 < drawn.size(); ++index) {
        const math::Vec2 projected = project(drawn[index], point);
        EXPECT_NEAR(projected.x, placed.x, 1.0e-4F) << index;
        EXPECT_NEAR(projected.y, placed.y, 1.0e-4F) << index;
    }

    const math::Vec2 alone = project(drawn.back(), point);
    EXPECT_NEAR(alone.x, projectScreen(point).x, 1.0e-4F);
    EXPECT_NEAR(alone.y, projectScreen(point).y, 1.0e-4F);
}

// A panel that grows from nothing starts with a transform that squashes its draws flat, and a transform with a number that is not finite places them nowhere.
TEST_F(Renderer2DPlacementTest, DrawsNothingUnderATransformThatShowsNothing) {
    const float infinite = std::numeric_limits<float>::infinity();
    const std::array<math::Transform2D, 4> hidden{math::Transform2D::scaling({0.0F, 0.0F}), math::Transform2D::scaling({1.0F, 0.0F}), math::Transform2D::rotation(std::numeric_limits<float>::quiet_NaN()), math::Transform2D::translation({infinite, 0.0F})};
    for (const math::Transform2D& transform : hidden) {
        // clang-format off
        const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
            drawing.beginScreen();
            drawing.pushTransform(transform);
            drawEveryKind(drawing);
            drawing.drawStroke(math::Spline2D(std::vector<math::Vec2>{{0.0F, 0.0F}, {10.0F, 5.0F}, {20.0F, 0.0F}}), {.width = 2.0F});
            drawing.popTransform();
            drawing.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white());
        });
        // clang-format on
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        EXPECT_EQ(drawn.size(), 1U);
    }
}

// The corners that the renderer reports for what a canvas holds follow the transforms of their draws, so the bounds of the debug tools land where the draws show.
TEST_F(Renderer2DPlacementTest, ReportsTheCornersOfTransformedDraws) {
    std::vector<Renderer2D::Drawn> visited;
    // clang-format off
    static_cast<void>(drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.pushTransform(math::Transform2D::translation({100.0F, 50.0F}));
        drawing.pushTransform(math::Transform2D::scaling({2.0F, 4.0F}));
        drawing.draw({.texture = texture, .position = {0.0F, 0.0F}, .size = {10.0F, 10.0F}, .pivot = {}});
        drawing.popTransform();
        drawing.popTransform();
        drawing.visitDrawn([&visited](const Renderer2D::Drawn& drawn) { visited.push_back(drawn); });
    }));
    // clang-format on

    ASSERT_EQ(visited.size(), 1U);
    EXPECT_EQ(visited[0].corners[0], (math::Vec2{100.0F, 50.0F}));
    EXPECT_EQ(visited[0].corners[2], (math::Vec2{120.0F, 90.0F}));
}

// Every kind of draw takes the product of the tints pushed around it, and a draw after the last pop takes none.
TEST_F(Renderer2DPlacementTest, TintsEveryKindOfDraw) {
    const math::Color warm{1.0F, 0.5F, 0.25F, 1.0F};
    const math::Color faded{0.5F, 1.0F, 1.0F, 0.5F};
    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.pushTint(warm);
        drawing.pushTint(faded);
        drawEveryKind(drawing);
        drawing.popTint();
        drawing.popTint();
        drawing.drawRect({0.0F, 0.0F, 4.0F, 4.0F}, math::Color::white());
    });
    // clang-format on

    ASSERT_GE(drawn.size(), 2U);
    for (std::size_t index = 0; index + 1 < drawn.size(); ++index) {
        EXPECT_EQ(tintOf(drawn[index]), (math::Color{0.5F, 0.5F, 0.25F, 0.5F})) << index;
    }

    EXPECT_EQ(tintOf(drawn.back()), math::Color::white());
}

// A clip pushed under a transform that keeps it upright takes the coordinates of the transform, so it covers the pixels of the rectangle the transform makes of it.
TEST_F(Renderer2DPlacementTest, ClipsInTheCoordinatesOfTheTransform) {
    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.pushClip({30.0F, 40.0F, 20.0F, 10.0F});
        drawing.drawRect({0.0F, 0.0F, 100.0F, 100.0F}, math::Color::white());
        drawing.popClip();
        drawing.pushTransform(math::Transform2D::translation({10.0F, 20.0F}) * math::Transform2D::scaling({2.0F, 2.0F}));
        drawing.pushClip({10.0F, 10.0F, 10.0F, 5.0F});
        drawing.drawRect({0.0F, 0.0F, 100.0F, 100.0F}, math::Color::white(), {.layer = 1});
        drawing.popClip();
        drawing.popTransform();
    });
    // clang-format on

    ASSERT_EQ(drawn.size(), 2U);
    EXPECT_GT(drawn[0].scissor.width, 0.0F);
    EXPECT_EQ(drawn[1].scissor, drawn[0].scissor);
}

// A page that scrolls holds far more than its view shows, so a draw that its clip hides whole sends nothing to the GPU, wherever its transform puts it.
TEST_F(Renderer2DPlacementTest, SendsNothingOfTheDrawsThatTheirClipHides) {
    // clang-format off
    const auto drawAt = [this](math::Vec2 place) {
        return drawClipped([this, place](Renderer2D& drawing) {
            drawing.pushTransform(math::Transform2D::translation(place));
            drawEveryKind(drawing);
            drawing.popTransform();
        });
    };
    // clang-format on

    const Renderer2D::Stats empty = drawClipped([](Renderer2D&) {});
    const Renderer2D::Stats shown = drawAt({120.0F, 120.0F});
    EXPECT_GT(shown.instances, empty.instances);
    EXPECT_GT(shown.vertices, empty.vertices);

    for (const math::Vec2 place : {math::Vec2{120.0F, 40.0F}, math::Vec2{120.0F, 260.0F}, math::Vec2{20.0F, 120.0F}, math::Vec2{260.0F, 120.0F}}) {
        const Renderer2D::Stats hidden = drawAt(place);
        EXPECT_EQ(hidden.instances, empty.instances) << place.x << ", " << place.y;
        EXPECT_EQ(hidden.vertices, empty.vertices) << place.x << ", " << place.y;
        EXPECT_EQ(hidden.drawCalls, empty.drawCalls) << place.x << ", " << place.y;
    }
}

// What lies outside a clip still draws where its soft edge, its shadow, its outline or a turned corner reaches into the clip.
TEST_F(Renderer2DPlacementTest, KeepsTheDrawsThatReachIntoTheirClip) {
    const std::shared_ptr<text::Font> font = fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    Box2D shadowed;
    shadowed.background.color = math::Color::white();
    shadowed.shadows.push_back({.offset = {0.0F, 8.0F}, .blur = 8.0F});
    Box2D outlined;
    outlined.background.color = math::Color::white();
    outlined.outline.width = 4.0F;
    outlined.outline.offset = 4.0F;
    const std::vector<std::pair<const char*, std::function<void(Renderer2D&)>>> draws{
        // clang-format off
        {"soft edge", [](Renderer2D& drawing) { drawing.drawShape({.bounds = {120.0F, 70.0F, 40.0F, 26.0F}, .color = math::Color::white(), .softness = 10.0F}); }},
        {"shadow of a box", [&shadowed](Renderer2D& drawing) { drawing.drawBox({120.0F, 70.0F, 40.0F, 20.0F}, shadowed); }},
        {"outline of a box", [&outlined](Renderer2D& drawing) { drawing.drawBox({120.0F, 70.0F, 40.0F, 24.0F}, outlined); }},
        {"turned corner", [this](Renderer2D& drawing) { drawing.draw({.texture = texture, .position = {120.0F, 76.0F}, .size = {40.0F, 40.0F}, .pivot = {0.5F, 0.5F}, .rotation = 0.8F}); }},
        {"glow of a sprite", [this](Renderer2D& drawing) { drawing.draw({.texture = texture, .position = {120.0F, 60.0F}, .size = {38.0F, 38.0F}, .effect = {.glowSize = 4.0F}}); }},
        {"shadow of a text", [&font](Renderer2D& drawing) { drawing.drawText(*font, "Reach", {120.0F, 40.0F}, {.size = 12.0F, .shadowOffset = {0.0F, 80.0F}, .shadowColor = math::Color::black()}); }},
        // clang-format on
    };

    const std::size_t empty = drawClipped([](Renderer2D&) {}).instances;
    for (const auto& [name, draw] : draws) {
        EXPECT_GT(drawClipped(draw).instances, empty) << name;
    }
}

// A long text sends the lines that its clip shows alone, so a page of terms costs what a few lines of it cost.
TEST_F(Renderer2DPlacementTest, SendsOnlyTheLinesOfATextThatItsClipShows) {
    const std::shared_ptr<text::Font> font = fixture.engine().getService<text::FontLibrary>().getDefaultFont();
    // clang-format off
    const auto drawLines = [this, &font](int count, float top) {
        std::string lines;
        for (int line = 0; line < count; ++line) {
            lines += "harbor\n";
        }

        return drawClipped([&](Renderer2D& drawing) { drawing.drawText(*font, lines, {120.0F, top}, {.size = 10.0F}); }).instances;
    };
    // clang-format on

    const std::size_t few = drawLines(40, 40.0F);
    EXPECT_GT(few, 6U * 5U);
    EXPECT_LT(few, 6U * 20U);
    EXPECT_EQ(drawLines(400, 40.0F), few);
}

// A clip with rounded corners, or one that a transform turns, draws what it holds into the image of a mask of its shape, so it opens the canvases of the shape and of the content. A pop closes it only when what began inside it has ended, and a negative radius is refused.
TEST_F(Renderer2DPlacementTest, ClipsThroughAMaskWhenRoundedOrTurned) {
    std::size_t upright = 0;
    std::size_t rounded = 0;
    std::size_t turned = 0;
    // clang-format off
    static_cast<void>(drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.pushClip({0.0F, 0.0F, 40.0F, 40.0F});
        drawing.drawRect({0.0F, 0.0F, 100.0F, 100.0F}, math::Color::white());
        drawing.popClip();
        upright = drawing.getStats().canvases;

        drawing.pushClip({0.0F, 0.0F, 40.0F, 40.0F}, 8.0F);
        drawing.drawRect({0.0F, 0.0F, 100.0F, 100.0F}, math::Color::white());
        drawing.beginGroup({});
        EXPECT_THROW(drawing.popClip(), std::logic_error);
        drawing.endGroup();
        drawing.popClip();
        rounded = drawing.getStats().canvases;

        drawing.pushTransform(math::Transform2D::rotation(0.3F));
        drawing.pushClip({0.0F, 0.0F, 40.0F, 40.0F});
        drawing.drawRect({0.0F, 0.0F, 100.0F, 100.0F}, math::Color::white());
        drawing.popClip();
        drawing.popTransform();
        turned = drawing.getStats().canvases;

        EXPECT_THROW(drawing.pushClip({0.0F, 0.0F, 4.0F, 4.0F}, -1.0F), std::invalid_argument);
        EXPECT_THROW(drawing.popClip(), std::logic_error);
        EXPECT_THROW(drawing.popTransform(), std::logic_error);
        EXPECT_THROW(drawing.popTint(), std::logic_error);
    }));
    // clang-format on

    EXPECT_EQ(upright, 1U);
    EXPECT_EQ(rounded, upright + 3U);
    EXPECT_EQ(turned, rounded + 2U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A fade pushed under a transform lies in the coordinates of the transform, so its edges reach the canvas where the transform puts the rectangle.
TEST_F(Renderer2DPlacementTest, FadesInTheCoordinatesOfTheTransform) {
    RendererState2D state(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getFrameComposer(), renderer());
    state.transform = math::Transform2D::translation({100.0F, 0.0F}) * math::Transform2D::scaling({2.0F, 2.0F});
    state.pushFade({0.0F, 0.0F, 50.0F, 50.0F}, {.length = 10.0F, .left = 1.0F});
    ASSERT_EQ(state.getFade(0), 1U);
    const FadeEdge2D left = state.fadeEdges[state.fades[0].first];
    EXPECT_FLOAT_EQ(left.getCoverage({100.0F, 30.0F}), 0.0F);
    EXPECT_FLOAT_EQ(left.getCoverage({110.0F, 30.0F}), 0.5F);
    EXPECT_FLOAT_EQ(left.getCoverage({120.0F, 30.0F}), 1.0F);
}

// Lights and occluders take the coordinates of the canvas, so drawing them under a transform is refused.
TEST_F(Renderer2DPlacementTest, RefusesLightsUnderATransform) {
    // clang-format off
    static_cast<void>(drawFrame([&](Renderer2D& drawing) {
        drawing.beginWorld(Camera2D(), {.ambientLight = math::Color::black()});
        drawing.pushTransform(math::Transform2D::translation({4.0F, 4.0F}));
        EXPECT_THROW(drawing.drawLight({.radius = 10.0F}), std::logic_error);
        EXPECT_THROW(drawing.drawOccluder({.points = {{0.0F, 0.0F}, {4.0F, 0.0F}}, .closed = false}), std::logic_error);
        drawing.popTransform();
    }));
    // clang-format on
}

// A sprite with an outline draws the strip of its corners instead of the quad, mirrored as the sprite flips, and the sprites that share an outline and a flip share one strip and one draw.
TEST_F(Renderer2DPlacementTest, DrawsSpritesThroughTheStripOfTheirOutline) {
    graphics::Image diamond(32, 32);
    for (int row = 0; row < 32; ++row) {
        const int half = row < 16 ? row + 1 : 32 - row;
        diamond.fill({16 - half, row, half * 2, 1}, math::Color::white());
    }

    std::optional<graphics::ImageOutline> traced = graphics::ImageOutline::trace(diamond, diamond.getArea(), 8);
    ASSERT_TRUE(traced.has_value());
    const auto outline = std::make_shared<const graphics::ImageOutline>(std::move(*traced));
    const std::span<const math::Vec2> corners = outline->getCorners();
    const graphics::Texture cut = fixture.engine().getGraphics().createTexture(diamond);
    fixture.device().getGpu().setRecordingWrites(true);

    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.draw({.texture = cut, .position = {20.0F, 20.0F}, .outline = outline});
        drawing.draw({.texture = cut, .position = {60.0F, 20.0F}, .outline = outline});
        drawing.draw({.texture = cut, .position = {100.0F, 20.0F}, .flip = {.horizontal = true}, .outline = outline});
        drawing.draw({.texture = cut, .position = {140.0F, 20.0F}});
    });
    // clang-format on
    fixture.device().getGpu().setRecordingWrites(false);

    ASSERT_EQ(drawn.size(), 3U);
    EXPECT_EQ(drawn[0].vertices, static_cast<int>(corners.size()));
    EXPECT_EQ(drawn[0].instances, 2);
    EXPECT_EQ(drawn[1].vertices, static_cast<int>(corners.size()));
    EXPECT_EQ(drawn[1].instances, 1);
    EXPECT_EQ(drawn[2].vertices, 4);

    // The strip runs from side to side across the outline, and the flipped sprite takes its mirror after it.
    std::vector<float> strip{corners[0].x, corners[0].y};
    std::size_t front = 0;
    std::size_t back = corners.size() - 1;
    for (bool fromFront = true; front < back; fromFront = !fromFront) {
        const math::Vec2 corner = fromFront ? corners[++front] : corners[back--];
        strip.insert(strip.end(), {corner.x, corner.y});
    }
    const std::size_t count = strip.size();
    for (std::size_t index = 0; index < count; index += 2) {
        strip.insert(strip.end(), {1.0F - strip[index], strip[index + 1]});
    }

    const std::span<const std::byte> expected = std::as_bytes(std::span(strip));
    bool written = false;
    for (const gpu::NullDevice::WrittenBuffer& write : fixture.device().getGpu().getLastBufferWrites()) {
        written = written || (write.offset == 0 && std::ranges::equal(write.bytes, expected));
    }
    EXPECT_TRUE(written);
}

// A sprite drawn far smaller than its source reads mipmaps that spread its pixels over about the whole rectangle, which it then draws, while a texture without mipmaps keeps the outline at any size.
TEST_F(Renderer2DPlacementTest, DrawsAShrunkenSpriteThroughItsRectangleOnceItsMipmapsFillIt) {
    graphics::Image gem(32, 32);
    for (int row = 0; row < 16; ++row) {
        const int half = row < 8 ? row + 1 : 16 - row;
        gem.fill({16 - half, 8 + row, half * 2, 1}, math::Color::white());
    }

    std::optional<graphics::ImageOutline> traced = graphics::ImageOutline::trace(gem, gem.getArea(), 6);
    ASSERT_TRUE(traced.has_value());
    const auto outline = std::make_shared<const graphics::ImageOutline>(std::move(*traced));
    const graphics::Texture smooth = fixture.engine().getGraphics().createTexture(gem, {.filter = graphics::Texture::Filter::Linear});
    const graphics::Texture single = fixture.engine().getGraphics().createTexture(gem, {.filter = graphics::Texture::Filter::Linear, .mipmaps = false});

    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.draw({.texture = smooth, .position = {20.0F, 20.0F}, .rotation = 0.6F, .outline = outline});
        drawing.draw({.texture = smooth, .position = {60.0F, 20.0F}, .size = {32.0F, 2.0F}, .rotation = 0.6F, .outline = outline});
        drawing.draw({.texture = single, .position = {100.0F, 20.0F}, .size = {2.0F, 2.0F}, .outline = outline});
    });
    // clang-format on

    ASSERT_EQ(drawn.size(), 3U);
    EXPECT_EQ(drawn[0].vertices, 6);
    EXPECT_EQ(drawn[1].vertices, 4);
    EXPECT_EQ(drawn[2].vertices, 6);
}

// A distance field draws as one quad whose fragment block holds its style, the light of its shadows, the size of its cells and its area, and only once its texture is on the device.
TEST_F(Renderer2DPlacementTest, DrawsADistanceFieldWithItsStyle) {
    DistanceField2D field({.area = {10.0F, 20.0F, 64.0F, 32.0F}, .columns = 32, .rows = 16});
    const std::array circles{math::Circle2D{{40.0F, 36.0F}, 8.0F}};
    field.build({.circles = circles});
    EXPECT_THROW(renderer().drawDistanceField(field), std::logic_error);

    field.upload(fixture.engine().getGraphics());
    const Renderer2D::DistanceFieldStyle style{.outlineWidth = 2.0F, .glowRadius = 6.0F, .light = math::Vec2{20.0F, 24.0F}, .softness = 0.25F};
    EXPECT_THROW(renderer().drawDistanceField(field, {.softness = 0.0F}), std::invalid_argument);
    EXPECT_THROW(renderer().drawDistanceField(field, {.glowRadius = -1.0F}), std::invalid_argument);

    // clang-format off
    const std::vector<gpu::NullDevice::DrawRecord> drawn = drawFrame([&field, &style](Renderer2D& drawing) {
        drawing.beginScreen();
        drawing.drawDistanceField(field, style);
    });
    // clang-format on

    ASSERT_EQ(drawn.size(), 1U);
    EXPECT_EQ(drawn[0].vertices, 4);
    EXPECT_EQ(drawn[0].instances, 1);
    const std::span<const std::byte> block = findBlock(drawn[0], kFieldSlot);
    ASSERT_EQ(block.size(), 7 * 4 * sizeof(float));
    std::array<float, 12> tail{};
    std::memcpy(tail.data(), block.data() + 16 * sizeof(float), sizeof(tail));
    EXPECT_EQ(tail, (std::array{2.0F, 6.0F, 0.25F, 0.0F, 20.0F, 24.0F, 2.0F, 2.0F, 10.0F, 20.0F, 64.0F, 32.0F}));
}

// A text laid out once draws every frame without shaping it again, so a frame that draws it twice under transforms, tints and clips allocates no more than an empty frame once the storage of the renderer has grown.
TEST_F(Renderer2DPlacementTest, DrawsALaidOutTextWithoutAllocating) {
    const text::Style style{.size = 18.0F};
    const std::shared_ptr<const text::Layout> layout = fixture.engine().getService<text::FontLibrary>().getDefaultFont()->layout("Laid out once", style);
    fixture.device().getGpu().setRecordingDraws(false);
    // clang-format off
    const auto measure = [this](std::function<void(core::Engine&)> draw) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>(std::move(draw)));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine& engine) {
        engine.getService<haylen::graphics2d::Renderer2D>().beginScreen();
    });
    const std::size_t drawn = measure([&layout, &style](core::Engine& engine) {
        Renderer2D& drawing = engine.getService<haylen::graphics2d::Renderer2D>();
        drawing.beginScreen();
        drawing.pushTransform(math::Transform2D::compose({40.0F, 40.0F}, 0.2F, {1.5F, 1.5F}));
        drawing.pushTint(math::Color{1.0F, 1.0F, 1.0F, 0.5F});
        drawing.pushClip({0.0F, 0.0F, 200.0F, 60.0F}, 6.0F);
        drawing.drawText(*layout, {0.0F, 0.0F}, style);
        drawing.drawText(*layout, {0.0F, 30.0F}, style);
        drawing.popClip();
        drawing.popTint();
        drawing.popTransform();
    });
    // clang-format on

    EXPECT_EQ(drawn, empty);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics2d
