#include <gtest/gtest.h>

#include <map>
#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua {

// The module that `require('<id>')` of a plugin returns refuses the names that it does not have, as the modules of the engine do.
class ModuleLoaderTest : public ::testing::Test {
  protected:
    // An app with the plugin `device-camera`, whose `source/init.lua` is the one that the test gives.
    [[nodiscard]] static std::map<std::string, std::string> package(const std::string& module, const std::string& lua = "{}") {
        return {
            {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "lua": )" + lua + R"(, "plugins": {"device-camera": {}}})"},
            {"plugins/device-camera/plugin.json", R"({"contract": 1, "id": "device-camera", "version": "1.0.0", "platforms": ["ios"]})"},
            {"plugins/device-camera/source/init.lua", module},
            {"plugins/device-camera/source/lens.lua", "return {zoom = 2}"},
        };
    }

    static constexpr const char* kCamera = "return {options = {}, start = function() return 'started' end}";
};

TEST_F(ModuleLoaderTest, APluginRefusesANameThatItsModuleDoesNotHave) {
    test::LuaFixture fixture(package(kCamera));
    fixture.runLua("camera = require('device-camera')");

    const std::string answer = fixture.lua("if camera.available then return 'here' end return 'not here'");
    EXPECT_NE(answer.find("The plugin \"device-camera\" has no member \"available\"."), std::string::npos) << answer;
    const std::string similar = fixture.lua("return camera.star()");
    EXPECT_NE(similar.find("The plugin \"device-camera\" has no member \"star\". Did you mean \"start\"?"), std::string::npos) << similar;
}

TEST_F(ModuleLoaderTest, TheTableOfAPluginStaysATableToItsUsers) {
    test::LuaFixture fixture(package(kCamera));
    fixture.runLua("camera = require('device-camera')");

    EXPECT_EQ(fixture.lua("return camera.start()"), "started");
    EXPECT_EQ(fixture.lua("camera.stop = function() return 'stopped' end return camera.stop()"), "stopped");
    EXPECT_EQ(fixture.lua("return tostring(rawget(camera, 'available'))"), "nil");
    EXPECT_EQ(fixture.lua("return tostring(camera.options.missing)"), "nil");
    EXPECT_EQ(fixture.lua("return tostring(require('device-camera.lens').missing)"), "nil");
    EXPECT_EQ(fixture.lua("local names = {} for name in pairs(camera) do names[#names + 1] = name end table.sort(names) return table.concat(names, ' ')"), "options start stop");
    EXPECT_EQ(fixture.lua("local count = 0 for _ in ipairs(camera) do count = count + 1 end return count"), "0");
}

TEST_F(ModuleLoaderTest, APluginThatAnswersItsNamesItselfKeepsItsAnswers) {
    // clang-format off
    const auto answer = [](const std::string& module, const std::string& code) {
        test::LuaFixture fixture(package(module));
        return fixture.lua(code);
    };
    // clang-format on
    EXPECT_EQ(answer("return setmetatable({}, {__index = function(_, name) return 'made ' .. name end})", "return require('device-camera').lens"), "made lens");
    EXPECT_EQ(answer("local Camera = {} Camera.__index = Camera function Camera.new() return setmetatable({}, Camera) end return Camera", "return tostring(require('device-camera').new().lens)"), "nil");
    EXPECT_EQ(answer("return function() return 'called' end", "return require('device-camera')()"), "called");
}

TEST_F(ModuleLoaderTest, APluginRunsAsAnAutoloadWithoutTheHooksThatItLeavesOut) {
    test::LuaFixture fixture(package("local camera = {frames = 0} function camera:update() self.frames = self.frames + 1 end return camera", R"({"autoloads": ["device-camera"]})"));
    fixture.frames(1);
    fixture.frames(1);

    EXPECT_EQ(fixture.lua("return tostring(require('device-camera').frames > 0)"), "true");
}

} // namespace haylen::lua
