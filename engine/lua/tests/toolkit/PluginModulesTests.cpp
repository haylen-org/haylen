#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/AutoloadProvider.hpp"
#include "haylen/lua/AutoloadsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModuleProvider.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "haylen/lua/SearcherProvider.hpp"
#include "haylen/lua/SearchersClient.hpp"
#include "haylen/lua/ServiceProvider.hpp"
#include "haylen/lua/ServicesClient.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua {

// A plugin of any language adds Lua modules through `haylen.lua.Modules`, a module of source that runs once a script requires it and a module of the objects of a type that it registered through the contract, whose properties and methods scripts reach with no binding of their own, replaces a module of the engine there, finds modules through `haylen.lua.Searchers`, adds autoloads through `haylen.lua.Autoloads` and publishes such objects for scripts through `haylen.lua.Services`.
class PluginModulesTest : public ::testing::Test {
  protected:
    struct MapView {
        double zoom = 1.0;
        bool open = true;
    };

    // The accessors of the type `maps.MapView` as a plugin of C writes them, with the property `zoom` and the method `zoomBy`.
    class MapViewAccessors final : public haylen::core::TypeAccessorsProvider {
      public:
        const haylen::core::Variant& read(HaylenInstance target, std::uint32_t) override {
            value = haylen::core::Variant::fromNumber(static_cast<const MapView*>(target.pointer)->zoom);
            return value;
        }
        void write(HaylenInstance target, std::uint32_t, const haylen::core::Variant& given) override {
            static_cast<MapView*>(target.pointer)->zoom = given.getNumber();
        }
        const haylen::core::Variant& invoke(HaylenInstance target, std::uint32_t, std::span<const HaylenVariant> arguments) override {
            auto* view = static_cast<MapView*>(target.pointer);
            view->zoom *= haylen::core::ContractValues::fromC(arguments[0]).getNumber();
            value = haylen::core::Variant::fromNumber(view->zoom);
            return value;
        }
        bool isValid(HaylenInstance target) noexcept override {
            return static_cast<const MapView*>(target.pointer)->open;
        }

      private:
        haylen::core::Variant value;
    };

    class PluginModule final : public ModuleProvider {
      public:
        PluginModule(std::string_view text, std::span<const ModuleClient::Field> objects) : source(text), fields(objects) {}

        std::string_view getSource() noexcept override {
            return source;
        }
        std::uint32_t getFieldCount() noexcept override {
            return static_cast<std::uint32_t>(fields.size());
        }
        ModuleClient::Field getField(std::uint32_t index) override {
            return fields[index];
        }

      private:
        std::string_view source;
        std::span<const ModuleClient::Field> fields;
    };

    class PluginService final : public ServiceProvider {
      public:
        explicit PluginService(HaylenInstance object) : instance(object) {}

        HaylenInstance getInstance() noexcept override {
            return instance;
        }

      private:
        HaylenInstance instance;
    };

    // A searcher that knows the modules of a map of names to sources.
    class PluginSearcher final : public SearcherProvider {
      public:
        explicit PluginSearcher(std::map<std::string, std::string, std::less<>> known) : sources(std::move(known)) {}

        std::string_view find(std::string_view name) noexcept override {
            const auto found = sources.find(name);
            return found == sources.end() ? std::string_view() : std::string_view(found->second);
        }

      private:
        std::map<std::string, std::string, std::less<>> sources;
    };

    class PluginAutoload final : public AutoloadProvider {
      public:
        explicit PluginAutoload(std::string_view name) : module(name) {}

        std::string_view getModule() noexcept override {
            return module;
        }

      private:
        std::string_view module;
    };

    // A method of a plugin that takes the node of a script, keeps its handle and hands the node back.
    static int carryNode(lua_State* L) {
        const HaylenInstance given = ContractValues::readInstance(L, 1);
        haylen::nodes2d::Node2D kept = *static_cast<const haylen::nodes2d::Node2D*>(given.pointer);
        kept.setPosition({3.0F, 4.0F});
        ContractValues::pushInstance(L, {.type = given.type, .pointer = &kept});
        return 1;
    }

    [[nodiscard]] static ServicesClient getServices(haylen::core::Engine& engine) {
        return ServicesClient(engine.findObject(haylen::core::Names::intern(ServicesClient::kName)));
    }

    [[nodiscard]] static ModulesClient getModules(haylen::core::Engine& engine) {
        return ModulesClient(engine.findObject(haylen::core::Names::intern(ModulesClient::kName)));
    }

    [[nodiscard]] static SearchersClient getSearchers(haylen::core::Engine& engine) {
        return SearchersClient(engine.findObject(haylen::core::Names::intern(SearchersClient::kName)));
    }

    [[nodiscard]] static AutoloadsClient getAutoloads(haylen::core::Engine& engine) {
        return AutoloadsClient(engine.findObject(haylen::core::Names::intern(AutoloadsClient::kName)));
    }

    [[nodiscard]] static std::uint32_t addMapView(haylen::core::Engine& engine, MapViewAccessors& accessors) {
        const haylen::core::TypesClient types(engine.findObject(haylen::core::Names::intern(haylen::core::TypesClient::kName)));
        const std::array properties{haylen::core::TypesClient::Property::toC({.name = "zoom", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadWrite, .marks = {}, .unit = "", .range = {}, .next = nullptr})};
        const std::array methods{haylen::core::TypesClient::Method::toC({.name = "zoomBy", .arity = 1, .next = nullptr})};
        return types.add({.name = "maps.MapView", .category = haylen::core::TypesClient::Category::Object, .properties = properties, .methods = methods, .next = nullptr}, haylen::core::TypeAccessorsClient(accessors.getObject()));
    }
};

TEST_F(PluginModulesTest, ScriptsUseTheObjectsOfATypeOfAPluginWithNoBinding) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    MapViewAccessors accessors;
    MapView view;
    const std::array fields{ModuleClient::Field{.name = "view", .object = {.type = addMapView(engine, accessors), .pointer = &view}, .next = nullptr}};
    PluginModule maps("", fields);
    const HaylenHandle handle = getModules(engine).add("maps", maps.getClient(), test::Owners::make(fixture.engine()));

    fixture.runLua("maps = require('maps') maps.view.zoom = 2 grown = maps.view:zoomBy(1.5)");
    EXPECT_DOUBLE_EQ(view.zoom, 3.0);
    EXPECT_EQ(fixture.lua("return grown .. ' ' .. maps.view.zoom .. ' ' .. tostring(maps.view == require('maps').view)"), "3.0 3.0 true");
    EXPECT_NE(fixture.lua("return tostring(maps.view)").find("maps.MapView: "), std::string::npos);
    EXPECT_NE(fixture.lua("return maps.view.pan").find("The \"maps.MapView\" has no property or method \"pan\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return maps.view:zoomBy()").find("The method \"zoomBy\" of \"maps.MapView\" takes 1 arguments, not 0."), std::string::npos);

    // A script that keeps an object after its plugin closed it gets a sentence instead of the memory of the object.
    view.open = false;
    EXPECT_NE(fixture.lua("return maps.view.zoom").find("The \"maps.MapView\" is no longer usable"), std::string::npos);

    // A module that leaves takes its name out of the state, while the value that a script already required stays with it.
    getModules(engine).remove(handle);
    EXPECT_NE(fixture.lua("return require('maps')").find("The module \"maps\" was not found."), std::string::npos);
}

TEST_F(PluginModulesTest, APluginHandsTheNodeOfAScriptBackAsTheSameNode) {
    test::LuaFixture fixture;
    lua_register(fixture.lua(), "carry", &Binding::native<&carryNode>);
    fixture.runLua("world = require('haylen.nodes').newWorld() crate = require('haylen.nodes2d').tree(world):add({name = 'crate', data = {health = 3}}) carried = carry(crate)");
    EXPECT_EQ(fixture.lua("return tostring(carried == crate) .. ' ' .. crate.x .. ' ' .. carried.data.health"), "true 3.0 3");
}

TEST_F(PluginModulesTest, AModuleOfSourceRunsOnceAScriptRequiresIt) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    PluginModule greeter("local name = ... return {greet = function(who) return name .. ' greets ' .. who end}", {});
    const HaylenHandle handle = getModules(engine).add("greeter", greeter.getClient(), test::Owners::make(fixture.engine()));

    EXPECT_EQ(fixture.lua("return require('greeter').greet('ana')"), "greeter greets ana");

    PluginModule broken("return {", {});
    EXPECT_THROW(getModules(engine).add("broken", broken.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getModules(engine).add("greeter", greeter.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getModules(engine).add("haylen.greeter", greeter.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getModules(engine).add("dataview", greeter.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    getModules(engine).remove(handle);
}

TEST_F(PluginModulesTest, AModuleOfAPluginReplacesAModuleOfTheEngineUntilItLeaves) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    PluginModule log("return {replaced = true}", {});
    fixture.runLua("engineLog = require('haylen.log')");

    // A replacement that does not compile leaves the module of the engine as it was.
    PluginModule broken("return {", {});
    EXPECT_THROW(getModules(engine).replace("haylen.log", broken.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.log') == engineLog)"), "true");

    const HaylenHandle handle = getModules(engine).replace("haylen.log", log.getClient(), test::Owners::make(fixture.engine()));

    // A script that required the module of the engine keeps it, and the next `require` gets the module of the plugin.
    EXPECT_EQ(fixture.lua("return tostring(require('haylen.log').replaced) .. ' ' .. tostring(rawget(engineLog, 'replaced'))"), "true nil");
    EXPECT_THROW(getModules(engine).replace("haylen.log", log.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getModules(engine).replace("maps", log.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getModules(engine).replace("haylen.nothing", log.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);

    getModules(engine).remove(handle);
    EXPECT_EQ(fixture.lua("return tostring(rawget(require('haylen.log'), 'replaced')) .. ' ' .. type(require('haylen.log').info)"), "nil function");
}

TEST_F(PluginModulesTest, ASearcherOfAPluginFindsTheModulesThatNoOtherModuleTakes) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    PluginSearcher levels({{"levels.forest", "local name = ... return {name = name}"}, {"levels.broken", "return {"}});
    const HaylenHandle handle = getSearchers(engine).add(levels.getClient(), test::Owners::make(fixture.engine()));

    EXPECT_EQ(fixture.lua("return require('levels.forest').name"), "levels.forest");
    EXPECT_NE(fixture.lua("return require('levels.desert')").find("No searcher of a plugin finds it."), std::string::npos);
    EXPECT_NE(fixture.lua("return require('levels.broken')").find("The source of the Lua module \"levels.broken\" that a searcher of a plugin found does not compile"), std::string::npos);

    // A searcher that leaves finds nothing more, while a module that a script already required stays.
    getSearchers(engine).remove(handle);
    EXPECT_EQ(fixture.lua("return require('levels.forest').name"), "levels.forest");
    EXPECT_NE(fixture.lua("return require('levels.cave')").find("The module \"levels.cave\" was not found."), std::string::npos);
}

TEST_F(PluginModulesTest, AnAutoloadOfAPluginLoadsWhileTheAppRunsAndStopsWhenItLeaves) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    PluginModule analytics("return {start = function() started = (started or 0) + 1 end, stop = function() stopped = true end}", {});
    const HaylenHandle module = getModules(engine).add("plugin.analytics-hub", analytics.getClient(), test::Owners::make(fixture.engine()));
    PluginAutoload autoload("plugin.analytics-hub");
    const HaylenHandle handle = getAutoloads(engine).add(autoload.getClient(), test::Owners::make(fixture.engine()));

    EXPECT_EQ(fixture.lua("return started .. ' ' .. tostring(require('haylen').autoloads.analyticsHub ~= nil)"), "1 true");

    getAutoloads(engine).remove(handle);
    EXPECT_EQ(fixture.lua("return tostring(stopped) .. ' ' .. tostring(require('haylen').autoloads.analyticsHub)"), "true nil");

    PluginAutoload missing("plugin.missing");
    EXPECT_THROW(getAutoloads(engine).add(missing.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    getModules(engine).remove(module);
}

// An autoload that failed to start hears nothing, and one that left hears nothing more through what it owns.
TEST_F(PluginModulesTest, AnAutoloadOfAPluginThatFailedOrLeftHearsNothing) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    fixture.runLua("events = require('haylen.events') heard = {}");
    PluginModule broken("return {start = function() error('no network') end, update = function() heard[#heard + 1] = 'broken' end}", {});
    PluginModule tracker("return {start = function(self) events.on('score', function() heard[#heard + 1] = 'score' end, {owner = self}) end}", {});
    const HaylenHandle brokenModule = getModules(engine).add("broken", broken.getClient(), test::Owners::make(fixture.engine()));
    const HaylenHandle trackerModule = getModules(engine).add("tracker", tracker.getClient(), test::Owners::make(fixture.engine()));
    PluginAutoload brokenAutoload("broken");
    PluginAutoload trackerAutoload("tracker");

    EXPECT_THROW(getAutoloads(engine).add(brokenAutoload.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    const HaylenHandle handle = getAutoloads(engine).add(trackerAutoload.getClient(), test::Owners::make(fixture.engine()));
    fixture.frames(1);
    fixture.runLua("events.emit('score')");
    getAutoloads(engine).remove(handle);
    fixture.runLua("events.emit('score')");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ' ') .. ' ' .. tostring(require('haylen').autoloads.broken)"), "score nil");

    getModules(engine).remove(trackerModule);
    getModules(engine).remove(brokenModule);
}

// The name of a service answers with the one published last, and one that leaves hands the name back to the one before it.
TEST_F(PluginModulesTest, ScriptsReachTheServicePublishedLastUnderAName) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    MapViewAccessors accessors;
    const std::uint32_t type = addMapView(engine, accessors);
    MapView first{.zoom = 1.0, .open = true};
    MapView second{.zoom = 2.0, .open = true};
    PluginService firstService({.type = type, .pointer = &first});
    PluginService secondService({.type = type, .pointer = &second});
    const HaylenHandle firstHandle = getServices(engine).add("maps.MapView", firstService.getClient(), test::Owners::make(fixture.engine()));
    const HaylenHandle secondHandle = getServices(engine).add("maps.MapView", secondService.getClient(), test::Owners::make(fixture.engine()));

    fixture.runLua("plugins = require('haylen.plugins')");
    EXPECT_EQ(fixture.lua("return plugins.service('maps.MapView').zoom .. ' ' .. tostring(plugins.service('maps.Geocoder'))"), "2.0 nil");
    getServices(engine).remove(secondHandle);
    EXPECT_EQ(fixture.lua("return plugins.service('maps.MapView').zoom"), "1.0");
    getServices(engine).remove(firstHandle);
    EXPECT_EQ(fixture.lua("return tostring(plugins.service('maps.MapView'))"), "nil");

    EXPECT_THROW(getServices(engine).add("maps", firstService.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
    EXPECT_THROW(getServices(engine).add("haylen.maps.MapView", firstService.getClient(), test::Owners::make(fixture.engine())), haylen::core::ContractError);
}

} // namespace haylen::lua
