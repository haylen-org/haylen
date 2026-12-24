#include <gtest/gtest.h>
#include <lua.hpp>

#include <array>
#include <cstdint>
#include <string_view>
#include <type_traits>

#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua {

// Binds an object of the tests with two events, which Lua connects to with `listen(events, name, listener, options)` and reports with `report(events, name, value)`.
class ObjectEventsTest : public ::testing::Test {
  public:
    enum class Event : std::uint8_t {
        Begin,
        End,
    };

  protected:
    void SetUp() override;

    static Event readEvent(lua_State* L, int index);
    static int listen(lua_State* L);
    static int report(lua_State* L);
    static int heard(lua_State* L);

    test::LuaFixture fixture;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::ObjectEventsTest::Event> : EnumTable<haylen::lua::ObjectEventsTest::Event> {
    static constexpr std::array<Entry, 2> kNames{{
        {"begin", Value::Begin},
        {"end", Value::End},
    }};
};

} // namespace haylen::core

namespace haylen::lua {

void ObjectEventsTest::SetUp() {
    lua_State* L = fixture.lua();
    lua_register(L, "listen", &Binding::native<&listen>);
    lua_register(L, "report", &Binding::native<&report>);
    lua_register(L, "heard", &Binding::native<&heard>);
    Userdata::emplace<ObjectEvents>(L, "test object", std::type_identity<Event>{});
    lua_setglobal(L, "events");
}

ObjectEventsTest::Event ObjectEventsTest::readEvent(lua_State* L, int index) {
    return Stack::read<std::string_view>(L, index) == "begin" ? Event::Begin : Event::End;
}

int ObjectEventsTest::listen(lua_State* L) {
    Userdata::check<ObjectEvents>(L, 1).connect(L, 2);
    return 1;
}

int ObjectEventsTest::report(lua_State* L) {
    ObjectEvents& events = Userdata::check<ObjectEvents>(L, 1);
    const Event event = readEvent(L, 2);
    lua_pushvalue(L, 3);
    events.dispatch(L, event, 1);
    return 0;
}

int ObjectEventsTest::heard(lua_State* L) {
    Stack::push(L, Userdata::check<ObjectEvents>(L, 1).isHeard(readEvent(L, 2)));
    return 1;
}

TEST_F(ObjectEventsTest, CallsTheListenersOfAnEventInTheOrderTheyConnectedUntilTheyDisconnect) {
    // clang-format off
    fixture.runLua(R"(
        heardBefore = heard(events, 'begin')
        calls = {}
        first = listen(events, 'begin', function(value) calls[#calls + 1] = 'first ' .. value end)
        second = listen(events, 'begin', function(value) calls[#calls + 1] = 'second ' .. value end)
        listen(events, 'end', function(value) calls[#calls + 1] = 'end ' .. value end)
        report(events, 'begin', 1)
        report(events, 'end', 2)
        first:disconnect()
        report(events, 'begin', 3)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return tostring(heardBefore) .. ' ' .. table.concat(calls, ', ')"), "false first 1, second 1, end 2, second 3");
    EXPECT_EQ(fixture.lua("second:disconnect() return tostring(heard(events, 'begin')) .. ' ' .. tostring(heard(events, 'end'))"), "false true");
}

TEST_F(ObjectEventsTest, RefusesAnEventTheObjectLacksWithItsEvents) {
    EXPECT_EQ(fixture.lua("local ok, message = pcall(listen, events, 'middle', function() end) return message:match('The test.*')"), "The test object has no event \"middle\". Its events are \"begin\" and \"end\".");
    EXPECT_EQ(fixture.lua("local ok, message = pcall(listen, events, 'begin', function() end, {when = 1}) return message:match('Unknown.*')"), "Unknown option \"when\".");
}

TEST_F(ObjectEventsTest, EndsAListenerWithItsOwner) {
    // clang-format off
    fixture.runLua(R"(
        count = 0
        local owner = {}
        listen(events, 'begin', function() count = count + 1 end, {owner = owner})
        report(events, 'begin', 0)
        owner = nil
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(1);

    EXPECT_EQ(fixture.lua("report(events, 'begin', 0) return count"), "1");
}

TEST_F(ObjectEventsTest, CallsAListenerThatConnectsDuringAnEventFromTheNextEvent) {
    // clang-format off
    fixture.runLua(R"(
        calls = {}
        listen(events, 'begin', function(value)
            calls[#calls + 1] = 'outer ' .. value
            if value == 1 then
                listen(events, 'begin', function(inner) calls[#calls + 1] = 'inner ' .. inner end)
                later:disconnect()
            end
        end)
        later = listen(events, 'begin', function(value) calls[#calls + 1] = 'later ' .. value end)
        report(events, 'begin', 1)
        report(events, 'begin', 2)
    )");
    // clang-format on

    EXPECT_EQ(fixture.lua("return table.concat(calls, ', ')"), "outer 1, outer 2, inner 2");
}

TEST_F(ObjectEventsTest, PassesTheErrorOfAListenerToTheCaller) {
    fixture.runLua("listen(events, 'end', function(value) error('The listener of ' .. value .. ' failed.') end)");

    EXPECT_EQ(fixture.lua("local ok, message = pcall(report, events, 'end', 'the end') return tostring(ok) .. ' ' .. message:match('The listener.*')"), "false The listener of the end failed.");
}

} // namespace haylen::lua
