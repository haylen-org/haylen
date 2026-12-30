#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "HazePlugin.h"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Material2D.hpp"
#include "haylen/2d/graphics/Materials2DClient.hpp"
#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Paths2DClient.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/PolygonShapes2DClient.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/platform/PlatformPlugin.hpp"
#include "haylen/platform/PluginStreams.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "haylen/text/Alignment.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics2d {

// Draws the lists that plugins of every language record through `haylen.graphics2d.DrawLists2D` into the canvases of `haylen.graphics2d.Canvases2D`: the frame they draw matches the same commands sent to the renderer by C++, the video streams of plugins draw their newest frames, and the lists refuse open scopes, unknown families, streams that no plugin opened and owners that ended.
class DrawLists2DTest : public ::testing::Test {
  protected:
    // What the GPU device did in the last frame, pass by pass, which two frames that draw the same compare.
    struct Recorded {
        std::vector<int> draws{};
        std::vector<int> instances{};
        Renderer2D::Stats stats;
    };

    [[nodiscard]] Recorded record() {
        Recorded recorded{.stats = fixture.engine().getService<Renderer2D>().getStats()};
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            recorded.draws.push_back(pass.draws);
            recorded.instances.push_back(pass.instances);
        }

        return recorded;
    }

    static constexpr math::Rect2D kArea{10.0F, 10.0F, 60.0F, 40.0F};
    static constexpr std::array<HaylenVec2, 3> kTriangle{{{20.0F, 20.0F}, {60.0F, 20.0F}, {40.0F, 45.0F}}};

    // Has the plugin of C record its puppet of two images, whose hat lies 32 units and more above its feet.
    void recordPuppet(HaylenHandle body, HaylenHandle hat, HaylenHandle normalMap) {
        const std::vector<std::uint8_t>& shader = test::MaterialShaders::tint();
        ASSERT_EQ(haze.record(hazeObject.self, {shader.data(), shader.size()}, body, hat, normalMap, nullptr), HAYLEN_RESULT_OK);
    }

    test::EngineFixture fixture{std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.appPlugins = {{.id = "c-haze", .entry = &haylen_plugin_c_haze}}}};
    HaylenObject hazeObject = fixture.engine().findObject(core::Names::intern(TEST_HAZE_SERVICE));
    const TestHazeTable& haze = *static_cast<const TestHazeTable*>(hazeObject.table);
    graphics::TexturesClient textures = fixture.engine().getClient<graphics::TexturesClient>();
    DrawLists2DClient lists = fixture.engine().getClient<DrawLists2DClient>();
    Canvases2DClient canvases = fixture.engine().getClient<Canvases2DClient>();
    PolygonShapes2DClient polygons = fixture.engine().getClient<PolygonShapes2DClient>();
};

// A glass of a draw list takes the stops of a progressive blur, which add the passes of its sizes, and refuses more stops than a blur holds and a stream that no plugin opened.
TEST_F(DrawLists2DTest, BlursProgressivelyBehindAGlass) {
    const std::array<HaylenGraphics2DDrawLists2DBlurStop, 2> stops{DrawLists2DClient::BlurStop::toC({.offset = 0.0F, .radius = 0.0F}), DrawLists2DClient::BlurStop::toC({.offset = 1.0F, .radius = 24.0F})};
    // clang-format off
    const auto draw = [&](std::span<const HaylenGraphics2DDrawLists2DBlurStop> given) {
        const HaylenHandle list = lists.create(0, {.capacity = 1});
        DrawLists2DClient::BlurMap map{.to = {0.0F, 1.0F}, .stops = given};
        lists.addGlass(list, {.bounds = kArea}, {.saturation = 1.0F, .brightness = 1.0F, .blurMap = map});
        test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
            canvases.beginScreen({.order = 0, .sort = Canvases2DClient::Sort::Layer});
            canvases.draw(list);
        });
        lists.release(list);
        return record().stats.passes;
    };
    // clang-format on
    EXPECT_GT(draw(stops), draw({}));
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    const HaylenHandle list = lists.create(0, {.capacity = 1});
    const std::array<HaylenGraphics2DDrawLists2DBlurStop, 9> many{};
    EXPECT_THROW(lists.addGlass(list, {.bounds = kArea}, {.blurMap = {.to = {0.0F, 1.0F}, .stops = many}}), core::ContractError);
    EXPECT_THROW(lists.addGlass(list, {.bounds = kArea}, {.blurMap = {.kind = DrawLists2DClient::BlurKind::Map, .stops = stops, .plugin = "camera", .stream = "preview"}}), core::ContractError);
    lists.release(list);
}

// A draw of a list takes the material of a plugin as a draw of the renderer does, and keeps drawing with it after the plugin released it.
TEST_F(DrawLists2DTest, DrawsWithTheMaterialsOfPlugins) {
    const Materials2DClient materials = fixture.engine().getClient<Materials2DClient>();
    const HaylenHandle material = materials.create(0, {.shader = std::as_bytes(std::span(test::MaterialShaders::tint()))});
    const std::array<float, 1> strength{0.5F};
    materials.set(material, "strength", strength);
    EXPECT_THROW(materials.set(material, "missing", strength), core::ContractError);

    const HaylenHandle list = lists.create(0, {.capacity = 3});
    lists.addShape(list, {.bounds = kArea, .sweep = 6.283F, .color = math::Color::white()});
    lists.addShape(list, {.bounds = kArea, .sweep = 6.283F, .color = math::Color::white(), .material = material});
    const std::array<std::uint32_t, 3> indices{0, 1, 2};
    lists.addMesh(list, 0, {.points = kTriangle, .indices = indices, .tint = math::Color::white(), .material = material});
    materials.release(material);
    EXPECT_THROW(lists.addShape(list, {.bounds = kArea, .sweep = 6.283F, .material = material}), core::ContractError);

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
        canvases.beginScreen({.order = 0, .sort = Canvases2DClient::Sort::Layer});
        canvases.draw(list);
    });
    // clang-format on
    const Recorded sent = record();

    Material2D tint(graphics::Shader::parse(test::MaterialShaders::tint()));
    tint.set("strength", 0.5F);
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&tint, &indices](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        std::array<MeshVertex2D, 3> vertices{};
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            vertices[index] = {.position = {kTriangle[index].x, kTriangle[index].y}, .color = math::Color::white()};
        }

        renderer.beginScreen();
        renderer.drawShape({.bounds = kArea});
        renderer.drawShape({.bounds = kArea}, {.material = tint});
        renderer.drawMesh({}, vertices, indices, {.order = {.material = tint}});
    });
    // clang-format on
    const Recorded drawn = record();
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(sent.stats.drawCalls, drawn.stats.drawCalls);
    EXPECT_EQ(sent.draws, drawn.draws);
    EXPECT_EQ(sent.instances, drawn.instances);

    EXPECT_THROW(static_cast<void>(materials.create(0, {.shader = {}})), core::ContractError);
}

// A puppet of a plugin stands among the sprites of the app as one thing: the canvas sorts it by its feet, while its images keep their order, and a list that draws in the default order sorts each image alone.
TEST_F(DrawLists2DTest, SortsAPlacedListByItsFeetAmongTheDrawsOfTheCanvas) {
    const HaylenHandle body = textures.create(0, {.width = 4, .height = 4, .format = gpu::PixelFormat::Rgba8});
    const HaylenHandle hat = textures.create(0, {.width = 4, .height = 4, .format = gpu::PixelFormat::Rgba8});
    const graphics::Texture tree = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    recordPuppet(body, hat, 0);
    // clang-format off
    const auto drawCalls = [&](bool withTree) {
        return test::FrameRenderer::renderOnce(fixture, [&, withTree](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(Camera2D{}, {.sort = Renderer2D::SortMode::Y});
            EXPECT_EQ(haze.drawPuppet(hazeObject.self, {0.0F, 60.0F}, nullptr), HAYLEN_RESULT_OK);
            EXPECT_EQ(haze.drawPuppet(hazeObject.self, {0.0F, 50.0F}, nullptr), HAYLEN_RESULT_OK);
            if (withTree) {
                renderer.draw({.texture = tree, .position = {0.0F, 55.0F}});
            }
        }).drawCalls;
    };
    // clang-format on

    // Sorted one by one, the two hats would share one draw and the two bodies the next one.
    EXPECT_EQ(drawCalls(false), 4U);
    EXPECT_EQ(drawCalls(true), 5U) << "The tree draws between the two puppets.";
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(haze.drawPuppet(hazeObject.self, {}, nullptr), HAYLEN_RESULT_INVALID) << "No canvas is open between two frames.";
    textures.release(body);
    textures.release(hat);
}

// The image of a group inside a placed list, such as one that a filter grades, stands where the list stands.
TEST_F(DrawLists2DTest, SortsTheGroupsOfAPlacedListWithIt) {
    const HaylenHandle picture = textures.create(0, {.width = 4, .height = 4, .format = gpu::PixelFormat::Rgba8});
    const graphics::Texture tree = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    const std::array<float, 20> halved{0.5F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.5F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};
    const HaylenHandle list = lists.create(0, {.capacity = 3});
    lists.pushFilter(list, halved);
    lists.addImage(list, picture, {.area = {-2.0F, -4.0F, 4.0F, 4.0F}, .tint = math::Color::white()});
    lists.popFilter(list);

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{}, {.sort = Renderer2D::SortMode::Y});
        renderer.draw({.texture = tree, .position = {0.0F, 40.0F}});
        renderer.draw({.texture = tree, .position = {0.0F, 60.0F}});
        Canvases2DClient::Placement placement = canvases.getDefaultPlacement();
        placement.position = {0.0F, 50.0F};
        canvases.drawPlaced(list, placement);
    });
    // clang-format on
    EXPECT_EQ(stats.drawCalls, 4U) << "The group draws its image and its result between the two trees.";
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    lists.release(list);
    textures.release(picture);
}

// Light reaches the images of a placed list by their normal maps and by the light mask of the list, as it reaches the sprites of the app.
TEST_F(DrawLists2DTest, LightsAPlacedListAsTheSpritesOfTheApp) {
    const HaylenHandle picture = textures.create(0, {.width = 4, .height = 4, .format = gpu::PixelFormat::Rgba8});
    const HaylenHandle list = lists.create(0, {.capacity = 1});
    // clang-format off
    const auto countImages = [&](HaylenHandle normalMap, const std::function<void(Canvases2DClient::Order&)>& change) {
        lists.clear(list);
        lists.addImage(list, picture, {.area = {-8.0F, -8.0F, 16.0F, 16.0F}, .tint = math::Color::white(), .normalMap = normalMap});
        static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(Camera2D{}, {.ambientLight = math::Color{0.2F, 0.2F, 0.3F, 1.0F}});
            Canvases2DClient::Placement placement = canvases.getDefaultPlacement();
            change(placement.order);
            canvases.drawPlaced(list, placement);
            renderer.drawLight({.position = {0.0F, 0.0F}, .radius = 100.0F});
        }));
        const std::vector<gpu::NullDevice::PassRecord>& passes = fixture.device().getGpu().getLastFrame().passes;
        return passes.empty() ? std::size_t{0} : passes.front().colors;
    };
    // clang-format on

    // A scene whose draws take the light alike fills one image, one that glows two, and a normal map or a light mask of its own four.
    EXPECT_EQ(countImages(0, [](Canvases2DClient::Order&) {}), 1U);
    EXPECT_EQ(countImages(0, [](Canvases2DClient::Order& order) { order.emission = 1.0F; }), 2U);
    EXPECT_EQ(countImages(picture, [](Canvases2DClient::Order&) {}), 4U);
    EXPECT_EQ(countImages(0, [](Canvases2DClient::Order& order) { order.lightMask = 2; }), 4U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    Canvases2DClient::Placement placement = canvases.getDefaultPlacement();
    placement.order.lightMask = 256;
    EXPECT_THROW(canvases.drawPlaced(list, placement), core::ContractError);
    lists.release(list);
    textures.release(picture);
}

// A glass takes the material of its shape, so one that its plugin released is refused like that of a shape.
TEST_F(DrawLists2DTest, ShadesAGlassWithTheMaterialOfItsShape) {
    const Materials2DClient materials = fixture.engine().getClient<Materials2DClient>();
    const HaylenHandle material = materials.create(0, {.shader = std::as_bytes(std::span(test::MaterialShaders::tint()))});
    const HaylenHandle list = lists.create(0, {.capacity = 1});
    const DrawLists2DClient::Glass glass{.saturation = 1.0F, .brightness = 1.0F};
    lists.addGlass(list, {.bounds = kArea, .sweep = 6.283F, .color = math::Color::white(), .material = material}, glass);
    materials.release(material);
    EXPECT_THROW(lists.addGlass(list, {.bounds = kArea, .sweep = 6.283F, .material = material}, glass), core::ContractError);
    lists.release(list);
}

TEST_F(DrawLists2DTest, DrawsTheSameFrameAsTheCommandsOfTheRenderer) {
    const HaylenHandle list = lists.create(0, {.capacity = 8});
    const std::array<HaylenGraphics2DDrawLists2DShadow, 1> shadows{DrawLists2DClient::Shadow::toC({.offset = {0.0F, 2.0F}, .blur = 6.0F, .color = math::Color::black()})};
    lists.addShape(list, {.kind = DrawLists2DClient::ShapeKind::Ellipse, .bounds = kArea, .sweep = 6.283F, .color = math::Color::white(), .blend = DrawLists2DClient::Blend::Additive});
    lists.pushClip(list, kArea, 4.0F);
    lists.addBox(list, kArea, {.color = math::Color::white(), .radii = {6.0F, 6.0F, 6.0F, 6.0F}, .corner = DrawLists2DClient::CornerShape::Continuous, .borderWidths = {1.0F, 1.0F, 1.0F, 1.0F}, .borderColor = math::Color::black(), .shadows = shadows});
    lists.addPolygon(list, kTriangle, math::Color::black());
    lists.popClip(list);
    lists.addPolyline(list, kTriangle, {.width = 2.0F, .color = math::Color::white(), .join = DrawLists2DClient::Join::Miter, .cap = DrawLists2DClient::Cap::Square, .closed = true});

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
        canvases.beginScreen({.order = 0, .sort = Canvases2DClient::Sort::Layer});
        canvases.draw(list);
    });
    // clang-format on
    const Recorded sent = record();

    DrawList2D direct;
    direct.add<DrawList2D::Shape>() = {.shape = {.kind = Shape2D::Kind::Ellipse, .bounds = kArea, .sweep = 6.283F, .color = math::Color::white()}, .blend = graphics::BlendMode::Type::Additive};
    direct.add<DrawList2D::PushClip>() = {.rect = kArea, .radius = 4.0F};
    DrawList2D::Box& box = direct.add<DrawList2D::Box>();
    box.rect = kArea;
    box.box.background.color = math::Color::white();
    for (Box2D::Corner& corner : box.box.corners) {
        corner = {.radius = {6.0F, 6.0F}, .shape = Box2D::CornerShape::Continuous};
    }
    box.box.setBorder(1.0F, math::Color::black());
    box.box.shadows = {{.offset = {0.0F, 2.0F}, .blur = 6.0F, .color = math::Color::black()}};
    direct.add<DrawList2D::Polygon>() = {.points = {{20.0F, 20.0F}, {60.0F, 20.0F}, {40.0F, 45.0F}}, .color = math::Color::black()};
    static_cast<void>(direct.add<DrawList2D::PopClip>());
    direct.add<DrawList2D::Polyline>() = {.points = {{20.0F, 20.0F}, {60.0F, 20.0F}, {40.0F, 45.0F}}, .width = 2.0F, .color = math::Color::white(), .join = Stroke2D::Join::Miter, .cap = Stroke2D::Cap::Square, .closed = true};

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&direct](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.drawList(direct);
    });
    // clang-format on
    const Recorded drawn = record();

    EXPECT_EQ(sent.draws, drawn.draws);
    EXPECT_EQ(sent.instances, drawn.instances);
    EXPECT_GT(sent.stats.drawCalls, 0U);
    EXPECT_EQ(sent.stats.drawCalls, drawn.stats.drawCalls);
    EXPECT_EQ(sent.stats.vertices, drawn.stats.vertices);
    lists.release(list);
}

// A shape and a box of a list take the polygon of a plugin as their form, draw as the same commands of the renderer do, and follow the progress of a morph that moves after the list recorded it.
TEST_F(DrawLists2DTest, DrawsThePolygonsOfPluginsAtTheirProgress) {
    const HaylenHandle star = polygons.create(0, {.kind = PolygonShapes2DClient::Kind::Star, .points = 8, .innerRadius = 0.7F, .rounding = 0.1F});
    const HaylenHandle circle = polygons.create(0, {.kind = PolygonShapes2DClient::Kind::Circle});
    const HaylenHandle morph = polygons.createMorph(0, star, circle, {.progress = 0.25F});
    const HaylenHandle list = lists.create(0, {.capacity = 2});
    lists.addShape(list, {.bounds = kArea, .color = math::Color::white(), .polygon = morph});
    lists.addBox(list, kArea, {.color = math::Color::black(), .polygon = star});

    auto direct = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 8, .innerRadius = 0.7F, .rounding = 0.1F}), math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Circle}));
    Box2D box;
    box.background.color = math::Color::black();
    box.polygon = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 8, .innerRadius = 0.7F, .rounding = 0.1F}));
    for (const float progress : {0.25F, 0.8F}) {
        polygons.setProgress(morph, progress);
        direct->setProgress(progress);
        // clang-format off
        test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
            canvases.beginScreen({.order = 0, .sort = Canvases2DClient::Sort::Layer});
            canvases.draw(list);
        });
        const Recorded sent = record();
        test::FrameRenderer::renderOnce(fixture, [&direct, &box](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginScreen();
            renderer.drawShape({.bounds = kArea, .polygon = direct});
            renderer.drawBox(kArea, box);
        });
        // clang-format on
        const Recorded drawn = record();
        EXPECT_GT(sent.stats.vertices, 0U);
        EXPECT_EQ(sent.stats.vertices, drawn.stats.vertices);
        EXPECT_EQ(sent.stats.drawCalls, drawn.stats.drawCalls);
        EXPECT_EQ(polygons.contains(morph, kArea, {15.0F, 30.0F}), direct->contains(kArea, {15.0F, 30.0F}));
    }

    EXPECT_TRUE(polygons.contains(star, kArea, {40.0F, 30.0F}));
    EXPECT_FALSE(polygons.contains(star, kArea, {11.0F, 11.0F}));

    // The list keeps a shape that the plugin released, and a new draw refuses it.
    polygons.release(morph);
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
        canvases.beginScreen({.order = 0, .sort = Canvases2DClient::Sort::Layer});
        canvases.draw(list);
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_THROW(lists.addShape(list, {.bounds = kArea, .polygon = morph}), core::ContractError);
    EXPECT_THROW(polygons.setProgress(morph, 0.5F), core::ContractError);
    lists.release(list);
}

// A plugin shows a whole continent or one pixel of a sprite, so its camera has no limits of zoom.
TEST_F(DrawLists2DTest, ShowsAWorldAtAnyZoomOfItsCamera) {
    math::Vec2 whole{};
    math::Vec2 far{};
    math::Vec2 near{};
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        const Renderer2D& renderer = engine.getService<Renderer2D>();
        canvases.beginWorld({.zoom = 1.0F}, {});
        whole = renderer.getCanvasBounds().getSize();
        canvases.beginWorld({.zoom = 0.0078125F}, {});
        far = renderer.getCanvasBounds().getSize();
        canvases.beginWorld({.zoom = 64.0F}, {});
        near = renderer.getCanvasBounds().getSize();
        EXPECT_THROW(canvases.beginWorld({.zoom = 0.0F}, {}), core::ContractError);
    });
    // clang-format on
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FLOAT_EQ(far.x, whole.x * 128.0F);
    EXPECT_FLOAT_EQ(near.x, whole.x / 64.0F);
}

TEST_F(DrawLists2DTest, RefusesPolygonsThatEncloseNoAreaAndEndsThemWithTheirOwner) {
    const std::array<HaylenGraphics2DPolygonShapes2DVertex, 4> crossed{PolygonShapes2DClient::Vertex::toC({.position = {0.0F, 0.0F}}), PolygonShapes2DClient::Vertex::toC({.position = {1.0F, 1.0F}}), PolygonShapes2DClient::Vertex::toC({.position = {1.0F, 0.0F}}), PolygonShapes2DClient::Vertex::toC({.position = {0.0F, 1.0F}})};
    EXPECT_THROW(static_cast<void>(polygons.create(0, {.kind = PolygonShapes2DClient::Kind::Custom, .vertices = crossed})), core::ContractError);
    EXPECT_THROW(static_cast<void>(polygons.create(0, {.kind = PolygonShapes2DClient::Kind::Regular, .points = 2})), core::ContractError);
    EXPECT_THROW(static_cast<void>(polygons.create(0, {.kind = static_cast<PolygonShapes2DClient::Kind>(40)})), core::ContractError);

    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle pill = polygons.create(owner, {.kind = PolygonShapes2DClient::Kind::Pill});
    EXPECT_TRUE(polygons.contains(pill, kArea, {40.0F, 30.0F}));
    lifetimes.end(owner);
    EXPECT_THROW(static_cast<void>(polygons.contains(pill, kArea, {40.0F, 30.0F})), core::ContractError);
}

TEST_F(DrawLists2DTest, LaysTextOutOnceInAFamilyOfTheFontLibrary) {
    const HaylenHandle list = lists.create(0, {});
    lists.addText(list, "Score 12", {.family = "default", .size = 24.0F, .color = math::Color::white(), .position = {8.0F, 8.0F}});
    EXPECT_THROW(lists.addText(list, "Score 12", {.family = "missing", .size = 24.0F}), core::ContractError);

    // A plugin measures the text before it places what stands around it.
    const math::Vec2 line = lists.measureText("Score 12", {.family = "default", .size = 24.0F});
    const math::Vec2 wrapped = lists.measureText("Score 12", {.family = "default", .size = 24.0F, .maxWidth = line.x * 0.7F});
    EXPECT_GT(line.x, 24.0F);
    EXPECT_GT(wrapped.y, line.y);

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, list](core::Engine&) {
        canvases.beginScreen({});
        canvases.draw(list);
    });
    // clang-format on

    EXPECT_GT(fixture.engine().getService<Renderer2D>().getStats().drawCalls, 0U);
    lists.release(list);
}

TEST_F(DrawLists2DTest, DrawsTheNewestFrameOfAVideoStreamWithoutRecordingAgain) {
    const std::shared_ptr<platform::VideoStream> stream = fixture.engine().getService<platform::PlatformPlugin>().getStreams().openVideo("draw-lists", "frames", platform::VideoStream::Format::Rgba8, 0, 0);
    const std::vector<std::byte> small(4U * 2U * 4U, std::byte{255});
    stream->push(small.data(), 4, 2, 16, 0.0);

    const HaylenHandle list = lists.create(0, {});
    lists.addStream(list, {.plugin = "draw-lists", .name = "frames", .area = kArea, .tint = math::Color::white()});
    try {
        lists.addStream(list, {.plugin = "draw-lists", .name = "missing", .area = kArea, .tint = math::Color::white()});
        FAIL() << "A list recorded a stream that no native part opened.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_INVALID);
    }

    // clang-format off
    const auto draw = [this, list](core::Engine&) {
        canvases.beginScreen({});
        canvases.draw(list);
    };
    // clang-format on
    EXPECT_GT(test::FrameRenderer::renderOnce(fixture, draw).drawCalls, 0U);
    EXPECT_EQ(stream->getExternalTexture()->getFrameCount(), 1U);

    const std::vector<std::byte> large(8U * 4U * 4U, std::byte{128});
    stream->push(large.data(), 8, 4, 32, 1.0);
    EXPECT_GT(test::FrameRenderer::renderOnce(fixture, draw).drawCalls, 0U);
    EXPECT_EQ(stream->getExternalTexture()->getFrameCount(), 2U);
    EXPECT_EQ(stream->getExternalTexture()->getTexture(fixture.engine().getGraphics()).getWidth(), 8);
    lists.release(list);
}

TEST_F(DrawLists2DTest, RefusesAListThatLeftAScopeOpen) {
    const HaylenHandle list = lists.create(0, {});
    try {
        lists.popFade(list);
        FAIL() << "A fade ended that never began.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_INVALID);
    }

    lists.pushFilter(list, std::array<float, 20>{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F});
    HaylenResult refusal = HAYLEN_RESULT_OK;

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, list, &refusal](core::Engine&) {
        canvases.beginScreen({});
        try {
            canvases.draw(list);
        } catch (const core::ContractError& failure) {
            refusal = failure.getResult();
        }
    });
    // clang-format on

    EXPECT_EQ(refusal, HAYLEN_RESULT_INVALID);
    lists.release(list);
}

TEST_F(DrawLists2DTest, ForgetsTheListsOfAnOwnerThatEnded) {
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle list = lists.create(owner, {});
    lists.addPolygon(list, kTriangle, math::Color::white());
    lifetimes.end(owner);

    try {
        lists.clear(list);
        FAIL() << "A list of an owner that ended took a call.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_STALE);
    }
}

// Every value of the enums of the contract names a value of the enum of the engine that the lists convert it to.
TEST_F(DrawLists2DTest, ConvertsEveryValueOfTheContractEnums) {
    for (const DrawLists2DClient::Blend value : core::EnumNames<DrawLists2DClient::Blend>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<graphics::BlendMode::Type>(value, "blend")));
    }
    for (const DrawLists2DClient::ShapeKind value : core::EnumNames<DrawLists2DClient::ShapeKind>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Shape2D::Kind>(value, "shape kind")));
    }
    for (const DrawLists2DClient::Join value : core::EnumNames<DrawLists2DClient::Join>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Stroke2D::Join>(value, "join")));
    }
    for (const DrawLists2DClient::Cap value : core::EnumNames<DrawLists2DClient::Cap>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Stroke2D::Cap>(value, "cap")));
    }
    for (const DrawLists2DClient::FillRule value : core::EnumNames<DrawLists2DClient::FillRule>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<math::Polygon2D::FillRule>(value, "fill rule")));
    }
    for (const DrawLists2DClient::TextureMode value : core::EnumNames<DrawLists2DClient::TextureMode>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Stroke2D::TextureMode>(value, "texture mode")));
    }
    for (const Paths2DClient::Verb value : core::EnumNames<Paths2DClient::Verb>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Path2D::Verb>(value, "command of a path")));
    }
    for (const DrawLists2DClient::CornerShape value : core::EnumNames<DrawLists2DClient::CornerShape>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Box2D::CornerShape>(value, "corner shape")));
    }
    for (const DrawLists2DClient::BorderStyle value : core::EnumNames<DrawLists2DClient::BorderStyle>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Box2D::BorderStyle>(value, "border style")));
    }
    for (const DrawLists2DClient::BorderAlign value : core::EnumNames<DrawLists2DClient::BorderAlign>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Box2D::BorderAlign>(value, "border alignment")));
    }
    for (const DrawLists2DClient::TextAlignment value : core::EnumNames<DrawLists2DClient::TextAlignment>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<text::Alignment>(value, "text alignment")));
    }
    for (const Canvases2DClient::Sort value : core::EnumNames<Canvases2DClient::Sort>::values()) {
        EXPECT_NO_THROW(static_cast<void>(core::ContractEnums::convert<Renderer2D::SortMode>(value, "sort")));
    }

    EXPECT_THROW(static_cast<void>(core::ContractEnums::convert<Shape2D::Kind>(static_cast<DrawLists2DClient::ShapeKind>(9), "shape kind")), core::ContractError);
}

} // namespace haylen::graphics2d
