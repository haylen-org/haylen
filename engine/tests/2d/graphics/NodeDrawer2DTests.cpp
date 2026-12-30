#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "haylen/2d/animation/Animator2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/NodeDrawer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/particles/EmitterConfig2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/SkeletonFiles.hpp"
#include "support/TestFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::graphics2d {

class NodeDrawer2DTest : public ::testing::Test {
  protected:
    NodeDrawer2DTest() : fixture({{"content/units/tank.png", png(16, 16)}}) {}

    [[nodiscard]] static std::string png(int width, int height) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(width, height, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] nodes::NodesPlugin& getNodes() {
        return fixture.engine().getService<nodes::NodesPlugin>();
    }

    [[nodiscard]] Graphics2DPlugin& getGraphics() {
        return fixture.engine().getService<Graphics2DPlugin>();
    }

    nodes::Component add(const nodes2d::Node2D& node, std::string_view type, const core::Json& options = core::Json::object()) {
        return node.addComponent(getNodes().getComponentTypes().find(type), options);
    }

    test::EngineFixture fixture;
};

TEST_F(NodeDrawer2DTest, DrawsVisibleNodesInOneBatchAndCullsTheOthers) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D row = tree->add({});
    for (int index = 0; index < 10; ++index) {
        static_cast<void>(add(row.add({.position = {static_cast<float>(index) * 400.0F, 0.0F}}), "sprite2d", {{"texture", "units/tank.png"}}));
    }

    const nodes2d::Node2D hidden = tree->add({.visible = false});
    static_cast<void>(add(hidden.add({}), "sprite2d", {{"texture", "units/tank.png"}}));

    Camera2D camera;
    camera.anchor = Camera2D::Anchor::TopLeft;
    std::size_t inside = 0;
    NodeDrawer2D::Result result;
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        fixture.engine().getService<Renderer2D>().beginWorld(camera);
        const math::Rect2D view = fixture.engine().getService<Renderer2D>().getCanvasBounds();
        for (int index = 0; index < 10; ++index) {
            inside += view.intersects(math::Rect2D::fromCenter({static_cast<float>(index) * 400.0F, 0.0F}, {16.0F, 16.0F})) ? 1U : 0U;
        }

        result = getGraphics().drawTree(*tree);
    });
    // clang-format on

    EXPECT_GT(inside, 0U);
    EXPECT_LT(inside, 10U);
    EXPECT_EQ(result.drawn, inside);
    EXPECT_EQ(result.culled, 10U - inside);
    EXPECT_EQ(stats.sprites, inside);
    EXPECT_EQ(stats.drawCalls, 1U);
}

// A tree drawn small shows the nodes that the transform around it brings into the view.
TEST_F(NodeDrawer2DTest, DrawsTheNodesThatATransformBringsIntoTheView) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    for (int index = 0; index < 10; ++index) {
        static_cast<void>(add(tree->add({.position = {static_cast<float>(index) * 400.0F, 0.0F}}), "sprite2d", {{"texture", "units/tank.png"}}));
    }

    Camera2D camera;
    camera.anchor = Camera2D::Anchor::TopLeft;
    NodeDrawer2D::Result result;
    // clang-format off
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
        renderer.beginWorld(camera);
        renderer.pushTransform(math::Transform2D::scaling({0.1F, 0.1F}));
        result = getGraphics().drawTree(*tree);
    }));
    // clang-format on
    EXPECT_EQ(result.drawn, 10U);
    EXPECT_EQ(result.culled, 0U);
}

// Particles draw by where they flew: those of a node outside the view that reach into it draw, and those of a node inside the view that all left it do not, nor those of a turned node far away.
TEST_F(NodeDrawer2DTest, LeavesOutTheParticlesThatNobodySees) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    // clang-format off
    const auto throwOne = [&](math::Vec2 place, float speed, float rotation) {
        const nodes::Component particles = add(tree->add({.position = place, .rotation = rotation}), "particles2d");
        plugin.setEmitter(particles, {.texture = texture, .rate = 0.0F, .lifetime = {60.0F, 60.0F}, .speed = {speed, speed}, .direction = 0.0F, .spread = 0.0F});
        plugin.getEmitter(particles)->burst(1);
    };
    // clang-format on
    throwOne({-9000.0F, 0.0F}, 9000.0F, 0.0F);
    throwOne({0.0F, 0.0F}, 9000.0F, 0.0F);
    throwOne({9000.0F, 0.0F}, 0.0F, 1.0F);
    fixture.frames(60);

    NodeDrawer2D::Result result;
    // clang-format off
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        fixture.engine().getService<Renderer2D>().beginWorld(Camera2D());
        result = getGraphics().drawTree(*tree);
    }));
    // clang-format on
    EXPECT_EQ(result.drawn, 1U);
    EXPECT_EQ(result.culled, 2U);
}

// Endless particles that no view shows run until they took their room once and then hold still, and go on with their whole plume where their node stands before a view shows them again. Particles that end run to their end, and so do a burst that code asks for and particles told to run everywhere.
TEST_F(NodeDrawer2DTest, PausesTheEndlessParticlesThatNobodySees) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    using Cycle = particles2d::EmitterConfig2D::Cycle;
    // clang-format off
    const auto light = [&](const nodes2d::Node2D& node, Cycle cycle, const core::Json& values = core::Json::object()) {
        const nodes::Component particles = add(node, "particles2d", values);
        plugin.setEmitter(particles, {.texture = texture, .rate = 200.0F, .cycle = cycle, .duration = 0.2F, .lifetime = {0.2F, 0.2F}, .speed = {100.0F, 100.0F}});
        return plugin.getEmitter(particles);
    };
    const auto play = [&](int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
                fixture.engine().getService<Renderer2D>().beginWorld(Camera2D());
                static_cast<void>(getGraphics().drawTree(*tree));
            }));
        }
    };
    // clang-format on
    nodes2d::Node2D torch = tree->add({.position = {9000.0F, 0.0F}});
    const auto endless = light(torch, Cycle::Endless);
    const auto once = light(tree->add({.position = {9000.0F, 0.0F}}), Cycle::Once);
    const auto everywhere = light(tree->add({.position = {9000.0F, 0.0F}}), Cycle::Endless, {{"pauseOffscreen", false}});
    const auto shown = light(tree->add({}), Cycle::Endless);
    const auto onceShown = light(tree->add({}), Cycle::Once);
    std::array<int, 2> ends{};
    for (int frame = 0; frame < 60; ++frame) {
        play(1);
        ends[0] += once->isAlive() ? 1 : 0;
        ends[1] += onceShown->isAlive() ? 1 : 0;
    }

    EXPECT_NEAR(ends[0], ends[1], 1);
    EXPECT_GT(ends[0], 12);
    EXPECT_LT(endless->getCycleTime(), 0.3);
    EXPECT_GT(endless->getCount(), 20U);
    EXPECT_FALSE(once->isAlive());
    EXPECT_GT(everywhere->getCycleTime(), 0.9);
    EXPECT_GT(shown->getCycleTime(), 0.9);

    const std::size_t steady = endless->getCount();
    endless->burst(50);
    EXPECT_EQ(endless->getCount(), steady + 50);
    play(30);
    EXPECT_LT(endless->getCount(), steady + 10);

    const double held = endless->getCycleTime();
    torch.setPosition({100.0F, 0.0F});
    play(1);
    EXPECT_DOUBLE_EQ(endless->getCycleTime(), held);
    EXPECT_GT(endless->getCount(), 20U);
    for (const math::Vec2 position : endless->getPositions()) {
        EXPECT_LT(math::Vec2::distance(position, {100.0F, 0.0F}), 25.0F);
    }

    play(10);
    EXPECT_NEAR(endless->getCycleTime(), held + 10.0 / 60.0, 1e-3);
}

// Particles that paused beside the view come into it once their emitter, their effect or their node changes so that they reach it, and an emitter that starts again fills up out of view.
TEST_F(NodeDrawer2DTest, WakesPausedParticlesWhoseRoomChanges) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    NodeDrawer2D::Result result;
    // clang-format off
    const auto play = [&](int frames) {
        for (int frame = 0; frame < frames; ++frame) {
            static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
                fixture.engine().getService<Renderer2D>().beginWorld(Camera2D());
                result = getGraphics().drawTree(*tree);
            }));
        }
    };
    const auto jet = [&](float speed, float direction) {
        return particles2d::EmitterConfig2D{.texture = texture, .rate = 200.0F, .lifetime = {0.2F, 0.2F}, .speed = {speed, speed}, .direction = direction, .spread = 0.0F};
    };
    using Change = std::function<void(nodes2d::Node2D&, const nodes::Component&)>;
    const std::vector<std::pair<std::string_view, Change>> changes{
        {"emitter", [&](nodes2d::Node2D&, const nodes::Component& particles) { plugin.setEmitter(particles, jet(30000.0F, 0.0F)); }},
        {"configuration", [&](nodes2d::Node2D&, const nodes::Component& particles) { plugin.getEmitter(particles)->setConfig(jet(30000.0F, 0.0F)); }},
        {"scale", [](nodes2d::Node2D& node, const nodes::Component&) { node.setScale({300.0F, 300.0F}); }}
    };
    // clang-format on
    for (const auto& [name, change] : changes) {
        nodes2d::Node2D node = tree->add({.position = {-5000.0F, 0.0F}});
        const nodes::Component particles = add(node, "particles2d");
        plugin.setEmitter(particles, jet(100.0F, 0.0F));
        play(40);
        EXPECT_EQ(result.drawn, 0U) << name;
        const double held = plugin.getEmitter(particles)->getCycleTime();
        play(5);
        EXPECT_DOUBLE_EQ(plugin.getEmitter(particles)->getCycleTime(), held) << name;

        change(node, particles);
        play(30);
        EXPECT_EQ(result.drawn, 1U) << name;
        node.destroy();
    }

    // A jet that points away from the view turns toward it with its node.
    nodes2d::Node2D node = tree->add({.position = {-5000.0F, 0.0F}});
    const nodes::Component particles = add(node, "particles2d");
    plugin.setEmitter(particles, jet(30000.0F, math::Math::kPi));
    play(40);
    EXPECT_EQ(result.drawn, 0U);
    node.setRotation(math::Math::kPi);
    play(30);
    EXPECT_EQ(result.drawn, 1U);

    node.setPosition({90000.0F, 0.0F});
    play(40);
    const std::shared_ptr<particles2d::ParticleEmitter2D> emitter = plugin.getEmitter(particles);
    const std::size_t steady = emitter->getCount();
    EXPECT_GT(steady, 20U);
    emitter->restart();
    EXPECT_EQ(emitter->getCount(), 0U);
    play(40);
    EXPECT_NEAR(static_cast<double>(emitter->getCount()), static_cast<double>(steady), 4.0);
}

// Particles that look the same at every turn rest under a node that turns evenly, as does a plume that nothing in the world acts on, and both come back as they would look without a rest. Any other plume runs on, and so does one whose node changes its speed.
TEST_F(NodeDrawer2DTest, RestsThroughTheTurnsThatKeepWhatParticlesShow) {
    using Config = particles2d::EmitterConfig2D;
    const particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    const Config jet{.texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4)), .rate = 200.0F, .lifetime = {0.2F, 0.2F}, .speed = {100.0F, 100.0F}, .direction = 0.0F, .spread = 0.0F};
    constexpr float kTurn = 0.1F;
    constexpr math::Vec2 kPlace{100.0F, 0.0F};
    // clang-format off
    const auto change = [](Config config, const std::function<void(Config&)>& edit) {
        edit(config);
        return config;
    };
    const Config falling = change(jet, [](Config& config) { config.gravity = {0.0F, 400.0F}; });
    const Config sparkles = change(falling, [](Config& config) { config.spread = math::Math::kTau; });
    const auto shaped = [&](const Config& config, Config::Shape shape) {
        return change(config, [shape](Config& edited) { edited.shape = shape; edited.shapeSize = {60.0F, 5.0F}; edited.shapeArc = {0.0F, 1.0F}; });
    };
    const std::vector<std::tuple<std::string_view, bool, Config>> cases{
        {"sparkles", true, sparkles},
        {"sparkles of a disc", true, shaped(sparkles, Config::Shape::Circle)},
        {"sparkles of a ring", true, shaped(sparkles, Config::Shape::Ring)},
        {"sparkles of a cone all around", true, shaped(sparkles, Config::Shape::Cone)},
        {"sparkles that start at an angle", true, change(sparkles, [](Config& config) { config.rotation = {0.5F, 0.5F}; })},
        {"sparkles along their way", true, change(sparkles, [](Config& config) { config.alignToVelocity = true; })},
        {"sparkles of a part of a ring", false, shaped(sparkles, Config::Shape::Arc)},
        {"sparkles of a box", false, shaped(sparkles, Config::Shape::Rectangle)},
        {"narrow cone that falls", false, shaped(falling, Config::Shape::Cone)},
        {"jet", true, jet},
        {"jet that starts at an angle", true, change(jet, [](Config& config) { config.rotation = {0.5F, 0.5F}; })},
        {"jet along its way", true, change(jet, [](Config& config) { config.alignToVelocity = true; })},
        {"jet that falls", false, falling},
        {"jet to a point of the world", false, change(jet, [](Config& config) { config.attractors.push_back({.strength = 50.0F, .space = Config::Attractor::Space::World}); })}
    };
    // clang-format on
    for (const auto& [name, rests, config] : cases) {
        SCOPED_TRACE(name);
        std::vector<std::shared_ptr<nodes::World>> worlds;
        std::vector<nodes2d::Node2D> turning;
        // The first emitter of every tree takes the same seed, so emitters that ran as long hold the same particles.
        // clang-format off
        const auto light = [&](const Config& settings, math::Vec2 place, bool pauses) {
            worlds.push_back(getNodes().createWorld());
            const nodes2d::Node2D node = worlds.back()->getTree<nodes2d::NodeTree2D>()->add({.position = place, .rotation = turning.empty() ? 0.0F : turning.front().getRotation()});
            const nodes::Component particles = add(node, "particles2d", {{"pauseOffscreen", pauses}});
            plugin.setEmitter(particles, settings);
            turning.push_back(node);
            return plugin.getEmitter(particles);
        };
        const auto play = [&](int frames, float turn) {
            for (int frame = 0; frame < frames; ++frame) {
                for (nodes2d::Node2D& node : turning) {
                    node.setRotation(node.getRotation() + turn);
                }

                static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
                    fixture.engine().getService<Renderer2D>().beginWorld(Camera2D());
                    for (const std::shared_ptr<nodes::World>& world : worlds) {
                        static_cast<void>(getGraphics().drawTree(*world->getTree<nodes2d::NodeTree2D>()));
                    }
                }));
            }
        };
        // clang-format on
        const auto rested = light(config, {9000.0F, 0.0F}, true);
        play(60, kTurn);
        const int ran = static_cast<int>(std::lround(rested->getCycleTime() * 60.0));
        EXPECT_EQ(ran < 30, rests);
        if (!rests) {
            continue;
        }

        // One emitter that never rests runs as long as the rested one did, and one without speed tells how far each particle fell.
        const auto running = light(config, kPlace, false);
        // clang-format off
        const Config standing = change(config, [](Config& edited) { edited.speed = {0.0F, 0.0F}; edited.shape = Config::Shape::Point; });
        // clang-format on
        const auto still = light(standing, kPlace, false);
        play(ran - 1, kTurn);
        turning.front().setPosition(kPlace);
        play(1, kTurn);
        ASSERT_EQ(rested->getCount(), running->getCount());
        ASSERT_EQ(still->getCount(), running->getCount());
        ASSERT_GT(running->getCount(), 20U);
        for (std::size_t index = 0; index < running->getCount(); ++index) {
            const particles2d::ParticleEmitter2D::Particle back = rested->getParticle(index);
            const particles2d::ParticleEmitter2D::Particle wanted = running->getParticle(index);
            const math::Vec2 middle = still->getParticle(index).position;
            EXPECT_NEAR(back.age, wanted.age, 1e-4F);
            EXPECT_NEAR(math::Vec2::distance(back.position, middle), math::Vec2::distance(wanted.position, middle), 0.05F);
            EXPECT_NEAR(back.sprite.size.x, wanted.sprite.size.x, 1e-3F);

            // Sparkles fly every way, so only a plume has one place for each particle, and only a picture that follows its way has another angle.
            const bool plume = config.spread == 0.0F;
            if (plume) {
                EXPECT_LT(math::Vec2::distance(back.position, wanted.position), 0.05F);
            }

            if (plume || !config.alignToVelocity) {
                EXPECT_NEAR(math::Math::wrapAngle(back.sprite.rotation - wanted.sprite.rotation), 0.0F, 1e-3F);
            }
        }

        // A node that stops leaves another plume, which the particles take before they rest again.
        turning.front().setPosition({9000.0F, 0.0F});
        play(60, kTurn);
        const double turned = rested->getCycleTime();
        play(5, kTurn);
        EXPECT_DOUBLE_EQ(rested->getCycleTime(), turned);
        play(60, 0.0F);
        const double stopped = rested->getCycleTime();
        EXPECT_GT(stopped, turned + 0.15);
        play(5, 0.0F);
        EXPECT_DOUBLE_EQ(rested->getCycleTime(), stopped);
    }
}

// A node just outside the view still draws while the glow of its sprite or the shadow of its text reaches into the view. The offset of a shadow keeps its length on the canvas when the node scales. A pick takes the sprite alone, without its glow.
TEST_F(NodeDrawer2DTest, KeepsTheNodesWhoseGlowOrShadowReachesIntoTheView) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    static_cast<void>(add(tree->add({.position = {-20.0F, 100.0F}}), "sprite2d", {{"texture", "units/tank.png"}}));
    const nodes2d::Node2D glowingNode = tree->add({.position = {-20.0F, 200.0F}});
    const nodes::Component glowing = add(glowingNode, "sprite2d", {{"texture", "units/tank.png"}});
    Sprite2D lit = getGraphics().getSprite(glowing);
    lit.effect.glowSize = 32.0F;
    getGraphics().setSprite(glowing, lit);
    static_cast<void>(add(tree->add({.position = {100.0F, -80.0F}}), "text2d", {{"text", "Tank"}}));
    static_cast<void>(add(tree->add({.position = {300.0F, -80.0F}}), "text2d", {{"text", "Tank"}, {"shadowOffset", {0.0F, 80.0F}}, {"shadowColor", "#FF000000"}}));
    static_cast<void>(add(tree->add({.position = {500.0F, -80.0F}, .scale = {0.25F, 0.25F}}), "text2d", {{"text", "Tank"}, {"shadowOffset", {0.0F, 80.0F}}, {"shadowColor", "#FF000000"}}));

    Camera2D camera;
    camera.anchor = Camera2D::Anchor::TopLeft;
    NodeDrawer2D::Result result;
    debug::Picking picking;
    picking.select({.owner = debug::Picking::ownerOf(tree.get()), .item = glowingNode.getKey()});
    // clang-format off
    static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
        renderer.beginWorld(camera);
        renderer.setPicking(&picking);
        result = getGraphics().drawTree(*tree);
        renderer.setPicking(nullptr);
    }));
    // clang-format on
    EXPECT_EQ(result.drawn, 3U);
    EXPECT_EQ(result.culled, 2U);
    ASSERT_TRUE(picking.getPlacement().has_value());
    const std::array<math::Vec2, 4>& outline = picking.getPlacement()->outline;
    EXPECT_FLOAT_EQ(outline[2].x - outline[0].x, 16.0F);
}

// A texture made in code shows until the settings name a path again, whatever label a plugin gave it and whatever filter the settings ask for, a view of a texture of the package is no file either, and the sprite that an animation shows writes its source back into the settings.
TEST_F(NodeDrawer2DTest, ShowsTexturesAndSpritesThatCodeGives) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D node = tree->add({.name = "tank"});
    nodes::Component sprite = add(node, "sprite2d", {{"texture", "units/tank.png"}, {"filter", "linear"}});
    EXPECT_EQ(getGraphics().getSprite(sprite).texture.getOptions().filter, graphics::Texture::Filter::Linear);

    const graphics::Texture made = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    getGraphics().setTexture(sprite, made);
    EXPECT_EQ(getGraphics().getSprite(sprite).texture, made);

    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::Texture tank = fixture.engine().getAssets().load<graphics::Texture>("texture", "units/tank.png");
    device.setTextureLabel(made, "https://example.com/tank.png");
    for (const graphics::Texture& texture : {made, device.createView(tank, {})}) {
        getGraphics().setTexture(sprite, texture);
        sprite.set("filter", core::Variant::fromString("nearest"));
        sprite.set("filter", core::Variant::fromString("linear"));
        EXPECT_EQ(getGraphics().getSprite(sprite).texture, texture);
        EXPECT_EQ(sprite.get("texture").getString(), "");
    }

    sprite.set("texture", core::Variant::fromString("units/tank.png"));
    EXPECT_EQ(getGraphics().getSprite(sprite).texture.getPath(), "units/tank.png");

    Sprite2D shown = getGraphics().getSprite(sprite);
    shown.source = {1.0F, 2.0F, 3.0F, 2.0F};
    getGraphics().setSprite(sprite, shown);
    const math::Vec4 source = sprite.get("source").getVec4();
    EXPECT_EQ(source, (math::Vec4{1.0F, 2.0F, 3.0F, 2.0F}));

    const nodes::Component text = add(tree->add({}), "text2d", {{"text", "Tank"}});
    try {
        getGraphics().setSprite(text, shown);
        FAIL() << "A text component took a sprite.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "This call needs a component of the type \"sprite2d\".");
    }

    EXPECT_THROW(getGraphics().setFont(text, nullptr), std::invalid_argument);
}

// The lights and occluders of nodes join a lit canvas alone, a light by its reach, which for a turned texture goes to its corners, and an occluder wherever it lies, and a frame that draws them again allocates nothing in the drawer.
TEST_F(NodeDrawer2DTest, DrawsTheLightsAndOccludersOfNodesInLitCanvases) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D hero = tree->add({.position = {100.0F, 100.0F}});
    static_cast<void>(add(hero, "sprite2d", {{"texture", "units/tank.png"}}));
    static_cast<void>(add(hero, "light2d", {{"radius", 50.0F}, {"castsShadows", true}}));
    static_cast<void>(add(tree->add({.position = {-60.0F, 100.0F}, .scale = {-2.0F, 1.0F}}), "light2d", {{"radius", 50.0F}}));
    static_cast<void>(add(tree->add({.position = {-60.0F, 200.0F}, .rotation = math::Math::kPi * 0.25F}), "light2d", {{"radius", 50.0F}, {"texture", "units/tank.png"}}));
    static_cast<void>(add(tree->add({.position = {-600.0F, 100.0F}}), "light2d", {{"radius", 50.0F}}));
    static_cast<void>(add(tree->add({.position = {-600.0F, 0.0F}}), "occluder2d", {{"points", {{0.0F, 0.0F}, {10.0F, 0.0F}}}, {"closed", false}}));
    static_cast<void>(add(tree->add({}), "occluder2d"));

    Camera2D camera;
    camera.anchor = Camera2D::Anchor::TopLeft;
    NodeDrawer2D::Result lit;
    NodeDrawer2D::Result plain;
    std::size_t allocations = 0;
    // clang-format off
    const auto draw = [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(camera, {.ambientLight = math::Color::black()});
        {
            const test::AllocationTracker tracker;
            lit = getGraphics().drawTree(*tree);
            allocations = tracker.getAllocations();
        }

        renderer.beginWorld(camera);
        plain = getGraphics().drawTree(*tree);
    };
    // clang-format on
    for (int frame = 0; frame < 4; ++frame) {
        static_cast<void>(test::FrameRenderer::renderOnce(fixture, draw));
    }

    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, draw);
    EXPECT_EQ(lit.drawn, 5U);
    EXPECT_EQ(lit.culled, 2U);
    EXPECT_EQ(plain.drawn, 1U);
    EXPECT_EQ(plain.culled, 0U);
    EXPECT_EQ(stats.lights, 3U);
    EXPECT_EQ(stats.occluders, 1U);
    EXPECT_EQ(allocations, 0U);
}

TEST_F(NodeDrawer2DTest, RefusesFramesThatTheirTextureCannotCut) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D node = tree->add({});
    EXPECT_THROW(static_cast<void>(add(node, "frame2d", {{"texture", "units/tank.png"}, {"size", {-1.0F, 4.0F}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(add(node, "frame2d", {{"texture", "units/tank.png"}, {"borders", {10.0F, 10.0F, 10.0F, 10.0F}}})), std::invalid_argument);
    EXPECT_TRUE(node.getComponents().empty());

    const nodes::Component frame = add(node, "frame2d", {{"texture", "units/tank.png"}, {"borders", {4.0F, 4.0F, 4.0F, 4.0F}}, {"size", {64.0F, 32.0F}}});
    EXPECT_TRUE(frame.isValid());
}

// Nine pieces that an atlas packs apart take the place of the source and the borders, and each piece draws as a sprite.
TEST_F(NodeDrawer2DTest, CutsFramesFromNinePieces) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D node = tree->add({});
    core::Json pieces = core::Json::array();
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            pieces.push_back({static_cast<float>(column) * 6.0F, static_cast<float>(row) * 6.0F, 4.0F, 4.0F});
        }
    }

    core::Json eight = pieces;
    eight.erase(eight.size() - 1);
    EXPECT_THROW(static_cast<void>(add(node, "frame2d", {{"texture", "units/tank.png"}, {"pieces", eight}})), std::invalid_argument);
    static_cast<void>(add(node, "frame2d", {{"texture", "units/tank.png"}, {"pieces", pieces}, {"size", {64.0F, 32.0F}}}));

    Camera2D camera;
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        fixture.engine().getService<Renderer2D>().beginWorld(camera);
        static_cast<void>(getGraphics().drawTree(*tree));
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 9U);
}

// A skeleton draws the pose of the animator of its node, and a node without a pose draws nothing.
TEST_F(NodeDrawer2DTest, DrawsThePoseOfTheAnimatorOfItsNode) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D hero = tree->add({.name = "Hero", .position = {100.0F, 100.0F}});
    static_cast<void>(add(hero, "skeleton2d", {{"layer", 2}}));
    const nodes2d::Node2D statue = tree->add({.name = "Statue"});
    static_cast<void>(add(statue, "skeleton2d"));
    static_cast<void>(add(statue, "animator2d"));
    animation2d::Animator2D animator(add(hero, "animator2d"));
    animator.setSkeleton(test::SkeletonFiles::load(fixture.engine().getGraphics()));
    EXPECT_THROW(static_cast<void>(add(hero, "sprite2d", {{"texture", "units/tank.png"}})), std::invalid_argument);

    // The body, the cape and the fist of the pose draw as one mesh of 4, 4 and 4 vertices.
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        fixture.engine().getService<Renderer2D>().beginScreen();
        static_cast<void>(getGraphics().drawTree(*tree));
    });
    // clang-format on
    EXPECT_EQ(stats.drawCalls, 1U);
    EXPECT_EQ(stats.vertices, 12U);
}

// The particles of an emitter are born at the world place of their node and advance with the frames while the node is on.
TEST_F(NodeDrawer2DTest, PlaysParticlesAtTheirNode) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D parent = tree->add({.position = {50.0F, 20.0F}});
    nodes2d::Node2D node = parent.add({.position = {5.0F, 0.0F}});
    const nodes::Component particles = add(node, "particles2d");
    particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    plugin.setEmitter(particles, {.texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4)), .rate = 600.0F});
    fixture.frames(10);

    const std::shared_ptr<particles2d::ParticleEmitter2D> emitter = plugin.getEmitter(particles);
    ASSERT_NE(emitter, nullptr);
    EXPECT_GT(emitter->getCount(), 0U);
    test::VectorExpectations::expectNear(emitter->position, {55.0F, 20.0F});

    node.setEnabled(false);
    const std::size_t count = emitter->getCount();
    fixture.frames(10);
    EXPECT_EQ(emitter->getCount(), count);

    // A node that moved while it was off leaves nothing along the way.
    plugin.setEmitter(particles, {.texture = emitter->getConfig().texture, .rate = 0.0F, .rateOverDistance = 1.0F, .lifetime = {10.0F, 10.0F}});
    node.setEnabled(true);
    fixture.frames(2);
    node.setEnabled(false);
    fixture.frames(1);
    node.setPosition({105.0F, 0.0F});
    node.setEnabled(true);
    fixture.frames(2);
    EXPECT_EQ(plugin.getEmitter(particles)->getCount(), 0U);

    // Two equal emitters of a tree never move alike, and the same tree made again moves as the first one did.
    std::array<std::array<math::Vec2, 2>, 2> velocities{};
    for (std::array<math::Vec2, 2>& pair : velocities) {
        const std::shared_ptr<nodes::World> made = getNodes().createWorld();
        for (math::Vec2& velocity : pair) {
            const nodes::Component torch = add(made->getTree<nodes2d::NodeTree2D>()->add({}), "particles2d");
            plugin.setEmitter(torch, {.texture = emitter->getConfig().texture, .rate = 0.0F, .speed = {50.0F, 50.0F}, .spread = 1.0F});
            plugin.getEmitter(torch)->burst(1);
            velocity = plugin.getEmitter(torch)->getParticle(0).velocity;
        }
    }

    EXPECT_NE(velocities[0][0], velocities[0][1]);
    EXPECT_EQ(velocities[0], velocities[1]);
}

// A fountain on a node that turned to its other side still sprays up and leans to that side, and one on a node upside down sprays down.
TEST_F(NodeDrawer2DTest, MirrorsParticlesWithTheirNode) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    particles2d::Particles2DPlugin& plugin = fixture.engine().getService<particles2d::Particles2DPlugin>();
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4));
    const std::array<std::pair<math::Vec2, math::Vec2>, 3> cases{{{{1.0F, 1.0F}, {30.0F, -40.0F}}, {{-1.0F, 1.0F}, {-30.0F, -40.0F}}, {{1.0F, -1.0F}, {30.0F, 40.0F}}}};
    for (const auto& [scale, velocity] : cases) {
        const nodes2d::Node2D node = tree->add({.scale = scale});
        const nodes::Component particles = add(node, "particles2d");
        plugin.setEmitter(particles, {.texture = texture, .rate = 600.0F, .speed = {50.0F, 50.0F}, .direction = std::atan2(-40.0F, 30.0F), .spread = 0.0F});
        fixture.frames(3);
        const std::shared_ptr<particles2d::ParticleEmitter2D> emitter = plugin.getEmitter(particles);
        ASSERT_GT(emitter->getCount(), 0U);
        EXPECT_NEAR(emitter->getParticle(0).velocity.x, velocity.x, 1e-2F);
        EXPECT_NEAR(emitter->getParticle(0).velocity.y, velocity.y, 1e-2F);
    }
}

} // namespace haylen::graphics2d
