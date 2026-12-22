#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaApplication.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class RedrawTest : public ::testing::Test {
  protected:
    // Asks for frames while the test says so, like a plugin whose picture moves by itself.
    class AnimatingPlugin final : public haylen::core::Plugin {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("test.animating");
            definition.setName("Animating");
            definition.hook<&AnimatingPlugin::requestFrames>(haylen::core::Stages::kPlatform);
        }
        void requestFrames(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext&) {
            if (animating) {
                engine.getFrames().requestFrame(getLifetime());
            }
        }

        bool animating = false;
    };

    // Events of the test that a listener hears and that nothing hears.
    struct Changed {
        static void describe(haylen::core::TypeBuilder<Changed>& type) {
            type.name("TestChanged").category(haylen::core::TypeDescriptor::Category::Event);
        }
    };
    struct Unheard {
        static void describe(haylen::core::TypeBuilder<Unheard>& type) {
            type.name("TestUnheard").category(haylen::core::TypeDescriptor::Category::Event);
        }
    };

    static constexpr std::uint64_t kSettle = haylen::core::Engine::kSettleFrames;
    static constexpr std::string_view kOnChange = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})";

    // A fixture of an app that redraws on change, which drew its first complete frames and the settle after them, with the application that the test gives.
    [[nodiscard]] static std::unique_ptr<test::LuaFixture> makeIdle(std::map<std::string, std::string> files = {}, std::unique_ptr<haylen::core::Application> application = nullptr) {
        files.emplace("haylen.json", std::string(kOnChange));
        auto fixture = std::make_unique<test::LuaFixture>(std::move(files), std::move(application));
        fixture->frames(10);
        return fixture;
    }

    [[nodiscard]] static std::uint64_t committed(test::LuaFixture& fixture) {
        return fixture.device().getGpu().getCommittedFrames();
    }

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] static std::uint64_t drawn(test::LuaFixture& fixture, int frames, double seconds = 1.0 / 60.0) {
        const std::uint64_t before = committed(fixture);
        fixture.frames(frames, seconds);
        return committed(fixture) - before;
    }
};

TEST_F(RedrawTest, DrawsEveryFrameByDefault) {
    test::LuaFixture fixture;
    fixture.frames(10);
    EXPECT_EQ(fixture.engine().getRedraw(), haylen::platform::Window::Redraw::Always);
    EXPECT_EQ(drawn(fixture, 30), 30U);
}

// A frame that draws nothing allocates nothing either, in the renderer, the text, the UI or the engine.
TEST_F(RedrawTest, IdleAppThatRedrawsOnChangeDrawsAndAllocatesNothing) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle({{"source/main.lua", "local ui = require('haylen.ui') gui = ui.mount(ui.column{ui.label{text = 'Hello'}, ui.button{text = 'Press'}})"}});
    EXPECT_EQ(fixture->engine().getRedraw(), haylen::platform::Window::Redraw::OnChange);
    EXPECT_TRUE(fixture->engine().isFrameComplete());

    const test::AllocationTracker tracker;
    EXPECT_EQ(drawn(*fixture, 60), 0U);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_FALSE(fixture->engine().isDrawing());
}

// The frame that a change needs draws, and the settle of the frames after it draws too, so state that follows a frame behind shows.
TEST_F(RedrawTest, EventOfThePlatformDrawsTheFrameAndItsSettle) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->engine().handleEvent({.type = haylen::platform::Event::Type::MouseMove, .position = {10.0F, 10.0F}});
    EXPECT_EQ(drawn(*fixture, 10), 1U + kSettle);
}

TEST_F(RedrawTest, RequestFromCodeDrawsTheNextFrame) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("require('haylen.window').requestRedraw()");
    EXPECT_EQ(drawn(*fixture, 10), 1U + kSettle);
}

// A request for a later frame draws nothing until its moment, and then the frame of its moment and its settle.
TEST_F(RedrawTest, TimedRequestFromCodeDrawsTheFrameOfItsMoment) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("window = require('haylen.window') owner = {} window.requestRedraw({after = 0.5, owner = owner}) window.requestRedraw({after = 2})");
    EXPECT_EQ(drawn(*fixture, 25), 0U);
    EXPECT_EQ(drawn(*fixture, 20), 1U + kSettle);
    EXPECT_EQ(drawn(*fixture, 60), 0U) << "The second request waits for its own moment.";
    EXPECT_EQ(drawn(*fixture, 40), 1U + kSettle);
}

TEST_F(RedrawTest, TimedRequestRefusesSecondsThatAreNegativeOrNotFinite) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    EXPECT_NE(fixture->lua("require('haylen.window').requestRedraw({after = -1})").find("A frame request waits for a finite number of seconds, zero or more."), std::string::npos);
    EXPECT_NE(fixture->lua("require('haylen.window').requestRedraw({after = 0 / 0})").find("A frame request waits for a finite number of seconds, zero or more."), std::string::npos);
    EXPECT_NE(fixture->lua("require('haylen.window').requestRedraw({later = 1})").find("Unknown option \"later\"."), std::string::npos);
}

// The caret of a field that edits asks only for the frames where it shows or hides, so an app that rests with a field open draws a few frames each second.
TEST_F(RedrawTest, CaretOfAFieldThatEditsDrawsOnlyTheFramesOfItsBlink) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle({{"source/main.lua", "local ui = require('haylen.ui') gui = ui.mount(ui.column{ui.textField{id = 'name'}})"}});
    fixture->runLua("gui:command('name', 'focus')");
    fixture->frames(30);
    ASSERT_EQ(fixture->lua("return require('haylen.ui').focused().id"), "name");

    // Two seconds of a blink of 1.2 seconds change the caret three or four times.
    const std::uint64_t blinking = drawn(*fixture, 120);
    EXPECT_GE(blinking, 2U * (1U + kSettle));
    EXPECT_LE(blinking, 4U * (1U + kSettle));
}

// A carousel that turns by itself draws nothing while it waits and turns on time.
TEST_F(RedrawTest, CarouselThatTurnsByItselfDrawsNothingWhileItWaits) {
    // clang-format off
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle({{"source/main.lua", R"(
        local ui = require('haylen.ui')
        turns = {}
        gui = ui.mount(ui.carousel{height = 120, interval = 1, onChange = function(event) turns[#turns + 1] = event.page end, ui.label{text = 'First'}, ui.label{text = 'Second'}})
    )"}});
    // clang-format on
    EXPECT_EQ(drawn(*fixture, 45), 0U);
    EXPECT_EQ(fixture->lua("return #turns"), "0");

    fixture->frames(10);
    EXPECT_EQ(fixture->lua("return turns[1]"), "2");
}

// A message that rests on screen draws nothing until its time ends, and then leaves.
TEST_F(RedrawTest, MessageWithADurationDrawsNothingWhileItRests) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("require('haylen.ui').showMessage({text = 'Saved', duration = 1, onDismiss = function(event) reason = event.reason end})");
    fixture->frames(30);
    EXPECT_EQ(drawn(*fixture, 20), 0U);
    EXPECT_EQ(fixture->lua("return tostring(reason)"), "nil");

    fixture->frames(60);
    EXPECT_EQ(fixture->lua("return reason"), "timeout");
}

// The time of the frames that draw nothing still passes, so a timer fires on time and the frame it fires in draws.
TEST_F(RedrawTest, TimerFiresOnTimeAndDrawsItsFrame) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("haylen = require('haylen') started = haylen.elapsed() require('haylen.timer').after(0.5, function() fired = haylen.elapsed() end)");
    EXPECT_EQ(drawn(*fixture, 25), 0U);
    EXPECT_EQ(fixture->lua("return tostring(fired)"), "nil");

    EXPECT_EQ(drawn(*fixture, 20), 1U + kSettle);
    EXPECT_NEAR(std::stod(fixture->lua("return fired - started")), 0.5, 1.0 / 60.0 + 1.0e-6);
}

TEST_F(RedrawTest, TweenKeepsDrawingUntilItEnds) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("box = {x = 0} require('haylen.tween').to(box, 0.5, {x = 10})");
    EXPECT_EQ(drawn(*fixture, 20), 20U);
    EXPECT_NEAR(static_cast<double>(drawn(*fixture, 30)), 10.0 + static_cast<double>(kSettle), 1.0);
    EXPECT_EQ(fixture->lua("return box.x"), "10.0");
    EXPECT_EQ(drawn(*fixture, 20), 0U);
}

// After a long idle the next tween starts from its first step and the fixed steps owe nothing for the frames that drew nothing.
TEST_F(RedrawTest, FrameAfterALongIdleNeitherJumpsNorCatchesUp) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle({{"source/main.lua", "steps = 0 require('haylen.scene').push({fixedUpdate = function() steps = steps + 1 end})"}});
    fixture->frames(10);
    EXPECT_EQ(drawn(*fixture, 600), 0U);

    fixture->runLua("steps = 0 box = {x = 0} require('haylen.tween').to(box, 1, {x = 60})");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return steps"), "1");
    EXPECT_LT(std::stod(fixture->lua("return box.x")), 2.0);
}

// The task runs until its sleep as it spawns, and the frame it resumes in draws while the frames of its sleep draw nothing.
TEST_F(RedrawTest, WorkOfTheEventLoopDrawsItsFrames) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    const std::uint64_t before = committed(*fixture);
    fixture->runLua("done = false async = require('async') async.spawn(function() async.sleep(50):await() done = true end)");
    ASSERT_TRUE(fixture->frameUntil([&fixture] { return fixture->lua("return done") == "true"; }));
    fixture->frames(haylen::core::Engine::kSettleFrames);
    EXPECT_EQ(committed(*fixture) - before, 1U + kSettle);
    EXPECT_EQ(drawn(*fixture, 20), 0U);
}

TEST_F(RedrawTest, PluginThatAnimatesKeepsDrawing) {
    auto made = std::make_unique<AnimatingPlugin>();
    AnimatingPlugin& plugin = *made;
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle({}, std::make_unique<test::LuaApplication>([&made](haylen::core::PluginSet& set) { set.add(std::move(made)); }));
    plugin.animating = true;
    EXPECT_EQ(drawn(*fixture, 20), 20U);

    plugin.animating = false;
    EXPECT_EQ(drawn(*fixture, 20), kSettle);
}

TEST_F(RedrawTest, ResizeDrawsTheNewSize) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->device().resize({800.0F, 600.0F});
    EXPECT_EQ(drawn(*fixture, 10), 1U + kSettle);
    EXPECT_EQ(fixture->device().getGpu().getSurfaceSize().width, 800);
}

TEST_F(RedrawTest, ListenerOfTheEventBusDrawsTheNextFrame) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->engine().getTypes().add<Changed>();
    fixture->engine().getTypes().add<Unheard>();
    const haylen::core::Connection listener = fixture->engine().getEvents().on<Changed>([](const Changed&, haylen::core::EventBus::Event&) {});
    fixture->engine().getEvents().emit(Changed{});
    EXPECT_EQ(drawn(*fixture, 10), 1U + kSettle);

    fixture->engine().getEvents().emit(Unheard{});
    EXPECT_EQ(drawn(*fixture, 10), 0U);
}

TEST_F(RedrawTest, ErrorScreenKeepsDrawing) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("require('haylen.timer').after(0, function() error('broken') end)");
    fixture->frames(2);
    ASSERT_NE(fixture->engine().getError(), nullptr);
    EXPECT_EQ(drawn(*fixture, 20), 20U);
}

TEST_F(RedrawTest, ParticlesThatLiveKeepDrawing) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("emitter = require('haylen.particles2d').newEmitter({texture = require('haylen.graphics').whiteTexture(), rate = 0, lifetime = {0.2, 0.2}}) emitter.emitting = false emitter:burst(10)");
    EXPECT_EQ(drawn(*fixture, 5), 5U);

    fixture->runLua("emitter:update(1)");
    EXPECT_EQ(drawn(*fixture, 10), kSettle);
}

TEST_F(RedrawTest, AwakeBodiesKeepDrawing) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("nodesWorld = require('haylen.nodes').newWorld() world = require('haylen.physics2d').world(nodesWorld, {gravity = {0, 0}}) body = world:addBody({type = 'dynamic', position = {0, 0}})");
    EXPECT_EQ(drawn(*fixture, 5), 5U);

    fixture->runLua("world:destroy()");
    EXPECT_EQ(drawn(*fixture, 10), kSettle);
}

// The animator component of a tree of 3D nodes moves the nodes by itself, so the nodes plugin asks for frames while it plays.
TEST_F(RedrawTest, AnimatorOf3DThatPlaysKeepsDrawing) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    // clang-format off
    fixture->runLua(R"(
        local animation3d = require('haylen.animation3d')
        local walk = animation3d.newClip({name = 'walk', tracks = {animation3d.newTrack({target = 'Hips', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 1, 0}})}})
        nodesWorld = require('haylen.nodes').newWorld()
        tree = require('haylen.nodes3d').tree(nodesWorld)
        local character = tree:add({name = 'Character', children = {{name = 'Hips'}}})
        animator = animation3d.animator(character:addComponent('animator3d', {clip = 'walk'}))
        animator:addClip(walk)
    )");
    // clang-format on
    EXPECT_EQ(drawn(*fixture, 20), 20U);

    fixture->runLua("animator.paused = true");
    EXPECT_EQ(drawn(*fixture, 10), kSettle);
}

TEST_F(RedrawTest, AlwaysDrawsAgainOnceTheAppAsksForIt) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    fixture->runLua("require('haylen.window').setRedraw('always')");
    EXPECT_EQ(fixture->lua("return require('haylen.window').redraw()"), "always");
    EXPECT_EQ(drawn(*fixture, 20), 20U);

    fixture->runLua("require('haylen.window').setRedraw('onChange')");
    EXPECT_EQ(fixture->lua("return require('haylen.window').redraw()"), "onChange");
    EXPECT_EQ(drawn(*fixture, 20), 1U + kSettle);
}

TEST_F(RedrawTest, RefusesAnUnknownRedraw) {
    const std::unique_ptr<test::LuaFixture> fixture = makeIdle();
    EXPECT_NE(fixture->lua("require('haylen.window').setRedraw('sometimes')").find("error:"), std::string::npos);
}

} // namespace haylen::lua::core
