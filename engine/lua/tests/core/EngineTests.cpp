#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Ui.hpp"
#include "platform/NativeOverlays.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class EngineTest : public ::testing::Test {
  protected:
};

// The frame loop reuses its storage, so only the scripts allocate, through the allocator of Lua.
TEST_F(EngineTest, SteadyFramesAllocateNothing) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        box = {x = 0}
        require('haylen.scene').push({update = function(self, dt) box.x = box.x + dt end, render = function() end})
        require('haylen.timer').every(0.01, function() end)
        require('haylen.tween').to(box, 100, {x = 5})
    )");
    // clang-format on

    fixture.frames(10);
    const test::AllocationTracker tracker;
    fixture.frames(30);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A window without area, such as a canvas that its page hides, draws nothing, lays nothing out and hands no size to the GPU device or to the UI, while the app runs on, and draws at the right size once it has an area again.
TEST_F(EngineTest, DrawsNothingWhileTheWindowHasNoArea) {
    test::LuaFixture fixture({{"source/main.lua", "count = 0 sizes = {} require('haylen.events').on('windowResized', function(event) sizes[#sizes + 1] = string.format('%dx%d', event.width, event.height) end) require('haylen.ui').mount(require('haylen.ui').column{require('haylen.ui').button{text = 'Play'}}) require('haylen.scene').push({update = function() count = count + 1 end})"}});
    haylen::core::Engine& engine = fixture.engine();
    const haylen::ui::Backend& ui = engine.getService<haylen::ui::Ui>().getBackend();
    fixture.frames(2);
    const std::uint64_t drawnFrames = ui.getFrame();
    const haylen::math::Rect2D mapped = engine.getService<haylen::graphics::Viewport>().getPixelRect();
    const std::string before = fixture.lua("return count");

    fixture.device().resize({0.0F, 0.0F});
    fixture.frames(3);
    EXPECT_FALSE(engine.isDrawing());
    EXPECT_EQ(ui.getFrame(), drawnFrames);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelRect(), mapped);
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize().width, 1920);
    EXPECT_EQ(fixture.lua("return #sizes"), "0");
    EXPECT_EQ(fixture.lua("return count - " + before), "3");

    fixture.device().resize({1280.0F, 720.0F});
    fixture.frames(1);
    EXPECT_TRUE(engine.isDrawing());
    EXPECT_EQ(ui.getFrame(), drawnFrames + 1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelRect().getSize(), (haylen::math::Vec2{1280.0F, 720.0F}));
    EXPECT_EQ(fixture.device().getGpu().getSurfaceSize().width, 1280);
    EXPECT_EQ(fixture.lua("return table.concat(sizes, ',')"), "1280x720");
}

// An app of any orientation turns its design with the screen, so a phone turned on its side keeps the size of the design units and lays out wide.
TEST_F(EngineTest, TurnsTheDesignOfAnAppOfAnyOrientationWithTheScreen) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "orientation": "any", "design": {"width": 440, "height": 956, "scaling": "expand"}})"}});
    haylen::core::Engine& engine = fixture.engine();
    fixture.device().resize({1320.0F, 2868.0F});
    fixture.frames(1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getDesignSize(), haylen::math::Vec2(440.0F, 956.0F));
    const haylen::math::Vec2 portrait = engine.getService<haylen::graphics::Viewport>().getPixelsPerUnit();

    fixture.device().resize({2868.0F, 1320.0F});
    fixture.frames(1);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getDesignSize(), haylen::math::Vec2(956.0F, 440.0F));
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getPixelsPerUnit(), portrait);
    EXPECT_EQ(engine.getService<haylen::graphics::Viewport>().getVisibleRect(), haylen::math::Rect2D(0.0F, 0.0F, 956.0F, 440.0F));
    EXPECT_EQ(fixture.lua("local width, height = require('haylen.viewport').designSize() return width .. ' ' .. height"), "956.0 440.0");
}

TEST_F(EngineTest, HaltsUpdatesByTheLifecycleOptions) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lifecycle": {"halt": "inactive", "muteOnFocusLoss": true}})"}});
    haylen::core::Engine& engine = fixture.engine();
    EXPECT_EQ(engine.getLifecycle().halt, haylen::core::AppConfig::Lifecycle::Halt::Inactive);
    int ticks = 0;
    engine.getService<haylen::core::TimerScheduler>().every(0.05F, [&] { ++ticks; });

    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    EXPECT_TRUE(engine.isHalted());
    EXPECT_TRUE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    EXPECT_FALSE(engine.getService<haylen::audio::Audio>().getMixer().isBusMuted(haylen::audio::Mixer::kMaster)) << "What the app saves of its mute stays its own choice.";
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.audio').outputMuted()) .. ' ' .. tostring(require('haylen.audio').busMuted('master'))"), "true false");
    fixture.frames(5);
    EXPECT_EQ(ticks, 0);

    // Coming back does not jump the clock by the time the app was away.
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    EXPECT_FALSE(engine.getService<haylen::audio::Audio>().getMixer().isOutputMuted());
    fixture.frames(1, 10.0);
    EXPECT_EQ(ticks, 0);
    fixture.frames(1, 0.06);
    EXPECT_EQ(ticks, 1);

    engine.handleEvent({.type = haylen::platform::Event::Type::Suspended});
    EXPECT_TRUE(engine.isHalted());
    const std::uint64_t passes = engine.getService<haylen::graphics2d::Renderer2D>().getStats().passes;
    fixture.frames(3);
    EXPECT_EQ(engine.getService<haylen::graphics2d::Renderer2D>().getStats().passes, passes);
    engine.setLifecycle({.halt = haylen::core::AppConfig::Lifecycle::Halt::Never});
    EXPECT_FALSE(engine.isHalted());
    fixture.frames(1, 0.06);
    fixture.frames(1, 0.06);
    EXPECT_EQ(ticks, 2);
    engine.handleEvent({.type = haylen::platform::Event::Type::Resumed});
    EXPECT_FALSE(engine.isHalted());
}

// The storage and the preferences become durable for an app that the platform may end in the background, also when a listener of the event failed. The preferences commit once the I/O pool reached their write, and the storage commits on the I/O pool after every write queued before it.
TEST_F(EngineTest, MakesSavedDataDurableInTheBackgroundEvenWhenAListenerFails) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.events').on('appBackground', function() require('haylen.preferences').set('progress', 3) error('the save broke') end)");
    const int persisted = fixture.device().getPersistCount();
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    ASSERT_EQ(fixture.engine().getStorage().drain(), nullptr);
    EXPECT_EQ(fixture.device().getPersistCount(), persisted + 2);
    EXPECT_NE(fixture.engine().getStorage().readText("preferences.json").find("\"progress\": 3"), std::string::npos);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("the save broke"), std::string_view::npos);
}

TEST_F(EngineTest, ReportsLowMemoryToTheApp) {
    test::LuaFixture fixture({{"content/kept.json", "{}"}, {"content/dropped.json", "[]"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    const auto kept = assets.load<std::shared_ptr<const haylen::core::Json>>("json", "kept.json");
    static_cast<void>(assets.load<std::shared_ptr<const haylen::core::Json>>("json", "dropped.json"));
    EXPECT_EQ(assets.getCachedCount(), 1U);

    std::vector<haylen::platform::Event::MemoryLevel> warnings;
    const haylen::core::ScopedConnection lowMemory(fixture.engine().getEvents().on<haylen::core::Engine::AppLowMemory>([&](const haylen::core::Engine::AppLowMemory& memory, haylen::core::EventBus::Event&) { warnings.push_back(memory.level); }));
    // clang-format off
    fixture.runLua(R"(
        levels = {}
        require('haylen.events').on('appLowMemory', function(data) levels[#levels + 1] = 'app ' .. data.level end)
    )");
    // clang-format on

    fixture.frames(1);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory, .memoryLevel = haylen::platform::Event::MemoryLevel::Warning});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory, .memoryLevel = haylen::platform::Event::MemoryLevel::Critical});
    EXPECT_EQ(warnings, (std::vector<haylen::platform::Event::MemoryLevel>{haylen::platform::Event::MemoryLevel::Warning, haylen::platform::Event::MemoryLevel::Critical}));
    EXPECT_EQ(fixture.lua("return table.concat(levels, ', ')"), "app warning, app critical");
    EXPECT_EQ(assets.releaseUnused(), 0U) << "The warning already pruned the entries of released assets.";
}

TEST_F(EngineTest, PublishesTheLinksThatOpenTheApp) {
    // The link that launched the process waits until the main script of the app listens.
    test::LuaFixture fixture({{"source/main.lua", "links = {} require('haylen.events').on('linkOpened', function(link) links[#links + 1] = link.url end)"}}, nullptr, {.link = "island://open?map=harbor"});
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=peak");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(links, ', ')"), "island://open?map=harbor, island://open?map=cave, island://open?map=peak");
}

// A file of a type that the app declares arrives as its URL with the links, and the app hears its path apart from them.
TEST_F(EngineTest, PublishesTheFilesThatOpenTheAppApartFromTheLinks) {
    // clang-format off
    const std::string main = R"(
        opened = {}
        local events = require('haylen.events')
        events.on('fileOpened', function(file) opened[#opened + 1] = file.path .. ' ' .. file.name end)
        events.on('linkOpened', function(link) opened[#opened + 1] = link.url end))";
    // clang-format on
    test::LuaFixture fixture({{"source/main.lua", main}}, nullptr, {.link = "file:///levels/My%20Level.level"});
    fixture.frames(1);
    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(opened, ', ')"), "/levels/My Level.level My Level.level, island://open?map=cave");
}

// The files of one drop reach the app that plays together, with the point where they fell in design units, also an app that another app launched.
TEST_F(EngineTest, PublishesTheFilesDroppedOnTheWindowTogether) {
    const std::string main = "drops = {} require('haylen.events').on('filesDropped', function(drop) drops[#drops + 1] = drop end)";
    test::LuaFixture fixture({{"source/main.lua", main}});
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}, {"source/main.lua", main}});
    fixture.frames(1);

    const haylen::graphics::Viewport& viewport = fixture.engine().getService<haylen::graphics::Viewport>();
    haylen::platform::Process::getCurrent().getSystemState().reportFileDrop({.paths = {"/levels/My Level.level", "/levels/art"}, .position = viewport.toFramebuffer({40.0F, 30.0F})});
    fixture.frames(1);
    EXPECT_TRUE(fixture.engine().isLaunched());
    EXPECT_EQ(fixture.lua("return #drops"), "1");
    EXPECT_EQ(fixture.lua("local files = drops[1].files return table.concat({#files, files[1].path, files[1].name, files[2].name}, ', ')"), "2, /levels/My Level.level, My Level.level, art");
    EXPECT_EQ(fixture.lua("return string.format('%.0f %.0f', drops[1].x, drops[1].y)"), "40 30");
}

// The schemes of the links belong to the app that the process installed, so a link ends a launched app and waits for the app that launched it.
TEST_F(EngineTest, EndsALaunchedAppForTheLinksOfTheAppThatLaunchedIt) {
    const std::string main = "links = {} require('haylen.events').on('linkOpened', function(event) links[#links + 1] = event.url end)";
    test::LuaFixture fixture({{"source/main.lua", main}});
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}, {"source/main.lua", main}});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #links"), "0");

    haylen::platform::Process::getCurrent().getSystemState().reportLink("island://open?map=cave");
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().isLaunched());
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return #links") == "1"; }));
    EXPECT_EQ(fixture.lua("return links[1]"), "island://open?map=cave");
    EXPECT_TRUE(haylen::platform::Process::getCurrent().getSystemState().getLinks().take().empty());
}

// A Lua file that does not compile stops the app with the code `syntax`, whether the engine loads it, a `require` of the app does or the app raises the message of that failure again.
TEST_F(EngineTest, NamesTheKindAndThePhaseOfErrors) {
    {
        test::LuaFixture fixture({{"source/main.lua", "local broken = "}});
        EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "startup");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("file"), "source/main.lua");
    }
    {
        test::LuaFixture fixture({{"source/main.lua", "require('haylen.scene').push({update = function() require('broken') end})"}, {"source/broken.lua", "return {"}});
        fixture.frames(2);
        EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "frame");
        EXPECT_EQ(fixture.engine().getErrorRecord().at("file"), "source/broken.lua");
    }
    test::LuaFixture fixture({{"source/main.lua", "local ok, message = pcall(require, 'broken') error(message, 0)"}, {"source/broken.lua", "return {"}});
    EXPECT_EQ(fixture.engine().getErrorRecord().at("code"), "syntax");
}

TEST_F(EngineTest, NamesThePhaseOfErrorsAfterAStartThatFailed) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen.timer').after(0, function() error('later', 0) end)\nerror('first', 0)"}});
    EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "startup");

    fixture.engine().recover();
    fixture.frames(3);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "later");
    EXPECT_EQ(fixture.engine().getErrorRecord().at("phase"), "frame");
}

TEST_F(EngineTest, HandsTheErrorThatStoppedTheAppToTheHost) {
    test::LuaFixture fixture({{"source/main.lua", "local function explode()\n    error('the island sank')\nend\nexplode()"}});
    ASSERT_EQ(fixture.device().getErrorReports().size(), 1U);
    const haylen::core::Json& report = fixture.device().getErrorReports().front();
    EXPECT_EQ(report.at("message"), "the island sank");
    EXPECT_EQ(report.at("file"), "source/main.lua");
    EXPECT_EQ(report.at("line"), 2);
    EXPECT_NE(report.at("traceback").get<std::string>().find("source/main.lua:2"), std::string::npos);
    ASSERT_FALSE(report.at("frames").empty());
    EXPECT_EQ(report.at("frames").at(1), (haylen::core::Json{{"source", "source/main.lua"}, {"line", 2}, {"function", "local 'explode'"}, {"kind", "script"}}));
    EXPECT_EQ(report.at("code"), "runtime");
    EXPECT_EQ(report.at("phase"), "startup");
    EXPECT_EQ(report, fixture.engine().getErrorRecord());

    // Only the error that the error screen shows reaches the platform.
    fixture.engine().reportError("a later failure");
    EXPECT_EQ(fixture.device().getErrorReports().size(), 1U);
}

TEST_F(EngineTest, ReportsFailuresOfListenersWhenNativeUiCoversTheApp) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.events').on('appInactive', function() error('the cover broke', 0) end)");
    fixture.device().getNativeOverlays().coverApp();
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "the cover broke");
    EXPECT_EQ(fixture.engine().getAppState(), haylen::core::Engine::AppState::Inactive);
}

TEST_F(EngineTest, ShowsErrorsOfAsyncTasksWithTheirStack) {
    test::LuaFixture fixture({{"source/scenes/loader.lua", "return function()\n    require('async').sleep(1):await()\n    error('the island failed to load')\nend"}});
    fixture.runLua("require('async').spawn(require('scenes.loader'))");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_EQ(error.getMessage(), "the island failed to load");
    EXPECT_EQ(error.getFile(), "source/scenes/loader.lua");
    EXPECT_EQ(error.getLine(), 3);

    // The task shows its own frames only, without the native entry of Varn that runs it, and the task function, which native code calls, shows where it is defined.
    ASSERT_EQ(error.getFrames().size(), 2U);
    EXPECT_EQ(error.getFrames()[0].source, "[C]");
    EXPECT_EQ(error.getFrames()[0].function, "global 'error'");
    EXPECT_EQ(error.getFrames()[0].kind, haylen::core::AppError::Frame::Kind::Native);
    EXPECT_EQ(error.getFrames()[1].source, "source/scenes/loader.lua");
    EXPECT_EQ(error.getFrames()[1].line, 3);
    EXPECT_EQ(error.getFrames()[1].function, "function <source/scenes/loader.lua:1>");
    EXPECT_EQ(error.getFrames()[1].kind, haylen::core::AppError::Frame::Kind::Script);
    ASSERT_FALSE(fixture.device().getErrorReports().empty());
    EXPECT_EQ(fixture.device().getErrorReports().back(), fixture.engine().getErrorRecord());
    EXPECT_NE(fixture.lua("require('async').spawn(3)").find("bad argument #1 to 'spawn' (function expected, got number)"), std::string::npos);
}

TEST_F(EngineTest, BoundsThePollOfTheEventLoopByTheFrameTime) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        steps = 0
        for task = 1, 2000 do
            async.spawn(function()
                while true do
                    steps = steps + 1
                    async.yield():await()
                end
            end)
        end
    )");
    // clang-format on

    // Tasks that always hand the loop back would keep an unbounded poll running for ever, so each frame takes what its budget allows and leaves the rest ready.
    const auto started = std::chrono::steady_clock::now();
    fixture.frames(1);
    EXPECT_LT(std::chrono::steady_clock::now() - started, std::chrono::seconds(1));
    const haylen::core::Engine::EventLoopPoll& polled = fixture.engine().getEventLoopPoll();
    EXPECT_EQ(polled.budget, std::chrono::nanoseconds(4166666));
    EXPECT_TRUE(polled.ran);
    EXPECT_TRUE(polled.pending);
    EXPECT_EQ(polled.idleMilliseconds, 0);
    const std::string first = fixture.lua("return steps");
    EXPECT_TRUE(fixture.frameUntil([&] { return fixture.lua("return steps") != first; }));
    EXPECT_EQ(fixture.lua("local loop = require('haylen.debug').stats().eventLoop return string.format('%.6f %s %s %d', loop.budget, loop.ran, loop.pending, loop.idle)"), "0.004167 true true 0");

    // The budget is a quarter of the frame time, never less than 1 millisecond and never more than 8.
    fixture.frames(1, 1.0);
    EXPECT_EQ(fixture.engine().getEventLoopPoll().budget, std::chrono::milliseconds(8));
    fixture.frames(1, 0.001);
    EXPECT_EQ(fixture.engine().getEventLoopPoll().budget, std::chrono::milliseconds(1));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EngineTest, KeepsRunningWhileEveryRejectionIsObservedOrHandled) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async = require('async')
        local bridge = require('haylen.bridge')
        local cancellation = require('haylen').newCancellation()
        local function failing(message)
            return async.promise(function()
                async.sleep(1):await()
                error(message, 0)
            end)
        end
        caught = failing('A failure that does not matter.'):catch(function(message) return 'caught ' .. message end)
        abandoned = bridge.callAsync('store.slow', nil, {cancel = cancellation})
        cancellation:cancel()
        async.spawn(function()
            local results = async.allSettled({failing('First.'), failing('Second.')}):await()
            settled = tostring(results[1].ok) .. ' ' .. results[2].error
            recovered = caught:await()
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(recovered ~= nil)") == "true"; }));
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return settled .. ' | ' .. recovered"), "false Second. | caught A failure that does not matter.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A raised table describes its failure, so a cancellation never reaches the error screen, and any other code shows its message.
TEST_F(EngineTest, ShowsTheFailuresOfRaisedTablesExceptCancellations) {
    test::LuaFixture fixture;
    fixture.runLua("require('async').promise(function() error({code = 'cancelled', message = 'The download stopped.'}) end)");
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.runLua("require('async').promise(function() error({code = 'broken', message = 'The download broke.', data = {retry = 2}}) end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(fixture.engine().getError()->getMessage(), "A promise rejected, and nothing awaited or caught it. The download broke.");
}

// A request that the app cancelled, alone or inside a combinator, and a wait on a listener that it closed end by its own decision, so nothing stops the app when nobody awaits them.
TEST_F(EngineTest, KeepsTheNetworkCallsThatTheAppEndedOffTheErrorScreen) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local async, http, socket = require('async'), require('http'), require('socket')
        closed = false
        async.spawn(function()
            local listener = socket.tcp.listen('127.0.0.1', 0):await()
            local controller = http.client.controller()
            local options = {url = 'http://127.0.0.1:' .. listener.port .. '/', controller = controller}
            http.client.request(options)
            async.all({http.client.request(options)})
            async.sleep(20):await()
            controller:cancel()
            listener:close()

            local idle = socket.tcp.listen('127.0.0.1', 0):await()
            idle:accept()
            idle:close()
            closed = true
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return closed") == "true"; }));
    fixture.frames(5);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(EngineTest, StopsTheAppWhenARejectionOfNativeCodeIsNotObserved) {
    test::LuaFixture fixture({{"source/main.lua", "require('haylen.jobs').spawn(function() error('The job that nobody awaits failed.', 0) end)"}});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    EXPECT_TRUE(fixture.engine().getError()->getMessage().starts_with("A promise rejected, and nothing awaited or caught it. The job that nobody awaits failed.")) << fixture.engine().getError()->getMessage();
}

} // namespace haylen::lua::core
