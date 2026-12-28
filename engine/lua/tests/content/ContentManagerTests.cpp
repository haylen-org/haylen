#include <gtest/gtest.h>
#include <lua.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "support/LogListener.hpp"
#include "support/LuaContentAppFixture.hpp"

namespace haylen::lua::content {

class ContentManagerTest : public test::LuaContentAppFixture {};

TEST_F(ContentManagerTest, LogsAPrefetchThatFailsWhileNothingAwaitsItAndKeepsTheAppRunning) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    setPacksStatus(503);

    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&lines](haylen::core::Log::Level level, std::string_view line) {
        if (level == haylen::core::Log::Level::Warning && line.find("ahead of time") != std::string_view::npos) {
            lines.emplace_back(line);
        }
    });
    // clang-format on
    lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
    ASSERT_EQ(luaL_dostring(L, "require('haylen.content').prefetchAsync({'levels/forest.json'})"), LUA_OK) << lua_tostring(L, -1);
    const bool logged = frameUntil([&lines] { return !lines.empty(); });

    for (int frame = 0; frame < 30; ++frame) {
        engine->frame(1.0 / 60.0);
    }

    listener.stop();
    ASSERT_TRUE(logged);
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_NE(lines.front().find("The asset \"levels/forest.json\" did not reach the device ahead of time: "), std::string::npos) << lines.front();
    EXPECT_NE(lines.front().find("503"), std::string::npos) << lines.front();
    EXPECT_EQ(engine->getError(), nullptr) << "A prefetch that nothing awaits never stops the app.";
}

TEST_F(ContentManagerTest, RejectsAPrefetchWithTheFailureThatDescribesIt) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    setPacksStatus(503);

    lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
    // clang-format off
    ASSERT_EQ(luaL_dostring(L, R"lua(
        require('async').spawn(function()
            local done, message, failure = require('haylen.content').prefetchAsync({'levels/forest.json'}):await()
            prefetched = {done = done, message = message, code = failure.code, status = failure.data.httpStatus, retryable = failure.data.retryable, pack = failure.data.packId, record = failure.data.storedId, text = failure.message}
        end)
    )lua"), LUA_OK) << lua_tostring(L, -1);
    ASSERT_TRUE(frameUntil([L] {
        lua_getglobal(L, "prefetched");
        const bool settled = lua_istable(L, -1);
        lua_pop(L, 1);
        return settled;
    }));

    lua_getglobal(L, "prefetched");
    const auto field = [L](const char* name) {
        lua_getfield(L, -1, name);
        std::string value = lua_isstring(L, -1) != 0 ? lua_tostring(L, -1) : (lua_isboolean(L, -1) ? (lua_toboolean(L, -1) != 0 ? "true" : "false") : "nil");
        lua_pop(L, 1);
        return value;
    };
    // clang-format on
    EXPECT_EQ(field("done"), "nil");
    EXPECT_EQ(field("code"), "unexpectedHttpStatus");
    EXPECT_EQ(field("status"), "503");
    EXPECT_EQ(field("retryable"), "true");
    EXPECT_EQ(field("pack").size(), haylen::content::Digest::kSize * 2);
    EXPECT_EQ(field("record").size(), haylen::content::Digest::kSize * 2);
    EXPECT_EQ(field("text"), field("message"));
    lua_pop(L, 1);
}

} // namespace haylen::lua::content
