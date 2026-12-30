#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "AccentPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModuleProvider.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua {

// Several plugins change one Lua module of the engine at the same time, each in front of the ones before it and each calling the module that it stands in front of.
class ModuleLayersTest : public ::testing::Test {
  protected:
    // A Lua app with the two plugins of C that change `lerp` of `haylen.math`.
    class AccentApplication final : public haylen::core::Application {
      public:
        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add("c-offset", &haylen_plugin_c_offset);
            set.add("c-double", &haylen_plugin_c_double);
        }
        void configure(haylen::core::AppConfig& config) override {
            application.configure(config);
        }
        void start(haylen::core::Engine& engine) override {
            application.start(engine);
        }
        void stop(haylen::core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        lua::Application application;
    };

    // A module of source of a plugin.
    class SourceModule final : public ModuleProvider {
      public:
        explicit SourceModule(std::string_view text) : source(text) {}

        std::string_view getSource() noexcept override {
            return source;
        }
        std::uint32_t getFieldCount() noexcept override {
            return 0;
        }
        ModuleClient::Field getField(std::uint32_t) override {
            throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The module has no objects.");
        }

      private:
        std::string_view source;
    };

    [[nodiscard]] static HaylenHandle replaceLog(haylen::core::Engine& engine, SourceModule& module) {
        return engine.getClient<ModulesClient>().replace("haylen.log", module.getClient(), test::Owners::make(engine));
    }
};

// The plugins start in the order of the set, so the later one stands in front and gets what the earlier one answered, while everything else reaches the module of the engine.
TEST_F(ModuleLayersTest, TwoPluginsOfCStandInFrontOfOneModuleInTheOrderOfTheSet) {
    test::LuaFixture fixture({}, std::make_unique<AccentApplication>());
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return require('haylen.math').lerp(0, 10, 0.5)"), "12.0");
    EXPECT_EQ(fixture.lua("return type(require('haylen.math').clamp)"), "function");
}

// A module that leaves from under another hands what it stood in front of to it, and the one in front builds its value again.
TEST_F(ModuleLayersTest, AModuleThatLeavesFromBetweenJoinsTheOnesAroundIt) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    const auto modules = engine.getClient<ModulesClient>();
    SourceModule first("local name, inner = ... return {trail = 'first ' .. type(inner().info)}");
    SourceModule second("local name, inner = ... return {trail = 'second ' .. inner().trail}");
    SourceModule third("local name, inner = ... return {trail = 'third ' .. inner().trail}");
    fixture.runLua("engineLog = require('haylen.log')");
    const HaylenHandle firstHandle = replaceLog(engine, first);
    const HaylenHandle secondHandle = replaceLog(engine, second);
    const HaylenHandle thirdHandle = replaceLog(engine, third);
    EXPECT_EQ(fixture.lua("return require('haylen.log').trail"), "third second first function");

    modules.remove(secondHandle);
    EXPECT_EQ(fixture.lua("return require('haylen.log').trail"), "third first function");

    modules.remove(thirdHandle);
    EXPECT_EQ(fixture.lua("return require('haylen.log').trail"), "first function");

    modules.remove(firstHandle);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.log') == engineLog)"), "true");
}

} // namespace haylen::lua
