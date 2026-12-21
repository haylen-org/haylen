#include <gtest/gtest.h>

#include <lua.hpp>

#include <map>
#include <memory>
#include <string>

#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

// The file `source/plugin.lua` of each plugin of the app joins the plugin set and starts before the scripts of the app, each after the plugins it depends on: its hooks join the stages of the frame under the id of the plugin, its services reach scripts by name, and what its `start` registers belongs to the plugin and ends as it stops.
class ScriptedPluginTest : public ::testing::Test {
  protected:
    // A plugin of C++ that starts before the Lua layer, so it stops after every Lua part of a plugin, and writes in its stop what the scripts left in the globals `stopped` and `heard`.
    class Observer final : public core::Plugin {
      public:
        explicit Observer(std::string& target) : seen(target) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("observer");
        }
        void stop(core::Engine& engine) override {
            lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
            lua_getglobal(L, "stopped");
            seen = lua_toboolean(L, -1) != 0 ? "stopped" : "running";
            lua_getglobal(L, "heard");
            const lua_Integer count = luaL_len(L, -1);
            for (lua_Integer index = 1; index <= count; ++index) {
                lua_rawgeti(L, -1, index);
                seen += std::string(" ") + lua_tostring(L, -1);
                lua_pop(L, 1);
            }
            lua_pop(L, 2);
        }

      private:
        std::string& seen;
    };

    // The Lua application with the observer before every plugin of Lua.
    class ObservedApplication final : public core::Application {
      public:
        explicit ObservedApplication(std::string& target) : seen(target) {}

        void configurePlugins(core::PluginSet& set) override {
            set.add(std::make_unique<Observer>(seen));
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
        lua::Application application;
    };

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
        )"), std::make_unique<ObservedApplication>(seen));
        // clang-format on
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr);
    }

    EXPECT_EQ(seen, "stopped atlas");
}

// Each package plays in an engine of its own, which ends before the next one starts.
TEST_F(ScriptedPluginTest, RefusesAFileWithoutATableAServiceNamedAfterAnotherPluginAndAMissingDependency) {
    std::map<std::string, std::string> withoutMaps = package("return {}");
    withoutMaps["haylen.json"] = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"atlas": {}}})";
    const std::pair<std::map<std::string, std::string>, std::string> cases[] = {
        {package("return 3"), "The file \"plugins/maps/source/plugin.lua\" returns a number, not the table of the plugin \"maps\"."},
        {package("return {provides = {['roads.Router'] = {}}}"), "The plugin \"maps\" provides the service \"roads.Router\", whose name does not start with the id of the plugin."},
        {withoutMaps, "The plugin \"atlas\" depends on the plugin \"maps\", which \"plugins\" of \"haylen.json\" does not list."},
    };

    for (const auto& [files, sentence] : cases) {
        test::LuaFixture fixture(files);
        ASSERT_NE(fixture.engine().getError(), nullptr) << sentence;
        EXPECT_NE(std::string(fixture.engine().getError()->what()).find(sentence), std::string::npos) << fixture.engine().getError()->what();
    }
}

} // namespace haylen::lua
