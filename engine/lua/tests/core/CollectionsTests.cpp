#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

TEST(CollectionsTest, PoolsRecycleObjects) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        collections = require('haylen.collections')
        created = 0
        released = 0
        pool = collections.newPool({
            create = function()
                created = created + 1
                return {id = created}
            end,
            reset = function(bullet, x, y)
                bullet.x = x
                bullet.y = y
            end,
            release = function(bullet)
                released = released + 1
                bullet.x = nil
            end,
            capacity = 3,
            prewarm = 2,
        })
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return created .. ' ' .. pool.idle .. ' ' .. pool.active .. ' ' .. pool.capacity"), "2 2 0 3");

    fixture.runLua("first = pool:acquire(10, 20) second = pool:acquire(1, 2) third = pool:acquire(3, 4)");
    EXPECT_EQ(fixture.lua("return first.x .. ' ' .. first.y .. ' ' .. created .. ' ' .. pool.active .. ' ' .. pool.idle"), "10 20 3 3 0");
    EXPECT_EQ(fixture.lua("return tostring(pool:acquire(0, 0))"), "nil");

    // Released objects come back on the next acquire instead of new ones.
    EXPECT_EQ(fixture.lua("return tostring(pool:release(second)) .. ' ' .. tostring(pool:release(second)) .. ' ' .. released"), "true false 1");
    EXPECT_EQ(fixture.lua("local again = pool:acquire(5, 6) return tostring(again == second) .. ' ' .. again.x .. ' ' .. created"), "true 5 3");

    // clang-format off
    fixture.runLua(R"(
        visited = 0
        pool:each(function(bullet)
            visited = visited + 1
            if bullet == first then pool:release(bullet) end
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return visited .. ' ' .. pool.active"), "3 2");
    EXPECT_EQ(fixture.lua("pool:releaseAll() return pool.active .. ' ' .. pool.idle .. ' ' .. released"), "0 3 4");
    EXPECT_EQ(fixture.lua("local open = collections.newPool({create = function() return {} end}) open:prewarm(5) return open.idle .. ' ' .. open.capacity"), "5 0");

    // A pool without hooks recycles its objects as they are.
    EXPECT_EQ(fixture.lua("local plain = collections.newPool({create = function() return {} end}) local object = plain:acquire() object.hits = 3 plain:release(object) local again = plain:acquire() return tostring(again == object) .. ' ' .. again.hits .. ' ' .. plain.active"), "true 3 1");

    EXPECT_NE(fixture.lua("collections.newPool({})").find("create must be a function"), std::string::npos);
    EXPECT_NE(fixture.lua("collections.newPool({create = function() return {} end, size = 3})").find("Unknown option \"size\""), std::string::npos);
    EXPECT_NE(fixture.lua("collections.newPool({create = function() end}):acquire()").find("returned \"nil\""), std::string::npos);
}

// The reset hook receives every value that the acquire passed on a stack that grows for them, and more values than a stack holds fail with an error.
TEST(CollectionsTest, PassesManyValuesToTheResetHook) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        pool = require('haylen.collections').newPool({
            create = function() return {} end,
            reset = function(object, ...) received = select('#', ...) .. ' ' .. select(-1, ...) end,
        })
        function acquireMany(count)
            local values = {}
            for index = 1, count do
                values[index] = index
            end
            return select(2, pcall(pool.acquire, pool, table.unpack(values)))
        end
    )");
    // clang-format on
    fixture.runLua("acquireMany(5000)");
    EXPECT_EQ(fixture.lua("return received"), "5000 5000");
    EXPECT_NE(fixture.lua("return acquireMany(600000)").find("too many values to deliver"), std::string::npos);
}

TEST(CollectionsTest, RingBuffersKeepTheNewestValues) {
    test::LuaFixture fixture;
    fixture.runLua("collections = require('haylen.collections') history = collections.newRingBuffer(3)");
    EXPECT_EQ(fixture.lua("return tostring(history:push('a')) .. ' ' .. tostring(history:push({name = 'b'})) .. ' ' .. tostring(history:push(3))"), "false false false");
    EXPECT_EQ(fixture.lua("return tostring(history.full) .. ' ' .. tostring(history:push('d')) .. ' ' .. history.size .. ' ' .. history.capacity"), "true true 3 3");
    EXPECT_EQ(fixture.lua("return history:front().name .. ' ' .. history:back() .. ' ' .. history:get(2) .. ' ' .. tostring(history:get(4)) .. ' ' .. tostring(history:get(4294967298))"), "b d 3 nil nil");
    EXPECT_EQ(fixture.lua("local values = history:values() return #values .. ' ' .. values[3]"), "3 d");
    EXPECT_EQ(fixture.lua("return history:pop().name .. ' ' .. history.size"), "b 2");
    EXPECT_EQ(fixture.lua("history:clear() return history.size .. ' ' .. tostring(history:pop()) .. ' ' .. tostring(history:front()) .. ' ' .. tostring(history:back())"), "0 nil nil nil");
    fixture.runLua("watched = setmetatable({}, {__mode = 'k'}) local holder = {} holder.trail = collections.newRingBuffer(2) holder.trail:push(holder) watched[holder] = true");
    fixture.runLua("collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("return tostring(next(watched))"), "nil") << "A value that refers back to its ring buffer keeps neither alive.";
    EXPECT_NE(fixture.lua("collections.newRingBuffer(0)").find("capacity of at least one"), std::string::npos);
}

} // namespace haylen::lua::core
