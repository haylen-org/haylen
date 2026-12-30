#include <gtest/gtest.h>

#include <cstdint>
#include <exception>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "VortexPlugin.h"
#include "haylen/2d/particles/ParticleEffect2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/particles/ModuleOption.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::particles {

// A plugin of C adds one module of particles to each dimension, whose options the emitters and the effect files give it.
class ModuleOptionsTest : public ::testing::Test {
  protected:
    static constexpr math::Color kTint{.r = 0.25F, .g = 0.5F, .b = 0.75F, .a = 1.0F};

    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        const std::vector<std::uint8_t> png = test::TestFiles::pngImage(4, 4, 0xFFFFFFFFU);
        return {
            {"content/effects/spark.png", std::string(png.begin(), png.end())}, {"content/effects/vortex.particles2d", R"({"texture": "spark.png", "modules": [{"name": "test.vortex", "options": {"tint": [0.25, 0.5, 0.75, 1], "turn": 1.25}}]})"}, {"content/effects/wrong.particles2d", R"({"texture": "spark.png", "modules": [{"name": "test.vortex", "options": {"tint": [1, 2, 3, 4, 5]}}]})"}, {"content/effects/vortex.particles3d", R"({"modules": [{"name": "test.vortex", "options": {"tint": [0.25, 0.5, 0.75, 1], "turn": 1.25}}]})"}, {"content/effects/wrong.particles3d", R"({"modules": [{"name": "test.vortex", "options": {"tint": [1, 2, 3, 4, 5]}}]})"},
        };
    }

    [[nodiscard]] graphics::Texture makeTexture() {
        return app.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    }

    [[nodiscard]] std::uint64_t getEmitter() const {
        return static_cast<const TestVortexTable*>(vortexes.table)->getEmitter(vortexes.self);
    }

    test::EngineFixture app{getFiles(), nullptr, {.appPlugins = {{.id = "c-vortex", .entry = &haylen_plugin_c_vortex}}}};
    HaylenObject vortexes = app.engine().findObject(core::Names::intern(TEST_VORTEX_SERVICE));
};

// The module turns, sizes and tints the particles by the options of its emitter and by its own defaults for the ones that the emitter leaves out, and an update of many particles allocates nothing.
TEST_F(ModuleOptionsTest, APluginOfCReadsItsOptionsAndChangesTheParticlesOf2D) {
    const particles2d::Particles2DPlugin& plugin = app.engine().getService<particles2d::Particles2DPlugin>();
    particles2d::EmitterConfig2D::Module vortex = plugin.findModule("test.vortex");
    const particles2d::EmitterConfig2D plain{.texture = makeTexture(), .rate = 0.0F, .bursts = {{.count = {4, 4}}}, .lifetime = {5.0F, 5.0F}, .modules = {vortex}};
    vortex.options = {{"turn", 1.25F}, {"tint", kTint}};
    particles2d::EmitterConfig2D given = plain;
    given.modules = {vortex};

    particles2d::ParticleEmitter2D first(plain, 3);
    first.update(0.1F);
    first.update(0.1F);
    const std::uint64_t key = getEmitter();
    ASSERT_EQ(first.getCount(), 4U);
    EXPECT_FLOAT_EQ(first.getParticle(0).sprite.rotation, 0.5F);
    EXPECT_FLOAT_EQ(first.getParticle(0).sprite.size.x, 6.0F);

    particles2d::ParticleEmitter2D second(given, 3);
    second.update(0.1F);
    {
        const test::AllocationTracker tracker;
        second.update(0.1F);
        EXPECT_EQ(tracker.getAllocations(), 0U);
    }

    ASSERT_EQ(second.getCount(), 4U);
    EXPECT_FLOAT_EQ(second.getParticle(3).sprite.rotation, 1.25F);
    EXPECT_FLOAT_EQ(second.getParticle(3).sprite.size.x, 6.0F);
    EXPECT_EQ(second.getParticle(3).sprite.color, kTint);

    // The key tells the emitters apart and stays the same for as long as each one lives.
    EXPECT_NE(key, 0U);
    EXPECT_NE(getEmitter(), key);
    first.update(0.1F);
    EXPECT_EQ(getEmitter(), key);
}

TEST_F(ModuleOptionsTest, RefusesTheOptionsThatAModuleOf2DDoesNotTake) {
    // clang-format off
    const auto fail = [this](particles::ModuleOption option) {
        particles2d::EmitterConfig2D::Module vortex = app.engine().getService<particles2d::Particles2DPlugin>().findModule("test.vortex");
        vortex.options = {std::move(option)};
        try {
            const particles2d::ParticleEmitter2D emitter({.texture = makeTexture(), .modules = {vortex}});
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on

    EXPECT_NE(fail({"trun", 1.0F}).find("The particle module \"test.vortex\" has no option \"trun\"."), std::string::npos);
    EXPECT_NE(fail({"trun", 1.0F}).find("\"turn\""), std::string::npos);
    EXPECT_NE(fail({"tint", 1.0F}).find("The option \"tint\" of the particle module \"test.vortex\" takes 4 numbers, not 1."), std::string::npos);
    EXPECT_NE(fail({"turn", std::numeric_limits<float>::infinity()}).find("must be finite"), std::string::npos);
}

TEST_F(ModuleOptionsTest, AnEffectFileOf2DGivesTheOptionsOfAModule) {
    assets::Manager& assets = app.engine().getAssets();
    const auto effect = assets.load<std::shared_ptr<particles2d::ParticleEffect2D>>("particles2d", "effects/vortex.particles2d");
    ASSERT_EQ(effect->config.modules.size(), 1U);
    EXPECT_TRUE(effect->config.modules.front().client.isPresent());
    const std::vector<particles::ModuleOption> expected{{"tint", kTint}, {"turn", 1.25F}};
    EXPECT_EQ(effect->config.modules.front().options, expected);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<particles2d::ParticleEffect2D>>("particles2d", "effects/wrong.particles2d")), std::exception);
}

// The module turns, sizes and tints the particles by the options of its emitter and by its own defaults for the ones that the emitter leaves out, and an update of many particles allocates nothing.
TEST_F(ModuleOptionsTest, APluginOfCReadsItsOptionsAndChangesTheParticlesOf3D) {
    const particles3d::Particles3DPlugin& plugin = app.engine().getService<particles3d::Particles3DPlugin>();
    particles3d::EmitterConfig3D::Module vortex = plugin.findModule("test.vortex");
    const particles3d::EmitterConfig3D plain{.rate = 0.0F, .bursts = {{.count = {4, 4}}}, .lifetime = {5.0F, 5.0F}, .modules = {vortex}};
    vortex.options = {{"turn", 1.25F}, {"tint", kTint}};
    particles3d::EmitterConfig3D given = plain;
    given.modules = {vortex};

    particles3d::ParticleEmitter3D first(plain, 3);
    first.update(0.1F);
    first.update(0.1F);
    const std::uint64_t key = getEmitter();
    ASSERT_EQ(first.getCount(), 4U);
    EXPECT_FLOAT_EQ(first.getParticle(0).rotation, 0.5F);
    EXPECT_FLOAT_EQ(first.getParticle(0).size.x, 6.0F);

    particles3d::ParticleEmitter3D second(given, 3);
    second.update(0.1F);
    {
        const test::AllocationTracker tracker;
        second.update(0.1F);
        EXPECT_EQ(tracker.getAllocations(), 0U);
    }

    ASSERT_EQ(second.getCount(), 4U);
    EXPECT_FLOAT_EQ(second.getParticle(3).rotation, 1.25F);
    EXPECT_FLOAT_EQ(second.getParticle(3).size.x, 6.0F);
    EXPECT_EQ(second.getParticle(3).color, kTint);

    // The key tells the emitters apart and stays the same for as long as each one lives.
    EXPECT_NE(key, 0U);
    EXPECT_NE(getEmitter(), key);
    first.update(0.1F);
    EXPECT_EQ(getEmitter(), key);
}

TEST_F(ModuleOptionsTest, RefusesTheOptionsThatAModuleOf3DDoesNotTake) {
    // clang-format off
    const auto fail = [this](particles::ModuleOption option) {
        particles3d::EmitterConfig3D::Module vortex = app.engine().getService<particles3d::Particles3DPlugin>().findModule("test.vortex");
        vortex.options = {std::move(option)};
        try {
            const particles3d::ParticleEmitter3D emitter({.modules = {vortex}});
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on

    EXPECT_NE(fail({"trun", 1.0F}).find("The particle module \"test.vortex\" has no option \"trun\"."), std::string::npos);
    EXPECT_NE(fail({"trun", 1.0F}).find("\"turn\""), std::string::npos);
    EXPECT_NE(fail({"tint", 1.0F}).find("The option \"tint\" of the particle module \"test.vortex\" takes 4 numbers, not 1."), std::string::npos);
    EXPECT_NE(fail({"turn", std::numeric_limits<float>::infinity()}).find("must be finite"), std::string::npos);
}

TEST_F(ModuleOptionsTest, AnEffectFileOf3DGivesTheOptionsOfAModule) {
    assets::Manager& assets = app.engine().getAssets();
    const auto effect = assets.load<std::shared_ptr<particles3d::ParticleEffect3D>>("particles3d", "effects/vortex.particles3d");
    ASSERT_EQ(effect->config.modules.size(), 1U);
    EXPECT_TRUE(effect->config.modules.front().client.isPresent());
    const std::vector<particles::ModuleOption> expected{{"tint", kTint}, {"turn", 1.25F}};
    EXPECT_EQ(effect->config.modules.front().options, expected);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<particles3d::ParticleEffect3D>>("particles3d", "effects/wrong.particles3d")), std::exception);
}

} // namespace haylen::particles
