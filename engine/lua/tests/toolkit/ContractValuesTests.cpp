#include <gtest/gtest.h>
#include <lua.hpp>

#include <memory>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/ContractValues.hpp"

namespace haylen::lua {

// A plugin written in Lua lets go of a listener while the listener runs, as one that ends its own registration does, and the listener keeps what it holds until it returns.
TEST(ContractValuesTest, ReleasesACallbackOnceItsCallReturned) {
    lua_State* L = luaL_newstate();
    luaL_openlibs(L);
    const auto held = std::make_shared<int>(0);
    const std::weak_ptr<int> watched = held;
    // clang-format off
    const HaylenCallback callback = haylen::core::ContractCallback::make<haylen::core::LifetimesClient::Ended>([L, held](const haylen::core::LifetimesClient::Ended&) {
        const std::weak_ptr<int> kept = held;
        const long before = kept.use_count();
        ASSERT_EQ(luaL_dostring(L, "heard:release()"), LUA_OK);
        EXPECT_EQ(kept.use_count(), before);
    });
    ContractValues::pushCallback(L, callback, [](lua_State*, int, const haylen::core::ContractCallback& value) {
        const auto arguments = haylen::core::LifetimesClient::Ended::toC({});
        value.invoke(arguments.header);
    });
    // clang-format on
    lua_setglobal(L, "heard");

    EXPECT_EQ(watched.use_count(), 2);
    ASSERT_EQ(luaL_dostring(L, "heard({}) return pcall(heard, {})"), LUA_OK) << lua_tostring(L, -1);
    EXPECT_FALSE(lua_toboolean(L, -2));
    EXPECT_STREQ(lua_tostring(L, -1), "The callback was released. Call a callback only until you release it.");
    EXPECT_EQ(watched.use_count(), 1);
    lua_close(L);
}

} // namespace haylen::lua
