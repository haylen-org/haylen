#include <gtest/gtest.h>
#include <lua.hpp>

#include <string>

#include "haylen/content/ContentManager.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "support/LuaContentAppFixture.hpp"

namespace haylen::lua::content {

// An app without a server whose expansion is a pack that a store installs next to the app, or leaves out for a player who does not own it.
class ContentPackTest : public test::LuaContentAppFixture {
  protected:
    ContentPackTest() {
        shipExpansion();
    }
};

TEST_F(ContentPackTest, TakesPacksFromTheSourcesThatLuaGives) {
    run(shipped.getPath() / "app");
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
    lua::Stack::push(L, (shipped.getPath() / "packs" / "expansion").string());
    lua_setglobal(L, "packFolder");

    // A source that returns something else than a folder and one whose promise rejects fail the load, while a source that answers at once with nothing passes the pack on to one that waits for the store itself and then in a promise, so a yield passes through both continuations of the source.
    // clang-format off
    ASSERT_EQ(luaL_dostring(L, R"lua(
        local content = require('haylen.content')
        local async = require('async')
        local load = function()
            local island, message = require('haylen.assets').loadAsync('expansion/island.json', 'json'):await()
            return island and island.palms or message
        end
        async.spawn(function()
            local wrong = content.addPackSource(function() return 42 end)
            refusedValue = load()
            wrong:disconnect()
            local offline = content.addPackSource(function() return async.promise(function() error('The store is offline.', 0) end) end)
            refusedPromise = load()
            offline:disconnect()
            content.addPackSource(function(pack) skipped = pack end)
            content.addPackSource(function(pack, progress)
                progress({receivedBytes = 5, totalBytes = 10})
                async.sleep(5):await()
                return async.promise(function()
                    async.sleep(10):await()
                    return packFolder
                end)
            end)
            loaded = load()
        end)
    )lua"), LUA_OK) << lua_tostring(L, -1);
    ASSERT_TRUE(frameUntil([L] {
        lua_getglobal(L, "loaded");
        const bool settled = !lua_isnil(L, -1);
        lua_pop(L, 1);
        return settled;
    }));
    const auto global = [L](const char* name) {
        lua_getglobal(L, name);
        std::string value = luaL_tolstring(L, -1, nullptr);
        lua_pop(L, 2);
        return value;
    };
    // clang-format on
    EXPECT_NE(global("refusedValue").find("must return the folder of the pack"), std::string::npos) << global("refusedValue");
    EXPECT_NE(global("refusedPromise").find("failed to deliver the pack \"expansion\". The store is offline."), std::string::npos) << global("refusedPromise");
    EXPECT_EQ(global("skipped"), "expansion");
    EXPECT_EQ(global("loaded"), "7");
    EXPECT_TRUE(engine->getContent().isLocal("expansion/island.json"));
}

} // namespace haylen::lua::content
