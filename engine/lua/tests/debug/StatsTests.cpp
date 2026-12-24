#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/graphics/GpuInstance2D.hpp"
#include "debug/StatsWindow.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/StaticSpriteBatch2D.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/MemoryClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Monitor.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/debug/TrackedCount.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/LuaUiFixture.hpp"
#include "support/RecordingScene.hpp"

namespace haylen::lua::debug {

class ObjectCounterTest : public ::testing::Test {
  protected:
    // Reads a counter the way the statistics do, as zero before its first object.
    [[nodiscard]] static haylen::debug::ObjectCounter::Snapshot counted(std::string_view name) {
        return haylen::debug::ObjectCounter::find(name).value_or(haylen::debug::ObjectCounter::Snapshot{});
    }

    [[nodiscard]] static haylen::graphics::Device::Pool pool(haylen::graphics::Device& device, std::string_view name) {
        std::vector<haylen::graphics::Device::Pool> pools;
        device.readPools(pools);
        for (const haylen::graphics::Device::Pool& found : pools) {
            if (found.name == name) {
                return found;
            }
        }

        throw std::runtime_error("The device has no pool \"" + std::string(name) + "\".");
    }
};

TEST_F(ObjectCounterTest, CountsTrackedObjectsAndTheirMemory) {
    haylen::debug::ObjectCounter counter("StatsTests.Thing", haylen::debug::ObjectCounter::Kind::Native);
    {
        haylen::debug::TrackedObject first(counter);
        first.setBytes(100);
        const haylen::debug::TrackedObject copy(first);
        haylen::debug::TrackedObject assigned(counter);
        assigned = first;
        EXPECT_EQ(counted("StatsTests.Thing").alive, 3U);
        EXPECT_EQ(counted("StatsTests.Thing").bytes, 100);
        first.setBytes(40);
        EXPECT_EQ(counted("StatsTests.Thing").bytes, 40);
    }

    const haylen::debug::ObjectCounter::Snapshot after = counted("StatsTests.Thing");
    EXPECT_EQ(after.created, 3U);
    EXPECT_EQ(after.destroyed, 3U);
    EXPECT_EQ(after.alive, 0U);
    EXPECT_EQ(after.bytes, 0);

    {
        haylen::debug::TrackedCount held(counter);
        held.set(10);
        held.set(4);
        const haylen::debug::TrackedCount copy(held);
        EXPECT_EQ(counted("StatsTests.Thing").alive, 8U);
    }

    EXPECT_EQ(counted("StatsTests.Thing").created, 17U);
    EXPECT_EQ(counted("StatsTests.Thing").alive, 0U);
    EXPECT_FALSE(haylen::debug::ObjectCounter::find("StatsTests.Missing").has_value());

    std::vector<std::string> seen;
    // clang-format off
    haylen::core::Connection observer = haylen::debug::ObjectCounter::addObserver([&seen](std::string_view name, bool created, std::size_t count) {
        if (name == "StatsTests.Thing") {
            seen.push_back((created ? "+" : "-") + std::to_string(count));
        }
    });
    // clang-format on
    // An observer that leaves, such as the one of an embedded app that ended, takes no other along.
    haylen::debug::ObjectCounter::addObserver([](std::string_view, bool, std::size_t) {}).disconnect();
    EXPECT_TRUE(haylen::debug::ObjectCounter::isObserved());
    { const haylen::debug::TrackedObject observed(counter); }
    observer.disconnect();
    EXPECT_FALSE(haylen::debug::ObjectCounter::isObserved());
    { const haylen::debug::TrackedObject unobserved(counter); }
    EXPECT_EQ(seen, (std::vector<std::string>{"+1", "-1"}));
}

TEST_F(ObjectCounterTest, CountsLuaUserdataUntilTheyAreCollected) {
    test::LuaFixture fixture;
    const haylen::debug::ObjectCounter::Snapshot before = counted("haylen.Signal");
    fixture.runLua("signals = {} for index = 1, 5 do signals[index] = require('haylen.signal').newSignal() end");
    EXPECT_EQ(counted("haylen.Signal").created, before.created + 5);
    EXPECT_EQ(counted("haylen.Signal").alive, before.alive + 5);
    EXPECT_EQ(counted("haylen.Signal").kind, haylen::debug::ObjectCounter::Kind::Userdata);

    fixture.runLua("signals = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(counted("haylen.Signal").destroyed, before.destroyed + 5);
    EXPECT_EQ(counted("haylen.Signal").alive, before.alive);
}

TEST_F(ObjectCounterTest, CountsEngineResources) {
    test::LuaFixture fixture;
    haylen::graphics::Device& device = fixture.engine().getGraphics();
    const haylen::debug::ObjectCounter::Snapshot textures = counted("Texture");
    const haylen::debug::ObjectCounter::Snapshot targets = counted("RenderTarget");
    const haylen::graphics::Device::Pool images = pool(device, "images");
    EXPECT_EQ(images.size, haylen::gpu::NullDevice::kImagePoolSize);
    {
        const haylen::graphics::Texture texture = device.createTexture(haylen::graphics::Image(8, 4, haylen::math::Color::white()));
        const haylen::graphics::RenderTarget target = device.createRenderTarget(16, 16);
        EXPECT_EQ(counted("Texture").alive, textures.alive + 1);
        EXPECT_EQ(counted("Texture").bytes, textures.bytes + 8 * 4 * 4);
        EXPECT_EQ(counted("RenderTarget").alive, targets.alive + 1);
        EXPECT_EQ(counted("RenderTarget").bytes, targets.bytes + 16 * 16 * 4);
        EXPECT_EQ(pool(device, "images").used, images.used + 2);
    }

    device.collectGarbage();
    EXPECT_EQ(counted("Texture").alive, textures.alive);
    EXPECT_EQ(counted("RenderTarget").bytes, targets.bytes);
    EXPECT_EQ(pool(device, "images").used, images.used);

    // Bodies and contacts follow the world, and particles follow their emitter.
    const std::uint64_t bodies = counted("PhysicsBody2D").alive;
    {
        const std::shared_ptr<haylen::nodes::World> nodesWorld = fixture.engine().getService<haylen::nodes::NodesPlugin>().createWorld();
        const std::shared_ptr<haylen::physics2d::PhysicsWorld2D> world = fixture.engine().getService<haylen::physics2d::Physics2DPlugin>().createWorld(*nodesWorld, {});
        haylen::physics2d::Body2D body = world->addBody();
        world->addBody();
        EXPECT_EQ(counted("PhysicsBody2D").alive, bodies + 2);
        body.destroy();
        EXPECT_EQ(counted("PhysicsBody2D").alive, bodies + 1);
        EXPECT_EQ(counted("PhysicsBody2D").destroyed, counted("PhysicsBody2D").created - counted("PhysicsBody2D").alive);
    }

    EXPECT_EQ(counted("PhysicsBody2D").alive, bodies);

    const std::uint64_t particles = counted("Particle").alive;
    const std::uint64_t emitters = counted("ParticleEmitter").alive;
    {
        haylen::particles2d::ParticleEmitter2D emitter({.texture = device.getWhiteTexture(), .rate = 0.0F, .maxParticles = 32});
        emitter.burst(12);
        EXPECT_EQ(counted("Particle").alive, particles + 12);
        EXPECT_EQ(counted("ParticleEmitter").alive, emitters + 1);
        emitter.clear();
        EXPECT_EQ(counted("Particle").alive, particles);
        emitter.burst(3);
    }

    EXPECT_EQ(counted("Particle").alive, particles);
    EXPECT_EQ(counted("ParticleEmitter").alive, emitters);

    const std::uint64_t tweens = counted("Tween").alive;
    fixture.runLua("tweened = require('haylen.tween').to({x = 0}, 1, {x = 1})");
    EXPECT_EQ(counted("Tween").alive, tweens + 1);
    fixture.runLua("tweened:cancel() tweened = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(counted("Tween").alive, tweens);
}

TEST(StatsTest, CapturesFramesCountersAndMemory) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    fixture.runLua("tweened = {x = 0} require('haylen.tween').to(tweened, 5, {x = 1}) require('haylen.timer').after(5, function() end) require('haylen.scene').push({})");
    fixture.frames(6);

    const haylen::debug::Stats stats = plugin.captureStats(fixture.engine());
    EXPECT_EQ(stats.counts.scenes, 1U);
    EXPECT_EQ(stats.counts.tweens, 1U);
    EXPECT_EQ(stats.counts.timers, 1U);
    EXPECT_EQ(stats.counts.sockets, 0U);
    EXPECT_EQ(stats.frame.fixedSteps, 1U);
    EXPECT_GT(stats.frame.fps, 0.0);
    EXPECT_LE(stats.frame.minimum, stats.frame.average);
    EXPECT_GE(stats.frame.maximum, stats.frame.onePercentLow);
    EXPECT_GE(stats.frame.onePercentLow, stats.frame.average);
    EXPECT_GT(stats.memory.scripts, 0U);
    EXPECT_GT(stats.memory.textures, 0);
    for (const std::string_view pool : {"images", "buffers", "samplers", "programs", "pipelines"}) {
        EXPECT_NE(std::ranges::find(stats.pools, pool, &haylen::gpu::Device::Pool::name), stats.pools.end()) << pool;
    }

    EXPECT_FALSE(stats.objects.empty());
}

// A plugin counts the memory that it allocates itself under a category, which the statistics and `debug.stats` show with its peak.
TEST(StatsTest, ShowsTheMemoryThatPluginsCountByCategory) {
    test::LuaFixture fixture;
    const haylen::core::MemoryClient memory = fixture.engine().getClient<haylen::core::MemoryClient>();
    const HaylenName blocks = haylen::core::Names::intern("tests.blocks");
    memory.track(blocks, 4096);
    memory.track(blocks, 1024);
    memory.track(blocks, -2048);

    const haylen::debug::Stats stats = fixture.engine().getService<haylen::debug::DebugPlugin>().captureStats(fixture.engine());
    const auto found = std::ranges::find(stats.memory.tracked, blocks, &haylen::core::MemoryClient::Category::name);
    ASSERT_NE(found, stats.memory.tracked.end());
    EXPECT_EQ(found->bytes, 3072);
    EXPECT_EQ(found->peak, 5120);
    EXPECT_EQ(fixture.lua("local used = require('haylen.debug').stats().memory.tracked['tests.blocks'] return used.bytes .. ' ' .. used.peak"), "3072 5120");
}

// The statistics count the bodies of each dimension apart, so the bodies of a 2D world and of a 3D world never add up in one number.
TEST(StatsTest, CountsTheBodiesOfEachDimensionApart) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local debugging = require('haylen.debug')
        local physics2d = require('haylen.physics2d')
        local physics3d = require('haylen.physics3d')
        local before = debugging.stats().counts
        local nodes = require('haylen.nodes')
        nodesWorld2d = nodes.newWorld()
        world2d = physics2d.world(nodesWorld2d, {gravity = {0, 0}})
        world2d:addBody({position = {0, 0}, shape = physics2d.newBox({10, 10})})
        nodesWorld3d = nodes.newWorld()
        world3d = physics3d.world(nodesWorld3d)
        world3d:addBody({shape = physics3d.newSphere(0.5)})
        world3d:addBody({type = 'static', shape = physics3d.newBox({10, 1, 10})})
        local after = debugging.stats().counts
        return (after.bodies2d - before.bodies2d) .. ' ' .. (after.bodies3d - before.bodies3d)
    )"), "1 2");
    // clang-format on
}

// Static batches report the bytes of their instance buffers, and the renderer the bytes of the buffers it streams batches through.
TEST(StatsTest, ReportsTheGpuMemoryOfBatches) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    const std::int64_t before = plugin.captureStats(fixture.engine()).memory.batches;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(4, 4));
    std::vector<haylen::graphics2d::SpriteInstance2D> sprites(1000);
    haylen::graphics2d::StaticSpriteBatch2D batch = fixture.engine().getService<haylen::graphics2d::Renderer2D>().createStaticBatch(texture, sprites);
    fixture.runLua("local g = require('haylen.graphics2d') require('haylen.scene').push({render = function() g.beginScreen() g.drawRect({0, 0, 10, 10}, '#FFFFFFFF') end})");
    fixture.frames(2);

    const haylen::debug::Stats stats = plugin.captureStats(fixture.engine());
    EXPECT_EQ(stats.memory.batches - before, static_cast<std::int64_t>(1000 * sizeof(haylen::graphics2d::GpuInstance2D)));
    EXPECT_GT(stats.memory.buffers, 0);
    EXPECT_EQ(fixture.lua("local memory = require('haylen.debug').stats().memory return tostring(memory.batches > 0 and memory.buffers > 0)"), "true");

    batch = {};
    fixture.frames(2);
    EXPECT_EQ(plugin.captureStats(fixture.engine()).memory.batches, before);
}

// Reads the monitors of the plugin and the history of a monitor into fresh vectors, the way a test compares them.
class MonitorReader final {
  public:
    [[nodiscard]] static std::vector<std::shared_ptr<haylen::debug::Monitor>> list(const haylen::debug::DebugPlugin& plugin) {
        std::vector<std::shared_ptr<haylen::debug::Monitor>> registered;
        plugin.readMonitors(registered);
        return registered;
    }

    [[nodiscard]] static std::vector<float> history(const haylen::debug::Monitor& monitor) {
        std::vector<float> values;
        monitor.readHistory(values);
        return values;
    }
};

TEST(StatsTest, SamplesMonitorsEveryFrame) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    int calls = 0;
    plugin.addMonitor("enemies", [&calls] { return ++calls * 2.0; });
    fixture.frames(3);
    ASSERT_EQ(MonitorReader::list(plugin).size(), 1U);
    EXPECT_EQ(MonitorReader::list(plugin)[0]->getValue(), 6.0);
    EXPECT_EQ(MonitorReader::history(*MonitorReader::list(plugin)[0]), (std::vector<float>{2.0F, 4.0F, 6.0F}));

    plugin.addMonitor("enemies", [] { return 1.0; });
    EXPECT_EQ(MonitorReader::list(plugin).size(), 1U);
    EXPECT_TRUE(plugin.removeMonitor("enemies"));
    EXPECT_FALSE(plugin.removeMonitor("enemies"));
    EXPECT_THROW(plugin.addMonitor("", [] { return 1.0; }), std::invalid_argument);
    EXPECT_THROW(plugin.addMonitor("nothing", {}), std::invalid_argument);

    // A monitor may remove itself while it samples.
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        count = 0
        debugging.addMonitor('count', function() count = count + 1 return count end)
        debugging.addMonitor('once', function() debugging.removeMonitor('once') return 1 end)
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local monitors = debugging.monitors() return #monitors .. ' ' .. monitors[1].name .. ' ' .. string.format('%g', monitors[1].value) .. ' ' .. #monitors[1].history"), "1 count 2 2");
    EXPECT_EQ(fixture.lua("return tostring(debugging.removeMonitor('count')) .. ' ' .. #debugging.monitors()"), "true 0");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("debugging.addMonitor('broken', function() return 'many' end)");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("A debug monitor function returns a number."), std::string::npos);
}

TEST(StatsTest, MonitorConnectionsRemoveAndHoldMonitors) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    int calls = 0;
    haylen::core::Connection connection = plugin.addMonitor("enemies", [&calls] { return ++calls; });
    fixture.frames(1);
    connection.setBlocked(true);
    fixture.frames(2);
    EXPECT_TRUE(connection.isBlocked());
    connection.setBlocked(false);
    fixture.frames(1);
    EXPECT_EQ(MonitorReader::history(*MonitorReader::list(plugin)[0]), (std::vector<float>{1.0F, 2.0F}));

    // A replaced monitor ends its connection, so disconnecting it leaves the replacement alone.
    haylen::core::Connection replacement = plugin.addMonitor("enemies", [] { return 5.0; });
    EXPECT_FALSE(connection.isConnected());
    connection.disconnect();
    ASSERT_EQ(MonitorReader::list(plugin).size(), 1U);
    replacement.disconnect();
    EXPECT_TRUE(MonitorReader::list(plugin).empty());
    EXPECT_FALSE(replacement.isConnected());

    // A sampler that returns nothing skips the frame and keeps the last value.
    plugin.addMonitor("even", [&calls]() -> std::optional<double> { return ++calls % 2 == 0 ? std::optional<double>(calls) : std::nullopt; });
    fixture.frames(4);
    EXPECT_EQ(MonitorReader::history(*MonitorReader::list(plugin)[0]).size(), 2U);
    EXPECT_EQ(MonitorReader::list(plugin)[0]->getValue(), 6.0);
}

TEST(StatsTest, EndsMonitorsWithTheirOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        scene = require('haylen.scene')
        level = {}
        local held = {}
        owned = debugging.addMonitor('level', function() return 1 end, {owner = level})
        debugging.addMonitor('held', function() return 2 end, {owner = held})
        free = debugging.addMonitor('free', function() return 3 end)
        blocked = debugging.addMonitor('blocked', function() blockedCalls = (blockedCalls or 0) + 1 return 4 end)
        blocked.blocked = true
        scene.push(level)
        held = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local names = {} for _, monitor in ipairs(debugging.monitors()) do names[#names + 1] = monitor.name end return table.concat(names, ' ')"), "level free blocked");

    fixture.runLua("scene.pop()");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local names = {} for _, monitor in ipairs(debugging.monitors()) do names[#names + 1] = monitor.name end return table.concat(names, ' ') .. ' ' .. tostring(owned.connected) .. ' ' .. tostring(blockedCalls)"), "free blocked false nil");
    EXPECT_EQ(fixture.lua("free:disconnect() return #debugging.monitors() .. ' ' .. tostring(free.connected)"), "1 false");
    EXPECT_NE(fixture.lua("debugging.addMonitor('weak', function() return 1 end, {weak = true})").find("Unknown option \"weak\""), std::string::npos);
    EXPECT_NE(fixture.lua("debugging.addMonitor('number', function() return 1 end, {owner = 5})").find("An owner must be a table or a userdata, not number."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(StatsTest, ReturnsStatisticsToLua) {
    test::LuaFixture fixture;
    fixture.runLua("debugging = require('haylen.debug') require('haylen.scene').push({}) listening = require('haylen.events').on('never', function() end)");
    fixture.frames(3);
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local stats = debugging.stats()
        return table.concat({
            stats.frame.fixedSteps, stats.counts.scenes, tostring(stats.frame.fps > 0), tostring(stats.memory.scripts > 0),
            tostring(stats.pools.images.size > stats.pools.images.used), tostring(stats.objects.Texture.alive >= 1),
            stats.objects['haylen.Connection'] and stats.objects['haylen.Connection'].kind or 'none', tostring(stats.rendering.drawCalls >= 0),
        }, ' ')
    )"), "1 1 true true true true userdata true");
    // clang-format on
}

// A frame that owes more fixed steps than `maxFixedSteps` runs that many and drops the rest of its time, and the statistics tell the milliseconds of game time it dropped.
TEST(StatsTest, ReportsTheGameTimeThatAFrameDroppedBeyondItsFixedSteps) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Slow Motion", "identifier": "com.haylen.app.slow", "fixedRate": 20, "maxFixedSteps": 2})"}});
    fixture.runLua("debugging = require('haylen.debug') haylen = require('haylen') steps = 0 require('haylen.scene').push({fixedUpdate = function() steps = steps + 1 end})");
    fixture.frames(1, 0.0);
    fixture.frames(1, 0.25);
    EXPECT_EQ(fixture.lua("local frame = debugging.stats().frame return string.format('%d %d %.0f %.2f', steps, frame.fixedSteps, frame.droppedTime, haylen.delta())"), "2 2 150 0.10");
    fixture.frames(1, 0.05);
    EXPECT_EQ(fixture.lua("return string.format('%.0f', debugging.stats().frame.droppedTime)"), "0");
}

// The rendering of the statistics holds the counters of the frame composer and of every renderer by their names, where the counters of one name add up, such as the draw calls of the renderers of 2D and of 3D.
TEST(StatsTest, ReturnsTheCountersOfTheComposerAndOfEveryRendererByName) {
    test::LuaFixture fixture;
    ASSERT_TRUE(fixture.readShaders3D());
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        local m = require('haylen.math')
        local graphics2d = require('haylen.graphics2d')
        local graphics3d = require('haylen.graphics3d')
        local world = graphics3d.renderWorld(require('haylen.nodes').newWorld())
        local mesh = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
        for place = -1, 1 do
            world:add({mesh = mesh, materials = {graphics3d.newMaterial()}, transform = m.compose({place, 0, 0})})
        end

        local camera = graphics3d.newCamera({position = m.vec3(0, 0, 5)})
        require('haylen.scene').push({render = function()
            graphics3d.render(world, camera)
            graphics2d.beginScreen()
            graphics2d.drawRect({0, 0, 8, 8}, '#FFFFFF')
        end})
    )");
    // clang-format on
    fixture.frames(4);

    const haylen::graphics::FrameComposer::Stats& composed = fixture.engine().getFrameComposer().getStats();
    const haylen::graphics2d::Renderer2D::Stats& flat = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats();
    const haylen::graphics3d::Renderer3D::Stats& deep = fixture.engine().getService<haylen::graphics3d::Renderer3D>().getStats();
    ASSERT_GT(flat.drawCalls, 0U);
    ASSERT_GT(deep.drawCalls, 0U);
    EXPECT_EQ(fixture.lua("return debugging.stats().rendering.drawCalls"), std::to_string(composed.drawCalls + flat.drawCalls + deep.drawCalls));
    EXPECT_EQ(fixture.lua("return debugging.stats().rendering.passes"), std::to_string(composed.passes + flat.passes + deep.passes));
    EXPECT_EQ(fixture.lua("local rendering = debugging.stats().rendering return rendering.canvases .. ' ' .. rendering.views3D .. ' ' .. rendering.instances3D"), "1 1 3");
}

// An app that reads the statistics in its first update, before the composer finished a frame, reads the counters of the composer at zero.
TEST(StatsTest, ReturnsTheCountersOfTheComposerAtZeroBeforeTheFirstFrame) {
    test::LuaFixture fixture;
    fixture.runLua("debugging = require('haylen.debug')");
    EXPECT_EQ(fixture.lua("local rendering = debugging.stats().rendering return rendering.drawCalls .. ' ' .. rendering.passes .. ' ' .. rendering.uploadedBytes"), "0 0 0");
}

// The counters of the layout of the UI reach Lua: a frame that changes nothing lays out nothing, and a label whose text changes lays out its subtree again.
TEST(StatsTest, ReturnsTheLayoutCountersOfTheUi) {
    test::LuaFixture fixture;
    fixture.runLua("debugging = require('haylen.debug') ui = require('haylen.ui') page = ui.mount(ui.column{ui.label{id = 'name', text = 'Harbor'}, ui.label{text = 'Still'}}, {placement = 'screen'})");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("local layout = debugging.stats().layout return table.concat({layout.measures, layout.arranges, layout.roots.area, layout.roots.environment, layout.roots.change}, ' ')"), "0 0 0 0 0");

    // The statistics hold the last frame that ended, so the frame after the change reports it.
    fixture.runLua("page:set('name', {text = 'Harbor lights'})");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("local layout = debugging.stats().layout return table.concat({tostring(layout.measures > 0), tostring(layout.arranges > 0), layout.roots.change}, ' ')"), "true true 1");
}

// The age of the input reaches Lua in milliseconds where the GPU device reports when the display showed a frame, and stays out of the statistics elsewhere.
TEST(StatsTest, ReturnsTheAgeOfTheInputWhereTheDeviceReportsIt) {
    test::LuaFixture fixture;
    fixture.runLua("debugging = require('haylen.debug')");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(debugging.stats().frame.inputAge)"), "nil");

    fixture.device().getGpu().setInputAge(0.0125);
    EXPECT_EQ(fixture.lua("return string.format('%.1f', debugging.stats().frame.inputAge)"), "12.5");
}

TEST(StatsTest, PublishesObjectEventsWhenAsked) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        debugging = require('haylen.debug')
        local events = require('haylen.events')
        seen = {}
        events.on('objectCreated', function(data) if data.type == 'haylen.Signal' then seen[#seen + 1] = 'created ' .. data.count end end)
        events.on('objectDestroyed', function(data) if data.type == 'haylen.Signal' then seen[#seen + 1] = 'destroyed ' .. data.count end end)
        local quiet = require('haylen.signal').newSignal()
        debugging.setObjectEvents(true)
        local loud = require('haylen.signal').newSignal()
        loud = nil
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(debugging.objectEvents()) .. ' ' .. #seen"), "true 0");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("debugging.setObjectEvents(false) return table.concat(seen, ', ')"), "created 1, destroyed 1");
    EXPECT_FALSE(haylen::debug::ObjectCounter::isObserved());
}

TEST(StatsTest, StartsWithTheModeOfHaylenJson) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Stats", "debug": {"stats": "compact", "objectEvents": true}})"}});
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    EXPECT_EQ(plugin.getStatsMode(), haylen::debug::StatsDisplay::Mode::Compact);
    EXPECT_TRUE(plugin.hasObjectEvents());
    EXPECT_EQ(fixture.engine().getConfig().toJson()["debug"]["stats"], "compact");
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"stats": "loud"}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"graphs": true}})"))), std::invalid_argument);
    EXPECT_EQ(haylen::core::EnumNames<haylen::debug::StatsDisplay::Mode>::name(haylen::debug::StatsDisplay::Mode::Full), "full");
    EXPECT_EQ(haylen::core::EnumNames<haylen::debug::StatsDisplay::Mode>::fromName("off"), haylen::debug::StatsDisplay::Mode::Off);
    EXPECT_EQ(plugin.getStatsDisplay().getItems(), haylen::debug::StatsDisplay::getDefaultItems());
}

// The items of the compact display come from the list of the app, which also writes back.
TEST(StatsTest, StartsWithTheItemsOfHaylenJson) {
    test::LuaFixture picked({{"haylen.json", R"({"name": "Stats", "debug": {"statsItems": ["physics3d", "frameRate", "Enemies"]}})"}});
    haylen::debug::StatsDisplay& display = picked.engine().getService<haylen::debug::DebugPlugin>().getStatsDisplay();
    EXPECT_EQ(display.getItems(), (std::vector<std::string>{"physics3d", "frameRate", "Enemies"}));
    EXPECT_EQ(picked.engine().getConfig().toJson()["debug"]["statsItems"], haylen::core::Json::parse(R"(["physics3d", "frameRate", "Enemies"])"));
    EXPECT_THROW(static_cast<void>(haylen::core::AppConfig::fromJson(haylen::core::Json::parse(R"({"debug": {"statsItems": [""]}})"))), std::invalid_argument);
    EXPECT_EQ(haylen::core::EnumNames<haylen::debug::StatsDisplay::Item>::fromName("particles2d"), haylen::debug::StatsDisplay::Item::Particles2D);
    EXPECT_EQ(haylen::core::EnumNames<haylen::debug::StatsDisplay::Item>::name(haylen::debug::StatsDisplay::Item::DrawCalls), "drawCalls");
}

// The compact display draws a line for each item it shows, so the player picks how much it covers, and nothing at all without items.
TEST(StatsTest, DrawsALineForEveryItemItShows) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    haylen::debug::StatsDisplay& display = plugin.getStatsDisplay();
    fixture.frames(2);
    const std::size_t quiet = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Compact);
    fixture.frames(2);
    const std::size_t standard = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;

    for (const auto& [name, item] : haylen::core::EnumNames<haylen::debug::StatsDisplay::Item>::kNames) {
        display.setShowing(name, true);
    }

    fixture.frames(2);
    const std::size_t every = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;
    EXPECT_GT(every, standard);

    const haylen::core::Connection enemies = plugin.addMonitor("Enemies", [] { return std::optional(12.0); });
    display.setShowing("Enemies", true);
    fixture.frames(2);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, every);

    display.setItems({});
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, quiet);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("debugging = require('haylen.debug')");
    EXPECT_EQ(fixture.lua("debugging.setStatsItem('physics2d', true) debugging.setStatsItem('audio', true) debugging.setStatsItem('Enemies', true) return table.concat(debugging.statsItems(), ' ') .. ' ' .. tostring(debugging.statsItem('memory'))"), "physics2d audio Enemies false");
}

// The compact display draws with the renderer on top of everything, and the full overlay draws the window with every section open.
TEST(StatsTest, DrawsTheCompactDisplayAndTheOverlay) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    fixture.frames(2);
    const std::size_t quiet = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;

    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Compact);
    fixture.frames(2);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, quiet);

    // clang-format off
    fixture.runLua(R"(
        local events = require('haylen.events')
        local owner = {}
        events.on('stale', function() end, {owner = owner})
        owner = nil
        collectgarbage()
        require('haylen.signal').newSignal('named')
        require('haylen.debug').addMonitor('frames', function() return 1 end)
    )");
    // clang-format on
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, 0U);

    // The compact display draws above the error screen too.
    fixture.engine().reportError("broken on purpose");
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Off);
    fixture.frames(2);
    const std::size_t failed = fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances;
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Compact);
    fixture.frames(2);
    EXPECT_GT(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().instances, failed);
}

// The compact display keeps its lines while the numbers stay, and the monitors and drawings walk copies they keep, so those frames allocate no more than frames without them.
TEST(StatsTest, DrawsTheCompactDisplayWithoutAllocating) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    // clang-format off
    const auto measure = [&fixture] {
        fixture.frames(5, 1.0 / 240.0);
        const test::AllocationTracker tracker;
        fixture.frames(10, 1.0 / 240.0);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t quiet = measure();

    const haylen::core::Connection monitor = plugin.addMonitor("frames", [] { return std::optional(1.0); });
    const haylen::core::Connection drawer = plugin.addDrawer("marks", [](const haylen::debug::DebugDrawClient& target) { target.drawLine({0.0F, 0.0F, 0.0F}, {4.0F, 4.0F, 0.0F}, 1.0F, haylen::math::Color::white()); });
    plugin.setDrawing("marks", true);
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Compact);
    for (const auto& [name, item] : haylen::core::EnumNames<haylen::debug::StatsDisplay::Item>::kNames) {
        plugin.getStatsDisplay().setShowing(name, true);
    }

    plugin.getStatsDisplay().setShowing("frames", true);

    EXPECT_EQ(measure(), quiet);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

class StatsWindowTest : public ::testing::Test {
  protected:
    static void openEverySection(haylen::ui::Gui& gui) {
        haylen::core::Json sections = haylen::core::Json::array();
        for (const haylen::debug::StatsWindow::Section& section : haylen::debug::StatsWindow::kSections) {
            sections.push_back(section.id);
        }

        gui.set("sections", {{"expanded", std::move(sections)}});
    }
};

// The overlay lists the scenes, the log, the objects and the events with their listeners once their sections open.
TEST_F(StatsWindowTest, DrawsEverySectionOfTheOverlay) {
    std::vector<std::string> entries;
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::RecordingScene>("first", entries));
    fixture.runLua("require('haylen.events').on('tick', function() end) require('haylen.signal').newSignal('named')");

    for (const haylen::core::Log::Level level : {haylen::core::Log::Level::Info, haylen::core::Log::Level::Warning, haylen::core::Log::Level::Error}) {
        haylen::core::Log::write(level, "A line of the overlay log.");
    }

    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(1024, 1024, haylen::math::Color::white()));
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(2);

    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findWindow(haylen::debug::StatsWindow::kTitle);
    ASSERT_NE(gui, nullptr);
    openEverySection(*gui);
    fixture.frames(2);
    EXPECT_EQ(gui->getCollection("scenes").getCount(), 1U);
    EXPECT_GT(gui->getCollection("events").getCount(), 0U);
    EXPECT_GT(gui->getCollection("objects").getCount(), 0U);

    const haylen::ui::Component* lines = gui->find("log");
    ASSERT_NE(lines, nullptr);
    EXPECT_EQ(std::ranges::count_if(lines->getChildren(), [](const std::unique_ptr<haylen::ui::Component>& line) { return line->getProperties().value("text", std::string()) == "A line of the overlay log."; }), 3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(plugin.getStatsMode(), haylen::debug::StatsDisplay::Mode::Full);
}

// The statistics window shows its texts, charts and rows again only when they changed, so frames that show the same rows with every section open allocate no more than frames without the window. The charts of the frames and the monitors take one more value each frame until their histories are full, so the frames that repeat come after that. The profiler measures with a clock of fixed steps, so the times it shows are the same in every frame however busy the machine is, and every frame takes the time of one fixed step, so each one runs the same scopes.
TEST_F(StatsWindowTest, DrawsTheOverlayWithoutAllocating) {
    std::vector<std::string> entries;
    double now = 0.0;
    test::LuaFixture fixture;
    // clang-format off
    fixture.engine().getProfiler().setClock([&now] {
        now += 0.0001;
        return now;
    });
    // clang-format on
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    // clang-format off
    const auto measure = [&fixture] {
        fixture.frames(static_cast<int>(std::max(haylen::debug::Profiler::kHistoryFrames, haylen::debug::Monitor::kHistoryValues)));
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    fixture.engine().getService<haylen::core::SceneManager>().push(std::make_shared<test::RecordingScene>("first", entries));
    fixture.runLua("require('haylen.events').on('tick', function() end) named = require('haylen.signal').newSignal('a signal whose name is longer than a short string')");
    const haylen::core::Connection monitor = plugin.addMonitor("a monitor whose name is longer than a short string", [] { return std::optional(1.0); });
    const haylen::core::Connection drawer = plugin.addDrawer("a drawing whose name is longer than a short string", [](const haylen::debug::DebugDrawClient&) {});
    for (const haylen::core::Log::Level level : {haylen::core::Log::Level::Debug, haylen::core::Log::Level::Info, haylen::core::Log::Level::Warning, haylen::core::Log::Level::Error}) {
        haylen::core::Log::write(level, "A line of the overlay log that is longer than a short string.");
    }

    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(1024, 1024, haylen::math::Color::white()));
    const std::size_t quiet = measure();

    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(2);
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findWindow(haylen::debug::StatsWindow::kTitle);
    ASSERT_NE(gui, nullptr);
    openEverySection(*gui);

    EXPECT_EQ(measure(), quiet);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(plugin.getStatsMode(), haylen::debug::StatsDisplay::Mode::Full);
}

// The switch of a drawing turns it on as the API does, and follows the drawing when the API turns it off, also for a drawing named like a section of the window.
TEST_F(StatsWindowTest, TurnsTheDrawingsFromTheirSwitches) {
    test::LuaUiFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.getEngine().getService<haylen::debug::DebugPlugin>();
    const haylen::core::Connection drawer = plugin.addDrawer("Scenes", [](const haylen::debug::DebugDrawClient&) {});
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(2);

    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findWindow(haylen::debug::StatsWindow::kTitle);
    ASSERT_NE(gui, nullptr);
    gui->set("sections", {{"expanded", haylen::core::Json::array({"drawings"})}});
    fixture.frames(2);

    std::vector<std::string> names;
    plugin.readDrawingNames(names);
    const auto found = std::ranges::find(names, "Scenes");
    ASSERT_NE(found, names.end());
    const std::string id = std::string(haylen::debug::StatsWindow::kDrawingPrefix) + std::to_string(found - names.begin());
    fixture.click(*gui, id);
    EXPECT_TRUE(plugin.isDrawing("Scenes"));

    plugin.setDrawing("Scenes", false);
    fixture.frames(2);
    const std::optional<haylen::core::Json> toggle = gui->getProperties(id);
    ASSERT_TRUE(toggle.has_value());
    EXPECT_EQ(toggle->at("checked"), false);
}

// A monitor whose value stays keeps its text when another monitor comes and the window builds the charts again.
TEST_F(StatsWindowTest, KeepsTheTextOfAMonitorWhenAnotherOneComes) {
    test::LuaUiFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.getEngine().getService<haylen::debug::DebugPlugin>();
    const haylen::core::Connection first = plugin.addMonitor("a", [] { return std::optional(1.0); });
    plugin.setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(2);

    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findWindow(haylen::debug::StatsWindow::kTitle);
    ASSERT_NE(gui, nullptr);
    const std::string id = std::string(haylen::debug::StatsWindow::kMonitorValuePrefix) + "0";
    // clang-format off
    const auto readText = [&gui, &id] {
        const std::optional<haylen::core::Json> label = gui->getProperties(id);
        return label ? label->value("text", std::string()) : std::string();
    };
    // clang-format on
    EXPECT_EQ(readText(), "a 1");

    const haylen::core::Connection second = plugin.addMonitor("b", [] { return std::optional(2.0); });
    fixture.frames(2);
    EXPECT_EQ(readText(), "a 1");
}

// The debug windows draw in the colors of the debug theme whatever the theme of the app, so a light theme leaves them dark.
TEST_F(StatsWindowTest, DrawsTheDebugWindowsInTheDebugThemeWhateverTheThemeOfTheApp) {
    test::LuaUiFixture fixture;
    fixture.getFixture().runLua("require('haylen.ui').setTheme('light')");
    fixture.getEngine().getService<haylen::debug::DebugPlugin>().setStatsMode(haylen::debug::StatsDisplay::Mode::Full);
    fixture.frames(2);

    const haylen::math::Color raised = haylen::ui::Theme::debug().getColor(haylen::ui::Theme::Color::Raised);
    const haylen::math::Color text = haylen::ui::Theme::debug().getColor(haylen::ui::Theme::Color::Text);
    const haylen::math::Color lightText = haylen::ui::Theme::light().getColor(haylen::ui::Theme::Color::Text);
    const haylen::ui::DrawListPlayer::Drawn drawn = test::UiFixture::inspect(fixture.getUi());
    // clang-format off
    const auto written = [&drawn](const haylen::math::Color& color) {
        return std::ranges::any_of(drawn.texts, [&color](const haylen::ui::DrawListPlayer::DrawnText& shown) { return shown.style.color == color; });
    };
    // clang-format on

    EXPECT_TRUE(std::ranges::any_of(drawn.shapes, [&raised](const haylen::graphics2d::Shape2D& shape) { return shape.color == raised; }));
    EXPECT_TRUE(written(text));
    EXPECT_FALSE(written(lightText));
}

// A monitor whose owner ended samples no more and leaves after the next frame, while a monitor without an owner stays until its connection ends.
TEST(StatsTest, AMonitorWhoseOwnerEndedLeavesAndOneWithoutAnOwnerStays) {
    test::LuaFixture fixture;
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    haylen::core::LifetimeSource owner;
    int samples = 0;
    int unownedSamples = 0;
    const haylen::core::Connection monitor = plugin.addMonitor("owned", [&samples] { return ++samples * 1.0; }, owner.getLifetime());
    haylen::core::Connection unowned = plugin.addMonitor("unowned", [&unownedSamples] { return ++unownedSamples * 1.0; });
    fixture.frames(2);
    EXPECT_EQ(samples, 2);
    EXPECT_EQ(unownedSamples, 2);

    owner.end();
    fixture.frames(2);
    EXPECT_EQ(samples, 2);
    EXPECT_EQ(unownedSamples, 4);
    ASSERT_EQ(MonitorReader::list(plugin).size(), 1U);
    EXPECT_EQ(MonitorReader::list(plugin)[0]->getName(), "unowned");
    EXPECT_FALSE(monitor.isConnected());
    EXPECT_TRUE(unowned.isConnected());

    unowned.disconnect();
    EXPECT_TRUE(MonitorReader::list(plugin).empty());
}

} // namespace haylen::lua::debug
