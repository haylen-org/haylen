#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "SparksPlugin.h"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/particles/Emitters2DClient.hpp"
#include "haylen/2d/particles/Module2DProvider.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/ParticleSystem2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestFiles.hpp"

namespace haylen::particles2d {

// Plugins of every language play effects in the 2D nodes and steer their emitters through `haylen.particles2d.Emitters2D`, such as the sparks of a plugin of C.
class Emitters2DServiceTest : public ::testing::Test {
  protected:
    // A module that puts out the torch it burns on: it destroys the node of its emitter in its first update.
    class Rain final : public Module2DProvider {
      public:
        explicit Rain(nodes2d::Node2D value) : torch(std::move(value)) {}

        void update(const Module2DClient::Step&) override {
            ++updates;
            torch.destroy();
        }
        [[nodiscard]] std::span<const std::byte> getKernel() noexcept override {
            return {};
        }
        [[nodiscard]] std::string_view getKernelProgram() noexcept override {
            return {};
        }

        nodes2d::Node2D torch;
        int updates = 0;
    };

    [[nodiscard]] HaylenResult strike(std::uint32_t& count) {
        const HaylenObject sparks = app.engine().findObject(core::Names::intern(TEST_SPARKS_SERVICE));
        return static_cast<const TestSparksTable*>(sparks.table)->strike2D(sparks.self, tree->getKey(), node.getKey(), &count, &failure);
    }

    [[nodiscard]] nodes::Component addParticles() {
        return node.addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find("particles2d"));
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static std::string getImage() {
        const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
        return {png.begin(), png.end()};
    }

    test::EngineFixture app{{{"content/effects/spark.png", getImage()}, {"content/effects/rain.particles", R"({"texture": "spark.png"})"}}, nullptr, {.appPlugins = {{.id = "c-sparks", .entry = &haylen_plugin_c_sparks}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D node = tree->add({.name = "Anvil", .position = {100.0F, 50.0F}});
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Emitters2DServiceTest, APluginPlaysAnEffectOfItsOwnAndSteersItsEmitters) {
    const nodes::Component component = addParticles();
    std::uint32_t count = 0;
    ASSERT_EQ(strike(count), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(count, 9U);

    const std::shared_ptr<ParticleSystem2D> system = app.engine().getService<Particles2DPlugin>().getSystem(component);
    ASSERT_TRUE(system);
    const std::shared_ptr<ParticleEmitter2D> flash = system->findEmitter("flash");
    ASSERT_TRUE(flash);
    ASSERT_EQ(flash->getPositions().size(), 7U);
    EXPECT_EQ(flash->getPositions().front(), node.getPosition());
    EXPECT_FALSE(system->isEmitting());

    // The service that the plugin calls answers its other calls over the same emitters.
    const auto emitters = app.engine().getClient<Emitters2DClient>();
    emitters.start(tree->getKey(), node.getKey(), "smoke");
    EXPECT_FALSE(flash->emitting);
    EXPECT_TRUE(system->isEmitting());
    emitters.clear(tree->getKey(), node.getKey(), "smoke");
    EXPECT_EQ(system->getCount(), 7U);
    emitters.restart(tree->getKey(), node.getKey(), "");
    EXPECT_EQ(system->getCount(), 0U);
    EXPECT_TRUE(flash->emitting);
}

// Hot reload reaches the effect and the next load finds it for as long as the node plays it, whatever the plugin released.
TEST_F(Emitters2DServiceTest, TheEffectOfAFileStaysLoadedWhileANodePlaysIt) {
    static_cast<void>(addParticles());
    const auto assets = app.engine().getClient<assets::AssetsClient>();
    const HaylenHandle rain = assets.load("particles2d", "effects/rain.particles", {}, 0);
    app.engine().getClient<Emitters2DClient>().setEffect(tree->getKey(), node.getKey(), assets.getValue(rain));
    assets.release(rain);
    EXPECT_TRUE(app.engine().getAssets().isLoaded("particles2d", "effects/rain.particles"));

    node.destroy();
    app.frames(1);
    EXPECT_FALSE(app.engine().getAssets().isLoaded("particles2d", "effects/rain.particles"));
}

// The emitter whose module destroys its node ends its update first, and the particles of the other nodes go on.
TEST_F(Emitters2DServiceTest, AModuleDestroysTheNodeOfItsEmitter) {
    Rain rain(node);
    app.engine().getClient<Modules2DClient>().add("test.rain", rain.getClient(), test::Owners::make(app.engine()));
    const Particles2DPlugin& plugin = app.engine().getService<Particles2DPlugin>();
    const graphics::Texture spark = app.engine().getGraphics().createTexture(graphics::Image(4, 4));
    const nodes::Component torch = addParticles();
    plugin.setEmitter(torch, {.texture = spark, .rate = 0.0F, .bursts = {{.count = {4, 4}}}, .maxParticles = 8, .modules = {plugin.findModule("test.rain")}});
    const nodes::Component lantern = tree->add({}).addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find("particles2d"));
    plugin.setEmitter(lantern, {.texture = spark, .rate = 0.0F, .bursts = {{.count = {3, 3}}}, .maxParticles = 8});

    tree->getComponents().run(nodes::Phase::AfterTransforms, 0.1F);
    EXPECT_EQ(rain.updates, 1);
    EXPECT_FALSE(node.isValid());
    EXPECT_EQ(plugin.getEmitter(lantern)->getCount(), 3U);
}

TEST_F(Emitters2DServiceTest, TellsWhatANodeLacks) {
    std::uint32_t count = 0;
    EXPECT_EQ(strike(count), HAYLEN_RESULT_NOT_FOUND);
    static_cast<void>(addParticles());
    const auto emitters = app.engine().getClient<Emitters2DClient>();
    EXPECT_EQ(emitters.getFacts(tree->getKey(), node.getKey(), "").emitters, 0U);
    EXPECT_THROW(emitters.burst(tree->getKey(), node.getKey(), "", 1), core::ContractError);
    ASSERT_EQ(strike(count), HAYLEN_RESULT_OK) << message;
    try {
        emitters.burst(tree->getKey(), node.getKey(), "fire", 1);
        FAIL() << "An emitter that the effect lacks took a burst.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_NOT_FOUND);
        EXPECT_NE(std::string(error.what()).find("fire"), std::string::npos);
    }
}

} // namespace haylen::particles2d
