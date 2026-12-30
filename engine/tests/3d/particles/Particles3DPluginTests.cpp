#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::particles3d {

// Plays an app with a drop in its package that sounds as it lands.
class Particles3DPluginTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> tone = test::TestFiles::wav(48000, 1, std::vector<float>(48000, 0.5F));
        return {
            {"content/effects/drop.particles3d", R"({"rate": 0, "observers": [{"condition": "age", "above": 0.1, "action": "sound", "sound": "tone.wav"}]})"},
            {"content/effects/tone.wav", std::string(tone.begin(), tone.end())},
        };
    }

    test::EngineFixture fixture{makeFiles()};
};

TEST_F(Particles3DPluginTest, PlaysTheSoundThatAnEffectOfAFileNames) {
    core::Engine& engine = fixture.engine();
    const auto effect = engine.getAssets().load<std::shared_ptr<ParticleEffect3D>>("particles3d", "effects/drop.particles3d");
    const std::shared_ptr<ParticleSystem3D> drops = engine.getService<Particles3DPlugin>().makeSystem(*effect);

    drops->getEmitter(0)->burst(1);
    drops->update(0.05F);
    EXPECT_EQ(engine.getService<audio::Audio>().getMixer().getVoiceCount(), 0U);

    drops->update(0.1F);
    EXPECT_EQ(engine.getService<audio::Audio>().getMixer().getVoiceCount(), 1U);
}

// Endless particles that no view shows run until they took their room once and then hold still, and go on with their whole plume where their node stands as a view shows them again, while particles that end run to their end.
TEST_F(Particles3DPluginTest, PausesTheEndlessParticlesThatNobodySees) {
    ASSERT_TRUE(fixture.readShaders3D());
    core::Engine& engine = fixture.engine();
    const std::shared_ptr<nodes::World> nodesWorld = engine.getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    const std::shared_ptr<graphics3d::RenderWorld3D> world = engine.getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*nodesWorld);
    graphics3d::Camera3D camera;
    camera.position = {0.0F, 0.0F, 5.0F};
    // clang-format off
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& drawn) {
        drawn.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    const auto light = [&](nodes3d::Node3D node, EmitterConfig3D::Cycle cycle, const core::Json& values = core::Json::object()) {
        const nodes::Component particles = node.addComponent(engine.getService<nodes::NodesPlugin>().getComponentTypes().find("particles3d"), values);
        const Particles3DPlugin& plugin = engine.getService<Particles3DPlugin>();
        plugin.setEmitter(particles, {.rate = 200.0F, .cycle = cycle, .duration = 0.2F, .lifetime = {0.2F, 0.2F}, .speed = {1.0F, 1.0F}});
        return plugin.getEmitter(particles);
    };
    // clang-format on
    nodes3d::Node3D torch = tree->add({.position = {0.0F, 0.0F, 90.0F}});
    const auto endless = light(torch, EmitterConfig3D::Cycle::Endless);
    const auto once = light(tree->add({.position = {0.0F, 0.0F, 90.0F}}), EmitterConfig3D::Cycle::Once);
    const auto everywhere = light(tree->add({.position = {0.0F, 0.0F, 90.0F}}), EmitterConfig3D::Cycle::Endless, {{"pauseOffscreen", false}});
    const auto shown = light(tree->add({}), EmitterConfig3D::Cycle::Endless);
    fixture.frames(60);
    EXPECT_LT(endless->getCycleTime(), 0.3);
    EXPECT_GT(endless->getCount(), 20U);
    EXPECT_FALSE(once->isAlive());
    EXPECT_GT(everywhere->getCycleTime(), 0.9);
    EXPECT_GT(shown->getCycleTime(), 0.9);

    const std::size_t steady = endless->getCount();
    endless->burst(50);
    EXPECT_EQ(endless->getCount(), steady + 50);
    fixture.frames(30);
    EXPECT_LT(endless->getCount(), steady + 10);

    const double held = endless->getCycleTime();
    torch.setPosition({0.5F, 0.0F, 0.0F});
    fixture.frames(1);
    EXPECT_DOUBLE_EQ(endless->getCycleTime(), held);
    EXPECT_GT(endless->getCount(), 20U);
    for (const math::Vec3 position : endless->getPositions()) {
        EXPECT_LT(math::Vec3::distance(position, {0.5F, 0.0F, 0.0F}), 0.3F);
    }

    fixture.frames(10);
    EXPECT_NEAR(endless->getCycleTime(), held + 10.0 / 60.0, 1e-3);
}

// Particles that paused beside the view come into it once their emitter, its configuration or their node changes so that they reach it, while the turns of a node leave those that fly everywhere at rest.
TEST_F(Particles3DPluginTest, WakesPausedParticlesWhoseRoomChanges) {
    ASSERT_TRUE(fixture.readShaders3D());
    core::Engine& engine = fixture.engine();
    const Particles3DPlugin& plugin = engine.getService<Particles3DPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = engine.getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    const std::shared_ptr<graphics3d::RenderWorld3D> world = engine.getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*nodesWorld);
    graphics3d::Camera3D camera;
    camera.position = {0.0F, 0.0F, 5.0F};
    camera.fieldOfView = 0.5F;
    // clang-format off
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& drawn) {
        drawn.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    const auto jet = [](float speed, float direction) {
        return EmitterConfig3D{.rate = 200.0F, .lifetime = {0.2F, 0.2F}, .speed = {speed, speed}, .direction = {direction, 0.0F, 0.0F}, .spread = 0.0F};
    };
    const auto advances = [this, &plugin](const nodes::Component& particles) {
        const double before = plugin.getEmitter(particles)->getCycleTime();
        fixture.frames(5);
        return plugin.getEmitter(particles)->getCycleTime() > before;
    };
    using Change = std::function<void(nodes3d::Node3D&, const nodes::Component&)>;
    const std::vector<std::pair<std::string_view, Change>> changes{
        {"emitter", [&](nodes3d::Node3D&, const nodes::Component& particles) { plugin.setEmitter(particles, jet(300.0F, 1.0F)); }},
        {"configuration", [&](nodes3d::Node3D&, const nodes::Component& particles) { plugin.getEmitter(particles)->setConfig(jet(300.0F, 1.0F)); }},
        {"scale", [](nodes3d::Node3D& node, const nodes::Component&) { node.setScale({300.0F, 300.0F, 300.0F}); }}
    };
    const auto add = [&engine, &tree](const EmitterConfig3D& config) {
        nodes3d::Node3D node = tree->add({.position = {-60.0F, 0.0F, 0.0F}});
        const nodes::Component particles = node.addComponent(engine.getService<nodes::NodesPlugin>().getComponentTypes().find("particles3d"), core::Json::object());
        engine.getService<Particles3DPlugin>().setEmitter(particles, config);
        return std::pair{node, particles};
    };
    // clang-format on
    for (const auto& [name, change] : changes) {
        auto [node, particles] = add(jet(1.0F, 1.0F));
        fixture.frames(40);
        EXPECT_FALSE(advances(particles)) << name;
        change(node, particles);
        fixture.frames(40);
        EXPECT_TRUE(advances(particles)) << name;
        node.destroy();
    }

    // A jet that points away from the view turns toward it with its node.
    auto [node, particles] = add(jet(300.0F, -1.0F));
    fixture.frames(40);
    EXPECT_FALSE(advances(particles));
    node.setRotation(math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi));
    fixture.frames(40);
    EXPECT_TRUE(advances(particles));
    node.destroy();

    EmitterConfig3D sparkles = jet(1.0F, 1.0F);
    sparkles.spread = math::Math::kPi * 2.0F;
    auto [coin, glitter] = add(sparkles);
    fixture.frames(40);
    for (int step = 1; step <= 10; ++step) {
        coin.setRotation(math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.2F * static_cast<float>(step)));
        EXPECT_FALSE(advances(glitter)) << "in step " << step;
    }

    // An emitter that starts again fills up out of view.
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin.getEmitter(glitter);
    const std::size_t steady = emitter->getCount();
    EXPECT_GT(steady, 20U);
    emitter->restart();
    EXPECT_EQ(emitter->getCount(), 0U);
    fixture.frames(40);
    EXPECT_NEAR(static_cast<double>(emitter->getCount()), static_cast<double>(steady), 4.0);
}

} // namespace haylen::particles3d
