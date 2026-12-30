#include <gtest/gtest.h>

#include <lua.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourceProvider.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Module.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModuleProvider.hpp"
#include "haylen/lua/ModulesClient.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/TransitionClient.hpp"
#include "haylen/test/FakeScenesScenes.hpp"
#include "haylen/test/FakeScenesTransition.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

class AppPluginTest : public ::testing::Test {
  protected:
    // A plugin of an app, which counts the updates it saw.
    class CounterPlugin final : public haylen::core::Plugin {
      public:
        static constexpr std::string_view kService = "game.Counter";

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("game.counter");
            definition.setName("Counter");
            definition.provide(*this);
            definition.hook<&CounterPlugin::update>(haylen::core::Stages::kUpdate);
        }
        void update(haylen::core::Engine&, const StageContext&) {
            ++updates;
        }

        int updates = 0;
    };

    // The Lua module of the plugin, which tells Lua how many updates the plugin saw.
    class CounterModule final : public lua::Module {
      public:
        [[nodiscard]] std::string_view getName() const noexcept override {
            return "game.counter";
        }
        [[nodiscard]] std::string_view getPlugin() const noexcept override {
            return "game.counter";
        }
        void install(haylen::core::Engine&, lua_State* L) override {
            lua::Binding::preload(L, "game.counter", &lua::Binding::native<&open>);
        }

      private:
        static int getUpdates(lua_State* L) {
            lua_pushinteger(L, lua::Runtime::getEngine(L).getService<CounterPlugin>().updates);
            return 1;
        }

        static int open(lua_State* L) {
            const luaL_Reg functions[] = {{"updates", &getUpdates}, {nullptr, nullptr}};
            lua::Binding::newModule(L, functions);
            return 1;
        }
    };

    // A module of a plugin that records the order in which the modules installed.
    class OrderModule final : public lua::Module {
      public:
        OrderModule(std::string moduleName, std::string pluginId, std::vector<std::string>& installed) : name(std::move(moduleName)), plugin(std::move(pluginId)), order(installed) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return name;
        }
        [[nodiscard]] std::string_view getPlugin() const noexcept override {
            return plugin;
        }
        // Records its name, and whether the last module of the engine was already installed when it installed.
        void install(haylen::core::Engine&, lua_State* L) override {
            lua_getglobal(L, "package");
            lua_getfield(L, -1, "preload");
            lua_getfield(L, -1, "haylen.native");
            const bool afterTheEngine = !lua_isnil(L, -1);
            lua_pop(L, 3);
            order.push_back(afterTheEngine ? name : name + " before the engine");
        }

      private:
        std::string name;
        std::string plugin;
        std::vector<std::string>& order;
    };

    // A module of a plugin that replaces the module `game.counter`, whose `updates` answers ten more than the module that it stands in front of.
    class CounterReplacement final : public lua::Module {
      public:
        explicit CounterReplacement(std::string pluginId) : plugin(std::move(pluginId)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "game.counter";
        }
        [[nodiscard]] std::string_view getPlugin() const noexcept override {
            return plugin;
        }
        [[nodiscard]] bool isReplacement() const noexcept override {
            return true;
        }
        void install(haylen::core::Engine&, lua_State* L) override {
            lua::Binding::replace(L, "game.counter", &lua::Binding::native<&open>);
        }

      private:
        static int getUpdates(lua_State* L) {
            lua_getfield(L, lua_upvalueindex(1), "updates");
            lua_call(L, 0, 1);
            lua_pushinteger(L, lua_tointeger(L, -1) + 10);
            return 1;
        }

        static int open(lua_State* L) {
            lua_newtable(L);
            lua_pushvalue(L, 2);
            lua_call(L, 0, 1);
            lua_pushcclosure(L, &lua::Binding::native<&getUpdates>, 1);
            lua_setfield(L, -2, "updates");
            return 1;
        }

        std::string plugin;
    };

    // A plugin whose objects scripts hold, which logs the last call of an object and its own end.
    class KeeperPlugin final : public haylen::core::Plugin {
      public:
        static constexpr std::string_view kService = "game.Keeper";

        explicit KeeperPlugin(std::vector<std::string>& calls) : log(calls) {}

        ~KeeperPlugin() override {
            log.emplace_back("plugin destroyed");
        }

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("game.keeper");
            definition.setName("Keeper");
            definition.provide(*this);
        }
        void stop(haylen::core::Engine&) override {
            log.emplace_back("plugin stopped");
        }

        // Leaves an object of the plugin on the stack, whose finalizer calls the plugin.
        void pushObject(lua_State* L) {
            *static_cast<KeeperPlugin**>(lua_newuserdatauv(L, sizeof(KeeperPlugin*), 0)) = this;
            lua_createtable(L, 0, 1);
            lua_pushcfunction(L, &lua::Binding::native<&releaseObject>);
            lua_setfield(L, -2, "__gc");
            lua_setmetatable(L, -2);
        }

      private:
        static int releaseObject(lua_State* L) {
            (*static_cast<KeeperPlugin**>(lua_touserdata(L, 1)))->log.emplace_back("object released");
            return 0;
        }

        std::vector<std::string>& log;
    };

    // Runs a Lua app with the plugin `game.keeper`, which starts after the plugins of the Lua layer.
    class KeeperApplication final : public haylen::core::Application {
      public:
        explicit KeeperApplication(std::vector<std::string>& calls) : log(calls) {}

        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<KeeperPlugin>(log));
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
        std::vector<std::string>& log;
        lua::Application application;
    };

    // A renderer of a plugin, which draws an entry of its own in every frame and gives scripts the module of the 3D renderer that the app removed.
    class RendererPlugin final : public haylen::core::Plugin, public haylen::graphics::FrameSourceProvider, public lua::ModuleProvider {
      public:
        static constexpr std::string_view kService = "acme-renderer.Renderer";

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("acme-renderer");
            definition.setName("Renderer");
            definition.provide(*this);
            definition.require(haylen::core::LifetimesClient::kName, lifetimesObject);
            definition.require(haylen::graphics::FrameSourcesClient::kName, sourcesObject);
            definition.require(lua::ModulesClient::kName, modulesObject);
            definition.hook<&RendererPlugin::render>(haylen::core::Stages::kRender);
        }
        void start(haylen::core::Engine&) override {
            owner = haylen::core::LifetimesClient(lifetimesObject).create({});
            source = haylen::graphics::FrameSourcesClient(sourcesObject).add(FrameSourceProvider::getClient(), owner);
            lua::ModulesClient(modulesObject).replace("haylen.graphics3d", ModuleProvider::getClient(), owner);
        }
        void stop(haylen::core::Engine&) override {
            haylen::core::LifetimesClient(lifetimesObject).end(owner);
        }
        void render(haylen::core::Engine&, const StageContext&) {
            static_cast<void>(haylen::graphics::FrameSourcesClient(sourcesObject).addEntry(source, 1, 0));
        }

        std::string_view getSource() noexcept override {
            return "return {renderer = 'acme'}";
        }
        std::uint32_t getFieldCount() noexcept override {
            return 0;
        }
        lua::ModuleClient::Field getField(std::uint32_t) override {
            throw std::logic_error("The module of the renderer has no objects.");
        }

        void composite(std::uint64_t, const haylen::graphics::FrameSourceClient::Pass&) override {
            ++drawn;
        }

        int drawn = 0;

      private:
        HaylenObject lifetimesObject{};
        HaylenObject sourcesObject{};
        HaylenObject modulesObject{};
        HaylenOwner owner = 0;
        HaylenHandle source = 0;
    };

    // Runs a Lua app with the renderer of the plugin `acme-renderer`.
    class RendererApplication final : public haylen::core::Application {
      public:
        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<RendererPlugin>());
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

    // Stands in front of the scenes of the engine, whose stack it hands on, and draws every effect that a change names itself, with a curtain that keeps the progresses it drew.
    class TheaterPlugin final : public haylen::core::Plugin {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("theater");
            definition.setName("Theater");
            definition.wrap<haylen::scenes::ScenesProvider>(scenes);
        }
        void start(haylen::core::Engine&) override {
            scenes.answers.pushScene = [this](haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) { scenes.getInner().pushScene(scene, options); };
            scenes.answers.getDepth = [this] { return scenes.getInner().getDepth(); };
            scenes.answers.getScene = [this](std::uint32_t index) { return scenes.getInner().getScene(index); };
            scenes.answers.isTransitioning = [this] { return scenes.getInner().isTransitioning(); };
            // clang-format off
            scenes.answers.makeEffect = [this](std::string_view, const haylen::scenes::ScenesClient::EffectOptions&) {
                ++held;
                return curtain.getClient();
            };
            // clang-format on
            curtain.answers.getNeeds = [] { return haylen::scenes::TransitionClient::Needs{.switchProgress = 0.5F, .exitProgress = 0.5F}; };
            curtain.answers.render = [this](const haylen::scenes::TransitionClient::Frames& frames) { progresses.push_back(frames.progress); };
            curtain.answers.release = [this] { --held; };
        }

        std::vector<float> progresses;
        int held = 0;

      private:
        test::FakeScenesScenes scenes;
        test::FakeScenesTransition curtain;
    };

    // Runs a Lua app with the plugin `theater`.
    class TheaterApplication final : public haylen::core::Application {
      public:
        explicit TheaterApplication(std::unique_ptr<TheaterPlugin> plugin) : theater(std::move(plugin)) {}

        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::move(theater));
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
        std::unique_ptr<TheaterPlugin> theater;
        lua::Application application;
    };

    // Adds the plugin to the set of the engine and its module before the Lua of the app runs, the way a C++ app keeps a Lua application. The script plugin runs already, so the module installs at once.
    class PluginApplication final : public haylen::core::Application {
      public:
        void configurePlugins(haylen::core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<CounterPlugin>());
        }
        void configure(haylen::core::AppConfig& config) override {
            application.configure(config);
        }
        void start(haylen::core::Engine& engine) override {
            engine.getService<lua::ScriptPlugin>().addModule(std::make_unique<CounterModule>());
            application.start(engine);
        }
        void stop(haylen::core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        lua::Application application;
    };
};

TEST_F(AppPluginTest, RunsAPluginOfTheAppWithItsLuaModule) {
    test::LuaFixture fixture({{"source/main.lua", "counter = require('game.counter') before = counter.updates()"}}, std::make_unique<PluginApplication>());
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return before .. ' ' .. counter.updates()"), "0 3");
    EXPECT_NE(fixture.engine().findService<CounterPlugin>(), nullptr);
}

// The Lua state closes once every plugin stopped and before the first one is destroyed, so an object that a script holds until the end still reaches a plugin that started after the scripts.
TEST_F(AppPluginTest, ReleasesTheObjectsOfScriptsBeforeAPluginOfTheAppIsDestroyed) {
    std::vector<std::string> calls;
    {
        test::LuaFixture fixture({}, std::make_unique<KeeperApplication>(calls));
        lua_State* L = fixture.engine().getService<lua::ScriptPlugin>().getState();
        fixture.engine().getService<KeeperPlugin>().pushObject(L);
        lua_setglobal(L, "kept");
        fixture.frames(1);
    }

    EXPECT_EQ(calls, (std::vector<std::string>{"plugin stopped", "object released", "plugin destroyed"}));
}

// The modules of the engine install in order when the script plugin starts, and a module added later installs at once, after them.
TEST_F(AppPluginTest, InstallsModulesInOrderAndAModuleAddedAfterTheStartAtOnce) {
    std::vector<std::string> installed;
    test::LuaFixture fixture({}, std::make_unique<PluginApplication>());
    lua::ScriptPlugin& script = fixture.engine().getService<lua::ScriptPlugin>();
    script.addModule(std::make_unique<OrderModule>("game.first", "game.counter", installed));
    script.addModule(std::make_unique<OrderModule>("game.second", "game.counter", installed));
    EXPECT_EQ(installed, (std::vector<std::string>{"game.first", "game.second"}));
    EXPECT_THROW(script.addModule(std::make_unique<OrderModule>("game.first", "game.counter", installed)), std::invalid_argument);

    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return require('game.counter').updates()"), "2");
}

// A module whose plugin is not in the set installs nothing, and requiring it names the plugin, whether the app removes a plugin of the engine or a project adds a module without its plugin.
TEST_F(AppPluginTest, LeavesOutTheModulesOfThePluginsThatTheSetLacks) {
    std::vector<std::string> installed;
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.video"]}})"}}, std::make_unique<PluginApplication>());
    fixture.engine().getService<lua::ScriptPlugin>().addModule(std::make_unique<OrderModule>("game.absent", "game.missing", installed));
    EXPECT_TRUE(installed.empty());

    EXPECT_EQ(fixture.lua("local ok, message = pcall(require, 'haylen.video') return tostring(ok) .. ' ' .. message"), R"(false The Lua module "haylen.video" needs the plugin "haylen.video", which this app leaves out. Take "haylen.video" out of "engine.remove" in "haylen.json", or add the plugin in the application.)");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(require, 'game.absent') return tostring(ok) .. ' ' .. message"), R"(false The Lua module "game.absent" needs the plugin "game.missing", which this app leaves out. Take "game.missing" out of "engine.remove" in "haylen.json", or add the plugin in the application.)");
    EXPECT_EQ(fixture.lua("return require('game.counter').updates()"), "0");
}

// An app of 2D leaves 3D out with two plugins that everything of 3D builds on, and requiring a module of 3D names the one to take out of the list, which the script would not find by the name of the module.
TEST_F(AppPluginTest, NamesTheRemovalThatTookAModuleOf3DAlong) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.gltf", "haylen.navigation3d"]}})"}});
    for (const std::string_view module : {"haylen.graphics3d", "haylen.physics3d", "haylen.animation3d", "haylen.procedural3d", "haylen.particles3d", "haylen.terrain3d"}) {
        const std::string name(module);
        EXPECT_EQ(fixture.lua("local ok, message = pcall(require, '" + name + "') return tostring(ok) .. ' ' .. message"), "false The Lua module \"" + name + "\" needs the plugin \"" + name + "\", which builds on \"haylen.gltf\", and this app leaves both out. Take \"haylen.gltf\" out of \"engine.remove\" in \"haylen.json\".");
    }

    const std::string navigation = fixture.lua("local ok, message = pcall(require, 'haylen.navigation3d') return message");
    EXPECT_NE(navigation.find("Take \"haylen.navigation3d\" out of \"engine.remove\""), std::string::npos) << navigation;
    EXPECT_EQ(fixture.lua("return type(require('haylen.graphics2d')) .. type(require('haylen.physics2d'))"), "tabletable");
}

// The app removes the 3D renderer of the engine, and its scripts require the module of the same name from the plugin whose renderer draws the frames.
TEST_F(AppPluginTest, DrawsWithTheRendererOfAPluginInThePlaceOfTheOneOfTheEngine) {
    const std::string config = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.graphics3d"]}})";
    test::LuaFixture fixture({{"haylen.json", config}, {"source/main.lua", "renderer = require('haylen.graphics3d').renderer"}}, std::make_unique<RendererApplication>());
    fixture.frames(3);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return renderer"), "acme");
    EXPECT_GT(fixture.engine().getService<RendererPlugin>().drawn, 0);
}

// A script names an effect that the plugin in front of the scenes draws itself, and the change eases it with the curve of the script and lets go of it at its end.
TEST_F(AppPluginTest, PlaysTheEffectThatThePluginOfTheScenesDrawsWithTheCurveOfTheScript) {
    auto plugin = std::make_unique<TheaterPlugin>();
    const TheaterPlugin& theater = *plugin;
    test::LuaFixture fixture({{"source/main.lua", "scene = require('haylen.scene') scene.push({name = 'menu'})"}}, std::make_unique<TheaterApplication>(std::move(plugin)));
    fixture.frames(1);
    fixture.runLua("scene.push({name = 'level'}, {effect = 'theater.curtain', duration = 0.4, ease = 'quadIn'})");
    fixture.frames(10, 0.1);
    EXPECT_EQ(fixture.lua("return scene.top().name .. ' ' .. tostring(scene.transitioning())"), "level false");
    EXPECT_TRUE(std::ranges::any_of(theater.progresses, [](float progress) { return std::abs(progress - 0.0625F) < 0.001F; }));
    EXPECT_EQ(theater.held, 0);
}

// A module that declares that it replaces another takes its place and reaches it, another one stands in front of both, a script keeps the module it required before, and a module that takes a name already added is refused.
TEST_F(AppPluginTest, AReplacementTakesThePlaceOfTheModuleOfItsName) {
    std::vector<std::string> installed;
    test::LuaFixture fixture({}, std::make_unique<PluginApplication>());
    lua::ScriptPlugin& script = fixture.engine().getService<lua::ScriptPlugin>();
    fixture.frames(1);
    fixture.runLua("first = require('game.counter')");

    script.addModule(std::make_unique<CounterReplacement>("game.counter"));
    EXPECT_EQ(fixture.lua("return require('game.counter').updates() .. ' ' .. first.updates()"), "11 1");

    script.addModule(std::make_unique<CounterReplacement>("game.counter"));
    EXPECT_EQ(fixture.lua("return require('game.counter').updates()"), "21");
    EXPECT_THROW(script.addModule(std::make_unique<OrderModule>("game.counter", "game.counter", installed)), std::invalid_argument);
}

// A replacement whose plugin the set lacks keeps the module that it would replace.
TEST_F(AppPluginTest, AReplacementWithoutItsPluginKeepsTheModuleOfItsName) {
    test::LuaFixture fixture({}, std::make_unique<PluginApplication>());
    fixture.engine().getService<lua::ScriptPlugin>().addModule(std::make_unique<CounterReplacement>("game.missing"));
    EXPECT_EQ(fixture.lua("return require('game.counter').updates()"), "0");
}

} // namespace haylen::lua::platform
