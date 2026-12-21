#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModuleProvider.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "haylen/lua/ServiceProvider.hpp"
#include "haylen/lua/ServicesClient.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

// A plugin of any language adds Lua modules through `haylen.lua.Modules`, a module of source that runs once a script requires it and a module of the objects of a type that it registered through the contract, whose properties and methods scripts reach with no binding of their own, and publishes such objects for scripts through `haylen.lua.Services`.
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

    [[nodiscard]] static ServicesClient getServices(haylen::core::Engine& engine) {
        return ServicesClient(engine.findObject(haylen::core::Names::intern(ServicesClient::kName)));
    }

    [[nodiscard]] static ModulesClient getModules(haylen::core::Engine& engine) {
        return ModulesClient(engine.findObject(haylen::core::Names::intern(ModulesClient::kName)));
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
    const HaylenHandle handle = getModules(engine).add("maps", maps.getClient(), 0);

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
    EXPECT_NE(fixture.lua("return require('maps')").find("module 'maps' not found"), std::string::npos);
}

TEST_F(PluginModulesTest, AModuleOfSourceRunsOnceAScriptRequiresIt) {
    test::LuaFixture fixture;
    haylen::core::Engine& engine = fixture.engine();
    PluginModule greeter("local name = ... return {greet = function(who) return name .. ' greets ' .. who end}", {});
    const HaylenHandle handle = getModules(engine).add("greeter", greeter.getClient(), 0);

    EXPECT_EQ(fixture.lua("return require('greeter').greet('ana')"), "greeter greets ana");

    PluginModule broken("return {", {});
    EXPECT_THROW(static_cast<void>(getModules(engine).add("broken", broken.getClient(), 0)), haylen::core::ContractError);
    EXPECT_THROW(static_cast<void>(getModules(engine).add("greeter", greeter.getClient(), 0)), haylen::core::ContractError);
    EXPECT_THROW(static_cast<void>(getModules(engine).add("haylen.greeter", greeter.getClient(), 0)), haylen::core::ContractError);
    EXPECT_THROW(static_cast<void>(getModules(engine).add("dataview", greeter.getClient(), 0)), haylen::core::ContractError);
    getModules(engine).remove(handle);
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
    const HaylenHandle firstHandle = getServices(engine).add("maps.MapView", firstService.getClient(), 0);
    const HaylenHandle secondHandle = getServices(engine).add("maps.MapView", secondService.getClient(), 0);

    fixture.runLua("plugins = require('haylen.plugins')");
    EXPECT_EQ(fixture.lua("return plugins.service('maps.MapView').zoom .. ' ' .. tostring(plugins.service('maps.Geocoder'))"), "2.0 nil");
    getServices(engine).remove(secondHandle);
    EXPECT_EQ(fixture.lua("return plugins.service('maps.MapView').zoom"), "1.0");
    getServices(engine).remove(firstHandle);
    EXPECT_EQ(fixture.lua("return tostring(plugins.service('maps.MapView'))"), "nil");

    EXPECT_THROW(static_cast<void>(getServices(engine).add("maps", firstService.getClient(), 0)), haylen::core::ContractError);
    EXPECT_THROW(static_cast<void>(getServices(engine).add("haylen.maps.MapView", firstService.getClient(), 0)), haylen::core::ContractError);
}

} // namespace haylen::lua
