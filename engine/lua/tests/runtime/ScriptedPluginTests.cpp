#include <gtest/gtest.h>

#include <lua.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/storage/PreferencesClient.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

// The file `source/plugin.lua` of each plugin of the app joins the plugin set and starts before the scripts of the app, each after the plugins it depends on: its hooks join the stages of the frame under the id of the plugin, its services reach scripts by name, and what its `start` registers belongs to the plugin and ends as it stops.
class ScriptedPluginTest : public ::testing::Test {
  protected:
    // What the observer writes in its stop.
    using Look = std::function<std::string(core::Engine& engine)>;

    // A plugin of C++ that starts before the Lua layer, so it stops after every Lua part of a plugin, and writes in its stop what its look sees.
    class Observer final : public core::Plugin {
      public:
        Observer(std::string& target, Look value) : seen(target), look(std::move(value)) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("observer");
        }
        void stop(core::Engine& engine) override {
            seen = look(engine);
        }

      private:
        std::string& seen;
        Look look;
    };

    // The Lua application with the observer before every plugin of Lua.
    class ObservedApplication final : public core::Application {
      public:
        ObservedApplication(std::string& target, Look value) : seen(target), look(std::move(value)) {}

        void configurePlugins(core::PluginSet& set) override {
            set.add(std::make_unique<Observer>(seen, look));
            application.configurePlugins(set);
        }
        void configure(core::AppConfig& config) override {
            application.configure(config);
        }
        void start(core::Engine& engine) override {
            application.start(engine);
        }
        void stop(core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        std::string& seen;
        Look look;
        lua::Application application;
    };

    // What the scripts left in the globals `stopped` and `heard`.
    [[nodiscard]] static std::string readGlobals(core::Engine& engine) {
        lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
        lua_getglobal(L, "stopped");
        std::string seen = lua_toboolean(L, -1) != 0 ? "stopped" : "running";
        lua_getglobal(L, "heard");
        const lua_Integer count = luaL_len(L, -1);
        for (lua_Integer index = 1; index <= count; ++index) {
            lua_rawgeti(L, -1, index);
            seen += std::string(" ") + lua_tostring(L, -1);
            lua_pop(L, 1);
        }
        lua_pop(L, 2);
        return seen;
    }

    static void collectRoom(void* user, const void* item) {
        static_cast<std::vector<procedural2d::Generators2DClient::Room>*>(user)->push_back(procedural2d::Generators2DClient::Room::fromC(*static_cast<const HaylenProcedural2DGenerators2DRoom*>(item)));
    }

    // Whether the easing registry still holds the curve that the plugin `curves` contributes.
    [[nodiscard]] static std::string findCurve(core::Engine& engine) {
        const core::EasingRegistry* curves = engine.findService<core::EasingRegistry>();
        return curves != nullptr && curves->find("curves.half").has_value() ? "present" : "absent";
    }

    static constexpr const char* kManifest = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"atlas": {}, "maps": {}}})";

    // A package whose plugin `atlas` depends on the plugin `maps`, whose file is the one that the test gives.
    [[nodiscard]] static std::map<std::string, std::string> package(const std::string& maps) {
        // clang-format off
        return {
            {"haylen.json", kManifest},
            {"plugins/atlas/plugin.json", R"({"contract": 1, "id": "atlas", "version": "1.0.0", "platforms": ["ios"], "dependencies": {"maps": "1.0"}})"},
            {"plugins/atlas/source/plugin.lua", R"(
                local Atlas = {}

                function Atlas:start()
                    started = (started or '') .. 'atlas'
                end

                return Atlas
            )"},
            {"plugins/maps/plugin.json", R"({"contract": 1, "id": "maps", "version": "1.0.0", "platforms": ["ios"]})"},
            {"plugins/maps/source/plugin.lua", maps},
            {"source/main.lua", R"(
                log = log or {}
                local stages = require('haylen.stages')
                stages.add('haylen.stage.update', function() log[#log + 1] = 'script' end)
            )"},
        };
        // clang-format on
    }

    // A package and the sentence of the error that stops it as it starts.
    using Refusal = std::pair<std::map<std::string, std::string>, std::string>;

    // Each package plays in an engine of its own, which ends before the next one starts.
    static void expectRefusals(std::span<const Refusal> refusals) {
        for (const auto& [files, sentence] : refusals) {
            test::LuaFixture fixture(files);
            ASSERT_NE(fixture.engine().getError(), nullptr) << sentence;
            EXPECT_NE(std::string(fixture.engine().getError()->what()).find(sentence), std::string::npos) << fixture.engine().getError()->what();
        }
    }
};

TEST_F(ScriptedPluginTest, StartsThePluginsBeforeTheAppWithTheirHooksAndServices) {
    // clang-format off
    test::LuaFixture fixture(package(R"(
        local Maps = {}

        function Maps:start()
            started = (started or '') .. 'maps '
            ticks = 0
            require('haylen.timer').every(0.01, function() ticks = ticks + 1 end)
        end

        Maps.hooks = {
            {stage = 'haylen.stage.update', run = function() log[#log + 1] = 'maps' end, before = {'haylen.lua'}},
        }

        Maps.provides = {
            ['maps.Geocoder'] = {lookup = function(place) return 'Found ' .. place end},
        }

        log = {}
        return Maps
    )"));
    // clang-format on
    fixture.frames(1);

    EXPECT_EQ(fixture.lua("return started"), "maps atlas");
    EXPECT_EQ(fixture.lua("return table.concat(log, ' ')"), "maps script");
    EXPECT_EQ(fixture.lua("return require('haylen.plugins').service('maps.Geocoder').lookup('Lisbon')"), "Found Lisbon");
    EXPECT_EQ(fixture.lua("return tostring(ticks > 0)"), "true");
}

// The plugin `maps` stops after `atlas`, which depends on it, so its listener hears `atlas` stop, and then ends with it before any other plugin stops.
TEST_F(ScriptedPluginTest, StopsWithItsStopAndEndsWhatItOwns) {
    std::string seen;
    {
        // clang-format off
        test::LuaFixture fixture(package(R"(
            local Maps = {}

            function Maps:start()
                heard = {}
                require('haylen.events').on('pluginStopped', function(event) heard[#heard + 1] = event.id end)
            end

            function Maps:stop()
                stopped = true
            end

            return Maps
        )"), std::make_unique<ObservedApplication>(seen, &readGlobals));
        // clang-format on
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr);
    }

    EXPECT_EQ(seen, "stopped atlas");
}

// What `start` registers belongs to the table of the plugin, whose own functions and fields never read as the options of a call that got none.
TEST_F(ScriptedPluginTest, KeepsItsFieldsOutOfTheOptionsOfItsCalls) {
    // clang-format off
    test::LuaFixture fixture(package(R"(
        local Maps = {owner = 'The team of the maps'}

        function Maps:start()
            require('haylen.timer').waitAsync(0.01)
            require('haylen.system').readClipboardAsync()
        end

        function Maps:cancel()
        end

        return Maps
    )"));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The plugin `prefs` gives the preferences of the engine from Lua, which `engine.choose` of `haylen.json` picks over those of the storage, so a plugin of C++ that uses the service calls the methods of its table.
TEST_F(ScriptedPluginTest, ProvidesAServiceOfTheContractThatItsManifestDeclares) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"prefs": {}}, "engine": {"choose": {"haylen.storage.Preferences": "prefs"}}})"},
        {"plugins/prefs/plugin.json", R"({"contract": 1, "id": "prefs", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"provides": ["haylen.storage.Preferences"]}}})"},
        {"plugins/prefs/source/plugin.lua", R"(
            local Preferences = {values = {}}

            function Preferences:get(key)
                return self.values[key] or 'null'
            end

            function Preferences:set(key, value)
                self.values[key] = value
            end

            function Preferences:remove(key)
                local had = self.values[key] ~= nil
                self.values[key] = nil
                return had
            end

            function Preferences:has(key)
                return self.values[key] ~= nil
            end

            function Preferences:getValues()
                return '{}'
            end

            function Preferences:clear()
                self.values = {}
            end

            function Preferences:isDirty()
                return false
            end

            function Preferences:save() end

            function Preferences:load() end

            return {provides = {['haylen.storage.Preferences'] = Preferences}}
        )"},
        {"source/main.lua", ""},
    });
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    const storage::PreferencesClient preferences = fixture.engine().getClient<storage::PreferencesClient>();
    preferences.set("audio.volume", "0.5");
    EXPECT_EQ(preferences.get("audio.volume"), "0.5");
    EXPECT_TRUE(preferences.remove("audio.volume"));
    EXPECT_EQ(preferences.get("audio.volume"), "null");
}

// The plugin `counter` stands in front of the preferences of the storage, counts what it writes and hands every call to the preferences inside it.
TEST_F(ScriptedPluginTest, WrapsAServiceOfTheContractAndCallsTheProviderInsideIt) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"counter": {}}})"},
        {"plugins/counter/plugin.json", R"({"contract": 1, "id": "counter", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.storage.Preferences"]}}})"},
        {"plugins/counter/source/plugin.lua", R"(
            local Counter = {}

            Counter.wraps = {
                ['haylen.storage.Preferences'] = function(inner)
                    return setmetatable({
                        set = function(_, key, value)
                            writes = (writes or 0) + 1
                            inner:set(key, value)
                        end,
                    }, {__index = function(_, name)
                        return function(_, ...) return inner[name](inner, ...) end
                    end})
                end,
            }

            return Counter
        )"},
        {"source/main.lua", ""},
    });
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    const storage::PreferencesClient preferences = fixture.engine().getClient<storage::PreferencesClient>();
    preferences.set("audio.volume", "0.5");
    EXPECT_EQ(preferences.get("audio.volume"), "0.5");
    EXPECT_EQ(fixture.lua("return tostring(writes)"), "1");
    EXPECT_TRUE(preferences.remove("audio.volume"));
}

// The plugin `layers` hands the sink of the generators to the ones inside it, once through a function of its own, and the callback and the options of every timer to the timers inside it from a coroutine.
TEST_F(ScriptedPluginTest, HandsTheSinksAndTheCallbacksItReceivesToTheProviderInsideIt) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"layers": {}}})"},
        {"plugins/layers/plugin.json", R"({"contract": 1, "id": "layers", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.procedural2d.Generators2D", "haylen.timers.Timers"]}}})"},
        {"plugins/layers/source/plugin.lua", R"(
            local Layers = {}

            function Layers.forward(inner, methods)
                return setmetatable(methods, {__index = function(_, name)
                    return function(_, ...) return inner[name](inner, ...) end
                end})
            end

            Layers.wraps = {
                ['haylen.procedural2d.Generators2D'] = function(inner)
                    return Layers.forward(inner, {generateDungeon = function(_, rooms, options)
                        seen = 0
                        inner:generateDungeon(function(room) seen = seen + room.width end, options)
                        return inner:generateDungeon(rooms, options)
                    end})
                end,
                ['haylen.timers.Timers'] = function(inner)
                    return Layers.forward(inner, {after = function(_, seconds, fired, options)
                        return coroutine.wrap(function() return inner:after(seconds, fired, options) end)()
                    end})
                end,
            }

            return Layers
        )"},
        {"source/main.lua", "require('haylen.timer').after(0.01, function() fired = true end)"},
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(fired)") == "true"; }));

    const auto generators = fixture.engine().getClient<procedural2d::Generators2DClient>();
    std::vector<procedural2d::Generators2DClient::Room> rooms;
    static_cast<void>(generators.generateDungeon(HaylenSink{.write = &ScriptedPluginTest::collectRoom, .user = &rooms}, {.method = procedural2d::DungeonMethod2D::Bsp, .width = 60, .height = 40, .minRoomSize = 4, .maxRoomSize = 8, .minLeafSize = 10, .maxRooms = 8, .roomAttempts = 100, .padding = 1, .seed = 9, .next = nullptr}));
    ASSERT_FALSE(rooms.empty());
    std::int32_t width = 0;
    for (const procedural2d::Generators2DClient::Room& room : rooms) {
        width += room.width;
    }

    EXPECT_EQ(fixture.lua("return seen"), std::to_string(width));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The plugin `story` stands in front of the scenes and the navigation. An object that the engine has none of reaches it as `nil`, which it gives back only where the contract marks the object as one that may be missing.
TEST_F(ScriptedPluginTest, GivesNilForAnObjectOnlyWhereItMayBeMissing) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"story": {}}})"},
        {"plugins/story/plugin.json", R"({"contract": 1, "id": "story", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.scenes.Scenes", "haylen.ui.Navigation"], "contributes": ["haylen.tweens.Motions"]}}})"},
        {"plugins/story/source/plugin.lua", R"(
            local Story = {}

            function Story.forward(inner)
                return setmetatable({}, {__index = function(_, name)
                    return function(_, ...) return inner[name](inner, ...) end
                end})
            end

            Story.wraps = {
                ['haylen.scenes.Scenes'] = function(inner)
                    scenes = inner
                    return Story.forward(inner)
                end,
                ['haylen.ui.Navigation'] = function(inner)
                    navigation = inner
                    return Story.forward(inner)
                end,
            }
            Story.contributes = {['haylen.tweens.Motions'] = {{name = 'story.none', factory = {make = function() end}}}}

            return Story
        )"},
        {"source/main.lua", ""},
    });
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_EQ(fixture.lua("return tostring(scenes:getScene(7)) .. ' ' .. tostring(scenes:makeEffect('story.none', {}))"), "nil nil");
    const auto scenes = fixture.engine().getClient<haylen::scenes::ScenesClient>();
    EXPECT_FALSE(scenes.getScene(7).isPresent());
    EXPECT_FALSE(scenes.makeEffect("story.none", {}).isPresent());

    EXPECT_NE(fixture.lua("scenes:pushScene(nil, {})").find("bad argument #1 to 'pushScene' (object \"haylen.scenes.Scene\" that the engine handed over expected, got nil)"), std::string::npos);
    EXPECT_NE(fixture.lua("navigation:createTabs({tabs = {{id = 'home'}}})").find("The field \"tabs[1].root\" of \"createTabs\" is invalid: object \"haylen.ui.Screen\" or table that implements it expected, got nil."), std::string::npos);
    EXPECT_NE(fixture.lua("require('haylen.tween').to({x = 0}, 1, {x = 1}, {motion = 'story.none'})").find("A value of \"make\" is invalid: object \"haylen.tweens.Motion\" or table that implements it expected, got nil."), std::string::npos);
}

// The plugin `watch` reads the mode of the owner of each timer from the source that the engine lends it and hands the source on, which no table of a script takes the place of.
TEST_F(ScriptedPluginTest, CallsTheObjectsThatScriptsNeverImplement) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"watch": {}}})"},
        {"plugins/watch/plugin.json", R"({"contract": 1, "id": "watch", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.timers.Timers"]}}})"},
        {"plugins/watch/source/plugin.lua", R"(
            local Watch = {}

            Watch.wraps = {
                ['haylen.timers.Timers'] = function(inner)
                    timers = inner
                    return setmetatable({after = function(_, seconds, fired, options)
                        mode = options.parent:getProcessMode()
                        return inner:after(seconds, fired, options)
                    end}, {__index = function(_, name)
                        return function(_, ...) return inner[name](inner, ...) end
                    end})
                end,
            }

            return Watch
        )"},
        {"source/main.lua", R"(
            level = {processMode = 'always'}
            require('haylen').setPaused(true)
            require('haylen.timer').after(0.01, function() fired = true end, {owner = level})
        )"},
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(fired)") == "true"; }));

    EXPECT_EQ(fixture.lua("return mode"), "always");
    EXPECT_NE(fixture.lua("timers:after(1, function() end, {parent = {getProcessMode = function() return 'always' end}})").find("Scripts call the objects of the interface \"haylen.core.ProcessModeSource\" and implement none."), std::string::npos);
}

// The plugin `curtain` stands in front of the scenes. A change takes over the scene and the transition of its options, also when it fails, so a later use of either names who has it, while a mistake in the arguments leaves both with the script, and an object that a function of the plugin returned belongs to its caller.
TEST_F(ScriptedPluginTest, EndsTheObjectsThatAScriptHandsOver) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"curtain": {}}})"},
        {"plugins/curtain/plugin.json", R"({"contract": 1, "id": "curtain", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"wraps": ["haylen.scenes.Scenes"]}}})"},
        {"plugins/curtain/source/plugin.lua", R"(
            local Curtain = {}
            failures = {}

            function Curtain.try(object, call, ...)
                local succeeded, failure = pcall(call, object, ...)
                failures[#failures + 1] = succeeded and 'none' or tostring(failure)
            end

            Curtain.wraps = {
                ['haylen.scenes.Scenes'] = function(inner)
                    return setmetatable({
                        pushScene = function(_, scene, options)
                            Curtain.try(inner, inner.pushScene, scene, {custom = options.custom, seconds = 'long'})
                            asked = inner:isPreloaded(scene)
                            inner:pushScene(scene, options)
                            Curtain.try(inner, inner.isPreloaded, scene)
                            Curtain.try(inner, inner.pop, {custom = options.custom})
                        end,
                        replaceScene = function(_, scene, options)
                            Curtain.try(inner, inner.replaceScene, scene, {seconds = -1})
                            Curtain.try(scene, scene.release)
                        end,
                        getScene = function(_, index)
                            given = inner:getScene(index)
                            return given
                        end,
                    }, {__index = function(_, name)
                        return function(_, ...) return inner[name](inner, ...) end
                    end})
                end,
            }

            return Curtain
        )"},
        {"source/main.lua", R"(
            scene = require('haylen.scene')
            menu = {enter = function() entered = true end}
            scene.push(menu, {effect = 'fade', duration = 0.1})
        )"},
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(entered)") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(asked) .. ' ' .. tostring(scene.top() == menu)"), "false true");
    EXPECT_EQ(fixture.lua("scene.replace({}) return #failures"), "5");

    const std::string takenByPush = "now belongs to \"haylen.scenes.Scenes\", which took it in \"pushScene\". Use an object before you hand it over, and make another one or ask for it again to go on.";
    EXPECT_NE(fixture.lua("return failures[1]").find("The field \"seconds\""), std::string::npos);
    EXPECT_NE(fixture.lua("return failures[2]").find("The object \"haylen.scenes.Scene\" " + takenByPush), std::string::npos);
    EXPECT_NE(fixture.lua("return failures[3]").find("The object \"haylen.scenes.Transition\" " + takenByPush), std::string::npos);
    EXPECT_NE(fixture.lua("return failures[4]").find("must be a finite number of 0 or more."), std::string::npos);
    EXPECT_NE(fixture.lua("return failures[5]").find("which took it in \"replaceScene\""), std::string::npos);
    EXPECT_NE(fixture.lua("given:release()").find("now belongs to the caller of \"getScene\" of \"haylen.scenes.Scenes\", which the function returned it to."), std::string::npos);
}

// The plugin `curves` adds an easing curve to the registry of the contract from its plugin file, which the plugin owns, so the curve eases while the plugin runs and leaves the registry as the plugin stops.
TEST_F(ScriptedPluginTest, ContributesToARegistryOfTheContractUntilItStops) {
    std::string seen;
    {
        // clang-format off
        test::LuaFixture fixture({
            {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"curves": {}}})"},
            {"plugins/curves/plugin.json", R"({"contract": 1, "id": "curves", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.tweens.Easings"]}}})"},
            {"plugins/curves/source/plugin.lua", R"(
                local Half = {}

                function Half:apply(progress)
                    return progress * 0.5
                end

                return {contributes = {['haylen.tweens.Easings'] = {{name = 'curves.half', easing = Half}}}}
            )"},
            {"source/main.lua", ""},
        }, std::make_unique<ObservedApplication>(seen, &findCurve));
        // clang-format on
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr);

        const core::EasingRegistry* curves = fixture.engine().findService<core::EasingRegistry>();
        ASSERT_NE(curves, nullptr);
        const std::optional<math::EasingCurve> half = curves->find("curves.half");
        ASSERT_TRUE(half.has_value());
        EXPECT_FLOAT_EQ(half->apply(0.5f), 0.25f);
    }

    EXPECT_EQ(seen, "absent");
}

// The authenticator of the plugin `accounts` answers with a promise, so a sign-in waits for it: its value is the account, and its failure is the failure of the sign-in, with the state that its code names or as a plain failure with its sentence.
TEST_F(ScriptedPluginTest, AnswersACallOfTheContractWithAPromise) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"accounts": {}}})"},
        {"plugins/accounts/plugin.json", R"({"contract": 1, "id": "accounts", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.net.Authenticators"]}}})"},
        {"plugins/accounts/source/plugin.lua", R"(
            local async = require('async')
            local Accounts = {}

            function Accounts:signIn(options)
                return async.promise(function()
                    async.sleep(1):await()
                    if options.failure then
                        error(options.failure)
                    end
                    return {outcome = 'signedIn', account = 'account-7', name = 'Ana'}
                end)
            end

            function Accounts:signOut()
            end

            return {contributes = {['haylen.net.Authenticators'] = {{name = 'accounts.Local', authenticator = Accounts}}}}
        )"},
        {"source/main.lua", R"(
            local net = require('haylen.net')
            local failures = {{}, {failure = {code = 'cancelled', message = 'Closed.'}}, {failure = {code = 'offline', message = 'The account server is down.'}}}
            answers = {}
            require('async').spawn(function()
                for index, parameters in ipairs(failures) do
                    local account, message, failure = net.signInAsync('accounts.Local', {parameters = parameters}):await()
                    answers[index] = account and account.id or failure.code .. ': ' .. message
                end
            end)
        )"},
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "3"; }));
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "account-7 | cancelled: The player turned the sign-in down. | failed: The account server is down.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An answer that carries the code of its failure takes the one that the promise of the script rejected with, and `failed` for a failure that has only its sentence.
TEST_F(ScriptedPluginTest, AnswersAFailedCallOfTheContractWithTheCodeOfItsPromise) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"lobbies": {}}})"},
        {"plugins/lobbies/plugin.json", R"({"contract": 1, "id": "lobbies", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.net.Matchmakers"]}}})"},
        {"plugins/lobbies/source/plugin.lua", R"(
            local async = require('async')
            local Lobbies = {}

            function Lobbies:hostLobby() end

            function Lobbies:joinLobby() end

            function Lobbies:joinOrHostLobby() end

            function Lobbies:findLobbies(options)
                return async.promise(function()
                    async.sleep(1):await()
                    error(options.filter.failure)
                end)
            end

            return {contributes = {['haylen.net.Matchmakers'] = {{name = 'lobbies.Local', matchmaker = Lobbies}}}}
        )"},
        {"source/main.lua", R"(
            local net = require('haylen.net')
            local failures = {{code = 'offline', message = 'The lobby server is down.'}, {message = 'Nobody answered.'}}
            answers = {}
            require('async').spawn(function()
                for index, failure in ipairs(failures) do
                    local _, message, reason = net.findLobbiesAsync('lobbies.Local', {filter = {failure = failure}}):await()
                    answers[index] = reason.code .. ': ' .. message
                end
            end)
        )"},
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "2"; }));
    EXPECT_EQ(fixture.lua("return table.concat(answers, ' | ')"), "offline: The lobby server is down. | failed: Nobody answered.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The motions that a table of a script gives belong to their tweens, so each one leaves with its tween while the one of a tween that plays on stays. Every second one has no function `release`, which a table may leave out.
TEST_F(ScriptedPluginTest, LetsGoOfTheObjectsOfItsTablesAsTheyAreReleased) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"springs": {}}})"},
        {"plugins/springs/plugin.json", R"({"contract": 1, "id": "springs", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.tweens.Motions"]}}})"},
        {"plugins/springs/source/plugin.lua", R"(
            local Springs = {}
            made = 0
            released = 0
            kept = setmetatable({}, {__mode = 'k'})

            function Springs:make(parameters)
                local spring = {}

                function spring:evaluate(from, to, progress)
                    return from + (to - from) * progress
                end

                function spring:getDistance(from, to)
                    return math.abs(to - from)
                end

                if made % 2 == 0 then
                    function spring:release()
                        released = released + 1
                    end
                end

                made = made + 1
                kept[spring] = true
                return spring
            end

            return {contributes = {['haylen.tweens.Motions'] = {{name = 'springs.wobble', factory = Springs}}}}
        )"},
        {"source/main.lua", R"(
            local tween = require('haylen.tween')
            long = {x = 0}
            tween.to(long, 100, {x = 100}, {ease = 'linear', motion = 'springs.wobble'})
            for index = 1, 40 do
                tween.to({x = 0}, 0.1, {x = index}, {motion = 'springs.wobble'})
            end

            function countKept()
                collectgarbage()
                collectgarbage()
                local count = 0
                for _ in pairs(kept) do
                    count = count + 1
                end
                return count
            end
        )"},
    });
    // clang-format on
    fixture.frames(8, 0.125);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return made .. ' ' .. released .. ' ' .. countKept()"), "41 20 1");
    EXPECT_EQ(fixture.lua("return tostring(long.x > 0)"), "true");
}

TEST_F(ScriptedPluginTest, RefusesAFileWithoutATableAServiceNamedAfterAnotherPluginAndAMissingDependency) {
    std::map<std::string, std::string> withoutMaps = package("return {}");
    withoutMaps["haylen.json"] = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"atlas": {}}})";
    const Refusal cases[] = {
        {package("return 3"), "The file \"plugins/maps/source/plugin.lua\" returns a number, not the table of the plugin \"maps\"."},
        {package("return {provides = {['roads.Router'] = {}}}"), "The plugin \"maps\" provides the service \"roads.Router\", whose name does not start with the id of the plugin."},
        {withoutMaps, "The plugin \"atlas\" depends on the plugin \"maps\", which \"plugins\" of \"haylen.json\" does not list."},
    };

    expectRefusals(cases);
}

// A service of the contract needs its declaration in the manifest of the plugin, its table in the plugin file with every function that it calls and functions that run on the frame thread, and a contribution needs a registry and the functions of its interface.
TEST_F(ScriptedPluginTest, RefusesServicesOfTheContractThatItCannotGive) {
    std::map<std::string, std::string> withMemory = package("return {}");
    withMemory["plugins/maps/plugin.json"] = R"({"contract": 1, "id": "maps", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"provides": ["haylen.core.Memory"]}}})";
    std::map<std::string, std::string> withoutRegistry = package("return {}");
    withoutRegistry["plugins/maps/plugin.json"] = R"({"contract": 1, "id": "maps", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.storage.Preferences"]}}})";
    std::map<std::string, std::string> withoutTable = package("return {}");
    withoutTable["haylen.json"] = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"atlas": {}, "maps": {}}, "engine": {"choose": {"haylen.storage.Preferences": "maps"}}})";
    withoutTable["plugins/maps/plugin.json"] = R"({"contract": 1, "id": "maps", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"provides": ["haylen.storage.Preferences"]}}})";
    std::map<std::string, std::string> withoutFunctions = withoutTable;
    withoutFunctions["plugins/maps/source/plugin.lua"] = "return {provides = {['haylen.storage.Preferences'] = {get = function() return 'null' end}}}";
    std::map<std::string, std::string> withoutJoin = package("return {contributes = {['haylen.net.Matchmakers'] = {{name = 'maps.Lobbies', matchmaker = {hostLobby = function() end, findLobbies = function() end}}}}}");
    withoutJoin["plugins/maps/plugin.json"] = R"({"contract": 1, "id": "maps", "version": "1.0.0", "platforms": ["ios"], "parts": {"lua": {"contributes": ["haylen.net.Matchmakers"]}}})";
    // clang-format off
    const Refusal cases[] = {
        {withoutFunctions, "The table that the plugin \"maps\" provides for the service \"haylen.storage.Preferences\" needs the function \"set\". Add what it lacks to the table."},
        {withoutJoin, "The table of an object \"haylen.net.Matchmaker\" needs the function \"joinLobby\". Add what it lacks to the table."},
        {withMemory, "The plugin \"maps\" declares the service \"haylen.core.Memory\" in \"parts.lua.provides\" of its \"plugin.json\". The service \"haylen.core.Memory\" stays out of Lua."},
        {withoutTable, "while the \"provides\" of its plugin file gives nothing for it."},
        {withoutRegistry, "The plugin \"maps\" declares \"haylen.storage.Preferences\" in \"parts.lua.contributes\" of its \"plugin.json\", which is no registry of the plugin contract"},
        {package("return {provides = {['haylen.storage.Preferences'] = {}}}"), "The plugin \"maps\" provides the service \"haylen.storage.Preferences\" of the engine, which \"parts.lua.provides\" of its \"plugin.json\" does not declare."},
    };
    // clang-format on

    expectRefusals(cases);
}

} // namespace haylen::lua
