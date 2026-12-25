#include <gtest/gtest.h>

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/AssetsFixture.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::assets {

class AssetsManagerTest : public haylen::assets::AssetsFixture {};

// The manager learns when the last holder of an asset lets go, so a preloaded asset stays loaded until every group that holds it unloads.
TEST_F(AssetsManagerTest, PublishesLoadedUnloadedAndReloadedEvents) {
    test::LuaFixture fixture(getAssetFiles());
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::EventBus& events = fixture.engine().getEvents();
    std::vector<std::string> log;
    // clang-format off
    const auto record = [&log](std::string kind) {
        return [&log, kind](const auto& asset, haylen::core::EventBus::Event&) {
            log.push_back(kind + " " + asset.type + " " + asset.path);
        };
    };
    // clang-format on
    const haylen::core::Connection loaded = events.on<haylen::assets::Manager::AssetLoaded>(record("loaded"));
    const haylen::core::Connection unloaded = events.on<haylen::assets::Manager::AssetUnloaded>(record("unloaded"));
    const haylen::core::Connection reloaded = events.on<haylen::assets::Manager::AssetReloaded>(record("reloaded"));

    {
        const haylen::graphics::Texture red = assets.load<haylen::graphics::Texture>("texture", "./images/red.png");
        const haylen::graphics::Texture again = assets.load<haylen::graphics::Texture>("texture", "images/red.png");
        EXPECT_TRUE(log.empty()) << "Asset events wait for the end of the frame.";
        fixture.frames(1);
        EXPECT_EQ(log, (std::vector<std::string>{"loaded texture images/red.png"}));

        fixture.package().setFile("content/images/red.png", test::TestFiles::pngImage(8, 8, 0x00FF00FFU));
        EXPECT_EQ(assets.reload("images/red.png"), (haylen::assets::Manager::Reload{.inPlace = 1}));
        fixture.frames(1);
        EXPECT_EQ(log.back(), "reloaded texture images/red.png");
        EXPECT_EQ(red.getSize(), haylen::math::Vec2(8.0F, 8.0F));
    }
    fixture.frames(1);
    EXPECT_EQ(log.back(), "unloaded texture images/red.png");

    assets.defineGroup("first", {{.path = "images/blue.png"}});
    assets.defineGroup("second", {{.path = "images/blue.png"}});
    int completions = 0;
    assets.preload("first", {}, [&completions](std::vector<std::string>) { ++completions; });
    assets.preload("second", {}, [&completions](std::vector<std::string>) { ++completions; });
    ASSERT_TRUE(fixture.frameUntil([&] { return completions == 2; }));
    fixture.frames(1);
    EXPECT_EQ(log.back(), "loaded texture images/blue.png");

    log.clear();
    assets.unloadGroup("first");
    fixture.frames(1);
    EXPECT_TRUE(log.empty());
    assets.unloadGroup("second");
    fixture.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"unloaded texture images/blue.png"}));

    // clang-format off
    fixture.runLua(R"(
        local events = require('haylen.events')
        seen = {}
        events.on('assetLoaded', function(data) seen[#seen + 1] = 'loaded ' .. data.type .. ' ' .. data.path end)
        events.on('assetUnloaded', function(data) seen[#seen + 1] = 'unloaded ' .. data.path end)
        local font = require('haylen.assets').load('fonts/ui.ttf')
        font = nil
        collectgarbage() collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(seen, ', ')"), "loaded font fonts/ui.ttf, unloaded fonts/ui.ttf");
}

TEST_F(AssetsManagerTest, AddsTypesWhoseLoadsHandOutTheirValues) {
    test::LuaFixture fixture({{"content/levels/one.level", "3"}, {"content/levels/one.fragile", "3"}});
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    haylen::core::LifetimeSource plugin;
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "level",
        .extensions = {".LEVEL"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request& request) { return std::stoi(std::string(request.bytes.begin(), request.bytes.end())); },
        .finalize = [](int decoded, const haylen::assets::Manager::Request&) { return std::make_shared<int>(decoded); },
    }, plugin.getLifetime());
    // clang-format on

    EXPECT_TRUE(assets.hasType("level"));
    EXPECT_EQ(assets.getTypeForPath("levels/one.level"), "level");
    EXPECT_EQ(*assets.load<std::shared_ptr<int>>("level", "levels/one.level"), 3);
    EXPECT_THROW(static_cast<void>(assets.load<haylen::graphics::Texture>("level", "levels/one.level")), haylen::assets::LoadError);
    EXPECT_THROW(static_cast<void>((assets.addType<std::shared_ptr<int>, int, int>({.name = "broken"}, plugin.getLifetime()))), std::invalid_argument);

    // A type whose resources fail to build on the frame thread hands the failure to the load that waits for it, which then no longer counts as pending.
    // clang-format off
    assets.addType<std::shared_ptr<int>, int, int>({
        .name = "fragile",
        .extensions = {".fragile"},
        .normalize = [](const haylen::core::Json& options) { return options; },
        .decode = [](haylen::assets::Manager::Request&) { return 0; },
        .finalize = [](int, const haylen::assets::Manager::Request&) -> std::shared_ptr<int> { throw std::runtime_error("The fragile asset could not be built."); },
    }, plugin.getLifetime());
    // clang-format on
    std::string failure;
    const haylen::assets::Handle<std::shared_ptr<int>> fragile = assets.loadAsync<std::shared_ptr<int>>("fragile", "levels/one.fragile");
    fragile.onDone([&failure](const haylen::assets::Handle<std::shared_ptr<int>>& done) { failure = done.getError() != nullptr ? done.getError()->what() : "loaded"; }, {});
    ASSERT_TRUE(fixture.frameUntil([&] { return !failure.empty(); }));
    EXPECT_EQ(failure, "The fragile asset could not be built.");
    ASSERT_NE(fragile.getError(), nullptr);
    EXPECT_EQ(fragile.getError()->getProblem(), haylen::assets::LoadError::Problem::Creation);
    EXPECT_EQ(assets.getPendingCount(), 0U);

    // Lua loads an asset of a new type once the plugin of the type tells how Lua sees it.
    fixture.runLua("assets = require('haylen.assets')");
    EXPECT_NE(fixture.lua("assets.load('levels/one.level')").find("The asset type \"level\" loads, but no Lua module of the app gives it a form in Lua. Add a module that gives assets of this type a form in Lua."), std::string::npos);
    EXPECT_NE(fixture.lua("assets.load('level', 'levels/one.level')").find("The asset type \"levels/one.level\" does not exist."), std::string::npos);
    lua::modules::AssetsModule& forms = fixture.engine().getService<lua::ScriptPlugin>().getModule<lua::modules::AssetsModule>();
    forms.addPusher<std::shared_ptr<int>>("level", [](lua_State* L, const std::shared_ptr<int>& asset) { lua_pushinteger(L, *asset); });
    EXPECT_EQ(fixture.lua("return assets.load('levels/one.level')"), "3");
    EXPECT_THROW(forms.addPusher<std::shared_ptr<int>>("level", [](lua_State* L, const std::shared_ptr<int>&) { lua_pushnil(L); }), std::invalid_argument);

    // The types go with the plugin that added them.
    plugin.end();
    EXPECT_FALSE(assets.hasType("level"));
    EXPECT_NE(fixture.lua("assets.load('levels/one.level', 'level')").find("The asset type \"level\" does not exist."), std::string::npos);
}

} // namespace haylen::lua::assets
