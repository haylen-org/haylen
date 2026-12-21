#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(SignalLuaTest, ConnectsWithPriorityOnceOwnersAndDeferral) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        signal = require('haylen.signal')
        hit = signal.new('hit')
        calls = {}
        local function record(name) return function(...) calls[#calls + 1] = name .. ':' .. table.concat({...}, '/') end end
        hit:connect(record('normal'))
        hit:connect(record('first'), {priority = 5})
        hit:connect(record('once'), {once = true})
        later = hit:connect(record('later'), {deferred = true})
        owner = {}
        hit:connect(record('owned'), {owner = owner})
        hit:emit(1, 2)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:1/2 normal:1/2 once:1/2 owned:1/2");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return calls[#calls] .. ' ' .. hit.size .. ' ' .. hit.emissionCount .. ' ' .. hit.name"), "later:1/2 4 1 hit");

    fixture.runLua("calls = {} owner = nil collectgarbage() collectgarbage() later.blocked = true hit:emit(3)");
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ') .. ' ' .. tostring(later.blocked)"), "first:3 normal:3 true");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return hit.size"), "3");

    fixture.runLua("calls = {} hit.blocked = true hit:emit(4) hit.blocked = false later.blocked = false later:disconnect() hit:emit(5)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ') .. ' ' .. tostring(hit.blocked)"), "first:5 normal:5 false");
    EXPECT_EQ(fixture.lua("local list = signal.list() return #list .. ' ' .. list[1].name .. ' ' .. list[1].listeners .. ' ' .. list[1].emissions .. ' ' .. list[1].stale"), "1 hit 2 4 0");
    EXPECT_NE(fixture.lua("hit:connect(function() end, {weak = true})").find("Unknown option \"weak\""), std::string::npos);
    EXPECT_NE(fixture.lua("hit:connect(function() end, {owner = 5})").find("An owner must be a table or a userdata"), std::string::npos);

    // A deferred once listener runs its one call at the end of the frame.
    fixture.runLua("calls = {} hit:connect(function(value) calls[#calls + 1] = 'deferred once:' .. value end, {once = true, deferred = true}) hit:emit(6) hit:emit(7)");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:6 normal:6 first:7 normal:7 deferred once:6");

    // A deferred listener that disconnects, or whose owner is collected, before the end of the frame misses the call queued for it.
    // clang-format off
    fixture.runLua(R"(
        calls = {}
        local dropped = hit:connect(function() calls[#calls + 1] = 'dropped' end, {deferred = true})
        local owner = {}
        hit:connect(function() calls[#calls + 1] = 'collected' end, {deferred = true, owner = owner})
        hit:emit(8)
        dropped:disconnect()
        owner = nil
        collectgarbage()
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ' ')"), "first:8 normal:8");
}

// The values of a deferred call reach the listener on a stack that grows for them, however many the emit passed, also when a coroutine emitted them and the stack of the main thread is small.
TEST(SignalLuaTest, DeliversADeferredCallWithManyValues) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local burst = require('haylen.signal').new('burst')
        burst:connect(function(...) received = select('#', ...) .. ' ' .. select(-1, ...) end, {deferred = true})
        local values = {}
        for index = 1, 100000 do
            values[index] = index
        end
        coroutine.wrap(function() burst:emit(table.unpack(values)) end)()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return received"), "100000 100000");
}

TEST(EventsLuaTest, PublishesAndSubscribesByName) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        events = require('haylen.events')
        calls = {}
        events.on('damage', function(target, amount) calls[#calls + 1] = 'any ' .. target .. ' ' .. amount end)
        events.on('damage', function(target) calls[#calls + 1] = 'shield ' .. target return target == 'hero' end, {priority = 10, channel = 'player'})
        events.on('damage', function(_, amount) calls[#calls + 1] = 'big ' .. amount end, {once = true, filter = function(_, amount) return amount > 5 end})
        first = events.emitTo('player', 'damage', 'hero', 3)
        second = events.emit('damage', 'goblin', 9)
        events.emit('damage', 'goblin', 10)
        events.post('damage', 'queued', 1)
        events.postTo('player', 'damage', 'late', 2)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(calls, ', ')"), "shield hero, any goblin 9, big 9, any goblin 10");
    EXPECT_EQ(fixture.lua("return tostring(first) .. ' ' .. tostring(second)"), "true false");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(calls, ', ', 5)"), "any queued 1, shield late, any late 2");

    EXPECT_EQ(fixture.lua("for _, s in ipairs(events.topics()) do if s.name == 'damage' then return s.name .. ' ' .. s.listeners .. ' ' .. s.emissions end end"), "damage 2 5");
    EXPECT_NE(fixture.lua("events.on('x', function() end, {channels = 'a'})").find("Unknown option \"channels\""), std::string::npos);
    EXPECT_NE(fixture.lua("events.on('x', function() end, {filter = 3})").find("The option \"filter\" of \"on\" is invalid: function expected, got number."), std::string::npos);
    EXPECT_NE(fixture.lua("events.on('boom', function() error('listener broke') end) events.emit('boom')").find("listener broke"), std::string::npos);
}

TEST(EventsLuaTest, ReceivesEngineLifecycleEvents) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        events = require('haylen.events')
        scene = require('haylen.scene')
        log = {}
        for _, name in ipairs({'paused', 'unpaused', 'appInactive', 'appActive', 'appBackground', 'windowResized', 'sceneEntered', 'sceneExited', 'sceneEnterTransitionFinished'}) do
            events.on(name, function(payload) log[#log + 1] = name .. (type(payload) == 'table' and (payload.width and (' ' .. payload.width) or (payload.scene == menu and ' menu' or ' table')) or '') end)
        end
        menu = {}
        scene.push(menu)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("haylen.setPaused(true) haylen.setPaused(false) scene.pop()");
    fixture.frames(1);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resized});
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "sceneEntered menu, sceneEnterTransitionFinished menu, paused, unpaused, sceneExited menu, appInactive, appBackground, windowResized 1920.0");
    EXPECT_EQ(fixture.lua("return haylen.appState() .. ' ' .. tostring(haylen.halted()) .. ' ' .. tostring(haylen.paused())"), "background true false");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    EXPECT_EQ(fixture.lua("return haylen.appState() .. ' ' .. tostring(haylen.halted())"), "inactive false");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    EXPECT_EQ(fixture.lua("return haylen.appState()"), "active");
}

// An event of the engine reaches Lua as one table of the registered fields of its type, with enums by their names and without the fields that hold nothing.
TEST(EventsLuaTest, ReceivesTheRegisteredFieldsOfEngineEvents) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "design": {"width": 960, "height": 540, "scaling": "fit"}})"}});
    // clang-format off
    fixture.runLua(R"(
        events = require('haylen.events')
        log = {}
        events.on('appLowMemory', function(memory) log[#log + 1] = 'memory ' .. memory.level end)
        events.on('keyboardShown', function(keyboard) log[#log + 1] = 'keyboard ' .. keyboard.y .. ' ' .. keyboard.height end)
        events.on('powerSavingChanged', function(saving) log[#log + 1] = 'saving ' .. tostring(saving.enabled) end)
    )");
    // clang-format on
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::LowMemory, .memoryLevel = haylen::platform::Event::MemoryLevel::Critical});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = {0.0F, 600.0F, 1920.0F, 480.0F}});
    fixture.device().setPowerSaving(true);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(log, ', ')"), "memory critical, keyboard 300.0 240.0, saving true");
}

// A plugin of the app publishes its own C++ event, which scripts hear by its event name with the fields it registered.
class EventsLuaPluginTest : public ::testing::Test {
  protected:
    struct Scored {
        int points = 0;
        std::string_view player;

        static void describe(haylen::core::TypeBuilder<Scored>& type) {
            type.name("TestScored").category(haylen::core::TypeDescriptor::Category::Event).field<&Scored::points>("points").field<&Scored::player>("player");
        }
    };

    // The accessors of the event `maps.RegionChanged` of a plugin, whose value is the number of the region, which the engine hands them in `target`.
    class RegionAccessors final : public haylen::core::TypeAccessorsProvider {
      public:
        const haylen::core::Variant& read(HaylenInstance target, std::uint32_t) override {
            value = haylen::core::Variant::fromInteger(*static_cast<const std::int64_t*>(target.pointer));
            return value;
        }
        void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {}
        const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
            return value;
        }
        bool isValid(HaylenInstance) noexcept override {
            return true;
        }

      private:
        haylen::core::Variant value;
    };
};

TEST_F(EventsLuaPluginTest, HearsTheEventsOfCppByTheirName) {
    test::LuaFixture fixture;
    fixture.engine().getTypes().add<Scored>();
    fixture.runLua("events = require('haylen.events') heard = {} events.on('testScored', function(score) heard[#heard + 1] = score.player .. ' ' .. score.points end)");
    fixture.engine().getEvents().emit(Scored{.points = 3, .player = "ana"});
    fixture.engine().getEvents().post(Scored{.points = 5, .player = "ben"});
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "ana 3");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "ana 3, ben 5");

    // Only the engine and the plugins publish their events, and an event of the app takes a name of letters and digits.
    EXPECT_NE(fixture.lua("events.emit('testScored', 1)").find("The event \"testScored\" belongs to the engine or a plugin, so only they publish it."), std::string::npos);
    EXPECT_NE(fixture.lua("events.post('appActive')").find("The event \"appActive\" belongs to the engine or a plugin"), std::string::npos);
    EXPECT_NE(fixture.lua("events.on('player.died', function() end)").find("The name \"player.died\" is not the name of an event. Name an event in camelCase with letters and digits, such as \"scoreChanged\"."), std::string::npos);
    EXPECT_NE(fixture.lua("events.emit('Score')").find("The name \"Score\" is not the name of an event."), std::string::npos);
}

// A plugin of any language registers an event type through the contract, and scripts hear it by its event name with the fields that its accessors read.
TEST_F(EventsLuaPluginTest, HearsTheEventsThatAPluginRegistersThroughTheContract) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    const haylen::core::TypesClient types(engine.findObject(haylen::core::Names::intern(haylen::core::TypesClient::kName)));
    const haylen::core::EventsClient events(engine.findObject(haylen::core::Names::intern(haylen::core::EventsClient::kName)));
    RegionAccessors accessors;
    const std::array properties{haylen::core::TypesClient::Property::toC({.name = "region", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly, .marks = {}, .unit = "", .range = {}, .next = nullptr})};
    const std::uint32_t changed = types.add({.name = "maps.RegionChanged", .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}, .next = nullptr}, haylen::core::TypeAccessorsClient(accessors.getObject()));

    fixture.runLua("events = require('haylen.events') heard = {} events.on('maps.regionChanged', function(change) heard[#heard + 1] = change.region end)");
    std::int64_t region = 7;
    EXPECT_FALSE(events.emit({.type = changed, .pointer = &region}, ""));
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "7");
    EXPECT_NE(fixture.lua("events.emit('maps.regionChanged', 1)").find("belongs to the engine or a plugin, so only they publish it."), std::string::npos);
}

TEST(EventsLuaTest, ScenesListenForAsLongAsTheyLive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        signal = require('haylen.signal')
        timer = require('haylen.timer')
        events = require('haylen.events')
        changed = signal.new()
        heard = {}
        Level = haylen.class('Level', scene.Scene)
        function Level:enter()
            self:listen(changed, function(value) heard[#heard + 1] = 'signal ' .. value end)
            self:listen('score', function(value) heard[#heard + 1] = 'event ' .. value end)
            timer.every(0.1, function() heard[#heard + 1] = 'tick' end, {owner = self, count = 50})
        end
        level = Level()
        plain = {}
        scene.listen(plain, 'score', function(value) heard[#heard + 1] = 'plain ' .. value end, {priority = 1})
        scene.push(level)
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("changed:emit(1) events.emit('score', 2)");
    fixture.frames(6, 0.02);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "signal 1, plain 2, event 2, tick");
    fixture.runLua("heard = {} scene.pop()");
    fixture.frames(1);
    fixture.runLua("changed:emit(3) events.emit('score', 4)");
    fixture.frames(10, 0.02);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "plain 4");
    EXPECT_NE(fixture.lua("scene.listen({}, 5, function() end)").find("signal or event name expected"), std::string::npos);
    EXPECT_NE(fixture.lua("scene.listen(3, 'x', function() end)").find("An owner must be a table or a userdata"), std::string::npos);
}

TEST(EventsLuaTest, OwnerFunctionsDoNotKeepTheirOwnerAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        events = require('haylen.events')
        tracker = setmetatable({}, {__mode = 'k'})
        do
            local enemy = {name = 'goblin'}
            tracker[enemy] = true
            events.on('turn', function() enemy.turns = (enemy.turns or 0) + 1 end, {owner = enemy})
        end
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("for _, topic in ipairs(require('haylen.events').topics()) do if topic.name == 'turn' then return tostring(next(tracker)) .. ' ' .. topic.listeners end end"), "nil 0");
}

TEST(SignalLuaTest, ListenersDoNotKeepTheirSignalAlive) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        signal = require('haylen.signal')
        tracker = setmetatable({}, {__mode = 'k'})
        do
            local button = {pressed = signal.new()}
            tracker[button.pressed] = true
            button.pressed:connect(function() button.presses = (button.presses or 0) + 1 end)
            button.pressed:emit()
            presses = button.presses
        end
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(next(tracker)) .. ' ' .. presses"), "nil 1");
}

TEST(EventsLuaTest, ListenersOfACollectedOwnerCountAsStaleUntilRemoved) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        events = require('haylen.events')
        signal = require('haylen.signal')
        tick = signal.new('tick')
        function counts()
            local topic
            for _, entry in ipairs(events.topics()) do
                if entry.name == 'pulse' then topic = entry end
            end
            local named = signal.list()[1]
            return topic.listeners .. ' ' .. topic.stale .. ' ' .. named.listeners .. ' ' .. named.stale
        end
        do
            local owner = {}
            events.on('pulse', function() end, {owner = owner})
            tick:connect(function() end, {owner = owner})
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return counts()"), "1 0 1 0");

    fixture.runLua("collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("return counts()"), "1 1 1 1");
    fixture.runLua("events.emit('pulse')");
    EXPECT_EQ(fixture.lua("return counts()"), "0 0 1 1");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return counts()"), "0 0 0 0");
}

TEST(CoreLuaTest, PausesAndConfiguresTheLifecycle) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        counts = {game = 0, menu = 0, timer = 0, menuTimer = 0, realTimer = 0}
        game = {update = function() counts.game = counts.game + 1 end}
        menu = {processMode = 'whenPaused', transparent = true, update = function() counts.menu = counts.menu + 1 end}
        timer.every(0.1, function() counts.timer = counts.timer + 1 end)
        timer.every(0.1, function() counts.menuTimer = counts.menuTimer + 1 end, {owner = menu})
        timer.every(0.1, function() counts.realTimer = counts.realTimer + 1 end, {processMode = 'always', unscaled = true})
        scene.push(game)
        scene.push(menu)
        haylen.setTimeScale(0)
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.game .. ' ' .. counts.menu .. ' ' .. counts.timer .. ' ' .. counts.menuTimer .. ' ' .. counts.realTimer"), "0 5 0 0 5");
    fixture.runLua("haylen.setTimeScale(1)");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.menu .. ' ' .. counts.timer .. ' ' .. counts.menuTimer"), "10 0 5");

    EXPECT_EQ(fixture.lua("local l = haylen.lifecycle() return tostring(l.pauseOnBackground) .. tostring(l.pauseOnFocusLoss) .. tostring(l.muteOnFocusLoss)"), "truefalsefalse");
    fixture.runLua("haylen.setLifecycle({pauseOnFocusLoss = true})");
    EXPECT_TRUE(fixture.engine().getLifecycle().pauseOnFocusLoss);
    EXPECT_TRUE(fixture.engine().getLifecycle().pauseOnBackground);
    EXPECT_EQ(fixture.lua("return haylen.config.lifecycle.pauseOnBackground"), "true");
    EXPECT_NE(fixture.lua("haylen.setLifecycle({pauseOnSleep = true})").find("Unknown option \"pauseOnSleep\""), std::string::npos);
    EXPECT_NE(fixture.lua("scene.push({processMode = 'sometimes'})").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("timer.after(1, function() end, {count = 2})").find("Unknown option \"count\""), std::string::npos);
}

TEST(CoreLuaTest, TimersAndTweensFollowTheModeOfTheirOwner) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        haylen = require('haylen')
        scene = require('haylen.scene')
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        counts = {scene = 0, table = 0}
        level = {}
        music = {processMode = 'whenPaused'}
        box = {v = 0}
        scene.push(level)
        timer.every(0.1, function() counts.scene = counts.scene + 1 end, {owner = level})
        timer.every(0.1, function() counts.table = counts.table + 1 end, {owner = music})
        tween.to(box, 100, {v = 100}, {owner = level})
        haylen.setPaused(true)
    )");
    // clang-format on
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. counts.table .. ' ' .. box.v"), "0 5 0");

    fixture.runLua("level.processMode = 'always' music.processMode = 'pausable'");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. counts.table .. ' ' .. tostring(box.v > 0)"), "5 5 true");

    fixture.runLua("level.processMode = nil moved = box.v");
    fixture.frames(5, 0.1);
    EXPECT_EQ(fixture.lua("return counts.scene .. ' ' .. tostring(box.v == moved)"), "5 true");
}

// An owner gives its mode once per frame to everything it owns, however much that is.
TEST(CoreLuaTest, OwnersGiveTheirModeOncePerFrame) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        timer = require('haylen.timer')
        tween = require('haylen.tween')
        reads = 0
        owner = setmetatable({}, {__index = function(_, key) if key == 'processMode' then reads = reads + 1 end end})
        for index = 1, 20 do
            timer.every(0.01, function() end, {owner = owner})
            tween.to({x = 0}, 100, {x = 1}, {owner = owner})
        end
    )");
    // clang-format on
    fixture.frames(1);
    fixture.runLua("reads = 0");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return reads"), "3");
}

TEST(AutoloadTest, LoadsModulesBeforeMainAndRunsTheirCallbacks) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["state.player-data"]}})"},
        {"source/state/player-data.lua", R"(
            local data = {coins = 0, log = {}}
            function data:start()
                self.log[#self.log + 1] = 'start'
                require('haylen.input').on('keyDown', function(event) self.log[#self.log + 1] = event.type end, {owner = self})
            end
            function data:update(dt) self.coins = self.coins + 1 end
            function data:lateUpdate(dt) self.lateUpdates = (self.lateUpdates or 0) + 1 end
            function data:ui() self.uis = (self.uis or 0) + 1 end
            function data:stop() self.log[#self.log + 1] = 'stop' end
            return data
        )"},
        {"source/state/menu-music.lua", "return {processMode = 'whenPaused', ticks = 0, update = function(self) self.ticks = self.ticks + 1 end}"},
        {"source/main.lua", "startCoins = require('haylen').autoloads.playerData.coins sameTable = require('state.player-data') == require('haylen').autoloads.playerData"},
    });
    // clang-format on
    EXPECT_EQ(fixture.lua("return startCoins .. ' ' .. tostring(sameTable)"), "0 true");
    fixture.frames(3);
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::A});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local data = require('state.player-data') return data.coins .. ' ' .. table.concat(data.log, ',')"), "4 start,keyDown");
    EXPECT_EQ(fixture.lua("local data = require('state.player-data') return data.lateUpdates .. ' ' .. data.uis"), "4 4");

    fixture.runLua("haylen = require('haylen') music = haylen.autoload('soundtrack', 'state.menu-music')");
    fixture.frames(1);
    fixture.runLua("haylen.setPaused(true)");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return music.ticks .. ' ' .. tostring(haylen.autoloads.soundtrack == music)"), "2 true");
    EXPECT_EQ(fixture.lua("return require('state.player-data').coins"), "5");
    EXPECT_NE(fixture.lua("haylen.autoload('soundtrack', 'state.player-data')").find("already exists"), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.autoload('state.menu-music')").find("is already the autoload \"soundtrack\""), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.autoload('missing.module')").find("missing/module"), std::string::npos);
    EXPECT_NE(fixture.lua("haylen.autoload('', 'state.menu-music')").find("An autoload needs a name."), std::string::npos);

    fixture.runLua("stopLog = require('state.player-data').log");
    fixture.engine().stop();
    EXPECT_EQ(fixture.lua("return stopLog[#stopLog]"), "stop");
}

// The error screen stops the app, so its autoloads hear no more input, like its scenes.
TEST(AutoloadTest, HearsNoInputWhileTheErrorScreenShows) {
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["listener"]}})"},
        {"source/listener.lua", "heard = {} return {start = function(self) require('haylen.input').on('keyDown', function(event) heard[#heard + 1] = event.type end, {owner = self}) end}"},
    });
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::A});
    fixture.frames(1);
    fixture.engine().reportError("The level broke.");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::B});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return #heard"), "1");
}

// An autoload draws its overlay once in each frame, also while a transition covers the scenes, and draws none once the error screen shows.
TEST(AutoloadTest, DrawsItsOverlayInEveryFrameUntilTheErrorScreenShows) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["clock"]}})"},
        {"source/clock.lua", R"(
            local graphics2d = require('haylen.graphics2d')
            overlays = 0
            return {overlay = function()
                graphics2d.beginScreen()
                graphics2d.drawRect({0, 0, 10, 10}, '#FFFFFF')
                overlays = overlays + 1
            end}
        )"},
        {"source/main.lua", "scene = require('haylen.scene') scene.push({})"},
    });
    // clang-format on
    fixture.frames(1);
    fixture.runLua("overlays = 0 scene.push({}, {duration = 1, effect = 'fade'})");
    fixture.frames(3, 0.1);
    EXPECT_EQ(fixture.lua("return overlays .. ' ' .. tostring(scene.transitioning())"), "3 true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    fixture.engine().reportError("The level broke.");
    fixture.runLua("overlays = 0");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return overlays"), "0");
}

TEST(AutoloadTest, StopsEveryAutoloadWhenOneFails) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["first", "second"]}})"},
        {"source/first.lua", "return {stop = function() stopped = 'first' end}"},
        {"source/second.lua", "return {stop = function() error('second cannot stop') end}"},
    });
    // clang-format on
    fixture.engine().stop();
    EXPECT_EQ(fixture.lua("return stopped"), "first");
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("second cannot stop"), std::string::npos);
}

TEST(AutoloadTest, ReportsModulesThatAreNotTables) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["broken"]}})"}, {"source/broken.lua", "return 5"}});
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("must return a table"), std::string::npos);
}

TEST(ClassLuaTest, BuildsClassesWithInheritanceAndMixins) {
    test::LuaFixture fixture;
    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local class = require('haylen').class
        local Walker = {walk = function(self) return self.name .. ' walks' end}
        local Unit = class('Unit')
        function Unit:init(name, hp) self.name, self.hp = name, hp end
        function Unit:describe() return self.name .. ' ' .. self.hp end
        function Unit:__eq(other) return self.name == other.name end
        local Hero = class('Hero', Unit, Walker)
        function Hero:init(name) Hero.super.init(self, name, 100) self.level = 1 end
        function Hero:describe() return 'hero ' .. Unit.describe(self) end
        local hero = Hero('Ana')
        local other = Hero.new('Ana')
        local unit = Unit('Orc', 5)
        return table.concat({
            hero:describe(), hero:walk(), tostring(hero:is(Hero)), tostring(hero:is(Unit)), tostring(hero:is(Walker)), tostring(unit:is(Hero)),
            tostring(Hero:is(Unit)), tostring(hero == other), Hero.name, Hero.super.name, tostring(Hero), tostring(hero):sub(1, 5),
        }, ',')
    )"), "hero Ana 100,Ana walks,true,true,true,false,true,true,Hero,Unit,class Hero,Hero:");
    // clang-format on
    EXPECT_NE(fixture.lua("require('haylen').class(5)").find("string expected"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen').class('A', {})").find("class expected"), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen').class('A'):include(3)").find("table expected"), std::string::npos);
}

} // namespace haylen::lua::core
