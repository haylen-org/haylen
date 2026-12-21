#include <gtest/gtest.h>

#include <map>
#include <string>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

// The file `source/plugin.lua` of each plugin of the app runs before the scripts of the app, each after the plugins it depends on: its hooks join the stages of the frame under the id of the plugin, its services reach scripts by name, and what its `start` registers belongs to the plugin.
class PluginScriptsTest : public ::testing::Test {
  protected:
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

TEST_F(PluginScriptsTest, StartsThePluginsBeforeTheAppWithTheirHooksAndServices) {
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

// Each package plays in an engine of its own, which ends before the next one starts.
TEST_F(PluginScriptsTest, RefusesAFileWithoutATableAServiceNamedAfterAnotherPluginAndAMissingDependency) {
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
