#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "SparksPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/particles/Emitters3DClient.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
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
#include "support/TestFiles.hpp"

namespace haylen::particles3d {

// Plugins of every language play effects in the 3D nodes and steer their emitters through `haylen.particles3d.Emitters3D`, such as the sparks of a plugin of C.
class Emitters3DServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] HaylenResult strike(std::uint32_t& count) {
        const HaylenObject sparks = app.engine().findObject(core::Names::intern(TEST_SPARKS_SERVICE));
        return static_cast<const TestSparksTable*>(sparks.table)->strike3D(sparks.self, tree->getKey(), node.getKey(), &count, &failure);
    }

    [[nodiscard]] nodes::Component addParticles() {
        return node.addComponent(app.engine().getService<nodes::NodesPlugin>().getComponentTypes().find("particles3d"));
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static std::string getImage() {
        const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
        return {png.begin(), png.end()};
    }

    test::EngineFixture app{{{"content/effects/spark.png", getImage()}, {"content/effects/rain.particles3d", R"({"texture": "spark.png"})"}}, nullptr, {.appPlugins = {{.id = "c-sparks", .entry = &haylen_plugin_c_sparks}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D node = tree->add({.name = "Anvil", .position = {3.0F, 1.0F, -2.0F}});
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Emitters3DServiceTest, APluginPlaysAnEffectOfItsOwnAndSteersItsEmitters) {
    const nodes::Component component = addParticles();
    std::uint32_t count = 0;
    ASSERT_EQ(strike(count), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(count, 9U);

    const std::shared_ptr<ParticleSystem3D> system = app.engine().getService<Particles3DPlugin>().getSystem(component);
    ASSERT_TRUE(system);
    const std::shared_ptr<ParticleEmitter3D> flash = system->findEmitter("flash");
    ASSERT_TRUE(flash);
    ASSERT_EQ(flash->getPositions().size(), 7U);
    EXPECT_EQ(flash->getPositions().front(), node.getPosition());
    EXPECT_FALSE(system->isEmitting());

    // The service that the plugin calls answers its other calls over the same emitters.
    const auto emitters = app.engine().getClient<Emitters3DClient>();
    emitters.start(tree->getKey(), node.getKey(), "smoke");
    EXPECT_FALSE(flash->isEmitting());
    EXPECT_TRUE(system->isEmitting());
    emitters.clear(tree->getKey(), node.getKey(), "smoke");
    EXPECT_EQ(system->getCount(), 7U);
    emitters.restart(tree->getKey(), node.getKey(), "");
    EXPECT_EQ(system->getCount(), 0U);
    EXPECT_TRUE(flash->isEmitting());
}

// Hot reload reaches the effect and the next load finds it for as long as the node plays it, whatever the plugin released.
TEST_F(Emitters3DServiceTest, TheEffectOfAFileStaysLoadedWhileANodePlaysIt) {
    static_cast<void>(addParticles());
    const auto assets = app.engine().getClient<assets::AssetsClient>();
    const HaylenHandle rain = assets.load("particles3d", "effects/rain.particles3d", {}, 0);
    app.engine().getClient<Emitters3DClient>().setEffect(tree->getKey(), node.getKey(), assets.getValue(rain));
    assets.release(rain);
    EXPECT_TRUE(app.engine().getAssets().isLoaded("particles3d", "effects/rain.particles3d"));

    node.destroy();
    app.frames(1);
    EXPECT_FALSE(app.engine().getAssets().isLoaded("particles3d", "effects/rain.particles3d"));
}

TEST_F(Emitters3DServiceTest, TellsWhatANodeLacks) {
    std::uint32_t count = 0;
    EXPECT_EQ(strike(count), HAYLEN_RESULT_NOT_FOUND);
    static_cast<void>(addParticles());
    const auto emitters = app.engine().getClient<Emitters3DClient>();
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

} // namespace haylen::particles3d
