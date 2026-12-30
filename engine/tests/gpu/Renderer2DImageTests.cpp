#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/graphics/BlurPyramid2D.hpp"
#include "HazePlugin.h"
#include "core/EmbeddedFiles.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/2d/graphics/BlurMap2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/Filter2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/PostProcess2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/2d/graphics/TileLayer2D.hpp"
#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageOutline.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::gpu {

// Draws reference scenes with the 2D renderer of a real engine on the device of each graphics API, offscreen into a render target, and compares them with the reference images of `engine/tests/data/gpu`, which hold for every API.
class GpuRenderer2DTest : public ::testing::TestWithParam<Api> {
  protected:
    static constexpr int kSize = 128;

    // The difference in 255ths that a channel may take, and the pixels that may pass it, which leave room for the edges that APIs rasterize apart.
    static constexpr test::ImageComparison::Tolerance kTolerance{.channel = 6, .allowedPixels = kSize * kSize / 100};

    // A bent image needs a little more room, from 172 to 205 pixels between one device and another, all of them on the one pixel line where a shape fades out.
    static constexpr test::ImageComparison::Tolerance kBentTolerance{.channel = 6, .allowedPixels = kSize * kSize * 3 / 200};

    void SetUp() override {
        if (GetParam() == Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();

        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice, .appPlugins = {{.id = "c-haze", .entry = &haylen_plugin_c_haze}}});
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << core::EnumNames<Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
    }

    // The engine and its device go before the surface they draw into.
    void TearDown() override {
        target = {};
        fixture.reset();
        surface.reset();

        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    using Draw = std::function<void(core::Engine&, graphics2d::Renderer2D&, const graphics::RenderTarget&)>;

    // Draws the scene into the render target in one frame of the engine, reads the target back and compares it with the reference of the name.
    void expectScene(std::string_view name, Draw draw, const test::ImageComparison::Tolerance& tolerance = kTolerance) {
        std::optional<graphics::Image> image;
        readScene(name, std::move(draw), image);

        if (image) {
            test::ImageComparison::expectReference(*image, name, tolerance);
        }
    }

    // Draws the scene into the render target in one frame of the engine and reads the target back into the image.
    void readScene(std::string_view name, Draw draw, std::optional<graphics::Image>& image) {
        // clang-format off
        fixture->engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, draw = std::move(draw)](core::Engine& engine) {
            draw(engine, engine.getService<haylen::graphics2d::Renderer2D>(), target);
        }));
        // clang-format on
        fixture->frames(2);

        std::string failure;
        bool done = false;
        // The read ends with this call, so a read that the wait gave up on never writes into it later.
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readTarget(target, [&](core::Result<graphics::Image> read) {
            if (read.isOk()) {
                image = std::move(read).getValue();
            } else {
                failure = read.getFailure().message;
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        ASSERT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the scene \"" << name << "\" never finished.";
        ASSERT_TRUE(image.has_value()) << failure;
    }

    // The bytes of Display P3 of the colors of an image of sRGB, as a photo of Display P3 holds the colors that sRGB also shows.
    [[nodiscard]] static graphics::Image toDisplayP3(const graphics::Image& image) {
        graphics::Image wide(image.getWidth(), image.getHeight());
        for (int y = 0; y < image.getHeight(); ++y) {
            for (int x = 0; x < image.getWidth(); ++x) {
                const math::Color color = image.getPixel(x, y);
                const math::Color moved = math::ColorSpace::convert(color.getLinear(), math::ColorSpace::Kind::Srgb, math::ColorSpace::Kind::DisplayP3);
                wide.setPixel(x, y, math::Color::fromLinear(moved).withAlpha(color.a));
            }
        }

        return wide;
    }

    // The center of the cell of a sprite in a grid of four columns and two rows that fills the target.
    [[nodiscard]] static math::Vec2 cellCenter(std::size_t index) {
        return {static_cast<float>(index % 4) * 32.0F + 16.0F, static_cast<float>(index / 4) * 64.0F + 32.0F};
    }

    [[nodiscard]] static graphics2d::Filter2D makeFilter(std::initializer_list<graphics2d::Filter2D::Function> functions) {
        return graphics2d::Filter2D::fold(std::span<const graphics2d::Filter2D::Function>(functions.begin(), functions.size()));
    }

    // The distance from a point to the edge of the nearest of a circle and a box, negative inside them.
    [[nodiscard]] static float findGap(math::Vec2 point, const math::Circle2D& circle, const math::Rect2D& box) {
        const math::Vec2 beyond{std::abs(point.x - box.x - box.width * 0.5F) - box.width * 0.5F, std::abs(point.y - box.y - box.height * 0.5F) - box.height * 0.5F};
        const float outside = math::Vec2{std::max(beyond.x, 0.0F), std::max(beyond.y, 0.0F)}.getLength();
        const float toBox = outside + std::min(std::max(beyond.x, beyond.y), 0.0F);
        return std::min((point - circle.center).getLength() - circle.radius, toBox);
    }

    // How far two images of one drawing may lie apart in a channel that rounds its values up and down.
    static constexpr float kRounding = 2.0F;

    // The pixels by which two images of a drawing that other triangles made may move apart. A GPU moves the corners of a triangle onto a grid of steps in each pixel, 16 at least with the graphics API that asks for the fewest, each by up to half a step.
    static constexpr float kSnapping = 1.0F / 16.0F;

    // How many channels of two images of one drawing lie further apart than rounding takes them.
    [[nodiscard]] static int countDifferences(const graphics::Image& drawn, const graphics::Image& wanted) {
        const std::span<const std::uint8_t> got = drawn.getPixels();
        const std::span<const std::uint8_t> kept = wanted.getPixels();
        int differences = 0;
        for (std::size_t index = 0; index < kept.size(); ++index) {
            differences += std::abs(static_cast<float>(got[index]) - static_cast<float>(kept[index])) > kRounding ? 1 : 0;
        }

        return differences;
    }

    // How many pixels of a drawing lie further from those of the same drawing through other triangles than the snapping of the corners moves them, by the steps of the colors to the pixels beside, above and below them.
    [[nodiscard]] static int countStrays(const graphics::Image& drawn, const graphics::Image& wanted) {
        const std::span<const std::uint8_t> got = drawn.getPixels();
        const std::span<const std::uint8_t> kept = wanted.getPixels();
        const int width = wanted.getWidth();
        const int height = wanted.getHeight();
        const auto read = [width](std::span<const std::uint8_t> pixels, int x, int y, int channel) { return static_cast<float>(pixels[static_cast<std::size_t>((y * width + x) * 4 + channel)]); };

        int strays = 0;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                bool strayed = false;
                for (int channel = 0; channel < 4; ++channel) {
                    const float middle = read(kept, x, y, channel);
                    const float across = std::max(std::abs(read(kept, std::max(x - 1, 0), y, channel) - middle), std::abs(read(kept, std::min(x + 1, width - 1), y, channel) - middle));
                    const float down = std::max(std::abs(read(kept, x, std::max(y - 1, 0), channel) - middle), std::abs(read(kept, x, std::min(y + 1, height - 1), channel) - middle));
                    strayed = strayed || std::abs(read(got, x, y, channel) - middle) > kRounding + (across + down) * kSnapping;
                }

                strays += strayed ? 1 : 0;
            }
        }

        return strays;
    }

    // A camera that shows the target with the world origin at its top-left corner.
    [[nodiscard]] static graphics2d::Camera2D topLeft() {
        graphics2d::Camera2D camera;
        camera.anchor = graphics2d::Camera2D::Anchor::TopLeft;
        return camera;
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    graphics::RenderTarget target;
};

// A sprite draws the same pixels through the tight outline of its image as through its whole rectangle, whatever its flip, turn, scale and tint, with and without lights. The texture takes one sample in each lookup, since anisotropic filtering picks its samples by the ratio of the two sides of a pixel, which the rounding of the triangles alone tips over at the ratio of 1, and hides how far the smaller mipmaps of a shrunken sprite reach.
TEST_P(GpuRenderer2DTest, DrawsSpritesThroughTheirOutlineAsThroughTheirRectangle) {
    // A leaning drop of soft edges that no flip maps onto itself, whose corners stay empty.
    graphics::Image drop(32, 32, math::Color::transparent());
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 32; ++x) {
            const math::Vec2 place{static_cast<float>(x) - 14.0F, static_cast<float>(y) - 17.0F};
            const float across = place.x + place.y * 0.5F;
            const float cover = std::clamp(12.0F - std::hypot(across * 1.4F, place.y), 0.0F, 1.0F);
            drop.setPixel(x, y, {static_cast<float>(x) / 31.0F, static_cast<float>(y) / 31.0F, 0.6F, cover});
        }
    }

    std::optional<graphics::ImageOutline> traced = graphics::ImageOutline::trace(drop, drop.getArea(), 6);
    ASSERT_TRUE(traced.has_value());
    const auto outline = std::make_shared<const graphics::ImageOutline>(std::move(*traced));
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(drop, {.filter = graphics::Texture::Filter::Linear, .anisotropy = 1});
    for (const bool lit : {false, true}) {
        // clang-format off
        const auto drawSprites = [&](const std::shared_ptr<const graphics::ImageOutline>& shape) {
            return [&, shape](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
                graphics2d::Renderer2D::CanvasOptions options{.clear = math::Color::fromHex(0xFF1B2A3AU)};
                if (lit) {
                    options.ambientLight = math::Color{0.3F, 0.3F, 0.35F, 1.0F};
                }

                renderer.beginTarget(into, topLeft(), options);
                renderer.draw({.texture = texture, .position = cellCenter(0), .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(1), .flip = {.horizontal = true}, .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(2), .flip = {.vertical = true}, .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(3), .flip = {.horizontal = true, .diagonal = true}, .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(4), .rotation = 0.6F, .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(5), .size = {30.0F, 58.0F}, .outline = shape});
                renderer.draw({.texture = texture, .position = {16.0F, 8.0F}, .size = {16.0F, 16.0F}, .outline = shape});
                renderer.draw({.texture = texture, .position = {48.0F, 8.0F}, .size = {12.0F, 12.0F}, .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(6), .color = math::Color::fromHex(0xB0FF9A3CU), .outline = shape});
                renderer.draw({.texture = texture, .position = cellCenter(7), .flash = math::Color{1.0F, 1.0F, 1.0F, 0.5F}, .outline = shape});
                if (lit) {
                    renderer.drawLight({.position = {48.0F, 56.0F}, .radius = 90.0F, .color = math::Color::fromHex(0xFFFFE2A8U)});
                }
            };
        };
        // clang-format on

        std::optional<graphics::Image> whole;
        readScene("sprites through their rectangles", drawSprites(nullptr), whole);
        std::optional<graphics::Image> tight;
        readScene("sprites through their outlines", drawSprites(outline), tight);
        ASSERT_TRUE(whole.has_value() && tight.has_value());
        EXPECT_GT(whole->getPixel(16, 34).b, lit ? 0.3F : 0.5F) << "The first sprite does not show.";

        ASSERT_EQ(tight->getPixels().size(), whole->getPixels().size());
        EXPECT_EQ(countStrays(*tight, *whole), 0) << (lit ? "The lit" : "The plain") << " sprites lose or change pixels through their outlines.";
    }
}

// The distance field of a circle and a box fills them, draws the outline along their edges and fades the glow out around them where the distance to the shapes says.
TEST_P(GpuRenderer2DTest, DrawsTheFillOutlineAndGlowOfADistanceFieldByItsDistances) {
    constexpr float kOutline = 4.0F;
    constexpr float kGlow = 16.0F;
    const math::Circle2D circle{.center = {40.0F, 64.0F}, .radius = 18.0F};
    const math::Rect2D box{76.0F, 44.0F, 28.0F, 36.0F};
    graphics2d::DistanceField2D field({.area = {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}});
    field.build({.circles = {&circle, 1}, .boxes = {&box, 1}});
    field.upload(fixture->engine().getGraphics());

    std::optional<graphics::Image> image;
    // clang-format off
    readScene("distance field", [&field](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawDistanceField(field, {.fill = {1.0F, 0.0F, 0.0F, 1.0F}, .outlineColor = {0.0F, 1.0F, 0.0F, 1.0F}, .outlineWidth = kOutline, .glowColor = {0.0F, 0.0F, 1.0F, 1.0F}, .glowRadius = kGlow});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    // The pixels of the two fades of one pixel, along the edges of the shapes and of the outline, hold a mix that each API rounds in its own way, and the fill and the outline together cover those of the edges of the shapes.
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const float gap = findGap({static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F}, circle, box);
            const math::Color color = image->getPixel(x, y);
            if (std::abs(gap) < 1.25F) {
                EXPECT_NEAR(color.r + color.g, 1.0F, 0.03F) << "The background shows between the fill and the outline at " << x << ", " << y << ".";
                continue;
            }

            if (std::abs(gap - kOutline) < 1.25F) {
                continue;
            }

            const float reach = std::clamp(gap / kGlow, 0.0F, 1.0F);
            const float glow = 1.0F - reach * reach * (3.0F - 2.0F * reach);
            const bool outlined = gap > 0.0F && gap < kOutline;
            EXPECT_NEAR(color.r, gap < 0.0F ? 1.0F : 0.0F, 0.02F) << "The fill at " << x << ", " << y << ".";
            EXPECT_NEAR(color.g, outlined ? 1.0F : 0.0F, 0.02F) << "The outline at " << x << ", " << y << ".";
            EXPECT_NEAR(color.b, gap > kOutline ? glow * glow : 0.0F, 0.05F) << "The glow at " << x << ", " << y << ".";
        }
    }
}

// The shapes of a distance field hide the light from the points behind them, leave the points that the light reaches free as they are and soften the edge between both.
TEST_P(GpuRenderer2DTest, CastsTheShadowsOfTheShapesOfADistanceField) {
    constexpr float kSoftness = 1.0F / 6.0F;
    constexpr float kStep = 0.25F;
    const math::Circle2D circle{.center = {40.0F, 48.0F}, .radius = 12.0F};
    const math::Rect2D box{76.0F, 44.0F, 20.0F, 20.0F};
    const math::Vec2 light{60.0F, 10.0F};
    graphics2d::DistanceField2D field({.area = {0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}});
    field.build({.circles = {&circle, 1}, .boxes = {&box, 1}});
    field.upload(fixture->engine().getGraphics());

    std::optional<graphics::Image> image;
    // clang-format off
    readScene("shadows of a distance field", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::white()});
        renderer.drawDistanceField(field, {.outlineWidth = 0.0F, .light = light, .shadowColor = math::Color::black(), .softness = kSoftness});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    int hidden = 0;
    int reached = 0;
    int soft = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize; ++x) {
            const math::Vec2 point{static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
            const float start = findGap(point, circle, box);
            if (start < 1.25F) {
                continue;
            }

            // The nearest that the ray to the light passes the shapes, and how much of the light that leaves.
            const float reach = (light - point).getLength();
            const math::Vec2 toward = (light - point) * (1.0F / reach);
            float nearest = start;
            float share = std::numeric_limits<float>::max();
            for (float travelled = start; travelled < reach; travelled += kStep) {
                const float gap = findGap(point + toward * travelled, circle, box);
                nearest = std::min(nearest, gap);
                share = std::min(share, gap / (kSoftness * travelled));
            }

            const float seen = image->getPixel(x, y).r;
            if (nearest < -2.0F) {
                EXPECT_LT(seen, 0.02F) << "Light passes through a shape to " << x << ", " << y << ".";
                ++hidden;
            } else if (share >= 1.05F) {
                EXPECT_GT(seen, 0.98F) << "A shadow falls on " << x << ", " << y << ", which the light reaches.";
                ++reached;
            } else {
                soft += seen > 0.1F && seen < 0.9F ? 1 : 0;
            }
        }
    }
    EXPECT_GT(hidden, kSize);
    EXPECT_GT(reached, kSize * kSize / 4);
    EXPECT_GT(soft, kSize / 2);
}

// Rectangles, circles, rings, arcs, ellipses, polygons and lines, with the edges of one pixel that every curve of the engine fades over.
TEST_P(GpuRenderer2DTest, DrawsShapes) {
    // clang-format off
    expectScene("shapes", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        renderer.drawRect({8.0F, 8.0F, 40.0F, 24.0F}, math::Color::fromHex(0xFFE8A33DU));
        renderer.drawRectOutline({56.0F, 8.0F, 40.0F, 24.0F}, 3.0F, math::Color::fromHex(0xFF7BC67BU));
        renderer.drawCircle({28.0F, 60.0F}, 18.0F, math::Color::fromHex(0xFF4FA3E0U));
        renderer.drawRing({76.0F, 60.0F}, 16.0F, 4.0F, math::Color::fromHex(0xFFF2F2F2U));
        renderer.drawArc({108.0F, 60.0F}, 14.0F, 5.0F, 0.0F, std::numbers::pi_v<float>, math::Color::fromHex(0xFFD9534FU));
        renderer.drawEllipse({30.0F, 104.0F}, {22.0F, 12.0F}, math::Color::fromHex(0xFFB07CC6U));
        const std::array<math::Vec2, 5> star{{{76.0F, 84.0F}, {92.0F, 120.0F}, {58.0F, 98.0F}, {94.0F, 98.0F}, {60.0F, 120.0F}}};
        renderer.drawPolygon(star, math::Color::fromHex(0xCCF5D547U));
        renderer.drawLine({100.0F, 86.0F}, {124.0F, 122.0F}, 2.0F, math::Color::fromHex(0xFF5BC0BEU));
    });
    // clang-format on
}

// Paths fill by both rules and stroke with their curves smooth and their edges one pixel wide at scales on a step of the triangles that a fill keeps and between two steps.
TEST_P(GpuRenderer2DTest, DrawsPathsAtEveryScale) {
    // clang-format off
    expectScene("paths", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        graphics2d::Path2D star;
        for (int point = 0; point < 5; ++point) {
            const math::Vec2 corner = math::Vec2::fromAngle(static_cast<float>(point) * 2.0F * math::Math::kTau / 5.0F - math::Math::kHalfPi) * 20.0F;
            point == 0 ? star.moveTo(corner) : star.lineTo(corner);
        }

        star.close();
        graphics2d::Path2D leaf;
        leaf.moveTo({-18.0F, 0.0F});
        leaf.cubicTo({-8.0F, -20.0F}, {10.0F, -16.0F}, {18.0F, 0.0F});
        leaf.quadraticTo({2.0F, 22.0F}, {-18.0F, 0.0F});
        leaf.close();
        leaf.arc({0.0F, 1.0F}, 5.0F, 0.0F, math::Math::kTau);
        leaf.close();

        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromRgba8(24, 28, 40)});
        const std::array<float, 3> scales{1.0F, 0.83F, 1.37F};
        float x = 22.0F;
        for (const float scale : scales) {
            const math::Transform2D upper = math::Transform2D::compose({x, 32.0F}, 0.2F, {scale, scale});
            const math::Transform2D lower = math::Transform2D::compose({x, 92.0F}, -0.3F, {scale, scale});
            renderer.fillPath(star, {.color = math::Color::fromRgba8(255, 200, 60), .rule = math::Polygon2D::FillRule::EvenOdd}, {.transform = upper});
            renderer.fillPath(leaf, {.color = math::Color::fromRgba8(90, 200, 110), .rule = math::Polygon2D::FillRule::EvenOdd}, {.transform = lower});
            renderer.strokePath(leaf, {.width = 2.0F, .color = math::Color::white(), .join = graphics2d::Stroke2D::Join::Round}, {.transform = lower});
            x += 40.0F;
        }
    });
    // clang-format on
}

// Sprites of a generated texture, tinted, turned, flipped, scaled with both filters and blended in the modes of the engine.
TEST_P(GpuRenderer2DTest, DrawsSprites) {
    graphics::Image checker(8, 8, math::Color::white());
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            checker.setPixel(x, y, (x + y) % 2 == 0 ? math::Color::fromHex(0xFFFF6B6BU) : math::Color::fromHex(0xFF4ECDC4U));
        }
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture nearest = graphics.createTexture(checker, {.filter = graphics::Texture::Filter::Nearest});
    const graphics::Texture linear = graphics.createTexture(checker, {.filter = graphics::Texture::Filter::Linear});

    // clang-format off
    expectScene("sprites", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF202020U)});
        renderer.draw({.texture = nearest, .position = {32.0F, 32.0F}, .size = {48.0F, 48.0F}});
        renderer.draw({.texture = linear, .position = {96.0F, 32.0F}, .size = {48.0F, 48.0F}, .rotation = std::numbers::pi_v<float> / 6.0F});
        renderer.draw({.texture = nearest, .position = {32.0F, 96.0F}, .size = {40.0F, 40.0F}, .color = math::Color::fromHex(0xFF80C0FFU), .flip = {.horizontal = true}});
        renderer.draw({.texture = nearest, .position = {88.0F, 96.0F}, .size = {40.0F, 40.0F}, .color = math::Color{1.0F, 1.0F, 1.0F, 0.6F}});
        renderer.draw({.texture = nearest, .position = {104.0F, 104.0F}, .size = {40.0F, 40.0F}, .order = {.layer = 1, .blend = graphics::BlendMode::Type::Additive}});
    });
    // clang-format on
}

// The outline of a long sprite mirrored across its diagonal shows whole on its four sides.
TEST_P(GpuRenderer2DTest, OutlinesASpriteMirroredAcrossItsDiagonal) {
    const graphics::Texture bar = fixture->engine().getGraphics().createTexture(graphics::Image(32, 8, math::Color::white()));
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("outline of a mirrored sprite", [&bar](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.draw({.texture = bar, .position = {64.0F, 64.0F}, .size = {8.0F, 32.0F}, .flip = {.diagonal = true}, .effect = {.outlineWidth = 4.0F, .outlineColor = {0.0F, 0.0F, 1.0F, 1.0F}}});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    EXPECT_GT(image->getPixel(64, 64).r, 0.98F);
    for (const auto& [x, y] : {std::pair{57, 64}, std::pair{70, 64}, std::pair{64, 45}, std::pair{64, 82}}) {
        const math::Color color = image->getPixel(x, y);
        EXPECT_TRUE(color.b > 0.9F && color.r < 0.1F) << "The outline does not show at " << x << ", " << y << ".";
    }
}

// A texture of a lossless WebP image draws exactly as a texture of the same pixels, the four colored cells of `engine/tests/data/images/checker.png` with a translucent lower half, whose WebP file the test holds.
TEST_P(GpuRenderer2DTest, DrawsAWebpTextureAsTheSamePixels) {
    static constexpr std::array<std::uint8_t, 80> kWebp{0x52, 0x49, 0x46, 0x46, 0x48, 0x00, 0x00, 0x00, 0x57, 0x45, 0x42, 0x50, 0x56, 0x50, 0x38, 0x4C, 0x3B, 0x00, 0x00, 0x00, 0x2F, 0x0F, 0xC0, 0x03, 0x10, 0x1F, 0x20, 0x10, 0x20, 0xC6, 0x24, 0x2A, 0x52, 0x22, 0x4D, 0x48, 0x40, 0x74, 0xD9, 0x18, 0xFF, 0x77, 0x18, 0x23, 0x24, 0x20, 0x4E, 0xC8, 0xB2, 0x89, 0xE6, 0x0B, 0x04, 0x12, 0xD4, 0xD9, 0x22, 0x3D, 0xB8, 0x15, 0x67, 0x31, 0x10, 0x66, 0x1B, 0x4D, 0x72, 0x92, 0x93, 0xBC, 0xF7, 0x19, 0x44, 0xF4, 0x3F, 0xA0, 0xBE, 0x4D, 0x3F, 0x00};
    const std::array<math::Color, 4> colors{math::Color::fromRgba8(220, 60, 40), math::Color::fromRgba8(40, 160, 90), math::Color::fromRgba8(50, 90, 210), math::Color::fromRgba8(240, 200, 60)};
    graphics::Image pixels(16, 16);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            pixels.setPixel(x, y, colors[static_cast<std::size_t>(y / 8 * 2 + x / 8)].withAlpha(y < 8 ? 1.0F : 160.0F / 255.0F));
        }
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture reference = graphics.createTexture(pixels, {.filter = graphics::Texture::Filter::Nearest});
    const graphics::Texture webp = graphics.createTexture(graphics::Image::decode(kWebp), {.filter = graphics::Texture::Filter::Nearest});
    std::optional<graphics::Image> fromPixels;
    std::optional<graphics::Image> fromWebp;
    for (const auto& [texture, image] : {std::pair{&reference, &fromPixels}, std::pair{&webp, &fromWebp}}) {
        // clang-format off
        readScene("webp", [texture](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF202020U)});
            renderer.draw({.texture = *texture, .position = {64.0F, 64.0F}, .size = {96.0F, 96.0F}});
        }, *image);
        // clang-format on
    }

    ASSERT_TRUE(fromPixels.has_value() && fromWebp.has_value());
    EXPECT_TRUE(std::ranges::equal(fromPixels->getPixels(), fromWebp->getPixels()));
}

// A texture of Display P3 whose colors sRGB shows draws as the texture of the same colors of sRGB, within the rounding of the bytes of Display P3, although its half floats went through another format.
TEST_P(GpuRenderer2DTest, DrawsATextureOfDisplayP3AsTheSameColorsOfSrgb) {
    const std::array<math::Color, 4> colors{math::Color::fromRgba8(220, 60, 40), math::Color::fromRgba8(40, 160, 90), math::Color::fromRgba8(50, 90, 210), math::Color::fromRgba8(240, 200, 60)};
    graphics::Image pixels(16, 16);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            pixels.setPixel(x, y, colors[static_cast<std::size_t>(y / 8 * 2 + x / 8)].withAlpha(y < 8 ? 1.0F : 160.0F / 255.0F));
        }
    }

    graphics::Device& graphics = fixture->engine().getGraphics();
    const graphics::Texture reference = graphics.createTexture(pixels, {.filter = graphics::Texture::Filter::Nearest});
    const graphics::Texture wide = graphics.createTexture(toDisplayP3(pixels), {.filter = graphics::Texture::Filter::Nearest, .colorSpace = graphics::Texture::ColorSpace::DisplayP3});
    ASSERT_EQ(wide.getFormat(), Device::PixelFormat::Rgba16Float);
    std::optional<graphics::Image> fromSrgb;
    std::optional<graphics::Image> fromDisplayP3;
    for (const auto& [texture, image] : {std::pair{&reference, &fromSrgb}, std::pair{&wide, &fromDisplayP3}}) {
        // clang-format off
        readScene("display p3", [texture](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF202020U)});
            renderer.draw({.texture = *texture, .position = {64.0F, 64.0F}, .size = {96.0F, 96.0F}});
        }, *image);
        // clang-format on
    }

    ASSERT_TRUE(fromSrgb.has_value() && fromDisplayP3.has_value());
    const std::span<const std::uint8_t> expected = fromSrgb->getPixels();
    const std::span<const std::uint8_t> actual = fromDisplayP3->getPixels();
    ASSERT_EQ(expected.size(), actual.size());
    int largest = 0;
    for (std::size_t index = 0; index < expected.size(); ++index) {
        largest = std::max(largest, std::abs(static_cast<int>(expected[index]) - static_cast<int>(actual[index])));
    }

    EXPECT_LE(largest, 1);
}

// Batches of every number of textures, each in one draw call, where the last texture of the largest takes slot 31. The Metal device binds that slot at a compact index, since the Apple TV 4K of the first generation binds only the texture indices 0 to 30.
TEST_P(GpuRenderer2DTest, DrawsBatchesThatReachEveryTextureOfTheBatch) {
    const std::array<math::Color, graphics2d::SpriteData2D::kMaxTextures> colors{math::Color::fromHex(0xFFFF0000U), math::Color::fromHex(0xFF00FF00U), math::Color::fromHex(0xFF0000FFU), math::Color::fromHex(0xFFFFFF00U), math::Color::fromHex(0xFFFF00FFU), math::Color::fromHex(0xFF00FFFFU), math::Color::fromHex(0xFFFFFFFFU), math::Color::fromHex(0xFFFF8000U)};
    std::vector<graphics::Texture> textures;
    std::vector<graphics2d::SpriteInstance2D> sprites;
    std::vector<graphics2d::SpriteData2D> data;
    for (std::size_t index = 0; index < colors.size(); ++index) {
        textures.push_back(fixture->engine().getGraphics().createTexture(graphics::Image(2, 2, colors[index]), {.filter = graphics::Texture::Filter::Nearest}));
        sprites.push_back({.position = cellCenter(index), .size = {24.0F, 24.0F}});
        data.push_back({.texture = static_cast<std::uint8_t>(index)});
    }

    for (std::size_t count = 2; count <= colors.size(); ++count) {
        std::optional<graphics::Image> image;
        // clang-format off
        readScene("batch", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
            renderer.drawBatch(std::span(textures).first(count), std::span(sprites).first(count), std::span(data).first(count));
        }, image);
        // clang-format on
        ASSERT_TRUE(image.has_value());

        for (std::size_t index = 0; index < count; ++index) {
            const math::Vec2 center = cellCenter(index);
            EXPECT_EQ(image->getPixel(static_cast<int>(center.x), static_cast<int>(center.y)).toHex(), colors[index].toHex()) << "The sprite of the texture " << index << " of " << count << " drew the wrong color.";
        }
    }
}

// The cells of a tile layer share their edges to the pixel at any zoom, turn and place of the camera, so nothing of the background shows between them, and the linear filter never reads the next tile of the image.
TEST_P(GpuRenderer2DTest, DrawsTilesWithoutLinesBetweenThem) {
    constexpr int kCells = 48;
    constexpr float kCell = 8.0F;
    const math::Color tile{0.0F, 1.0F, 0.0F, 1.0F};
    graphics::Image sheet(16, 8, math::Color{0.0F, 0.0F, 1.0F, 1.0F});
    sheet.fill({0, 0, 8, 8}, tile);
    graphics2d::TileLayer2D layer({fixture->engine().getGraphics().createTexture(std::move(sheet), {.filter = graphics::Texture::Filter::Linear, .mipmaps = false})}, {.cellSize = {kCell, kCell}, .chunkSize = 8});
    layer.defineFrame(1, {.source = {0.0F, 0.0F, kCell, kCell}});
    const std::vector<float> cells(static_cast<std::size_t>(kCells * kCells), 1.0F);
    layer.setCells(0, 0, kCells, cells);

    for (const float zoom : {0.73F, 1.0F, 1.37F, 2.61F}) {
        for (const float turn : {0.0F, 0.3F}) {
            graphics2d::Camera2D camera;
            camera.position = {static_cast<float>(kCells) * kCell * 0.5F + 0.37F, static_cast<float>(kCells) * kCell * 0.5F + 0.61F};
            camera.setZoom({zoom, zoom});
            camera.rotation = turn;

            std::optional<graphics::Image> image;
            // clang-format off
            readScene("tiles", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
                renderer.beginTarget(into, camera, {.clear = math::Color{1.0F, 0.0F, 0.0F, 1.0F}});
                layer.draw(renderer);
            }, image);
            // clang-format on
            ASSERT_TRUE(image.has_value());

            int wrong = 0;
            for (int y = 0; y < kSize; ++y) {
                for (int x = 0; x < kSize; ++x) {
                    wrong += image->getPixel(x, y).toHex() == tile.toHex() ? 0 : 1;
                }
            }

            EXPECT_EQ(wrong, 0) << "Pixels between the tiles show at a zoom of " << zoom << " and a turn of " << turn << ".";
        }
    }
}

// A texture with the filter `PixelArt` gives every pixel of the destination the share that each texel covers of it, at a scale that is no whole number, for a sprite, for a sprite of a batch with several textures and for a part mask with twice the texels of its sprite, so no texel looks wider than the others and none blurs.
TEST_P(GpuRenderer2DTest, DrawsPixelArtEvenAtAnyScale) {
    constexpr int kTexels = 48;
    constexpr float kScale = 2.4F;
    constexpr float kLeft = 5.3F;
    graphics::Image stripes(kTexels, 1, math::Color::black());
    for (int texel = 1; texel < kTexels; texel += 2) {
        stripes.fill({texel, 0, 1, 1}, math::Color::white());
    }

    const graphics::Texture::Options options{.filter = graphics::Texture::Filter::PixelArt};
    const std::array<graphics::Texture, 2> textures{fixture->engine().getGraphics().createTexture(stripes, options), fixture->engine().getGraphics().createTexture(graphics::Image(2, 2, math::Color::white()), options)};

    // The part of the mask turns the texels black that the stripes hold black.
    graphics::Image parts(kTexels, 1, math::Color{1.0F, 0.0F, 0.0F, 1.0F});
    for (int texel = 1; texel < kTexels; texel += 2) {
        parts.fill({texel, 0, 1, 1}, math::Color::black());
    }

    const graphics::Texture mask = fixture->engine().getGraphics().createTexture(std::move(parts), options);
    const graphics::Texture coarse = fixture->engine().getGraphics().createTexture(graphics::Image(kTexels / 2, 1, math::Color::white()), options);
    const math::Vec2 size{static_cast<float>(kTexels) * kScale, 40.0F};
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("pixel art", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const std::array<graphics2d::SpriteInstance2D, 1> sprites{{{.position = {kLeft, 64.0F}, .size = size, .pivot = {}}}};
        const std::array<graphics2d::SpriteData2D, 1> data{};
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.draw({.texture = textures[0], .position = {kLeft, 8.0F}, .size = size, .pivot = {}});
        renderer.drawBatch(textures, sprites, data);
        renderer.draw({.texture = coarse, .position = {kLeft, 108.0F}, .size = {size.x, 16.0F}, .pivot = {}, .partColors = {.red = math::Color::black()}, .order = {.partMask = mask}});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    const int last = static_cast<int>(kLeft + size.x) - 1;
    for (int x = static_cast<int>(kLeft) + 1; x < last; ++x) {
        const float begin = (static_cast<float>(x) - kLeft) / kScale;
        const float end = begin + 1.0F / kScale;
        float white = 0.0F;
        for (int texel = 1; texel < kTexels; texel += 2) {
            white += std::max(0.0F, std::min(end, static_cast<float>(texel + 1)) - std::max(begin, static_cast<float>(texel))) * kScale;
        }

        EXPECT_NEAR(image->getPixel(x, 28).r, white, 0.03F) << "The sprite at the column " << x << ".";
        EXPECT_NEAR(image->getPixel(x, 84).r, white, 0.03F) << "The sprite of the batch at the column " << x << ".";
        EXPECT_NEAR(image->getPixel(x, 116).r, white, 0.03F) << "The part mask at the column " << x << ".";
    }
}

// Text of the font that the engine embeds, with an outline and a shadow.
TEST_P(GpuRenderer2DTest, DrawsText) {
    // clang-format off
    expectScene("text", [](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF101820U)});
        renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Haylen", {8.0F, 8.0F}, {.size = 28.0F, .color = math::Color::fromHex(0xFFF2AA4CU)});
        renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Every API\ndraws alike", {8.0F, 52.0F}, {.size = 16.0F, .outlineWidth = 1.5F, .outlineColor = math::Color::black(), .shadowOffset = {2.0F, 2.0F}, .shadowColor = math::Color{0.0F, 0.0F, 0.0F, 0.5F}});
    });
    // clang-format on
}

// A font places each glyph in its atlas the first time a text uses it, so where the glyphs of a text sit depends on what the font drew before. The same text draws the same pixels from a font that draws it first and from a font whose atlas holds other glyphs before them, plain, outlined and turned.
TEST_P(GpuRenderer2DTest, DrawsTheSameTextWhereverItsGlyphsSitInTheAtlas) {
    const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
    graphics::Device& graphics = fixture->engine().getGraphics();
    text::TrueTypeFont fresh(graphics, std::vector<std::uint8_t>(data.begin(), data.end()));
    text::TrueTypeFont used(graphics, std::vector<std::uint8_t>(data.begin(), data.end()));
    static_cast<void>(used.layout("Jumpy wizards quickly vex the bold fox 0123456789", {.size = 24.0F}));

    const std::string_view content = "Haylen draws";
    const text::Style plain{.size = 21.0F, .color = math::Color::white()};
    const text::Style outlined{.size = 17.0F, .color = math::Color::fromHex(0xFFF2AA4CU), .outlineWidth = 1.5F, .outlineColor = math::Color::black()};
    const std::shared_ptr<const text::Layout> freshLayout = fresh.layout(content, plain);
    const std::shared_ptr<const text::Layout> usedLayout = used.layout(content, plain);
    ASSERT_FALSE(freshLayout->glyphs.empty());
    ASSERT_EQ(freshLayout->glyphs.size(), usedLayout->glyphs.size());
    EXPECT_NE(freshLayout->glyphs.front().source, usedLayout->glyphs.front().source);

    std::optional<graphics::Image> fromFresh;
    std::optional<graphics::Image> fromUsed;
    for (const auto& [font, image] : {std::pair{&fresh, &fromFresh}, std::pair{&used, &fromUsed}}) {
        // clang-format off
        readScene("atlas placement", [font, content, &plain, &outlined](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF101820U)});
            renderer.drawText(*font, content, {6.3F, 10.6F}, plain);
            renderer.drawText(*font, content, {9.7F, 48.2F}, outlined);
            renderer.pushTransform(math::Transform2D::compose({14.0F, 84.0F}, 0.21F, {1.0F, 1.0F}));
            renderer.drawText(*font, content, {0.0F, 0.0F}, plain);
            renderer.popTransform();
        }, *image);
        // clang-format on
    }

    ASSERT_TRUE(fromFresh.has_value() && fromUsed.has_value());
    const test::ImageComparison::Result result = test::ImageComparison::compare(*fromFresh, *fromUsed, 0);
    EXPECT_EQ(result.differing, 0) << "The pixels differ by up to " << result.largest << " 255ths.";
}

// A lit canvas with an ambient light, a point light whose occluder casts a shadow, and a colored spot light.
TEST_P(GpuRenderer2DTest, DrawsLightsAndShadows) {
    // clang-format off
    expectScene("lighting", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{0.15F, 0.15F, 0.2F, 1.0F}, .clear = math::Color::black()});
        renderer.drawRect({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}, math::Color::fromHex(0xFFC8C0B0U));
        renderer.drawRect({56.0F, 56.0F, 16.0F, 16.0F}, math::Color::fromHex(0xFF6B4F3AU));
        renderer.drawOccluder({.points = {{56.0F, 56.0F}, {72.0F, 56.0F}, {72.0F, 72.0F}, {56.0F, 72.0F}}});
        renderer.drawLight({.position = {32.0F, 40.0F}, .radius = 96.0F, .color = math::Color::fromHex(0xFFFFE2A8U), .intensity = 1.2F, .castsShadows = true});
        renderer.drawLight({.type = lighting2d::Light2D::Type::Spot, .position = {112.0F, 112.0F}, .radius = 72.0F, .color = math::Color::fromHex(0xFF6FA8FFU), .rotation = -2.4F, .innerConeAngle = 0.15F, .outerConeAngle = 0.3F});
    });
    // clang-format on
}

// A directional light whose shadows blur over a wide window, a lamp behind a wall, a narrow spot light that casts a shadow and one that mixes its color in, over occluders that leave lit, half-lit and dark pixels.
TEST_P(GpuRenderer2DTest, DrawsSoftShadowsAndNarrowSpotLights) {
    // clang-format off
    expectScene("lighting-soft", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        using lighting2d::Light2D;
        renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{0.12F, 0.14F, 0.2F, 1.0F}, .clear = math::Color::black()});
        renderer.drawRect({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}, math::Color::fromHex(0xFFC8C0B0U));
        for (const math::Vec2 corner : {math::Vec2{24.0F, 28.0F}, math::Vec2{76.0F, 20.0F}, math::Vec2{48.0F, 76.0F}, math::Vec2{100.0F, 92.0F}}) {
            renderer.drawOccluder({.points = {corner, corner + math::Vec2{12.0F, 0.0F}, corner + math::Vec2{12.0F, 12.0F}, corner + math::Vec2{0.0F, 12.0F}}});
        }

        renderer.drawLight({.type = Light2D::Type::Directional, .color = math::Color::fromHex(0xFFFFE6C0U), .intensity = 0.5F, .rotation = 0.7F, .castsShadows = true, .shadowFilter = Light2D::ShadowFilter::Pcf13, .shadowSmoothness = 1.0F});
        renderer.drawLight({.position = {64.0F, 56.0F}, .radius = 60.0F, .color = math::Color::fromHex(0xFFFFA860U), .castsShadows = true, .shadowFilter = Light2D::ShadowFilter::Pcf5});
        renderer.drawLight({.type = Light2D::Type::Spot, .position = {4.0F, 120.0F}, .radius = 130.0F, .color = math::Color::fromHex(0xFF60C8FFU), .intensity = 1.5F, .rotation = -0.5F, .innerConeAngle = 0.08F, .outerConeAngle = 0.16F, .castsShadows = true, .shadowFilter = Light2D::ShadowFilter::Pcf5});
        renderer.drawLight({.type = Light2D::Type::Spot, .position = {120.0F, 4.0F}, .radius = 100.0F, .color = math::Color::fromHex(0xFFFF60C0U), .rotation = 2.2F, .innerConeAngle = 0.1F, .outerConeAngle = 0.3F, .blend = Light2D::Blend::Mix});
    });
    // clang-format on
}

// A lit canvas and an unlit one through each set of steps that the composite and the filters compile apart: bloom over a high range with its tones, a blur, a lookup texture, the split of the colors with a draw that bends the image, and all of them in one chain.
TEST_P(GpuRenderer2DTest, DrawsEveryStepOfPostProcessing) {
    using graphics2d::PostProcess2D;
    constexpr int kCells = 8;
    graphics::Image grades(kCells * kCells, kCells);
    for (int y = 0; y < kCells; ++y) {
        for (int x = 0; x < kCells * kCells; ++x) {
            const float red = static_cast<float>(x % kCells) / (kCells - 1);
            const float green = static_cast<float>(y) / (kCells - 1);
            const float blue = static_cast<float>(x / kCells) / (kCells - 1);
            grades.setPixel(x, y, {0.2F + 0.8F * red, green * green, 1.0F - 0.7F * blue, 1.0F});
        }
    }

    const graphics::Texture lookup = fixture->engine().getGraphics().createTexture(grades);

    struct Case {
        std::string_view name;
        PostProcess2D post;
        bool lit = false;
        bool bends = false;
        bool wide = false;
    };

    const std::array<Case, 6> cases{{
        {.name = "composite-bloom", .post = {.bloomStrength = 0.8F, .bloomThreshold = 0.5F, .bloomRadius = 14.0F}, .lit = true, .wide = true},
        {.name = "composite-blur", .post = {.contrast = 1.2F, .blur = 9.0F}},
        {.name = "composite-lookup", .post = {.colorLut = lookup, .colorLutStrength = 0.8F}, .lit = true},
        {.name = "composite-split", .post = {.distortion = 18.0F, .chromaticAberration = 6.0F}, .lit = true, .bends = true},
        {.name = "composite-bend", .post = {.saturation = 0.5F, .distortion = 18.0F}, .bends = true},
        {.name = "composite-chain", .post = {.vignetteStrength = 0.5F, .distortion = 18.0F, .chromaticAberration = 4.0F, .blur = 3.0F, .bloomStrength = 0.6F, .bloomThreshold = 0.4F, .colorLut = lookup, .colorLutStrength = 0.6F}, .lit = true, .bends = true},
    }};

    for (const Case& shown : cases) {
        SCOPED_TRACE(shown.name);
        // clang-format off
        expectScene(shown.name, [&shown](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            graphics2d::Renderer2D::CanvasOptions options{.postProcess = shown.post, .clear = math::Color::fromHex(0xFF1B2A41U)};
            if (shown.lit) {
                options.ambientLight = math::Color{0.4F, 0.4F, 0.5F, 1.0F};
            }

            if (shown.wide) {
                options.highDynamicRange = true;
                options.toneMapping = graphics2d::Renderer2D::ToneMapping::Agx;
                options.exposure = 1.3F;
            }

            renderer.beginTarget(into, topLeft(), options);
            renderer.drawRect({0.0F, 88.0F, 128.0F, 40.0F}, math::Color::fromHex(0xFF3FA45BU));
            renderer.drawCircle({40.0F, 48.0F}, 26.0F, math::Color::fromHex(0xFFF5D547U));
            renderer.drawRect({78.0F, 30.0F, 30.0F, 70.0F}, math::Color::fromHex(0xFFE4572EU));
            if (shown.bends) {
                renderer.drawCircle({64.0F, 72.0F}, 20.0F, math::Color::white(), {.distortion = 1.0F});
            }

            if (shown.lit) {
                renderer.drawLight({.position = {48.0F, 48.0F}, .radius = 70.0F, .color = math::Color::fromHex(0xFFFFE2A8U), .intensity = 1.6F});
            }
        }, shown.bends ? kBentTolerance : kTolerance);
        // clang-format on
    }
}

// A lit canvas whose draws take the lights alike while some of them shine by themselves: an unshaded shape, one that lets the lit floor through, a sign with an emission of its own, an additive glow and a multiplying shade over both.
TEST_P(GpuRenderer2DTest, DrawsShiningShapesOverALitFloor) {
    // clang-format off
    expectScene("lighting-emission", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        using Mode = graphics::BlendMode::Type;
        renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{0.2F, 0.2F, 0.3F, 1.0F}, .clear = math::Color::fromHex(0xFF406080U)});
        renderer.drawRect({8.0F, 8.0F, 112.0F, 112.0F}, math::Color::fromHex(0xFFC8C0B0U));
        renderer.drawCircle({36.0F, 36.0F}, 18.0F, math::Color::fromHex(0xFFF5D547U), {.layer = 1, .unshaded = true});
        renderer.drawCircle({92.0F, 36.0F}, 18.0F, math::Color::fromHex(0x80E4572EU), {.layer = 1, .unshaded = true});
        renderer.drawRect({20.0F, 72.0F, 40.0F, 24.0F}, math::Color::fromHex(0xFF3A86FFU), {.layer = 1, .emission = 0.7F});
        renderer.drawCircle({92.0F, 88.0F}, 20.0F, math::Color::fromHex(0x8060FFC0U), {.layer = 2, .blend = Mode::Additive, .emission = 0.5F});
        renderer.drawRect({28.0F, 28.0F, 72.0F, 72.0F}, math::Color::fromHex(0xFFB0A0D0U), {.layer = 3, .blend = Mode::Multiply});
        renderer.drawLight({.position = {64.0F, 64.0F}, .radius = 80.0F, .color = math::Color::fromHex(0xFFFFE2A8U), .intensity = 1.3F});
    });
    // clang-format on
}

// Particles of an emitter with a fixed seed, after a second of simulation, drawn additively.
TEST_P(GpuRenderer2DTest, DrawsParticles) {
    const graphics::Texture dot = fixture->engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    particles2d::ParticleEmitter2D emitter({.texture = dot, .rate = 60.0F, .maxParticles = 64, .lifetime = {1.5F, 1.5F}, .speed = {40.0F, 60.0F}, .direction = -std::numbers::pi_v<float> / 2.0F, .spread = 0.8F, .gravity = {0.0F, 30.0F}, .startSize = {6.0F, 6.0F}, .endSize = {2.0F, 2.0F}, .colors = {math::Color::fromHex(0xFFFFD166U), math::Color::fromHex(0x80EF476FU)}, .order = {.blend = graphics::BlendMode::Type::Additive}}, 7);
    emitter.position = {64.0F, 112.0F};
    for (int step = 0; step < 60; ++step) {
        emitter.update(1.0F / 60.0F);
    }

    // clang-format off
    expectScene("particles", [&emitter](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF0B0F1AU)});
        emitter.draw(renderer);
    });
    // clang-format on
}

// An emitter that simulates on the GPU draws the same particles as one that simulates on the CPU, when nothing about its particles is random, and its count arrives from the GPU.
TEST_P(GpuRenderer2DTest, SimulatesParticlesOnTheGpuAsTheCpuDoes) {
    particles2d::Particles2DPlugin& plugin = fixture->engine().getService<particles2d::Particles2DPlugin>();
    if (!plugin.getGpuSimulation()->isAvailable()) {
        GTEST_SKIP() << "The device runs no compute programs with indirect arguments, so its emitters simulate on the CPU.";
    }

    ASSERT_TRUE(fixture->frameUntil([&plugin] { return plugin.getGpuSimulation()->getPrograms().isReady(); }, std::chrono::seconds(60))) << "The programs of the simulation never compiled.";

    const graphics::Texture dot = fixture->engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    const particles2d::EmitterConfig2D config{.texture = dot, .rate = 0.0F, .maxParticles = 64, .lifetime = {2.0F, 2.0F}, .speed = {30.0F, 30.0F}, .direction = 0.0F, .spread = 0.0F, .gravity = {0.0F, 20.0F}, .startSize = {6.0F, 6.0F}, .endSize = {2.0F, 2.0F}, .colors = {math::Color::fromHex(0xFFFFD166U), math::Color::fromHex(0xFFEF476FU)}};
    particles2d::EmitterConfig2D onGpu = config;
    onGpu.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D cpu(config, 7);
    particles2d::ParticleEmitter2D gpu(onGpu, 7, plugin.getGpuSimulation());
    cpu.position = {16.0F, 64.0F};
    gpu.position = {80.0F, 64.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&cpu, &gpu}) {
        emitter->burst(12);
        for (int step = 0; step < 30; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    // A mirrored pair flies to the other side with everything that a mirror swaps, and its picture has a dark side.
    graphics::Image sides(4, 4, math::Color::white());
    for (int y = 0; y < 4; ++y) {
        sides.setPixel(0, y, math::Color::black());
        sides.setPixel(1, y, math::Color::black());
    }

    particles2d::EmitterConfig2D swapped{.texture = fixture->engine().getGraphics().createTexture(sides, {.filter = graphics::Texture::Filter::Nearest}), .rate = 0.0F, .maxParticles = 8, .lifetime = {2.0F, 2.0F}, .speed = {40.0F, 40.0F}, .direction = 0.3F, .spread = 0.0F, .gravity = {20.0F, 10.0F}, .tangentialAcceleration = {20.0F, 20.0F}, .startSize = {24.0F, 24.0F}, .endSize = {24.0F, 24.0F}, .rotation = {0.4F, 0.4F}, .spin = {1.0F, 1.0F}, .localSpace = true};
    particles2d::ParticleEmitter2D mirroredCpu(swapped, 7);
    swapped.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D mirroredGpu(swapped, 7, plugin.getGpuSimulation());
    mirroredCpu.position = {48.0F, 24.0F};
    mirroredGpu.position = {112.0F, 24.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&mirroredCpu, &mirroredGpu}) {
        emitter->mirrored = true;
        emitter->rotation = 0.2F;
        emitter->burst(1);
        for (int step = 0; step < 30; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    // A pair that comes back on the other side of its bounds starts its trail again there, so no ribbon runs across them.
    particles2d::EmitterConfig2D wrapping{.texture = dot, .rate = 0.0F, .maxParticles = 8, .lifetime = {2.0F, 2.0F}, .speed = {75.0F, 75.0F}, .direction = 0.0F, .spread = 0.0F, .bounds = math::Rect2D{-24.0F, -12.0F, 48.0F, 24.0F}, .boundsMode = particles2d::EmitterConfig2D::BoundsMode::Wrap, .startSize = {6.0F, 6.0F}, .endSize = {6.0F, 6.0F}, .trail = {.length = 8, .lifetime = 0.25F, .widthStart = 12.0F, .widthEnd = 12.0F}};
    particles2d::ParticleEmitter2D wrappingCpu(wrapping, 7);
    wrapping.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D wrappingGpu(wrapping, 7, plugin.getGpuSimulation());
    wrappingCpu.position = {32.0F, 104.0F};
    wrappingGpu.position = {96.0F, 104.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&wrappingCpu, &wrappingGpu}) {
        emitter->burst(1);
        for (int step = 0; step < 30; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    // A pair that ran for a month still takes its push from the noise of that moment, which depends on the clock alone at so low a frequency.
    particles2d::EmitterConfig2D stirred{.texture = dot, .rate = 0.0F, .maxParticles = 8, .lifetime = {2.0F, 2.0F}, .speed = {0.0F, 0.0F}, .turbulence = {.strength = 400.0F, .frequency = 1.0e-6F}, .startSize = {6.0F, 6.0F}, .endSize = {6.0F, 6.0F}};
    particles2d::ParticleEmitter2D stirredCpu(stirred, 7);
    stirred.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D stirredGpu(stirred, 7, plugin.getGpuSimulation());
    stirredCpu.position = {32.0F, 44.0F};
    stirredGpu.position = {96.0F, 44.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&stirredCpu, &stirredGpu}) {
        emitter->update(2600000.0F);
        emitter->burst(1);
        for (int step = 0; step < 30; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    // A pair on a tilted plane leaves a spark of the same plane where its particle dies.
    const auto spark = std::make_shared<particles2d::EmitterConfig2D>(particles2d::EmitterConfig2D{.texture = dot, .rate = 0.0F, .maxParticles = 8, .lifetime = {2.0F, 2.0F}, .speed = {0.0F, 0.0F}, .startSize = {8.0F, 8.0F}, .endSize = {8.0F, 8.0F}, .tilt = 1.0F});
    particles2d::EmitterConfig2D tilted{.texture = dot, .rate = 0.0F, .maxParticles = 8, .lifetime = {0.25F, 0.25F}, .speed = {120.0F, 120.0F}, .direction = std::numbers::pi_v<float> / 2.0F, .spread = 0.0F, .tilt = 1.0F, .subEmitters = {{.config = spark, .trigger = particles2d::EmitterConfig2D::SubEmitter::Trigger::Death}}};
    particles2d::ParticleEmitter2D tiltedCpu(tilted, 7);
    tilted.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D tiltedGpu(tilted, 7, plugin.getGpuSimulation());
    tiltedCpu.position = {8.0F, 64.0F};
    tiltedGpu.position = {72.0F, 64.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&tiltedCpu, &tiltedGpu}) {
        emitter->burst(1);
        for (int step = 0; step < 30; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    // A particle that the bounds end in the update that it was born in leaves its spark where it was born.
    const auto birth = std::make_shared<particles2d::EmitterConfig2D>(particles2d::EmitterConfig2D{.texture = dot, .rate = 0.0F, .maxParticles = 8, .lifetime = {2.0F, 2.0F}, .speed = {0.0F, 0.0F}, .startSize = {6.0F, 6.0F}, .endSize = {6.0F, 6.0F}});
    particles2d::EmitterConfig2D brief{.texture = dot, .rate = 8.0F, .maxParticles = 8, .lifetime = {1.0F, 1.0F}, .speed = {120.0F, 120.0F}, .direction = 0.0F, .spread = 0.0F, .bounds = math::Rect2D{-4.0F, -4.0F, 8.0F, 8.0F}, .subEmitters = {{.config = birth, .trigger = particles2d::EmitterConfig2D::SubEmitter::Trigger::Birth}}};
    particles2d::ParticleEmitter2D briefCpu(brief, 7);
    brief.simulation = particles2d::EmitterConfig2D::Simulation::Gpu;
    particles2d::ParticleEmitter2D briefGpu(brief, 7, plugin.getGpuSimulation());
    briefCpu.position = {4.0F, 5.0F};
    briefGpu.position = {68.0F, 5.0F};
    for (particles2d::ParticleEmitter2D* emitter : {&briefCpu, &briefGpu}) {
        emitter->update(0.0F);
        emitter->position.x += 16.0F;
        emitter->update(0.25F);
        emitter->emitting = false;
        for (int step = 0; step < 6; ++step) {
            emitter->update(1.0F / 60.0F);
        }
    }

    std::optional<graphics::Image> image;
    // clang-format off
    readScene("gpu-particles", [&cpu, &gpu, &mirroredCpu, &mirroredGpu, &wrappingCpu, &wrappingGpu, &stirredCpu, &stirredGpu, &tiltedCpu, &tiltedGpu, &briefCpu, &briefGpu](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF0B0F1AU)});
        cpu.draw(renderer);
        gpu.draw(renderer);
        mirroredCpu.draw(renderer);
        mirroredGpu.draw(renderer);
        wrappingCpu.draw(renderer);
        wrappingGpu.draw(renderer);
        stirredCpu.draw(renderer);
        stirredGpu.draw(renderer);
        tiltedCpu.draw(renderer);
        tiltedGpu.draw(renderer);
        briefCpu.draw(renderer);
        briefGpu.draw(renderer);
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    // The right half of the target shows what the left half shows.
    int different = 0;
    for (int y = 0; y < kSize; ++y) {
        for (int x = 0; x < kSize / 2; ++x) {
            const math::Color left = image->getPixel(x, y);
            const math::Color right = image->getPixel(x + kSize / 2, y);
            const float channel = std::max({std::abs(left.r - right.r), std::abs(left.g - right.g), std::abs(left.b - right.b)});
            different += channel * 255.0F > static_cast<float>(kTolerance.channel) ? 1 : 0;
        }
    }

    EXPECT_LE(different, kTolerance.allowedPixels);
    EXPECT_TRUE(fixture->frameUntil([&gpu] { return gpu.getCount() == 12; })) << "The GPU counted " << gpu.getCount() << " particles.";
}

// Post-processing of a target canvas: saturation, tint, vignette and contrast over shapes of every color.
TEST_P(GpuRenderer2DTest, PostProcessesCanvases) {
    // clang-format off
    expectScene("post-process", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.postProcess = graphics2d::PostProcess2D{.tint = math::Color::fromHex(0xFFFFF0D8U), .saturation = 0.6F, .contrast = 1.2F, .vignetteStrength = 0.6F}, .clear = math::Color::fromHex(0xFF3A86FFU)});

        for (int index = 0; index < 4; ++index) {
            const float x = 16.0F + static_cast<float>(index) * 28.0F;
            renderer.drawCircle({x + 10.0F, 64.0F}, 12.0F, math::Color::fromHsv(math::Math::kTau * static_cast<float>(index) / 4.0F, 0.8F, 1.0F));
        }
    });
    // clang-format on
}

// A render target that a first canvas fills and a second canvas draws as a sprite, turned and scaled, the way the engine composes its offscreen images.
TEST_P(GpuRenderer2DTest, ComposesRenderTargets) {
    const graphics::RenderTarget inner = fixture->engine().getGraphics().createRenderTarget(32, 32, {.filter = graphics::Texture::Filter::Linear});
    // clang-format off
    expectScene("render-targets", [&inner](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(inner, topLeft(), {.clear = math::Color::fromHex(0xFF2EC4B6U)});
        renderer.drawCircle({16.0F, 16.0F}, 10.0F, math::Color::fromHex(0xFFFF9F1CU));
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());

        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF011627U)});
        renderer.draw({.texture = inner.getTexture(), .position = {36.0F, 36.0F}, .size = {48.0F, 48.0F}});
        renderer.draw({.texture = inner.getTexture(), .position = {92.0F, 92.0F}, .size = {48.0F, 48.0F}, .rotation = std::numbers::pi_v<float> / 4.0F});
    });
    // clang-format on
}

// A canvas into a render target of several samples, memoryless or not, draws into its samples, which resolve into its texture, so the edges of a turned sprite mix the sprite with what lies behind it, while a target of one sample keeps those edges hard. The second color of a target of two takes nothing that the canvas draws.
TEST_P(GpuRenderer2DTest, DrawsCanvasesIntoTheSamplesOfARenderTarget) {
    graphics::Device& device = fixture->engine().getGraphics();
    const std::uint8_t counts = device.getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba8).sampleCounts;
    if (counts < 2) {
        GTEST_SKIP() << "The device draws into no render target of several samples.";
    }

    const int samples = static_cast<int>(std::bit_floor(counts));
    const graphics::Texture& white = device.getWhiteTexture();
    const graphics::RenderTarget single = device.createRenderTarget(32, 32);
    const graphics::RenderTarget kept = device.createRenderTarget(32, 32, {}, {.colorFormats = {gpu::Device::PixelFormat::Rgba8, gpu::Device::PixelFormat::Rgba8}, .sampleCount = samples});
    const graphics::RenderTarget memoryless = device.createRenderTarget(32, 32, {}, {.sampleCount = samples, .memoryless = true});
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("samples", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        for (const graphics::RenderTarget& layer : {single, kept, memoryless}) {
            renderer.beginTarget(layer, topLeft(), {.clear = math::Color::black()});
            renderer.draw({.texture = white, .position = {16.0F, 16.0F}, .size = {20.0F, 20.0F}, .rotation = 0.4F});
        }

        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        const std::array<graphics::RenderTarget, 3> drawn{single, kept, memoryless};
        for (std::size_t index = 0; index < drawn.size(); ++index) {
            renderer.draw({.texture = drawn[index].getTexture(), .position = {static_cast<float>(index) * 40.0F + 16.0F, 16.0F}, .size = {32.0F, 32.0F}});
        }
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    std::array<int, 3> mixed{};
    for (std::size_t index = 0; index < mixed.size(); ++index) {
        for (int y = 0; y < 32; ++y) {
            for (int x = 0; x < 32; ++x) {
                const float red = image->getPixel((static_cast<int>(index) * 40) + x, y).r;
                mixed[index] += red > 0.1F && red < 0.9F ? 1 : 0;
            }
        }
    }

    EXPECT_EQ(mixed[0], 0) << "A target of one sample mixed the edges of a sprite.";
    EXPECT_GT(mixed[1], 8) << "The samples of a target did not resolve into its texture.";
    EXPECT_GT(mixed[2], 8) << "The samples of a memoryless target did not resolve into its texture.";
}

// Groups whose blends mix with what lies below, which read a copy of what their canvas drew before them, over stripes of four colors.
TEST_P(GpuRenderer2DTest, BlendsGroupsWithWhatLiesBelow) {
    // clang-format off
    expectScene("blend-groups", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFFF1FAEEU, 0xFF457B9DU, 0xFFFFB703U};
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({static_cast<float>(index) * 32.0F, 0.0F, 32.0F, static_cast<float>(kSize)}, math::Color::fromHex(stripes[index]));
        }

        const std::array<std::pair<graphics::BlendMode::Type, float>, 3> groups{{{graphics::BlendMode::Type::Overlay, 32.0F}, {graphics::BlendMode::Type::Difference, 64.0F}, {graphics::BlendMode::Type::ColorBurn, 96.0F}}};
        for (const auto& [blend, y] : groups) {
            renderer.beginGroup({.opacity = 0.9F, .order = {.blend = blend}});
            renderer.drawCircle({48.0F, y}, 22.0F, math::Color::fromHex(0xFF2A9D8FU));
            renderer.drawCircle({80.0F, y}, 22.0F, math::Color::fromHex(0xFFE9C46AU));
            renderer.endGroup();
        }
    });
    // clang-format on
}

// A card over stripes whose content fades out to transparent toward the edges where it continues, through every program: shapes, meshes, sprites, text and the image of a group, with a row that fades across inside the fade of the card. The stripes show through the fade, and nothing darkens it.
TEST_P(GpuRenderer2DTest, FadesDrawsTowardTheEdgesOfTheirFades) {
    const graphics::Texture& white = fixture->engine().getGraphics().getWhiteTexture();
    // clang-format off
    expectScene("fades", [&white](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFFF1FAEEU, 0xFF457B9DU, 0xFFFFB703U};
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({static_cast<float>(index) * 32.0F, 0.0F, 32.0F, static_cast<float>(kSize)}, math::Color::fromHex(stripes[index]));
        }

        const math::Rect2D area{16.0F, 8.0F, 96.0F, 112.0F};
        renderer.pushClip(area);
        renderer.pushFade(area, {.length = 28.0F, .top = 1.0F, .bottom = 0.75F});

        for (int row = 0; row < 7; ++row) {
            const float y = 4.0F + static_cast<float>(row) * 18.0F;
            renderer.drawShape({.bounds = {20.0F, y, 88.0F, 14.0F}, .radii = {6.0F, 6.0F, 6.0F, 6.0F}, .color = math::Color::fromHex(0xFF2A9D8FU), .borderWidth = 2.0F, .borderColor = math::Color::fromHex(0xFF0B3D3AU)});
            renderer.draw({.texture = white, .position = {30.0F, y + 7.0F}, .size = {8.0F, 8.0F}, .color = math::Color::fromHex(0xFFE9C46AU)});
            renderer.drawText(*engine.getService<text::FontLibrary>().getDefaultFont(), "Row", {44.0F, y + 1.0F}, {.size = 12.0F, .color = math::Color::white()});
        }

        renderer.pushFade({16.0F, 58.0F, 96.0F, 20.0F}, {.length = 20.0F, .left = 1.0F, .right = 1.0F});
        renderer.beginGroup({.opacity = 0.8F});

        for (int column = 0; column < 6; ++column) {
            renderer.drawCircle({24.0F + static_cast<float>(column) * 16.0F, 68.0F}, 7.0F, math::Color::fromHex(0xFFF4A261U));
        }

        renderer.endGroup();
        renderer.drawLine({16.0F, 76.0F}, {112.0F, 76.0F}, 2.0F, math::Color::fromHex(0xFF264653U));
        renderer.popFade();
        renderer.popFade();
        renderer.popClip();
    });
    // clang-format on
}

// Draws outside every fade take programs without the steps that few draws need, and draw the same pixels as inside a fade that covers them whole, where the programs with every step draw them.
TEST_P(GpuRenderer2DTest, DrawsTheSamePixelsOutsideAFadeAsInsideOneThatCoversThem) {
    graphics::Image sheet(16, 16, math::Color::white());
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            sheet.setPixel(x, y, (x / 2 + y / 2) % 2 == 0 ? math::Color{1.0F, 0.42F, static_cast<float>(x) / 16.0F, 1.0F} : math::Color{0.3F, static_cast<float>(y) / 16.0F, 0.77F, 0.6F});
        }
    }

    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(std::move(sheet), {.filter = graphics::Texture::Filter::Linear});
    std::array<std::optional<graphics::Image>, 2> images;
    for (std::size_t index = 0; index < images.size(); ++index) {
        // clang-format off
        readScene("fast draws", [&texture, faded = index == 1](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
            if (faded) {
                renderer.pushFade({-512.0F, -512.0F, 1152.0F, 1152.0F}, {.length = 1.0F, .left = 1.0F, .top = 1.0F, .right = 1.0F, .bottom = 1.0F});
            }

            renderer.drawRect({4.0F, 4.0F, 28.0F, 20.0F}, math::Color::fromHex(0xB0E8A33DU));
            renderer.draw({.texture = texture, .source = {4.0F, 4.0F, 8.0F, 8.0F}, .position = {52.0F, 16.0F}, .size = {27.0F, 23.0F}, .rotation = 0.4F, .flash = {1.0F, 1.0F, 1.0F, 0.4F}});
            renderer.draw({.texture = texture, .position = {88.0F, 16.0F}, .size = {9.0F, 7.0F}, .color = math::Color::fromHex(0xC080C0FFU), .flip = {.horizontal = true, .diagonal = true}});
            renderer.draw({.texture = texture, .position = {112.0F, 16.0F}, .size = {24.0F, 24.0F}, .order = {.blend = graphics::BlendMode::Type::Multiply}});
            renderer.drawShape({.bounds = {4.0F, 32.0F, 56.0F, 36.0F}, .radii = {2.0F, 6.0F, 12.0F, 0.0F}, .rotation = 0.1F, .color = math::Color::fromHex(0xC02A9D8FU), .borderWidth = 3.0F, .borderColor = math::Color::fromHex(0xA0F1FAEEU)});
            renderer.drawCircle({82.0F, 48.0F}, 15.0F, math::Color::fromHex(0xFF4FA3E0U));
            renderer.drawRing({112.0F, 48.0F}, 13.0F, 4.0F, math::Color::fromHex(0xFFF2F2F2U));
            renderer.drawArc({20.0F, 88.0F}, 14.0F, 5.0F, 0.3F, 4.0F, math::Color::fromHex(0xFFD9534FU));
            renderer.drawEllipse({56.0F, 88.0F}, {18.0F, 9.0F}, math::Color::fromHex(0xFFB07CC6U));
            renderer.drawPolygon(std::array<math::Vec2, 3>{{{84.0F, 74.0F}, {104.0F, 102.0F}, {78.0F, 98.0F}}}, math::Color::fromHex(0xCCF5D547U));
            if (faded) {
                renderer.popFade();
            }
        }, images[index]);
        // clang-format on
        ASSERT_TRUE(images[index].has_value());
    }

    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// The light of a wide light without shadows comes from a map of half the size, and lights every pixel as the map of the whole size does, which a second light too small for the half size brings, here one without any light of its own.
TEST_P(GpuRenderer2DTest, LightsTheSameFromAMapOfHalfTheSize) {
    std::array<std::optional<graphics::Image>, 2> images;
    for (std::size_t index = 0; index < images.size(); ++index) {
        // clang-format off
        readScene("soft light", [whole = index == 1](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{0.15F, 0.15F, 0.2F, 1.0F}, .postProcess = graphics2d::PostProcess2D{.vignetteStrength = 0.4F}, .clear = math::Color::black()});
            renderer.drawRect({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}, math::Color::fromHex(0xFFC8C0B0U));
            renderer.drawLight({.position = {40.0F, 48.0F}, .radius = 140.0F, .color = math::Color::fromHex(0xFFFFE2A8U)});
            if (whole) {
                renderer.drawLight({.position = {40.0F, 48.0F}, .radius = 8.0F, .intensity = 0.0F});
            }
        }, images[index]);
        // clang-format on
        ASSERT_TRUE(images[index].has_value());
    }

    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// A composite that nothing grades takes a program without the grading, and gives the same pixels as the program with it, which the smallest step of the saturation from 1 brings.
TEST_P(GpuRenderer2DTest, CompositesTheSameWithoutGrading) {
    std::array<std::optional<graphics::Image>, 2> images;
    for (std::size_t index = 0; index < images.size(); ++index) {
        const float saturation = index == 0 ? 1.0F : std::nextafter(1.0F, 2.0F);
        // clang-format off
        readScene("plain composite", [saturation](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{0.9F, 0.7F, 1.2F, 1.0F}, .postProcess = graphics2d::PostProcess2D{.tint = math::Color::fromHex(0xFFFFF0D8U), .saturation = saturation, .vignetteStrength = 0.6F, .fade = {0.1F, 0.2F, 0.3F, 0.25F}}, .clear = math::Color{0.2F, 0.1F, 0.0F, 0.5F}});
            renderer.drawCircle({64.0F, 64.0F}, 50.0F, math::Color::fromHex(0xD03A86FFU));
            renderer.drawRect({0.0F, 90.0F, 128.0F, 38.0F}, math::Color::fromHex(0xFFF5D547U));
        }, images[index]);
        // clang-format on
        ASSERT_TRUE(images[index].has_value());
    }

    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// Each curve of the tones has a program of its own for the pass after bloom, which draws the pixels of the program that picks the curve while it runs. A bloom that nothing is bright enough for adds nothing.
TEST_P(GpuRenderer2DTest, MapsTheTonesTheSameAfterABloomAsInOnePass) {
    using ToneMapping = graphics2d::Renderer2D::ToneMapping;
    if (!fixture->engine().getService<graphics2d::Renderer2D>().isHdrLighting()) {
        GTEST_SKIP() << "This device draws no canvas in half floats.";
    }

    for (const auto& [name, curve] : core::EnumNames<ToneMapping>::kNames) {
        SCOPED_TRACE(name);
        std::array<std::optional<graphics::Image>, 2> images;
        for (std::size_t index = 0; index < images.size(); ++index) {
            const float strength = index == 0 ? 0.0F : 1.0F;
            // clang-format off
            readScene(name, [strength, curve](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
                renderer.beginTarget(into, topLeft(), {.ambientLight = math::Color{1.0F, 0.9F, 0.8F, 1.0F}, .postProcess = graphics2d::PostProcess2D{.contrast = 1.1F, .bloomStrength = strength, .bloomThreshold = 1000.0F, .bloomRadius = 4.0F}, .clear = math::Color::fromHex(0xFF1B2A41U), .highDynamicRange = true, .toneMapping = curve, .exposure = 1.4F, .whitePoint = 5.0F});
                for (int column = 0; column < 8; ++column) {
                    const float light = 0.25F * std::exp2(static_cast<float>(column) * 0.75F);
                    renderer.drawRect({static_cast<float>(column) * 16.0F, 8.0F, 16.0F, 50.0F}, math::Color::fromHex(0xFFE4572EU), {.emission = light});
                    renderer.drawRect({static_cast<float>(column) * 16.0F, 66.0F, 16.0F, 50.0F}, math::Color::fromHex(0xFFBFE0FFU), {.emission = light});
                }
            }, images[index]);
            // clang-format on
            ASSERT_TRUE(images[index].has_value());
        }

        EXPECT_EQ(countDifferences(*images[1], *images[0]), 0);
    }
}

// The image of a group and the content of a clip with rounded corners, which composite premultiplied colors, fade toward the edge of a fade as a plain draw does, instead of keeping their colors while their alpha drops, which would add them up toward white.
TEST_P(GpuRenderer2DTest, FadesGroupsAndRoundedClipsAsPlainDraws) {
    const math::Color grey{0.5F, 0.5F, 0.5F, 1.0F};
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("faded groups", [&grey](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.pushFade({0.0F, 0.0F, 128.0F, 128.0F}, {.length = 64.0F, .left = 1.0F});
        renderer.drawRect({0.0F, 0.0F, 128.0F, 32.0F}, grey);
        renderer.beginGroup({});
        renderer.drawRect({0.0F, 40.0F, 128.0F, 32.0F}, grey);
        renderer.endGroup();
        renderer.pushClip({-16.0F, 80.0F, 160.0F, 40.0F}, 8.0F);
        renderer.drawRect({0.0F, 80.0F, 128.0F, 40.0F}, grey);
        renderer.popClip();
        renderer.popFade();
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    for (const int x : {16, 32, 48, 96}) {
        const math::Color plain = image->getPixel(x, 16);
        const math::Color group = image->getPixel(x, 56);
        const math::Color clipped = image->getPixel(x, 100);
        EXPECT_NEAR(group.r, plain.r, 0.02F) << "The group differs from the plain draw at x " << x << ".";
        EXPECT_NEAR(clipped.r, plain.r, 0.02F) << "The rounded clip differs from the plain draw at x " << x << ".";
    }

    EXPECT_LT(image->getPixel(32, 16).r, 0.4F);
    EXPECT_NEAR(image->getPixel(96, 16).r, 0.5F, 0.02F);
}

// A material that reads a mipmapped texture at points that jump from one pixel to the next reads the full texture, at the level of the footprint of the pixel, instead of the smallest level that the jumps would pick, which smears a glow or a beam into a blur.
TEST_P(GpuRenderer2DTest, ReadsTexturesAtThePixelFootprintWherePointsJump) {
    graphics::Image checker(64, 64, math::Color::white());
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            checker.setPixel(x, y, (x + y) % 2 == 0 ? math::Color::fromHex(0xFFFF0000U) : math::Color::fromHex(0xFF0000FFU));
        }
    }

    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(checker, {.filter = graphics::Texture::Filter::Linear, .mipmaps = true});
    const graphics2d::Material2D material(graphics::Shader::parse(core::EmbeddedFiles::getScatteredSamplingShader()));

    // Every texel of the draw reads a texel at an even column and row, which is red, so a smaller level of the checker would show purple.
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("scattered sampling", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.draw({.texture = texture, .position = {64.0F, 64.0F}, .size = {64.0F, 64.0F}, .order = {.material = material}});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());
    int red = 0;
    for (int y = 34; y < 94; ++y) {
        for (int x = 34; x < 94; ++x) {
            const math::Color pixel = image->getPixel(x, y);
            red += pixel.r > 0.9F && pixel.b < 0.1F ? 1 : 0;
        }
    }

    EXPECT_GE(red, 60 * 60 * 98 / 100);
}

// Glass over stripes and circles: a plain blur, frosted glass with a tint, a rim and a refraction, a turned rounded rectangle and an ellipse, each reading what the canvas drew before it, so the later glass shows the earlier one blurred.
TEST_P(GpuRenderer2DTest, DrawsGlassOverWhatLiesBehindIt) {
    // clang-format off
    expectScene("glass", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFFF1FAEEU, 0xFF457B9DU, 0xFFFFB703U};
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({static_cast<float>(index) * 32.0F, 0.0F, 16.0F, static_cast<float>(kSize)}, math::Color::fromHex(stripes[index]));
        }
        renderer.drawCircle({40.0F, 40.0F}, 18.0F, math::Color::fromHex(0xFF2A9D8FU));
        renderer.drawCircle({96.0F, 92.0F}, 22.0F, math::Color::fromHex(0xFFE9C46AU));
        renderer.drawGlass({.bounds = {8.0F, 8.0F, 52.0F, 36.0F}, .radii = {8.0F, 8.0F, 8.0F, 8.0F}}, {.blur = 6.0F});
        renderer.drawGlass({.bounds = {68.0F, 8.0F, 52.0F, 52.0F}, .radii = {14.0F, 14.0F, 14.0F, 14.0F}, .borderWidth = 1.0F, .borderColor = math::Color(1.0F, 1.0F, 1.0F, 0.5F)}, {.blur = 10.0F, .saturation = 1.6F, .tint = math::Color(1.0F, 1.0F, 1.0F, 0.25F), .rim = 0.7F, .refraction = 6.0F});
        renderer.drawGlass({.bounds = {14.0F, 70.0F, 56.0F, 34.0F}, .radii = {10.0F, 10.0F, 10.0F, 10.0F}, .rotation = 0.35F}, {.blur = 16.0F, .brightness = 0.8F, .refraction = 4.0F});
        renderer.drawGlass({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {74.0F, 72.0F, 44.0F, 40.0F}}, {.blur = 3.0F, .rim = 0.4F});
    });
    // clang-format on
}

// A glass whose colors hold their alpha already looks as the same glass of straight colors does, as a shape and as a polygon, over a target that is transparent between half transparent stripes.
TEST_P(GpuRenderer2DTest, DrawsAPremultipliedGlassAsTheStraightOne) {
    const auto star = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 5, .innerRadius = 0.5F, .rounding = 0.2F, .innerRounding = 0.3F}));
    const graphics2d::Glass2D look{.blur = 3.0F, .tint = math::Color(0.2F, 0.4F, 1.0F, 0.3F), .rim = 0.5F, .rimWidth = 4.0F};
    // clang-format off
    const auto drawGlasses = [&star, &look](bool premultiplied) {
        return [&star, &look, premultiplied](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            const math::Color straightFill(1.0F, 0.7F, 0.4F, 0.6F);
            const math::Color straightBorder(1.0F, 1.0F, 1.0F, 0.5F);
            const math::Color fill = premultiplied ? straightFill.getPremultiplied() : straightFill;
            const math::Color border = premultiplied ? straightBorder.getPremultiplied() : straightBorder;
            const graphics2d::DrawOrder2D order{.blend = premultiplied ? graphics::BlendMode::Type::Premultiplied : graphics::BlendMode::Type::Alpha};

            renderer.beginTarget(into, topLeft(), {.clear = math::Color::transparent()});
            for (int stripe = 0; stripe < 4; ++stripe) {
                renderer.drawRect({static_cast<float>(stripe) * 32.0F, 0.0F, 16.0F, static_cast<float>(kSize)}, math::Color(0.9F, 0.2F, 0.3F, 0.5F));
            }
            renderer.drawGlass({.bounds = {6.0F, 6.0F, 116.0F, 46.0F}, .radii = {12.0F, 12.0F, 12.0F, 12.0F}, .color = fill, .borderWidth = 3.0F, .borderColor = border}, look, order);
            renderer.drawGlass({.bounds = {32.0F, 58.0F, 64.0F, 64.0F}, .polygon = star, .color = fill, .borderWidth = 3.0F, .borderColor = border}, look, order);
        };
    };
    // clang-format on
    std::optional<graphics::Image> straight;
    std::optional<graphics::Image> premultiplied;
    readScene("straight glass", drawGlasses(false), straight);
    readScene("premultiplied glass", drawGlasses(true), premultiplied);
    ASSERT_TRUE(straight.has_value() && premultiplied.has_value());
    EXPECT_NEAR(straight->getPixel(24, 30).a, 0.6F * 0.3F, 0.01F) << "The glass between the stripes holds the alpha of its tint under the one of its fill.";

    // The read turns the colors into straight ones, which says little where a pixel is nearly transparent, so the comparison weighs them by their alpha again.
    float farthest = 0.0F;
    for (int row = 0; row < kSize; ++row) {
        for (int column = 0; column < kSize; ++column) {
            const math::Color expected = straight->getPixel(column, row).getPremultiplied();
            const math::Color seen = premultiplied->getPixel(column, row).getPremultiplied();
            farthest = std::max({farthest, std::abs(seen.r - expected.r), std::abs(seen.g - expected.g), std::abs(seen.b - expected.b), std::abs(seen.a - expected.a)});
        }
    }
    EXPECT_LT(farthest, 0.02F);
}

// A progressive blur of an edge between black and white softens it along the way down by the radius that its map gives each row, as a Gaussian blur of that radius does, and keeps the row without a radius sharp. A bounded glass reads nothing that lies past its box, so the red around the blue box never reaches it.
TEST_P(GpuRenderer2DTest, BlursProgressivelyByTheRadiusOfItsMap) {
    graphics2d::BlurMap2D map;
    map.setStops(std::array{graphics2d::BlurMap2D::Stop{0.0F, 0.0F}, graphics2d::BlurMap2D::Stop{1.0F, 24.0F}});
    std::optional<graphics::Image> edge;
    // clang-format off
    readScene("progressive-blur", [&map](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawRect({64.0F, 0.0F, 64.0F, 128.0F}, math::Color::white());
        renderer.drawGlass({.bounds = {0.0F, 0.0F, 128.0F, 128.0F}}, {.blur = 0.0F, .blurMap = map});
    }, edge);
    // clang-format on
    ASSERT_TRUE(edge.has_value());
    EXPECT_NEAR(edge->getPixel(61, 1).r, 0.0F, 0.02F);
    EXPECT_NEAR(edge->getPixel(66, 1).r, 1.0F, 0.02F);
    for (const int row : {64, 96, 112}) {
        const float deviation = map.getRadius((static_cast<float>(row) + 0.5F) / 128.0F) * graphics2d::BlurPyramid2D::kDeviation;
        for (const int column : {52, 58, 64, 70, 76}) {
            const float distance = static_cast<float>(column) + 0.5F - 64.0F;
            const float expected = 0.5F * (1.0F + std::erf(distance / (deviation * std::numbers::sqrt2_v<float>)));
            EXPECT_NEAR(edge->getPixel(column, row).r, expected, 0.06F) << "The pixel " << column << ", " << row << ".";
        }
    }

    map.edge = graphics2d::BlurMap2D::Edge::Bounded;
    std::optional<graphics::Image> bounded;
    // clang-format off
    readScene("bounded-blur", [&map](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color(1.0F, 0.0F, 0.0F, 1.0F)});
        renderer.drawRect({32.0F, 32.0F, 64.0F, 64.0F}, math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        renderer.drawGlass({.bounds = {32.0F, 32.0F, 64.0F, 64.0F}}, {.blur = 0.0F, .blurMap = map});
    }, bounded);
    // clang-format on
    ASSERT_TRUE(bounded.has_value());
    for (const math::Vec2 point : {math::Vec2{34.0F, 90.0F}, math::Vec2{64.0F, 93.0F}, math::Vec2{93.0F, 60.0F}}) {
        const math::Color inside = bounded->getPixel(static_cast<int>(point.x), static_cast<int>(point.y));
        EXPECT_NEAR(inside.r, 0.0F, 0.02F);
        EXPECT_NEAR(inside.b, 1.0F, 0.02F);
    }
    EXPECT_NEAR(bounded->getPixel(28, 90).r, 1.0F, 0.02F);
}

// Frames that draw the same glass again allocate nothing in the renderer and the device, whose passes over the region of each glass reuse their images and their passes.
TEST_P(GpuRenderer2DTest, DrawsGlassFramesWithoutAllocating) {
    // clang-format off
    fixture->engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginTarget(target, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        renderer.drawCircle({40.0F, 40.0F}, 18.0F, math::Color::fromHex(0xFF2A9D8FU));
        renderer.drawCircle({96.0F, 92.0F}, 22.0F, math::Color::fromHex(0xFFE9C46AU));
        renderer.drawGlass({.bounds = {8.0F, 8.0F, 52.0F, 36.0F}, .radii = {8.0F, 8.0F, 8.0F, 8.0F}}, {.blur = 6.0F});
        renderer.drawGlass({.bounds = {68.0F, 8.0F, 52.0F, 52.0F}, .radii = {14.0F, 14.0F, 14.0F, 14.0F}}, {.blur = 10.0F, .saturation = 1.6F, .tint = math::Color(1.0F, 1.0F, 1.0F, 0.25F), .rim = 0.7F, .refraction = 6.0F});
        renderer.drawGlass({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {74.0F, 72.0F, 44.0F, 40.0F}}, {.blur = 16.0F});
    }));
    // clang-format on
    fixture->frames(30);

    const test::AllocationTracker tracker;
    fixture->frames(60);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A material of a glass reads what lies behind it through `haylen_backdrop`, here 24 pixels to the left, which the refraction of the glass keeps ready past its edge.
TEST_P(GpuRenderer2DTest, ShadesGlassWithAMaterialThatReadsWhatLiesBehind) {
    const graphics2d::Material2D shift(graphics::Shader::parse(core::EmbeddedFiles::getBackdropShiftShader()));
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("glass material", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawRect({0.0F, 0.0F, 64.0F, static_cast<float>(kSize)}, math::Color(1.0F, 0.0F, 0.0F, 1.0F));
        renderer.drawRect({64.0F, 0.0F, 64.0F, static_cast<float>(kSize)}, math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        renderer.drawGlass({.bounds = {32.0F, 8.0F, 64.0F, 32.0F}}, {.blur = 0.0F, .refraction = 24.0F}, {.material = shift});
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    // Red behind the glass up to x 88 turns green, blue past it stays blue, and below the glass the blue half is untouched.
    const math::Color shifted = image->getPixel(70, 24);
    EXPECT_LT(shifted.r, 0.1F);
    EXPECT_GT(shifted.g, 0.9F);
    const math::Color right = image->getPixel(92, 24);
    EXPECT_GT(right.b, 0.9F);
    EXPECT_LT(right.g, 0.1F);
    const math::Color below = image->getPixel(70, 64);
    EXPECT_GT(below.b, 0.9F);
    EXPECT_LT(below.g, 0.1F);
}

// The effect of the screen of a plugin of C, a glass of its draw list whose material is its own shader, shows the pixels that the same glass of C++ shows.
TEST_P(GpuRenderer2DTest, ShadesTheGlassOfAPluginWithItsOwnShader) {
    const std::span<const std::uint8_t> package = core::EmbeddedFiles::getBackdropShiftShader();
    const HaylenObject haze = fixture->engine().findObject(core::Names::intern(TEST_HAZE_SERVICE));
    ASSERT_NE(haze.table, nullptr);
    const auto& plugin = *static_cast<const TestHazeTable*>(haze.table);
    const auto textures = fixture->engine().getClient<graphics::TexturesClient>();
    const HaylenHandle plain = textures.create(0, {.width = 4, .height = 4, .format = PixelFormat::Rgba8});
    ASSERT_EQ(plugin.record(haze.self, {package.data(), package.size()}, plain, plain, 0, nullptr), HAYLEN_RESULT_OK);

    std::optional<graphics::Image> image;
    // clang-format off
    readScene("glass material of a plugin", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawRect({0.0F, 0.0F, 64.0F, static_cast<float>(kSize)}, math::Color(1.0F, 0.0F, 0.0F, 1.0F));
        renderer.drawRect({64.0F, 0.0F, 64.0F, static_cast<float>(kSize)}, math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        EXPECT_EQ(plugin.drawHaze(haze.self, nullptr), HAYLEN_RESULT_OK);
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    // The shader turns the red of 24 pixels to the left into green, which a glass that drops it leaves blue.
    const math::Color shifted = image->getPixel(70, 24);
    EXPECT_LT(shifted.r, 0.1F);
    EXPECT_GT(shifted.g, 0.9F);
    EXPECT_GT(image->getPixel(92, 24).b, 0.9F);
    textures.release(plain);
}

// Glass in a canvas of a capture reads what the canvases before it drew into the capture, as glass on the screen does, so glass without saturation turns the red of an earlier canvas gray.
TEST_P(GpuRenderer2DTest, ReadsWhatEarlierCanvasesOfACaptureDrew) {
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("glass over canvases", [&](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const math::Rect2D visible = engine.getService<graphics::Viewport>().getVisibleRect();
        engine.getFrameComposer().beginCapture(into, math::Color::black());
        renderer.beginScreen();
        renderer.drawRect(visible, math::Color(1.0F, 0.0F, 0.0F, 1.0F));
        renderer.beginScreen();
        renderer.drawGlass({.bounds = {visible.x + visible.width * 0.25F, visible.y + visible.height * 0.25F, visible.width * 0.5F, visible.height * 0.5F}}, {.blur = 0.0F, .saturation = 0.0F});
        engine.getFrameComposer().endCapture();
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    const math::Color glass = image->getPixel(64, 64);
    EXPECT_NEAR(glass.r, 0.2126F, 0.02F);
    EXPECT_NEAR(glass.g, 0.2126F, 0.02F);
    const math::Color around = image->getPixel(8, 8);
    EXPECT_GT(around.r, 0.9F);
    EXPECT_LT(around.g, 0.1F);
}

// The view of overdraw starts white and leaves a share of each color under every draw, alike for a rectangle, a transparent sprite, a glass, the draws of a group and the draws of a lit canvas, and the picture comes back with the view off.
TEST_P(GpuRenderer2DTest, ShowsHowManyDrawsCoverEachPixel) {
    const graphics::Texture clear = fixture->engine().getGraphics().createTexture(graphics::Image(8, 8, math::Color::transparent()));
    // clang-format off
    const auto draw = [&clear](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const math::Rect2D visible = engine.getService<graphics::Viewport>().getVisibleRect();
        const math::Vec2 cell{visible.width * 0.25F, visible.height};
        const auto column = [&visible, &cell](int index) { return math::Rect2D{visible.x + static_cast<float>(index) * cell.x, visible.y, cell.x, cell.y}; };
        engine.getFrameComposer().beginCapture(into, math::Color::black());
        renderer.beginWorld(topLeft(), {.ambientLight = math::Color(0.1F, 0.1F, 0.1F, 1.0F)});
        renderer.drawRect({cell.x, 0.0F, cell.x * 3.0F, cell.y}, math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        renderer.beginScreen();
        renderer.draw({.texture = clear, .position = column(2).getCenter(), .size = cell});
        renderer.beginGroup({.opacity = 0.5F});
        renderer.drawRect(column(3), math::Color::white());
        renderer.drawGlass({.bounds = column(3)}, {.blur = 4.0F});
        renderer.endGroup();
        engine.getFrameComposer().endCapture();
    };
    // clang-format on

    graphics2d::Renderer2D& renderer = fixture->engine().getService<graphics2d::Renderer2D>();
    renderer.setDebugView(graphics2d::DebugView2D::Overdraw);
    std::optional<graphics::Image> counts;
    readScene("overdraw", draw, counts);
    renderer.setDebugView(graphics2d::DebugView2D::None);
    std::optional<graphics::Image> picture;
    readScene("picture after overdraw", draw, picture);
    ASSERT_TRUE(counts.has_value() && picture.has_value());

    // The image of a group covers the whole canvas, so its composite adds one layer to every column.
    const std::array<int, 4> layers{1, 2, 3, 4};
    for (std::size_t index = 0; index < layers.size(); ++index) {
        const math::Color shown = counts->getPixel(16 + static_cast<int>(index) * 32, 64);
        const auto count = static_cast<float>(layers[index]);
        EXPECT_NEAR(shown.r, std::pow(0.95F, count), 0.02F) << "The column " << index << ".";
        EXPECT_NEAR(shown.g, std::pow(0.8F, count), 0.02F) << "The column " << index << ".";
        EXPECT_NEAR(shown.b, std::pow(0.55F, count), 0.02F) << "The column " << index << ".";
    }

    EXPECT_LT(picture->getPixel(16, 64).b, 0.1F);
    EXPECT_GT(picture->getPixel(80, 64).b, picture->getPixel(80, 64).r);
}

// The outer shadow of a box draws as a ring around it, so the pixels that the box covers draw the box alone.
TEST_P(GpuRenderer2DTest, DrawsNoShadowUnderItsBox) {
    // clang-format off
    const auto draw = [](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const math::Rect2D visible = engine.getService<graphics::Viewport>().getVisibleRect();
        engine.getFrameComposer().beginCapture(into, math::Color::black());
        renderer.beginScreen();
        graphics2d::Box2D card;
        card.background.color = math::Color::white();
        card.setRadius(20.0F);
        card.shadows = {{.offset = {0.0F, 10.0F}, .blur = 60.0F, .color = math::Color::black()}};
        renderer.drawBox(math::Rect2D::fromCenter(visible.getCenter(), visible.getSize() * 0.5F), card);
        engine.getFrameComposer().endCapture();
    };
    // clang-format on

    graphics2d::Renderer2D& renderer = fixture->engine().getService<graphics2d::Renderer2D>();
    renderer.setDebugView(graphics2d::DebugView2D::Overdraw);
    std::optional<graphics::Image> counts;
    readScene("shadow around its box", draw, counts);
    renderer.setDebugView(graphics2d::DebugView2D::None);
    ASSERT_TRUE(counts.has_value());
    EXPECT_NEAR(counts->getPixel(64, 64).g, 0.8F, 0.02F) << "The middle of the box.";
    EXPECT_NEAR(counts->getPixel(29, 64).g, 0.8F, 0.02F) << "The shadow beside the box.";
    EXPECT_NEAR(counts->getPixel(4, 4).g, 1.0F, 0.02F) << "Past the shadow.";
}

// A mask and a group in a world canvas of a capture whose camera shows a viewport cut where the stage of the camera lies, as on the screen, and not in the coordinates of the whole visible area.
TEST_P(GpuRenderer2DTest, MasksAndGroupsInAWorldCanvasWithAViewport) {
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("world masks", [&](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const math::Rect2D visible = engine.getService<graphics::Viewport>().getVisibleRect();
        const math::Rect2D stage{visible.x + visible.width * 0.5F, visible.y, visible.width * 0.5F, visible.height};
        engine.getFrameComposer().beginCapture(into, math::Color::black());
        renderer.beginScreen();
        renderer.drawRect(visible, math::Color(1.0F, 0.0F, 0.0F, 1.0F));

        graphics2d::Camera2D camera = topLeft();
        camera.viewport = stage;
        renderer.beginWorld(camera);
        renderer.drawRect({0.0F, 0.0F, stage.width, stage.height}, math::Color(0.0F, 0.0F, 1.0F, 1.0F));
        renderer.pushMask({});
        renderer.drawRect({0.0F, 0.0F, stage.width, stage.height * 0.5F}, math::Color::white());
        renderer.endMaskShape();
        renderer.drawRect({0.0F, 0.0F, stage.width, stage.height}, math::Color(0.0F, 1.0F, 0.0F, 1.0F));
        renderer.popMask();
        renderer.beginGroup({.opacity = 0.5F});
        renderer.drawRect({0.0F, stage.height * 0.75F, stage.width, stage.height * 0.25F}, math::Color::white());
        renderer.endGroup();
        engine.getFrameComposer().endCapture();
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    const math::Color screen = image->getPixel(32, 64);
    EXPECT_GT(screen.r, 0.9F);
    EXPECT_LT(screen.g, 0.1F);
    EXPECT_LT(screen.b, 0.1F);
    const math::Color masked = image->getPixel(96, 32);
    EXPECT_LT(masked.r, 0.1F);
    EXPECT_GT(masked.g, 0.9F);
    EXPECT_LT(masked.b, 0.1F);
    const math::Color outside = image->getPixel(96, 80);
    EXPECT_LT(outside.r, 0.1F);
    EXPECT_LT(outside.g, 0.1F);
    EXPECT_GT(outside.b, 0.9F);
    const math::Color group = image->getPixel(96, 112);
    EXPECT_NEAR(group.r, 0.5F, 0.1F);
    EXPECT_NEAR(group.g, 0.5F, 0.1F);
    EXPECT_GT(group.b, 0.9F);
}

// A lit world canvas whose camera shows a viewport keeps its draws inside the viewport, the unshaded and additive draws and the light that reach past its top edge alike.
TEST_P(GpuRenderer2DTest, KeepsTheDrawsOfALitWorldCanvasInsideItsViewport) {
    std::optional<graphics::Image> image;
    // clang-format off
    readScene("lit viewport", [&](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        const math::Rect2D visible = engine.getService<graphics::Viewport>().getVisibleRect();
        const math::Rect2D stage{visible.x, visible.y + visible.height * 0.5F, visible.width, visible.height * 0.5F};
        engine.getFrameComposer().beginCapture(into, math::Color::black());
        renderer.beginScreen();
        renderer.drawRect(visible, math::Color(1.0F, 0.0F, 0.0F, 1.0F));

        graphics2d::Camera2D camera = topLeft();
        camera.viewport = stage;
        renderer.beginWorld(camera, {.ambientLight = math::Color(0.2F, 0.2F, 0.2F, 1.0F)});
        renderer.drawRect({0.0F, 0.0F, stage.width, stage.height}, math::Color(0.0F, 0.0F, 1.0F, 1.0F), {.layer = -2, .unshaded = true});
        renderer.drawRect({0.0F, -stage.height, stage.width * 0.5F, stage.height * 1.5F}, math::Color(0.0F, 1.0F, 0.0F, 1.0F), {.layer = -1, .blend = graphics::BlendMode::Type::Additive, .unshaded = true});
        renderer.drawRect({stage.width * 0.5F, -stage.height, stage.width * 0.5F, stage.height * 1.5F}, math::Color(0.0F, 1.0F, 0.0F, 1.0F), {.unshaded = true});
        renderer.drawLight({.type = lighting2d::Light2D::Type::Directional, .color = math::Color::white()});
        engine.getFrameComposer().endCapture();
    }, image);
    // clang-format on
    ASSERT_TRUE(image.has_value());

    for (const int x : {32, 96}) {
        const math::Color above = image->getPixel(x, 32);
        EXPECT_GT(above.r, 0.9F) << "The world canvas drew above its viewport at x " << x << ".";
        EXPECT_LT(above.g, 0.1F) << "The world canvas drew above its viewport at x " << x << ".";
        const math::Color inside = image->getPixel(x, 80);
        EXPECT_LT(inside.r, 0.1F);
        EXPECT_GT(inside.g, 0.9F);
    }
}

// Groups and masks draw the same pixels from images that hold only what they show as from images that hold the whole pass, which a transparent rectangle over it makes them take, whatever the view, the clip, the blend and the groups inside them. A channel may round to the step beside it, since the coordinates of a smaller quad round differently, as one channel of one pixel does on OpenGL.
TEST_P(GpuRenderer2DTest, DrawsPartsOfGroupsAsWholeGroups) {
    graphics2d::Camera2D camera;
    camera.position = {40.3F, 37.7F};
    camera.rotation = 0.2F;
    camera.setZoom({1.3F, 1.3F});

    std::array<std::optional<graphics::Image>, 2> images;
    for (const bool whole : {false, true}) {
        // clang-format off
        readScene("group parts", [&camera, whole](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            text::Font& font = *engine.getService<text::FontLibrary>().getDefaultFont();
            const auto cover = [&renderer, whole]() {
                if (whole) {
                    renderer.drawRect({-400.0F, -400.0F, 800.0F, 800.0F}, math::Color::transparent());
                }
            };
            renderer.beginTarget(into, camera, {.clear = math::Color::fromHex(0xFF457B9DU)});
            for (int index = 0; index < 6; ++index) {
                const math::Vec2 place{static_cast<float>(index % 3) * 34.0F, static_cast<float>(index / 3) * 40.0F};
                renderer.pushClip({place.x - 14.0F, place.y - 12.5F, 27.5F, 30.0F});
                renderer.pushMask({.mode = index % 2 == 0 ? graphics2d::Renderer2D::MaskMode::Inside : graphics2d::Renderer2D::MaskMode::Outside});
                renderer.drawCircle(place, 11.3F, math::Color::white());
                cover();
                renderer.endMaskShape();
                renderer.drawRect({place.x - 13.0F, place.y - 9.0F, 26.0F, 24.0F}, math::Color::fromHex(0xFFE63946U));
                renderer.beginGroup({.opacity = 0.6F, .order = {.blend = index < 3 ? graphics::BlendMode::Type::Alpha : graphics::BlendMode::Type::Additive}});
                renderer.drawText(font, "Aq", {place.x - 9.0F, place.y - 9.0F}, {.size = 15.0F});
                renderer.drawCircle(place + math::Vec2{5.0F, 5.0F}, 6.0F, math::Color::fromHex(0xFFFFB703U));
                cover();
                renderer.endGroup();
                cover();
                renderer.popMask();
                renderer.popClip();
            }
            renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::Overlay}});
            renderer.drawRect({10.0F, 10.0F, 50.0F, 20.0F}, math::Color::fromHex(0xC0F1FAEEU));
            cover();
            renderer.endGroup();
            renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::Difference}});
            renderer.drawCircle({30.0F, 60.0F}, 14.0F, math::Color::fromHex(0xC0F1FAEEU));
            cover();
            renderer.endGroup();
            renderer.beginGroup({.opacity = 0.8F});
            renderer.drawRect({50.0F, 45.0F, 26.0F, 22.0F}, math::Color::fromHex(0xFF2A9D8FU));
            renderer.beginGroup({.order = {.blend = graphics::BlendMode::Type::SoftLight}});
            renderer.drawCircle({66.0F, 58.0F}, 12.0F, math::Color::fromHex(0xE0E63946U));
            cover();
            renderer.endGroup();
            cover();
            renderer.endGroup();
        }, images[whole ? 1 : 0]);
        // clang-format on
    }

    ASSERT_TRUE(images[0] && images[1]);
    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// Blurs and drop shadows draw the same picture from images that hold only what they reach as from images that hold the whole pass, wherever the group lies, under a clip, turned and past the edge of the pass.
TEST_P(GpuRenderer2DTest, BlursPartsOfGroupsAsWholeGroups) {
    graphics2d::BlurMap2D map;
    map.setStops(std::array{graphics2d::BlurMap2D::Stop{0.0F, 0.0F}, graphics2d::BlurMap2D::Stop{1.0F, 9.0F}});
    map.area = math::Rect2D{60.0F, 60.0F, 40.0F, 40.0F};
    graphics2d::Filter2D::Function shadow{.kind = graphics2d::Filter2D::Kind::DropShadow};
    shadow.shadow = {.offset = {3.5F, 5.25F}, .blur = 4.0F, .color = math::Color(0.0F, 0.0F, 0.0F, 0.7F)};
    graphics2d::Filter2D::Function sharp = shadow;
    sharp.shadow.blur = 0.0F;
    const auto fold = [](std::initializer_list<graphics2d::Filter2D::Function> functions) { return graphics2d::Filter2D::fold(std::span<const graphics2d::Filter2D::Function>(functions.begin(), functions.size())); };
    const std::array<graphics2d::Filter2D, 4> filters{
        fold({{.kind = graphics2d::Filter2D::Kind::Blur, .amount = 3.0F}}),
        fold({{.kind = graphics2d::Filter2D::Kind::Blur, .amount = 1.5F}, shadow}),
        fold({sharp}),
        fold({{.kind = graphics2d::Filter2D::Kind::Blur, .map = map}}),
    };
    const std::array<math::Vec2, 4> places{math::Vec2{27.3F, 25.9F}, math::Vec2{91.0F, 22.0F}, math::Vec2{6.0F, 96.4F}, math::Vec2{79.0F, 81.0F}};

    std::array<std::optional<graphics::Image>, 2> images;
    for (const bool whole : {false, true}) {
        // clang-format off
        readScene("blurred parts", [&filters, &places, whole](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF457B9DU)});
            for (std::size_t index = 0; index < filters.size(); ++index) {
                const math::Vec2 place = places[index];
                renderer.pushClip({place.x - 24.0F, place.y - 22.0F, 44.0F, 48.0F});
                renderer.beginGroup({.opacity = 0.9F, .filter = filters[index]});
                renderer.pushTransform(math::Transform2D::translation(place) * math::Transform2D::rotation(0.3F * static_cast<float>(index)));
                renderer.drawRect({-11.0F, -9.0F, 22.0F, 18.0F}, math::Color::fromHex(0xFFE63946U));
                renderer.drawCircle({4.0F, 3.0F}, 7.0F, math::Color::fromHex(0xFFFFB703U));
                renderer.popTransform();
                if (whole) {
                    renderer.drawRect({-400.0F, -400.0F, 800.0F, 800.0F}, math::Color::transparent());
                }
                renderer.endGroup();
                renderer.popClip();
            }
        }, images[whole ? 1 : 0]);
        // clang-format on
    }

    ASSERT_TRUE(images[0] && images[1]);
    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// Small groups that blur alike lie in one image, and none of them reads what the one beside it drew, also where a clip cuts a group in its middle, where one covers another and at the corner of that image, while one that the edge of the canvas cuts keeps its shadow full up to that edge. The same groups draw into an image each while a transparent rectangle makes them hold the whole pass.
TEST_P(GpuRenderer2DTest, BlursGroupsBesideEachOtherAsAlone) {
    graphics2d::Filter2D::Function shadow{.kind = graphics2d::Filter2D::Kind::DropShadow};
    shadow.shadow = {.offset = {3.0F, 4.0F}, .blur = 1.0F, .color = math::Color(0.0F, 0.0F, 0.0F, 0.7F)};
    const std::array<graphics2d::Filter2D::Function, 2> functions{graphics2d::Filter2D::Function{.kind = graphics2d::Filter2D::Kind::Blur, .amount = 1.5F}, shadow};
    const graphics2d::Filter2D filter = graphics2d::Filter2D::fold(functions);
    const std::array<math::Color, 6> colors{math::Color::fromHex(0xFFE63946U), math::Color::fromHex(0xFFFFB703U), math::Color::fromHex(0xFF2A9D8FU), math::Color::fromHex(0xFFF1FAEEU), math::Color::fromHex(0xFF1D3557U), math::Color::fromHex(0xFFE63946U)};
    const std::array<math::Vec2, 6> places{math::Vec2{32.3F, 31.7F}, math::Vec2{92.3F, 31.7F}, math::Vec2{38.3F, 36.7F}, math::Vec2{64.0F, 91.0F}, math::Vec2{71.5F, 95.0F}, math::Vec2{1.5F, 80.0F}};

    std::array<std::optional<graphics::Image>, 2> images;
    for (const bool whole : {false, true}) {
        // clang-format off
        readScene("blurred neighbors", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF457B9DU)});
            for (std::size_t index = 0; index < colors.size(); ++index) {
                const math::Vec2 place = places[index];
                renderer.pushClip({place.x - 30.0F, place.y - 30.0F, index == 1 ? 31.0F : 60.0F, 60.0F});
                renderer.beginGroup({.filter = filter});
                renderer.drawRect({place.x - 4.0F, place.y - 4.0F, 8.0F, 8.0F}, colors[index]);
                if (whole) {
                    renderer.drawRect({-400.0F, -400.0F, 800.0F, 800.0F}, math::Color::transparent());
                }
                renderer.endGroup();
                renderer.popClip();
            }
        }, images[whole ? 1 : 0]);
        // clang-format on
    }

    ASSERT_TRUE(images[0] && images[1]);
    EXPECT_EQ(countDifferences(*images[0], *images[1]), 0);
}

// The fields of metaballs that lie beside each other in one image show each surface as it looks alone, turned and cut by the edge of the canvas too.
TEST_P(GpuRenderer2DTest, DrawsMetaballsBesideEachOtherAsAlone) {
    const std::array<math::Vec2, 4> places{math::Vec2{28.3F, 30.7F}, math::Vec2{95.6F, 33.2F}, math::Vec2{1.5F, 90.0F}, math::Vec2{84.0F, 100.4F}};
    const math::Color ground = math::Color::fromHex(0xFF457B9DU);
    // clang-format off
    const auto read = [&](std::optional<std::size_t> alone, std::optional<graphics::Image>& image) {
        readScene("metaballs", [&, alone](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
            renderer.beginTarget(into, topLeft(), {.clear = ground});
            for (std::size_t index = 0; index < places.size(); ++index) {
                if (alone && *alone != index) {
                    continue;
                }

                const std::array<math::Vec2, 3> points{math::Vec2{-6.0F, 0.0F}, math::Vec2{5.0F, 3.0F}, math::Vec2{1.0F, -7.0F}};
                renderer.pushTransform(math::Transform2D::translation(places[index]) * math::Transform2D::rotation(static_cast<float>(index) * 0.7F));
                renderer.drawMetaballs(points, 5.0F, {.color = math::Color::fromHex(0xFFFFB703U), .outlineColor = math::Color::fromHex(0xFFE63946U), .outlineWidth = 0.15F});
                renderer.popTransform();
            }
        }, image);
    };
    // clang-format on
    std::optional<graphics::Image> together;
    read(std::nullopt, together);
    ASSERT_TRUE(together);
    std::vector<std::uint8_t> wanted;
    int covered = 0;
    for (std::size_t index = 0; index < places.size(); ++index) {
        std::optional<graphics::Image> alone;
        read(index, alone);
        ASSERT_TRUE(alone);
        const std::span<const std::uint8_t> pixels = alone->getPixels();
        if (wanted.empty()) {
            wanted.assign(pixels.begin(), pixels.end());
            continue;
        }

        // The surfaces lie apart, so a pixel that is no ground belongs to one of them.
        for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            if (std::abs(static_cast<float>(pixels[pixel]) - ground.r * 255.0F) > 2.0F) {
                std::ranges::copy(pixels.subspan(pixel, 4), wanted.begin() + static_cast<std::ptrdiff_t>(pixel));
                ++covered;
            }
        }
    }

    EXPECT_GT(covered, 300);
    EXPECT_EQ(countDifferences(*together, graphics::Image(together->getWidth(), together->getHeight(), wanted)), 0);
}

// A group faded by a dither and masks whose soft circles turn into patterns of whole cells, which stay put on the canvas, over stripes.
TEST_P(GpuRenderer2DTest, DithersGroupsAndMasks) {
    // clang-format off
    expectScene("dither", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFFF1FAEEU, 0xFF457B9DU, 0xFFFFB703U};
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({0.0F, static_cast<float>(index) * 32.0F, static_cast<float>(kSize), 16.0F}, math::Color::fromHex(stripes[index]));
        }
        renderer.beginGroup({.opacity = 0.5F, .dither = 2.0F});
        renderer.drawRect({8.0F, 8.0F, 48.0F, 48.0F}, math::Color::fromHex(0xFF2A9D8FU));
        renderer.endGroup();
        renderer.pushMask({.mode = graphics2d::Renderer2D::MaskMode::Outside, .dither = 2.0F});
        renderer.drawShape({.bounds = {72.0F, 8.0F, 48.0F, 48.0F}, .radii = {24.0F, 24.0F, 24.0F, 24.0F}, .softness = 24.0F});
        renderer.endMaskShape();
        renderer.drawRect({64.0F, 0.0F, 64.0F, 64.0F}, math::Color::fromHex(0xFF264653U));
        renderer.popMask();
        renderer.pushMask({.mode = graphics2d::Renderer2D::MaskMode::Inside, .dither = 4.0F});
        renderer.drawShape({.bounds = {16.0F, 72.0F, 96.0F, 48.0F}, .radii = {24.0F, 24.0F, 24.0F, 24.0F}, .softness = 20.0F});
        renderer.endMaskShape();
        renderer.drawRect({0.0F, 64.0F, 128.0F, 64.0F}, math::Color::fromHex(0xFFE9C46AU));
        renderer.popMask();
    });
    // clang-format on
}

// Draws placed by transforms, colored by tints and cut by a clip with rounded corners and a clip that a transform turns, with a text laid out once and drawn twice.
TEST_P(GpuRenderer2DTest, PlacesTintsAndClipsDraws) {
    // clang-format off
    expectScene("placement", [](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFFF1FAEEU, 0xFF457B9DU, 0xFFFFB703U};

        renderer.pushClip({6.0F, 6.0F, 52.0F, 52.0F}, 14.0F);
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({0.0F, static_cast<float>(index) * 16.0F, 64.0F, 16.0F}, math::Color::fromHex(stripes[index]));
        }
        renderer.popClip();

        renderer.pushTransform(math::Transform2D::compose({96.0F, 32.0F}, 0.5F, {1.0F, 1.0F}));
        renderer.pushClip({-20.0F, -20.0F, 40.0F, 40.0F});
        for (std::size_t index = 0; index < stripes.size(); ++index) {
            renderer.drawRect({-32.0F, -32.0F + static_cast<float>(index) * 16.0F, 64.0F, 16.0F}, math::Color::fromHex(stripes[index]));
        }
        renderer.popClip();
        renderer.popTransform();

        const text::Style style{.size = 16.0F, .color = math::Color::white(), .outlineWidth = 1.0F, .outlineColor = math::Color::black()};
        const std::shared_ptr<const text::Layout> layout = engine.getService<text::FontLibrary>().getDefaultFont()->layout("Placed", style);
        renderer.pushTransform(math::Transform2D::compose({12.0F, 76.0F}, 0.0F, {1.5F, 1.5F}));
        renderer.pushTint(math::Color::fromHex(0xFF2A9D8FU));
        renderer.drawShape({.bounds = {0.0F, 0.0F, 64.0F, 20.0F}, .radii = {6.0F, 6.0F, 6.0F, 6.0F}, .color = math::Color::white()});
        renderer.popTint();
        renderer.drawText(*layout, {4.0F, 1.0F}, style);
        renderer.popTransform();

        renderer.pushTransform(math::Transform2D::compose({70.0F, 110.0F}, -0.3F, {1.0F, 1.0F}));
        renderer.pushTint(math::Color{1.0F, 0.8F, 0.3F, 0.8F});
        renderer.drawText(*layout, {0.0F, 0.0F}, style);
        renderer.popTint();
        renderer.popTransform();
    });
    // clang-format on
}

// Boxes whose corners take a horizontal and a vertical radius of their own, which the box program fades over one pixel along the whole curve, and a corner whose radius reaches past half a side next to one without a radius.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithEllipticalCorners) {
    // clang-format off
    expectScene("box-corners", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        graphics2d::Box2D wide;
        wide.background.color = math::Color::fromHex(0xFFE8A33DU);
        for (graphics2d::Box2D::Corner& corner : wide.corners) {
            corner.radius = {24.0F, 10.0F};
        }
        renderer.drawBox({8.0F, 8.0F, 52.0F, 40.0F}, wide);

        graphics2d::Box2D tall = wide;
        tall.background.color = math::Color::fromHex(0xFF4FA3E0U);
        tall.setBorder(3.0F, math::Color::fromHex(0xFFF2F2F2U));
        for (graphics2d::Box2D::Corner& corner : tall.corners) {
            corner.radius = {10.0F, 22.0F};
        }
        renderer.drawBox({68.0F, 8.0F, 52.0F, 52.0F}, tall);

        graphics2d::Box2D leaf;
        leaf.background.color = math::Color::fromHex(0xFF7BC67BU);
        leaf.corners[0].radius = {56.0F, 40.0F};
        leaf.corners[2].radius = {30.0F, 20.0F};
        renderer.drawBox({8.0F, 68.0F, 56.0F, 52.0F}, leaf);

        graphics2d::Box2D tab;
        tab.background.color = math::Color::fromHex(0xFFB07CC6U);
        tab.corners[0].radius = {16.0F, 16.0F};
        tab.corners[1].radius = {16.0F, 16.0F};
        renderer.drawBox({72.0F, 76.0F, 48.0F, 44.0F}, tab);
    });
    // clang-format on
}

// Borders with a width and a color for each side, whose colors meet along the line from the outer corner to the inner one, inside, across and outside the rectangle of the box.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithAColorForEachSide) {
    // clang-format off
    expectScene("box-sides", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        graphics2d::Box2D box;
        box.background.color = math::Color::fromHex(0xFF2E4A62U);
        box.border.sides = {{
            {.width = 6.0F, .color = math::Color::fromHex(0xFFD9534FU)},
            {.width = 3.0F, .color = math::Color::fromHex(0xFF5BC0BEU)},
            {.width = 10.0F, .color = math::Color::fromHex(0xFFF5D547U)},
            {.width = 1.0F, .color = math::Color::fromHex(0xFF7BC67BU)},
        }};
        box.setRadius(12.0F);
        renderer.drawBox({10.0F, 10.0F, 50.0F, 50.0F}, box);

        box.border.align = graphics2d::Box2D::BorderAlign::Center;
        renderer.drawBox({74.0F, 14.0F, 42.0F, 42.0F}, box);

        box.border.align = graphics2d::Box2D::BorderAlign::Outside;
        box.setRadius(0.0F);
        renderer.drawBox({16.0F, 80.0F, 36.0F, 30.0F}, box);

        graphics2d::Box2D underline;
        underline.background.color = math::Color::fromHex(0xFFF2F2F2U);
        underline.border.sides[2] = {.width = 4.0F, .color = math::Color::fromHex(0xFFE8A33DU)};
        renderer.drawBox({72.0F, 84.0F, 48.0F, 24.0F}, underline);
    });
    // clang-format on
}

// Dashed and dotted borders, which fit a whole number of dashes or dots on every side, with gaps that show the background, and a dashed outline at its offset.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithDashedAndDottedBorders) {
    // clang-format off
    expectScene("box-dashes", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        graphics2d::Box2D dashed;
        dashed.background.color = math::Color::fromHex(0xFF2E4A62U);
        dashed.setBorder(3.0F, math::Color::fromHex(0xFFF2F2F2U));
        dashed.border.style = graphics2d::Box2D::BorderStyle::Dashed;
        renderer.drawBox({8.0F, 8.0F, 52.0F, 40.0F}, dashed);

        graphics2d::Box2D dotted = dashed;
        dotted.border.style = graphics2d::Box2D::BorderStyle::Dotted;
        dotted.setBorder(5.0F, math::Color::fromHex(0xFFF5D547U));
        dotted.setRadius(14.0F);
        renderer.drawBox({68.0F, 8.0F, 52.0F, 52.0F}, dotted);

        graphics2d::Box2D focused;
        focused.background.color = math::Color::fromHex(0xFF4FA3E0U);
        focused.setRadius(8.0F);
        focused.outline = {.width = 2.0F, .color = math::Color::fromHex(0xFFF2F2F2U), .style = graphics2d::Box2D::BorderStyle::Dashed, .offset = 3.0F, .dash = 4.0F, .gap = 3.0F};
        renderer.drawBox({18.0F, 72.0F, 92.0F, 40.0F}, focused);
    });
    // clang-format on
}

// Each shape of corner: round, cut, superellipses of two exponents and continuous, with a border that follows the shape.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithEveryCornerShape) {
    // clang-format off
    expectScene("box-shapes", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        const std::array<std::pair<graphics2d::Box2D::CornerShape, float>, 5> shapes{{
            {graphics2d::Box2D::CornerShape::Round, 2.0F},
            {graphics2d::Box2D::CornerShape::Cut, 2.0F},
            {graphics2d::Box2D::CornerShape::Superellipse, 4.0F},
            {graphics2d::Box2D::CornerShape::Superellipse, 8.0F},
            {graphics2d::Box2D::CornerShape::Continuous, 2.0F},
        }};
        for (std::size_t index = 0; index < shapes.size(); ++index) {
            graphics2d::Box2D box;
            box.background.color = math::Color::fromHex(0xFF4FA3E0U);
            box.setBorder(3.0F, math::Color::fromHex(0xFFF2F2F2U));
            for (graphics2d::Box2D::Corner& corner : box.corners) {
                corner = {.radius = {16.0F, 16.0F}, .shape = shapes[index].first, .exponent = shapes[index].second};
            }
            const auto column = static_cast<float>(index % 3);
            const auto row = static_cast<float>(index / 3);
            renderer.drawBox({4.0F + column * 42.0F, 8.0F + row * 60.0F, 36.0F, 52.0F}, box);
        }
    });
    // clang-format on
}

// Linear, radial and conic gradients over the background and a gradient over the border, from the ramps that the renderer keeps.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithGradients) {
    // clang-format off
    expectScene("box-gradients", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A3AU)});
        const std::array<math::Color, 3> colors{math::Color::fromHex(0xFFD9534FU), math::Color::fromHex(0xFFF5D547U), math::Color::fromHex(0xFF4FA3E0U)};

        graphics2d::Box2D linear;
        linear.background.gradient = graphics::Gradient::fromColors(colors);
        linear.background.gradient->setAngle(0.5F);
        linear.setRadius(10.0F);
        renderer.drawBox({8.0F, 8.0F, 52.0F, 52.0F}, linear);

        graphics2d::Box2D radial;
        radial.background.gradient = graphics::Gradient::fromColors(colors, graphics::Gradient::Kind::Radial);
        radial.setRadius(26.0F);
        renderer.drawBox({68.0F, 8.0F, 52.0F, 52.0F}, radial);

        graphics2d::Box2D conic;
        conic.background.gradient = graphics::Gradient::fromColors(colors, graphics::Gradient::Kind::Conic);
        renderer.drawBox({8.0F, 68.0F, 52.0F, 52.0F}, conic);

        graphics2d::Box2D bordered;
        bordered.background.color = math::Color::fromHex(0xFF2E4A62U);
        bordered.setBorder(6.0F, math::Color::white());
        bordered.border.gradient = graphics::Gradient::fromColors(colors);
        bordered.setRadius(14.0F);
        renderer.drawBox({68.0F, 68.0F, 52.0F, 52.0F}, bordered);
    });
    // clang-format on
}

// Outer shadows that blur, move and spread below their boxes, inner shadows inside the border, and the shadow of a box with cut corners, each an analytic blur of one quad.
TEST_P(GpuRenderer2DTest, DrawsBoxesWithOuterAndInnerShadows) {
    // clang-format off
    expectScene("box-shadows", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFFE6E9EDU)});
        graphics2d::Box2D card;
        card.background.color = math::Color::white();
        card.setRadius(10.0F);
        card.shadows = {{.offset = {0.0F, 4.0F}, .blur = 12.0F, .color = math::Color::fromHex(0x60000000U)}, {.offset = {0.0F, 1.0F}, .blur = 2.0F, .color = math::Color::fromHex(0x40000000U)}};
        renderer.drawBox({14.0F, 14.0F, 40.0F, 36.0F}, card);

        graphics2d::Box2D spread;
        spread.background.color = math::Color::fromHex(0xFF4FA3E0U);
        spread.shadows = {{.offset = {6.0F, 6.0F}, .blur = 0.0F, .spread = 2.0F, .color = math::Color::fromHex(0xFF1B2A3AU)}};
        renderer.drawBox({72.0F, 14.0F, 38.0F, 34.0F}, spread);

        graphics2d::Box2D well;
        well.background.color = math::Color::fromHex(0xFFF2F2F2U);
        well.setRadius(12.0F);
        well.setBorder(2.0F, math::Color::fromHex(0xFF8899AAU));
        well.shadows = {{.offset = {0.0F, 3.0F}, .blur = 8.0F, .color = math::Color::fromHex(0x80000000U), .inset = true}};
        renderer.drawBox({12.0F, 70.0F, 46.0F, 46.0F}, well);

        graphics2d::Box2D cut;
        cut.background.color = math::Color::fromHex(0xFFE8A33DU);
        for (graphics2d::Box2D::Corner& corner : cut.corners) {
            corner = {.radius = {10.0F, 10.0F}, .shape = graphics2d::Box2D::CornerShape::Cut};
        }
        cut.shadows = {{.offset = {0.0F, 4.0F}, .blur = 10.0F, .spread = -1.0F, .color = math::Color::fromHex(0x70000000U)}};
        renderer.drawBox({72.0F, 70.0F, 40.0F, 40.0F}, cut);
    });
    // clang-format on
}

// A polygon covers the pixels that its own test of a point takes, with its border as wide as asked inside its outline, and glass shows only inside its form.
TEST_P(GpuRenderer2DTest, DrawsPolygonsInTheirForm) {
    const auto circle = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Circle}));
    const auto star = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 5, .innerRadius = 0.5F, .rounding = 0.2F, .innerRounding = 0.3F}), math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Rectangle, .rounding = 0.3F}));
    star->setProgress(0.4F);
    const math::Rect2D area{14.0F, 14.0F, 100.0F, 100.0F};
    std::optional<graphics::Image> bordered;
    std::optional<graphics::Image> filled;
    std::optional<graphics::Image> glass;
    // clang-format off
    readScene("polygon border", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawShape({.bounds = area, .polygon = circle, .color = math::Color(1.0F, 0.0F, 0.0F, 1.0F), .borderWidth = 8.0F, .borderColor = math::Color(0.0F, 0.0F, 1.0F, 1.0F)});
    }, bordered);
    readScene("polygon fill", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawShape({.bounds = area, .polygon = star, .color = math::Color::white()});
    }, filled);
    readScene("polygon glass", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::black()});
        renderer.drawGlass({.bounds = area, .polygon = star}, {.blur = 4.0F, .tint = math::Color::white(), .rim = 0.0F});
    }, glass);
    // clang-format on
    ASSERT_TRUE(bordered && filled && glass);

    std::size_t compared = 0;
    for (int row = 0; row < 128; ++row) {
        for (int column = 0; column < 128; ++column) {
            const math::Vec2 point{static_cast<float>(column) + 0.5F, static_cast<float>(row) + 0.5F};
            const float distance = (point - area.getCenter()).getLength();
            const math::Color ring = bordered->getPixel(column, row);
            if (distance < 40.5F) {
                EXPECT_NEAR(ring.r, 1.0F, 0.02F) << "The pixel " << column << ", " << row << ".";
            } else if (distance > 43.5F && distance < 48.5F) {
                EXPECT_NEAR(ring.b, 1.0F, 0.02F) << "The pixel " << column << ", " << row << ".";
            } else if (distance > 51.5F) {
                EXPECT_NEAR(ring.r + ring.b, 0.0F, 0.02F) << "The pixel " << column << ", " << row << ".";
            }

            // The pixels that the edge fades over lie on both sides of the outline, so they tell nothing about the form.
            const bool inside = star->contains(area, point);
            bool clear = true;
            for (const math::Vec2 step : {math::Vec2{1.5F, 0.0F}, math::Vec2{-1.5F, 0.0F}, math::Vec2{0.0F, 1.5F}, math::Vec2{0.0F, -1.5F}, math::Vec2{1.1F, 1.1F}, math::Vec2{-1.1F, 1.1F}, math::Vec2{1.1F, -1.1F}, math::Vec2{-1.1F, -1.1F}}) {
                clear = clear && star->contains(area, point + step) == inside;
            }

            if (clear) {
                ++compared;
                EXPECT_NEAR(filled->getPixel(column, row).g, inside ? 1.0F : 0.0F, 0.02F) << "The pixel " << column << ", " << row << ".";
                EXPECT_NEAR(glass->getPixel(column, row).g, inside ? 1.0F : 0.0F, 0.02F) << "The pixel " << column << ", " << row << ".";
            }
        }
    }

    EXPECT_GT(compared, 14000U);
}

// Eight groups of the same bands of color, each graded by one color function of a filter as it composites: grayscale, sepia, saturate, hue rotate, invert, brightness, contrast and a color matrix that swaps red and blue.
TEST_P(GpuRenderer2DTest, GradesGroupsByEveryColorFunction) {
    graphics2d::Filter2D::Function swap{.kind = graphics2d::Filter2D::Kind::ColorMatrix};
    swap.matrix.values = {0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    const std::array<graphics2d::Filter2D::Function, 8> functions{{
        {.kind = graphics2d::Filter2D::Kind::Grayscale, .amount = 1.0F},
        {.kind = graphics2d::Filter2D::Kind::Sepia, .amount = 1.0F},
        {.kind = graphics2d::Filter2D::Kind::Saturate, .amount = 0.3F},
        {.kind = graphics2d::Filter2D::Kind::HueRotate, .amount = std::numbers::pi_v<float> / 2.0F},
        {.kind = graphics2d::Filter2D::Kind::Invert, .amount = 1.0F},
        {.kind = graphics2d::Filter2D::Kind::Brightness, .amount = 0.5F},
        {.kind = graphics2d::Filter2D::Kind::Contrast, .amount = 2.0F},
        swap,
    }};
    // clang-format off
    expectScene("group-filters", [&functions](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF202020U)});
        const std::array<std::uint32_t, 4> bands{0xFFE63946U, 0xFF2A9D8FU, 0xFF457B9DU, 0xFFF4E3B2U};
        for (std::size_t index = 0; index < functions.size(); ++index) {
            const math::Vec2 corner{static_cast<float>(index % 4) * 32.0F, static_cast<float>(index / 4) * 64.0F};
            renderer.beginGroup({.filter = makeFilter({functions[index]})});
            for (std::size_t band = 0; band < bands.size(); ++band) {
                renderer.drawRect({corner.x + 2.0F, corner.y + 2.0F + static_cast<float>(band) * 15.0F, 28.0F, 15.0F}, math::Color::fromHex(bands[band]));
            }
            renderer.endGroup();
        }
    });
    // clang-format on
}

// A group blurred over a radius beside a sharp copy, and a group whose drop shadow falls blurred and moved under it, so the blur spreads past the edges of its draws and the shadow keeps their shape.
TEST_P(GpuRenderer2DTest, BlursGroupsAndCastsTheirDropShadows) {
    // clang-format off
    expectScene("group-blur", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFFF1FAEEU)});
        renderer.drawCircle({32.0F, 32.0F}, 18.0F, math::Color::fromHex(0xFF1D3557U));
        renderer.beginGroup({.filter = makeFilter({{.kind = graphics2d::Filter2D::Kind::Blur, .amount = 6.0F}})});
        renderer.drawCircle({96.0F, 32.0F}, 18.0F, math::Color::fromHex(0xFF1D3557U));
        renderer.drawRect({88.0F, 24.0F, 16.0F, 16.0F}, math::Color::fromHex(0xFFE63946U));
        renderer.endGroup();

        graphics2d::Filter2D::Function sharp{.kind = graphics2d::Filter2D::Kind::DropShadow};
        sharp.shadow = {.offset = {5.0F, 5.0F}, .blur = 0.0F, .color = math::Color::fromHex(0xA0000000U)};
        renderer.beginGroup({.filter = makeFilter({sharp})});
        renderer.drawRect({14.0F, 78.0F, 30.0F, 30.0F}, math::Color::fromHex(0xFFFFB703U));
        renderer.endGroup();

        graphics2d::Filter2D::Function soft{.kind = graphics2d::Filter2D::Kind::DropShadow};
        soft.shadow = {.offset = {0.0F, 6.0F}, .blur = 8.0F, .color = math::Color::fromHex(0xC0000000U)};
        renderer.beginGroup({.filter = makeFilter({soft})});
        renderer.drawCircle({96.0F, 90.0F}, 18.0F, math::Color::fromHex(0xFF457B9DU));
        renderer.endGroup();
    });
    // clang-format on
}

// A group cut by a gradient that fades it from left to right, and a group cut by the alpha of a picture of a disk, shown inside and outside, over stripes that show through where the masks leave nothing.
TEST_P(GpuRenderer2DTest, MasksGroupsByGradientsAndPictures) {
    constexpr int kDisk = 32;
    constexpr float kRadius = static_cast<float>(kDisk) / 2.0F;
    graphics::Image disk(kDisk, kDisk);
    for (int y = 0; y < kDisk; ++y) {
        for (int x = 0; x < kDisk; ++x) {
            const float distance = std::hypot(static_cast<float>(x) + 0.5F - kRadius, static_cast<float>(y) + 0.5F - kRadius);
            const float alpha = std::clamp(kRadius - 2.0F - distance, 0.0F, 1.0F);
            disk.setPixel(x, y, math::Color(1.0F, 1.0F, 1.0F, alpha));
        }
    }
    const graphics::Texture picture = fixture->engine().getGraphics().createTexture(disk, {.filter = graphics::Texture::Filter::Linear});
    const graphics::Gradient fade({{.offset = 0.0F, .color = math::Color::white()}, {.offset = 1.0F, .color = math::Color::transparent()}});
    // clang-format off
    expectScene("group-masks", [&picture, &fade](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFF1B2A41U)});
        for (int stripe = 0; stripe < 8; ++stripe) {
            renderer.drawRect({static_cast<float>(stripe) * 16.0F, 0.0F, 8.0F, static_cast<float>(kSize)}, math::Color::fromHex(0xFF3A506BU));
        }

        renderer.beginGroup({.mask = graphics2d::Renderer2D::GroupMask{.area = {8.0F, 8.0F, 112.0F, 48.0F}, .gradient = fade}});
        renderer.drawRect({8.0F, 8.0F, 112.0F, 48.0F}, math::Color::fromHex(0xFFFFB703U));
        renderer.drawCircle({64.0F, 32.0F}, 16.0F, math::Color::fromHex(0xFFE63946U));
        renderer.endGroup();

        renderer.beginGroup({.mask = graphics2d::Renderer2D::GroupMask{.area = {8.0F, 68.0F, 52.0F, 52.0F}, .image = picture}});
        renderer.drawRect({8.0F, 68.0F, 52.0F, 52.0F}, math::Color::fromHex(0xFF2A9D8FU));
        renderer.endGroup();

        renderer.beginGroup({.mask = graphics2d::Renderer2D::GroupMask{.area = {68.0F, 68.0F, 52.0F, 52.0F}, .image = picture, .mode = graphics2d::Renderer2D::MaskMode::Outside}});
        renderer.drawRect({68.0F, 68.0F, 52.0F, 52.0F}, math::Color::fromHex(0xFFE9C46AU));
        renderer.endGroup();
    });
    // clang-format on
}

// Clips with rounded corners, nested inside each other and around a group, cut stripes and a circle along curves whose edges fade over one pixel.
TEST_P(GpuRenderer2DTest, ClipsByRoundedShapes) {
    // clang-format off
    expectScene("rounded-clips", [](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
        renderer.beginTarget(into, topLeft(), {.clear = math::Color::fromHex(0xFFF1FAEEU)});
        const std::array<std::uint32_t, 4> stripes{0xFFE63946U, 0xFF2A9D8FU, 0xFF457B9DU, 0xFFFFB703U};
        renderer.pushClip({8.0F, 8.0F, 112.0F, 52.0F}, 20.0F);
        for (std::size_t index = 0; index < 8; ++index) {
            renderer.drawRect({static_cast<float>(index) * 16.0F, 0.0F, 16.0F, static_cast<float>(kSize)}, math::Color::fromHex(stripes[index % stripes.size()]));
        }
        renderer.pushClip({40.0F, 20.0F, 48.0F, 28.0F}, 10.0F);
        renderer.drawRect({0.0F, 0.0F, static_cast<float>(kSize), static_cast<float>(kSize)}, math::Color::fromHex(0xFF1D3557U));
        renderer.popClip();
        renderer.popClip();

        renderer.pushClip({16.0F, 72.0F, 96.0F, 48.0F}, 24.0F);
        renderer.beginGroup({.opacity = 0.8F});
        renderer.drawRect({0.0F, 64.0F, static_cast<float>(kSize), 64.0F}, math::Color::fromHex(0xFF457B9DU));
        renderer.drawCircle({64.0F, 96.0F}, 30.0F, math::Color::fromHex(0xFFE9C46AU));
        renderer.endGroup();
        renderer.popClip();
    });
    // clang-format on
}

// A shape that shows a part of its texture draws the picture that a sprite of that part draws inside a clip of the shape, up to its round corners at the densities of a desktop, a tablet and a phone, and a circle, which keeps its proportions in the middle of the area, shows the same part inside its edge.
TEST_P(GpuRenderer2DTest, DrawsAPartOfATextureInAShape) {
    graphics::Image bands(64, 32);
    for (int y = 0; y < 32; ++y) {
        for (int x = 0; x < 64; ++x) {
            bands.setPixel(x, y, {x < 24 ? 0.9F : (x < 32 ? 0.2F : (x < 40 ? 0.6F : 0.1F)), y < 10 ? 0.8F : (y < 20 ? 0.1F : 0.5F), x < 32 ? 0.1F : 0.7F, 1.0F});
        }
    }

    // The area starts and ends between two pixels at every density, where the clip and the shape cover the same pixels.
    const math::Rect2D area{8.0F, 8.0F, 40.0F, 32.0F};
    const math::Rect2D source{16.0F, 4.0F, 32.0F, 24.0F};
    const auto circle = std::make_shared<graphics2d::PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Circle}));
    for (const float density : {1.0F, 2.0F, 2.625F}) {
        SCOPED_TRACE(density);
        std::optional<graphics::Image> shaped;
        std::optional<graphics::Image> clipped;
        std::optional<graphics::Image> polygon;
        const auto draw = [&](std::string_view name, const std::function<void(graphics2d::Renderer2D&, const graphics::Texture&)>& paint, std::optional<graphics::Image>& image) {
            // clang-format off
            readScene(name, [&](core::Engine& engine, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
                graphics2d::Camera2D camera = topLeft();
                camera.setZoom({density, density});
                renderer.beginTarget(into, camera, {.clear = math::Color::black()});
                paint(renderer, engine.getGraphics().createTexture(bands, {.filter = graphics::Texture::Filter::Linear}));
            }, image);
            // clang-format on
        };

        // clang-format off
        draw("shape of a part", [&](graphics2d::Renderer2D& renderer, const graphics::Texture& texture) {
            renderer.drawShape({.bounds = area, .radii = {12.0F, 12.0F, 12.0F, 12.0F}, .texture = texture, .source = source});
        }, shaped);
        draw("clip of a part", [&](graphics2d::Renderer2D& renderer, const graphics::Texture& texture) {
            renderer.pushClip(area, 12.0F);
            renderer.draw({.texture = texture, .source = source, .position = area.getMin(), .size = area.getSize(), .pivot = {0.0F, 0.0F}});
            renderer.popClip();
        }, clipped);
        draw("polygon of a part", [&](graphics2d::Renderer2D& renderer, const graphics::Texture& texture) {
            renderer.drawShape({.bounds = area, .polygon = circle, .texture = texture, .source = source});
        }, polygon);
        // clang-format on
        ASSERT_TRUE(shaped && clipped && polygon);
        EXPECT_EQ(countStrays(*shaped, *clipped), 0);

        for (const math::Vec2 point : {math::Vec2{15.0F, 24.0F}, math::Vec2{23.0F, 18.0F}, math::Vec2{33.0F, 24.0F}, math::Vec2{40.0F, 27.0F}}) {
            const math::Vec2 pixel = point * density;
            const math::Color wanted = clipped->getPixel(static_cast<int>(pixel.x), static_cast<int>(pixel.y));
            const math::Color drawn = polygon->getPixel(static_cast<int>(pixel.x), static_cast<int>(pixel.y));
            EXPECT_NEAR(drawn.r, wanted.r, 0.02F) << point.x << ", " << point.y;
            EXPECT_NEAR(drawn.g, wanted.g, 0.02F) << point.x << ", " << point.y;
            EXPECT_NEAR(drawn.b, wanted.b, 0.02F) << point.x << ", " << point.y;
        }
    }
}

// The middle of a large opaque shape draws as a rectangle of whole pixels and only the band around it with the shape program. The two show what the shape program draws alone, as it does for a sweep that lacks the smallest part of a turn, wherever a scale puts the edges between the pixels and with a turn, a clip or a group around the shape. The GPU finds the place of a pixel from the triangle around it, so the fade of an edge may round to the next of the 255 steps, while no other pixel differs.
TEST_P(GpuRenderer2DTest, DrawsTheMiddleOfALargeShapeWithoutASeam) {
    constexpr int kSide = 400;
    constexpr float kEdge = static_cast<float>(kSide);
    using Around = std::function<void(graphics2d::Renderer2D&, const std::function<void()>&)>;
    // clang-format off
    const std::array<std::pair<std::string_view, Around>, 7> cases{{
        {"plain", [](graphics2d::Renderer2D&, const std::function<void()>& shape) { shape(); }},
        {"larger", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.pushTransform(math::Transform2D::compose({-3.1F, 2.3F}, 0.0F, {1.37F, 1.21F}));
            shape();
            renderer.popTransform();
        }},
        {"smaller", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.pushTransform(math::Transform2D::compose({7.7F, 9.2F}, 0.0F, {0.83F, 0.91F}));
            shape();
            renderer.popTransform();
        }},
        {"turned", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.pushTransform(math::Transform2D::compose({40.0F, -20.0F}, 0.2F, {1.0F, 1.0F}));
            shape();
            renderer.popTransform();
        }},
        {"clipped", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.pushClip({30.5F, 20.2F, 300.0F, 310.0F}, 40.0F);
            shape();
            renderer.popClip();
        }},
        {"grouped", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.beginGroup({.opacity = 0.6F});
            shape();
            renderer.endGroup();
        }},
        {"tinted", [](graphics2d::Renderer2D& renderer, const std::function<void()>& shape) {
            renderer.pushTint({0.7F, 0.9F, 0.8F, 1.0F});
            shape();
            renderer.popTint();
        }},
    }};
    // clang-format on

    target = fixture->engine().getGraphics().createRenderTarget(kSide, kSide);
    for (const auto& [name, around] : cases) {
        SCOPED_TRACE(name);
        // clang-format off
        const auto draw = [&](float sweep, std::optional<graphics::Image>& image) {
            readScene("large shape", [&](core::Engine&, graphics2d::Renderer2D& renderer, const graphics::RenderTarget& into) {
                renderer.beginTarget(into, topLeft(), {.clear = math::Color::white()});
                around(renderer, [&] {
                    renderer.drawShape({.bounds = {3.3F, 5.7F, kEdge - 9.1F, kEdge - 12.4F}, .radii = {24.0F, 8.0F, 0.0F, 15.5F}, .sweep = sweep, .color = math::Color::fromHex(0xFF123A6BU), .borderWidth = 1.3F, .borderColor = math::Color::fromHex(0xFFFFC040U)});
                });
            }, image);
        };
        // clang-format on

        std::optional<graphics::Image> split;
        std::optional<graphics::Image> whole;
        draw(math::Math::kTau, split);
        draw(std::nextafter(math::Math::kTau, 0.0F), whole);
        ASSERT_TRUE(split && whole);

        // The pixels of the fill and those outside have the colors of their neighbors in the whole shape, and only the others lie on the fade.
        for (int y = 0; y < kSide; ++y) {
            for (int x = 0; x < kSide; ++x) {
                const math::Color wanted = whole->getPixel(x, y);
                const bool even = wanted == whole->getPixel(std::max(x - 1, 0), y) && wanted == whole->getPixel(x, std::max(y - 1, 0)) && wanted == whole->getPixel(std::min(x + 1, kSide - 1), y) && wanted == whole->getPixel(x, std::min(y + 1, kSide - 1));
                const math::Color drawn = split->getPixel(x, y);
                const float strayed = std::max({std::abs(drawn.r - wanted.r), std::abs(drawn.g - wanted.g), std::abs(drawn.b - wanted.b)});
                ASSERT_LE(strayed, even ? 0.0F : 1.5F / 255.0F) << x << ", " << y;
            }
        }
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuRenderer2DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuRenderer2DTest);

} // namespace haylen::gpu
