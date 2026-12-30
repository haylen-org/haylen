#include <gtest/gtest.h>
#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ClassExtension.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/NativeProperty.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/math/Vec3.hpp"
#include "runtime/ErrorReader.hpp"
#include "runtime/Owners.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "toolkit/MemoryRefusal.hpp"
#include "toolkit/Probe.hpp"
#include "toolkit/ProbeLua.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua {

TEST(EnvironmentTest, RequiresModulesFromThePackageOnly) {
    // clang-format off
    test::LuaFixture fixture({
        {"source/main.lua", "loadedFromMain = require('app.config').name"},
        {"source/app/config.lua", "return {name = 'config'}"},
        {"source/app/world/init.lua", "return {name = 'world'}"},
        {"source/app/broken.lua", "return {"},
        {"content/app/outside.lua", "return {name = 'outside'}"},
    });
    // clang-format on

    EXPECT_EQ(fixture.lua("return loadedFromMain"), "config");
    EXPECT_EQ(fixture.lua("return require('app.world').name"), "world");
    EXPECT_EQ(fixture.lua("return require('app.config') == require('app.config')"), "true");
    EXPECT_EQ(fixture.lua("return package.path .. package.cpath"), "");
    EXPECT_NE(fixture.lua("return require('app.missing')").find("The module \"app.missing\" was not found. No module of the engine or of a plugin has this name. The app package has no file \"source/app/missing.lua\" or \"source/app/missing/init.lua\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return require('app.broken')").find("source/app/broken.lua"), std::string::npos);
    EXPECT_NE(fixture.lua("return require('app.outside')").find("no file \"source/app/outside.lua\""), std::string::npos);
    EXPECT_NE(fixture.lua("return require('os.missing')").find("error: "), std::string::npos);
}

TEST(EnvironmentTest, RequiresTheModulesOfThePluginsOfTheApp) {
    // clang-format off
    test::LuaFixture fixture({
        {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"ads-kit": {}}})"},
        {"plugins/ads-kit/plugin.json", R"({"contract": 1, "id": "ads-kit", "version": "1.0.0", "platforms": ["ios"]})"},
        {"plugins/ads-kit/source/init.lua", "return {name = 'ads', banner = require('ads-kit.banner').name}"},
        {"plugins/ads-kit/source/banner.lua", "return {name = 'banner'}"},
        {"plugins/ads-kit/source/formats/init.lua", "return {name = 'formats'}"},
        {"plugins/ads-kit/source/broken.lua", "return {"},
        {"plugins/other/plugin.json", R"({"contract": 1, "id": "other", "version": "1.0.0", "platforms": ["ios"]})"},
        {"plugins/other/source/init.lua", "return {}"},
        {"source/main.lua", "ads = require('ads-kit')"},
    });
    // clang-format on

    EXPECT_EQ(fixture.lua("return ads.name .. ' ' .. ads.banner"), "ads banner");
    EXPECT_EQ(fixture.lua("return select(2, require('ads-kit.formats'))"), "plugins/ads-kit/source/formats/init.lua");
    EXPECT_EQ(fixture.lua("return require('ads-kit.formats').name"), "formats");
    EXPECT_NE(fixture.lua("return require('ads-kit.broken')").find("plugins/ads-kit/source/broken.lua"), std::string::npos);
    EXPECT_NE(fixture.lua("return require('ads-kit.missing')").find("no file \"plugins/ads-kit/source/missing.lua\" or \"plugins/ads-kit/source/missing/init.lua\"."), std::string::npos);

    // Only the plugins that `haylen.json` lists have modules, so the folder of any other plugin is invisible.
    EXPECT_NE(fixture.lua("return require('other')").find("no file \"source/other.lua\" or \"source/other/init.lua\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(EnvironmentTest, StopsAnAppWhoseModuleHasTheNameOfAPlugin) {
    {
        // clang-format off
        test::LuaFixture fixture({
            {"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"ads-kit": {}}})"},
            {"plugins/ads-kit/plugin.json", R"({"contract": 1, "id": "ads-kit", "version": "1.0.0", "platforms": ["ios"]})"},
            {"source/ads-kit/about.txt", "Not a module."},
            {"source/ads-kit/banner.lua", "return {}"},
            {"source/main.lua", "started = true"},
        });
        // clang-format on

        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_STREQ(fixture.engine().getError()->what(), "The app module \"source/ads-kit/banner.lua\" has the name \"ads-kit.banner\", which \"require\" resolves to \"plugins/ads-kit/source/banner.lua\" of the plugin \"ads-kit\". Rename the module of the app.");
        EXPECT_EQ(fixture.lua("return started"), "nil");
    }

    test::LuaFixture shadowed({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "plugins": {"ads-kit": {}}})"}, {"plugins/ads-kit/plugin.json", R"({"contract": 1, "id": "ads-kit", "version": "1.0.0", "platforms": ["ios"]})"}, {"source/ads-kit/init.lua", "return {}"}});
    ASSERT_NE(shadowed.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(shadowed.engine().getError()->what()).find("source/ads-kit/init.lua\" has the name \"ads-kit\", which \"require\" resolves to \"plugins/ads-kit/source/init.lua\""), std::string::npos);
}

TEST(EnvironmentTest, ReportsErrorsWithTheirStack) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();

    fixture.runLua("function explode() error('boom') end");
    lua_getglobal(L, "explode");

    try {
        Runtime::protectedCall(L, 0, 0);
        FAIL() << "The call should fail.";
    } catch (const haylen::core::AppError& error) {
        EXPECT_STREQ(error.what(), "test:1: boom");
        ASSERT_EQ(error.getFrames().size(), 2U);
        EXPECT_EQ(error.getFrames()[1].getLocation(), "test:1");
        EXPECT_EQ(error.getFrames()[1].function, "function <test:1>");
    }

    EXPECT_EQ(lua_gettop(L), 0);

    EXPECT_THROW(Runtime::runChunk(L, "local = 1", "=broken"), haylen::core::AppError);
    EXPECT_THROW(Runtime::runChunk(L, "\x1bLua", "=binary"), haylen::core::AppError);
    EXPECT_THROW(Runtime::runChunk(L, "error('at run time')", "=failing"), haylen::core::AppError);
    Runtime::runChunk(L, "ranChunk = 'yes'", "=chunk");
    EXPECT_EQ(fixture.lua("return ranChunk"), "yes");
    EXPECT_EQ(lua_gettop(L), 0);

    Runtime::runReporting(L, [] { throw std::runtime_error("reported"); });
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "reported");
    EXPECT_TRUE(fixture.engine().getError()->getFrames().empty());
}

TEST(WarningsTest, WritesTheWarningsOfLuaToTheLog) {
    test::LuaFixture fixture;
    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&lines](haylen::core::Log::Level level, std::string_view line) {
        if (level == haylen::core::Log::Level::Warning) {
            lines.emplace_back(line);
        }
    });
    fixture.runLua(R"(
        setmetatable({}, {__gc = function() error('The finalizer failed.') end})
        collectgarbage()
        collectgarbage()
        warn('@off')
        warn('Hidden.')
        warn('@on')
        warn('Shown ', 'in pieces.')
    )");
    // clang-format on
    listener.stop();

    ASSERT_EQ(lines.size(), 2U);
    EXPECT_NE(lines[0].find("Lua warning: error in __gc (test:2: The finalizer failed.)"), std::string::npos) << lines[0];
    EXPECT_NE(lines[1].find("Lua warning: Shown in pieces."), std::string::npos) << lines[1];
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(EnvironmentTest, NamesTheOptionThatHoldsABadValue) {
    test::LuaFixture fixture;
    fixture.runLua("graphics2d = require('haylen.graphics2d') tween = require('haylen.tween') box = {x = 0}");

    EXPECT_NE(fixture.lua("graphics2d.beginScreen({sort = 'random'})").find("The option \"sort\" of \"beginScreen\" is invalid: unknown value 'random'."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {delay = 'soon'})").find("The option \"delay\" of \"to\" is invalid: number expected, got string."), std::string::npos);
    EXPECT_EQ(fixture.lua("tween.to(box, 1, {x = 1}, {delay = 0.5}) return 'ok'"), "ok");
}

// A value of the wrong type inside the options names the option or the item of a list that holds it, never the place of the value on the stack.
TEST(EnvironmentTest, NamesTheOptionOrTheItemOfANestedValueOfTheWrongType) {
    test::LuaFixture fixture;
    fixture.runLua("tween = require('haylen.tween') box = {x = 0}");

    EXPECT_NE(fixture.lua("tween.to(box, 1, {x = 1}, {ease = {points = 3}})").find("The option \"ease\" of \"to\" is invalid: The \"points\" of an easing curve are a list of heights or of {x, y} points, not a number."), std::string::npos);
}

TEST(EnvironmentTest, LoadsChunksOnlyAsText) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const test::TemporaryDirectory folder;
    folder.write("text.lua", "return 7");
    folder.write("binary.lua", "\x1bLua");
    lua_pushstring(L, folder.getPath().generic_string().c_str());
    lua_setglobal(L, "folder");

    // Real bytecode comes from the C API, since app code has no `string.dump`.
    std::string bytecode;
    ASSERT_EQ(luaL_loadstring(L, "return 42"), LUA_OK);
    // clang-format off
    lua_dump(L, [](lua_State*, const void* data, std::size_t size, void* output) {
        static_cast<std::string*>(output)->append(static_cast<const char*>(data), size);
        return 0;
    }, &bytecode, 0);
    // clang-format on
    lua_pop(L, 1);
    lua_pushlstring(L, bytecode.data(), bytecode.size());
    lua_setglobal(L, "bytecode");

    EXPECT_EQ(fixture.lua("return load('return 1 + 1')() + load('return 3', 'three', 't')()"), "5");
    EXPECT_EQ(fixture.lua("local parts = {'return ', '4'} return load(function() return table.remove(parts, 1) end)()"), "4");
    EXPECT_EQ(fixture.lua("local env = {} load('value = 5', 'chunk', nil, env)() return env.value .. ' ' .. tostring(value)"), "5 nil");
    EXPECT_EQ(fixture.lua("return select(2, load(bytecode))"), "attempt to load a binary chunk (mode is 't')");
    EXPECT_NE(fixture.lua("return load(bytecode, 'bytes', 'b')").find("bad argument #3 to 'load' (chunks load only as text, so the mode is 't')"), std::string::npos);
    EXPECT_EQ(fixture.lua("return type(string.dump) .. ' ' .. type(('').dump)"), "nil nil");
    EXPECT_EQ(fixture.lua("return type(package.loadlib)"), "nil");

    EXPECT_EQ(fixture.lua("return loadfile(folder .. '/text.lua')() + dofile(folder .. '/text.lua')"), "14");
    EXPECT_NE(fixture.lua("return select(2, loadfile(folder .. '/binary.lua'))").find("attempt to load a binary chunk (mode is 't')"), std::string::npos);
    EXPECT_NE(fixture.lua("return loadfile(folder .. '/text.lua', 'bt')").find("bad argument #2 to 'loadfile'"), std::string::npos);
    EXPECT_NE(fixture.lua("return dofile(folder .. '/binary.lua')").find("attempt to load a binary chunk (mode is 't')"), std::string::npos);
}

TEST(EnvironmentTest, CollectsGarbageInSteps) {
    test::LuaFixture fixture;
    EXPECT_EQ(fixture.lua("local previous = collectgarbage('generational') collectgarbage('incremental') return previous"), "incremental");
}

TEST(EnvironmentTest, KeepsEngineMetatablesOutOfReach) {
    test::LuaFixture fixture;
    fixture.runLua("point = require('haylen.math').vec2(1, 2)");

    EXPECT_EQ(fixture.lua("return getmetatable(point) .. ' ' .. debug.getmetatable(point)"), "haylen.Vec2 haylen.Vec2");
    EXPECT_NE(fixture.lua("setmetatable({}, getmetatable(point))").find("bad argument #2 to 'setmetatable'"), std::string::npos);
    EXPECT_NE(fixture.lua("debug.setmetatable(point, nil)").find("The metatable of this value is protected and cannot be changed."), std::string::npos);
    EXPECT_EQ(fixture.lua("return point.x + point:length() * 0"), "1.0");
    EXPECT_EQ(fixture.lua("return type(debug.getregistry)"), "nil");

    // Lua values keep their ordinary metatables and upvalues, while native functions show none.
    EXPECT_EQ(fixture.lua("local t = debug.setmetatable({}, {__index = {answer = 42}}) return t.answer"), "42");
    EXPECT_EQ(fixture.lua("local hidden = 3 local function f() return hidden end return select('#', debug.getupvalue(load, 1)) .. ' ' .. select('#', debug.setupvalue(load, 1, print)) .. ' ' .. debug.getupvalue(f, 1) .. ' ' .. debug.setupvalue(f, 1, 4) .. ' ' .. f()"), "0 0 hidden hidden 4");
    EXPECT_EQ(fixture.lua("return load('return 6')()"), "6");
}

// The stack slots and the functions of native frames hold the state of the engine while they run, and the user values of userdata hold what engine values keep, which scripts could otherwise overwrite.
TEST(EnvironmentTest, KeepsNativeFramesAndUserValuesOutOfReach) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local log = {}
        table.sort({3, 1, 2}, function(a, b)
            if #log == 0 then
                log[1] = tostring(debug.getlocal(2, 1))
                log[2] = select(2, pcall(debug.setlocal, 3, 1, 0))
                log[3] = tostring(debug.getinfo(2, 'f').func)
                log[4] = debug.getinfo(2, 'S').what
            end
            return a < b
        end)
        report = table.concat(log, ' | ')
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return report"), "nil | The locals of native functions cannot be changed. | nil | C");
    EXPECT_EQ(fixture.lua("return type(debug.getuservalue) .. ' ' .. type(debug.setuservalue)"), "nil nil");

    // Levels still count from the script that calls the debug library, which reads and changes the locals of Lua functions as before.
    EXPECT_EQ(fixture.lua("local first = 5 local name, value = debug.getlocal(1, 1) return name .. ' ' .. value"), "first 5");
    EXPECT_EQ(fixture.lua("local first = 1 debug.setlocal(1, 1, 9) return first"), "9");
    EXPECT_EQ(fixture.lua("local function where() return debug.getinfo(2, 'S').what .. ' ' .. debug.getinfo(1, 'n').name end local result = where() return result"), "main where");
    EXPECT_EQ(fixture.lua("return debug.getinfo(1, 'f').func ~= nil"), "true");

    // A function given in place of a level is no frame, so its parameters and its information stay readable.
    EXPECT_EQ(fixture.lua("return debug.getlocal(function(first, second) end, 2)"), "second");
    EXPECT_EQ(fixture.lua("local info = debug.getinfo(print) return info.what .. ' ' .. tostring(info.func == print)"), "C true");
}

TEST(PromiseTest, SettlesFromNativeCodeOnAnyThread) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const Promise loaded(fixture.engine());
    const Promise failed(fixture.engine());
    const Promise custom(fixture.engine());
    loaded.push(L);
    lua_setglobal(L, "loaded");
    failed.push(L);
    lua_setglobal(L, "failed");
    custom.push(L);
    lua_setglobal(L, "custom");

    // clang-format off
    fixture.runLua(R"(
        results = {}
        require('async').spawn(function()
            local map = loaded:await()
            local value, err = failed:await()
            results = {map.name, map.size[2], tostring(value), err, custom:await()}
        end)
    )");
    // clang-format on
    EXPECT_FALSE(loaded.isSettled());

    std::thread worker([&] { loaded.resolve(haylen::core::Json{{"name", "island"}, {"size", {56, 36}}}); });
    worker.join();
    failed.reject("The map is missing.");
    custom.resolveWith([](lua_State* state) { lua_pushinteger(state, 7); });
    EXPECT_TRUE(loaded.isSettled());
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "5"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ' ')"), "island 36 nil The map is missing. 7");
}

TEST(PromiseTest, RejectsWithTheOneFailureShapeFromAnyThread) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const Promise missing(fixture.engine());
    const Promise cancelled(fixture.engine());
    const Promise unawaited(fixture.engine());
    missing.push(L);
    lua_setglobal(L, "missing");
    cancelled.push(L);
    lua_setglobal(L, "cancelled");

    // clang-format off
    fixture.runLua(R"(
        results = {}
        require('async').spawn(function()
            local value, message, failure = missing:await()
            results[1] = table.concat({tostring(value), message, failure.message, failure.code, failure.data.path}, ' | ')
            local _, _, stopped = cancelled:await()
            results[2] = stopped.code .. ' ' .. tostring(stopped.data)
        end)
    )");
    // clang-format on

    std::thread worker([&] { missing.reject({.code = "notFound", .message = "The map is missing.", .data = {{"path", "maps/island.json"}}}); });
    worker.join();
    cancelled.rejectHandled({.code = "cancelled", .message = "The load was cancelled."});
    unawaited.reject({.code = "cancelled", .message = "Nothing awaits this load."});
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "2"; }));
    EXPECT_EQ(fixture.lua("return results[1]"), "nil | The map is missing. | The map is missing. | notFound | maps/island.json");
    EXPECT_EQ(fixture.lua("return results[2]"), "cancelled nil");

    // A handled failure that nothing awaits never reaches the error screen.
    fixture.frames(3);
    EXPECT_TRUE(unawaited.isSettled());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A promise that its owner or its cancellation ends first rejects as cancelled and stops its work, while one that settled first ignores them.
TEST(PromiseTest, GivesUpWhenItsOwnerOrItsCancellationEndsItFirst) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    fixture.runLua("owned = {} cancellation = require('haylen').newCancellation()");
    const Promise byOwner(fixture.engine());
    const Promise byCancellation(fixture.engine());
    const Promise settled(fixture.engine());
    int stopped = 0;

    lua_getglobal(L, "owned");
    lua_createtable(L, 0, 1);
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, "owner");
    byOwner.tie(L, -1, "test.byOwner", [&stopped] { ++stopped; });
    lua_pop(L, 2);
    lua_createtable(L, 0, 1);
    lua_getglobal(L, "cancellation");
    lua_setfield(L, -2, "cancel");
    byCancellation.tie(L, -1, "test.byCancellation");
    settled.tie(L, -1, "test.settled", [&stopped] { ++stopped; });
    lua_pop(L, 1);
    byOwner.push(L);
    lua_setglobal(L, "byOwner");
    byCancellation.push(L);
    lua_setglobal(L, "byCancellation");
    settled.push(L);
    lua_setglobal(L, "settled");

    settled.resolve(7);
    // clang-format off
    fixture.runLua(R"(
        results = {}
        require('async').spawn(function()
            for _, promise in ipairs({byOwner, byCancellation, settled}) do
                local value, message, failure = promise:await()
                results[#results + 1] = value and tostring(value) or (message .. ' ' .. failure.code)
            end
        end)
        owned = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "3"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ' | ')"), "The call \"test.byOwner\" was cancelled. cancelled | The call \"test.byCancellation\" was cancelled. cancelled | 7");
    EXPECT_EQ(stopped, 1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The rejection of a call that was given up reaches Lua through the loop, so a result that arrives in between finds the promise settled and does nothing.
TEST(PromiseTest, DropsAResultThatArrivesAfterTheCallWasGivenUp) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    fixture.runLua("cancellation = require('haylen').newCancellation()");
    const Promise late(fixture.engine());
    lua_createtable(L, 0, 1);
    lua_getglobal(L, "cancellation");
    lua_setfield(L, -2, "cancel");
    late.tie(L, -1, "test.late");
    lua_pop(L, 1);
    late.push(L);
    lua_setglobal(L, "late");

    // clang-format off
    fixture.runLua(R"(
        require('async').spawn(function()
            local value, message, failure = late:await()
            result = value and tostring(value) or (message .. ' ' .. failure.code)
        end)
        cancellation:cancel()
    )");
    // clang-format on
    late.resolve(7);
    late.rejectHandled("Too late.");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(result)") != "nil"; }));
    EXPECT_EQ(fixture.lua("return result"), "The call \"test.late\" was cancelled. cancelled");
    EXPECT_TRUE(late.isSettled());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The scene raises as it unloads, which the cancellation stops the preload with, and the timer waits behind it.
TEST(PromiseTest, GivesUpEveryCallWhenTheWorkOfOneFailsToStop) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        local scene = require('haylen.scene')
        local timer = require('haylen.timer')
        local cancellation = require('haylen').newCancellation()
        local level = {load = function() timer.waitAsync(100):await() end, unload = function() error('The unload broke.') end}
        results = {}
        for _, promise in ipairs({scene.preloadAsync(level, {cancel = cancellation}), timer.waitAsync(100, {cancel = cancellation})}) do
            require('async').spawn(function()
                local _, _, failure = promise:await()
                results[#results + 1] = failure.code
            end)
        end
        raised = select(2, pcall(cancellation.cancel, cancellation))
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "2"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ' ')"), "cancelled cancelled");
    EXPECT_NE(fixture.lua("return tostring(raised)").find("The unload broke."), std::string::npos);
}

// Varn copies the function that pushes the value every time a coroutine awaits, so a large reply must never be copied with it.
TEST(PromiseTest, SharesTheResolvedValueWithEveryAwait) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const Promise reply(fixture.engine());
    reply.push(L);
    lua_setglobal(L, "reply");
    // clang-format off
    fixture.runLua(R"(
        sizes = {}
        for task = 1, 8 do
            require('async').spawn(function()
                local size = #reply:await()
                sizes[#sizes + 1] = size
            end)
        end
    )");
    // clang-format on
    reply.resolve(haylen::core::Json(std::vector<int>(100000, 7)));

    const test::AllocationTracker tracker;
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #sizes") == "8"; }));
    EXPECT_EQ(fixture.lua("return sizes[8]"), "100000");
    EXPECT_LT(tracker.getTotal(), 1000000U) << "The eight awaits copied the reply.";
}

TEST(PromiseTest, RejectsValuesThatLuaCannotHold) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const Promise deep(fixture.engine());
    const Promise binary(fixture.engine());
    const Promise shallow(fixture.engine());
    deep.push(L);
    lua_setglobal(L, "deep");
    binary.push(L);
    lua_setglobal(L, "binary");
    shallow.push(L);
    lua_setglobal(L, "shallow");

    // clang-format off
    fixture.runLua(R"(
        results = {}
        require('async').spawn(function()
            for _, promise in ipairs({deep, binary, shallow}) do
                local value, err = promise:await()
                results[#results + 1] = err or type(value)
            end
        end)
    )");
    // clang-format on
    deep.resolve(haylen::core::Json::parse(std::string(200, '[') + std::string(200, ']')));
    binary.resolve(haylen::core::Json{{"payload", haylen::core::Json::binary({1, 2})}});
    shallow.resolve(haylen::core::Json::parse(std::string(100, '[') + std::string(100, ']')));
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #results") == "3"; }));
    EXPECT_EQ(fixture.lua("return table.concat(results, ' | ')"), "JSON value is nested too deeply to push to Lua. | table | table");
}

TEST(ErrorTest, CapturesTheStackOfSceneCallbacks) {
    test::LuaFixture fixture({{"source/scenes/battle.lua", "local function strike(enemy)\n  return enemy.health\nend\nreturn function()\n  local damage = strike(nil)\n  return damage\nend"}});
    fixture.runLua("require('haylen.scene').push({update = require('scenes.battle')})");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);

    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_EQ(error.getFile(), "source/scenes/battle.lua");
    EXPECT_EQ(error.getLine(), 2);
    EXPECT_TRUE(error.getMessage().starts_with("attempt to index")) << error.getMessage();

    // The scene function is the last frame, because the protected call that runs it belongs to the engine.
    ASSERT_EQ(error.getFrames().size(), 2U);
    EXPECT_EQ(error.getFrames()[0].getLocation(), "source/scenes/battle.lua:2");
    EXPECT_EQ(error.getFrames()[0].function, "upvalue 'strike'");
    EXPECT_EQ(error.getFrames()[1].getLocation(), "source/scenes/battle.lua:5");
    EXPECT_EQ(error.getFrames()[1].function, "function <source/scenes/battle.lua:4>");
    EXPECT_EQ(error.getFrames()[1].kind, haylen::core::AppError::Frame::Kind::Script);

    EXPECT_EQ(error.getTraceback(), "source/scenes/battle.lua:2  upvalue 'strike'\nsource/scenes/battle.lua:5  function <source/scenes/battle.lua:4>");
    EXPECT_EQ(error.getTraceback().find('\t'), std::string::npos);
    const haylen::core::Json json = error.toJson();
    EXPECT_EQ(json.at("line"), 2);
    EXPECT_EQ(json.at("traceback"), error.getTraceback());
    ASSERT_EQ(json.at("frames").size(), 2U);
    EXPECT_EQ(json.at("frames")[1], (haylen::core::Json{{"source", "source/scenes/battle.lua"}, {"line", 5}, {"function", "function <source/scenes/battle.lua:4>"}, {"kind", "script"}}));
}

TEST(ErrorTest, KeepsTheEndsOfARunawayRecursion) {
    test::LuaFixture fixture;
    fixture.runLua("local function dive(depth) return dive(depth + 1) + 1 end require('haylen.scene').push({update = function() dive(1) end})");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);

    const haylen::core::AppError& error = *fixture.engine().getError();
    EXPECT_NE(error.getMessage().find("stack overflow"), std::string::npos) << error.getMessage();
    EXPECT_LE(error.getFrames().size(), 22U);
    EXPECT_TRUE(std::ranges::any_of(error.getFrames(), [](const haylen::core::AppError::Frame& frame) { return frame.function.ends_with("levels skipped"); }));
}

// Failures of tasks reach the engine with the frames of where they were raised, which Varn lists from the innermost call out.
TEST(ErrorTest, ReadsTheStackOfTasksFromTheirFrames) {
    {
        // The frames name functions like the frames of the protected calls, and the native entry of Varn that runs the task is left out.
        test::LuaFixture fixture;
        fixture.runLua("local function dive(depth) if depth == 0 then error('too deep') end dive(depth - 1) end require('async').spawn(function() dive(2) end)");
        ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
        const std::vector<haylen::core::AppError::Frame>& frames = fixture.engine().getError()->getFrames();
        ASSERT_EQ(frames.size(), 5U);
        EXPECT_EQ(frames[0].getLocation(), "[C]");
        EXPECT_EQ(frames[0].function, "global 'error'");
        EXPECT_EQ(frames[0].kind, haylen::core::AppError::Frame::Kind::Native);
        EXPECT_EQ(frames[1].getLocation(), "test:1");
        EXPECT_EQ(frames[1].function, "upvalue 'dive'");
        EXPECT_EQ(frames[1].kind, haylen::core::AppError::Frame::Kind::Script);
        EXPECT_EQ(frames.back().getLocation(), "test:1");
        EXPECT_EQ(frames.back().function, "function <test:1>");
    }

    {
        // A stack deeper than Varn lists keeps its innermost and its outermost frames around the line the protected calls show for the levels they skip.
        test::LuaFixture fixture;
        fixture.runLua("local function dive(depth) if depth == 0 then error('too deep') end dive(depth - 1) end require('async').spawn(function() dive(200) end)");
        ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
        const std::vector<haylen::core::AppError::Frame>& frames = fixture.engine().getError()->getFrames();
        ASSERT_EQ(frames.size(), 64U);
        EXPECT_EQ(frames.front().function, "global 'error'");
        EXPECT_EQ(frames[31].function, "upvalue 'dive'");
        EXPECT_EQ(frames[32].getLocation(), "...");
        EXPECT_EQ(frames[32].function, "140 levels skipped");
        EXPECT_EQ(frames[32].kind, haylen::core::AppError::Frame::Kind::Native);
        EXPECT_EQ(frames[33].function, "upvalue 'dive'");
        EXPECT_EQ(frames.back().function, "function <test:1>");
    }

    test::LuaFixture fixture;
    fixture.runLua("require('async').spawn(load('error(\"chunk failure\")', '=chunk'))");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getError() != nullptr; }));
    ASSERT_FALSE(fixture.engine().getError()->getFrames().empty());
    EXPECT_EQ(fixture.engine().getError()->getFrames().back().kind, haylen::core::AppError::Frame::Kind::Main);
    EXPECT_EQ(fixture.engine().getError()->getFrames().back().function, "main chunk");
    EXPECT_EQ(fixture.engine().getError()->getFrames().back().getLocation(), "chunk:1");
}

TEST(ErrorReaderTest, FindsTheScriptPositionOfErrors) {
    const haylen::core::AppError nested = ErrorReader::read("The scene could not start: source/main.lua:12: missing sprite");
    EXPECT_EQ(nested.getMessage(), "The scene could not start: source/main.lua:12: missing sprite");
    EXPECT_EQ(nested.getFile(), "source/main.lua");
    EXPECT_EQ(nested.getLine(), 12);

    const haylen::core::AppError plain = ErrorReader::read("The app could not be loaded.");
    EXPECT_EQ(plain.getMessage(), "The app could not be loaded.");
    EXPECT_TRUE(plain.getFile().empty());
    EXPECT_EQ(plain.getLine(), 0);
    EXPECT_TRUE(plain.getTraceback().empty());

    const haylen::core::AppError huge = ErrorReader::read("source/main.lua:99999999999: a line number beyond any int");
    EXPECT_TRUE(huge.getFile().empty());
    EXPECT_EQ(huge.getLine(), 0);

    // A position further in takes the whole chunk name, and a long message without spaces is read in one pass.
    const haylen::core::AppError later = ErrorReader::read("x.lua:1 then deep/scene.lua.lua:3: failed");
    EXPECT_EQ(later.getFile(), "deep/scene.lua.lua");
    EXPECT_EQ(later.getLine(), 3);
    EXPECT_EQ(later.getMessage(), "x.lua:1 then deep/scene.lua.lua:3: failed");
    const haylen::core::AppError blob = ErrorReader::read(std::string(1000000, 'a') + ".lua:5: end");
    EXPECT_EQ(blob.getLine(), 5);
    EXPECT_EQ(blob.getMessage(), "end");

    // A message without a position points at the innermost script frame, skipping native ones.
    const haylen::core::AppError value = ErrorReader::read("(error object is a table value)", {{.source = "[C]", .function = "global 'error'", .kind = haylen::core::AppError::Frame::Kind::Native}, {.source = "source/main.lua", .line = 7, .function = "main chunk", .kind = haylen::core::AppError::Frame::Kind::Main}});
    EXPECT_EQ(value.getFile(), "source/main.lua");
    EXPECT_EQ(value.getLine(), 7);
    EXPECT_EQ(value.getTraceback(), "[C]                global 'error'\nsource/main.lua:7  main chunk");
}

// An error value that is no text and describes itself as no text names its type, like the stand-alone interpreter.
TEST(ErrorTest, NamesTheTypeOfErrorValuesWithoutText) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    fixture.runLua("function raiseTable() error({}) end function raiseBlank() error(setmetatable({}, {__tostring = function() return '' end})) end");

    for (const char* function : {"raiseTable", "raiseBlank"}) {
        lua_getglobal(L, function);

        try {
            Runtime::protectedCall(L, 0, 0);
            ADD_FAILURE() << "The call of \"" << function << "\" should fail.";
        } catch (const haylen::core::AppError& error) {
            EXPECT_STREQ(error.what(), "(error object is a table value)") << function;
        }
    }
}

// The guard turns only the exceptions of C++ into errors, so the error value of a script that a native function called reaches the protected call around it as the same value.
TEST(ErrorTest, PassesTheErrorsOfLuaThroughTheGuardUntouched) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        lua_call(state, 0, 0);
        return 0;
    }>);
    // clang-format on
    lua_setglobal(L, "callNative");
    EXPECT_EQ(fixture.lua("local raised = {} local ok, value = pcall(callNative, function() error(raised) end) return tostring(ok) .. ' ' .. tostring(value == raised)"), "false true");
    EXPECT_EQ(fixture.lua("return select(2, pcall(callNative, function() error('No boat left.', 0) end))"), "No boat left.");
}

// A failure whose message finds no memory in Lua raises the memory error of Lua instead, and the state goes on once memory is back.
TEST(ErrorTest, RaisesTheMemoryErrorOfLuaWhereAFailureFindsNoRoom) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        MemoryRefusal::begin(state);
        throw std::runtime_error("The boat " + std::string(200, 'x') + " sank.");
    }>);
    lua_setglobal(L, "failPlain");
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        MemoryRefusal::begin(state);
        throw CodedError("sunk", "The boat " + std::string(200, 'x') + " sank.");
    }>);
    lua_setglobal(L, "failCoded");
    // clang-format on

    MemoryRefusal memory(L);
    for (const char* function : {"failPlain", "failCoded"}) {
        SCOPED_TRACE(function);
        const int top = lua_gettop(L);
        lua_getglobal(L, function);
        const int status = lua_pcall(L, 0, 0, 0);
        EXPECT_GT(memory.end(), 0U);
        EXPECT_EQ(status, LUA_ERRMEM);
        EXPECT_STREQ(lua_tostring(L, -1), "not enough memory");
        lua_settop(L, top);
        EXPECT_EQ(fixture.lua("local made = {} for index = 1, 1000 do made[index] = 'boat ' .. index end collectgarbage() return made[1000]"), "boat 1000");
    }
}

// The to-be-closed variables of a failed hook receive the error that the engine reports, which reads as its message.
TEST(ErrorTest, HandsTheErrorToTheClosingVariablesOfAFailedHook) {
    test::LuaFixture fixture;
    fixture.runLua("require('haylen.scene').push({update = function() local guard <close> = setmetatable({}, {__close = function(_, err) closedWith = tostring(err) end}) error('the update broke') end})");
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return closedWith"), "test:1: the update broke");
}

TEST(EnvironmentTest, RejectsStatesWithoutAnEngine) {
    lua_State* L = luaL_newstate();
    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        static_cast<void>(Runtime::getEngine(state));
        return 0;
    }>);
    // clang-format on
    ASSERT_NE(lua_pcall(L, 0, 0, 0), LUA_OK);
    EXPECT_NE(std::string(lua_tostring(L, -1)).find("not bound to a Haylen engine"), std::string::npos);
    lua_close(L);
}

TEST(CodedErrorTest, RaisesTheOneShapeOfFailures) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State*) -> int {
        throw CodedError("empty", "The wallet holds no coins.", {{"coins", 0}});
    }>);
    // clang-format on
    lua_setglobal(L, "spend");

    EXPECT_EQ(fixture.lua("local _, failure = pcall(spend) return failure.code .. ' ' .. failure.message .. ' ' .. failure.data.coins .. ' ' .. tostring(failure)"), "empty The wallet holds no coins. 0 The wallet holds no coins.");
    EXPECT_EQ(fixture.lua("spend()"), "error: The wallet holds no coins.");
}

// A vector is the garbage that a script of 3D makes most of, so it keeps no slot for other values, which would cost memory and a visit of the collector.
TEST(UserdataTest, MakesPlainValuesWithoutASlotForOthers) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    Userdata::emplace<haylen::math::Vec3>(L, 1.0F, 2.0F, 3.0F);
    EXPECT_EQ(lua_getiuservalue(L, -1, 1), LUA_TNONE);
    lua_pop(L, 1);
    lua_pushboolean(L, 1);
    EXPECT_THROW(Userdata::setField(L, -2, "owner", -1), std::logic_error);
    lua_settop(L, 0);
}

TEST(ReferenceLifetimeTest, KeepsValuesAliveAndReleasesThem) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();

    EXPECT_FALSE(Reference().isValid());
    lua_pushstring(L, "kept");
    Reference reference(L, -1);
    lua_pop(L, 1);
    EXPECT_TRUE(reference.isValid());
    reference.push(L);
    EXPECT_STREQ(lua_tostring(L, -1), "kept");
    lua_pop(L, 1);

    Reference moved(std::move(reference));
    EXPECT_EQ(moved.getState(), L);

    lua_State* thread = lua_newthread(L);
    lua_pushstring(thread, "from a thread");
    const Reference threaded(thread, -1);
    EXPECT_EQ(threaded.getState(), L);
    EXPECT_EQ(Runtime::getMainThread(thread), L);
    lua_settop(L, 0);
    Reference assigned;
    assigned = std::move(moved);
    assigned.push(L);
    EXPECT_STREQ(lua_tostring(L, -1), "kept");
    lua_pop(L, 1);
    EXPECT_TRUE(assigned.isValid());
    assigned.reset();
    assigned.reset();
    EXPECT_FALSE(assigned.isValid());
}

TEST(JsonConverterTest, ConvertsBetweenTablesAndJson) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();

    const haylen::core::Json document = haylen::core::Json::parse(R"({"name": "island", "days": 3, "ratio": 0.5, "alive": true, "tags": ["a", "b"], "empty": [], "nested": {"deep": {"value": null}}})");
    JsonConverter::push(L, document);
    lua_setglobal(L, "document");
    EXPECT_EQ(fixture.lua("return document.name .. document.days .. document.ratio .. tostring(document.alive)"), "island30.5true");
    EXPECT_EQ(fixture.lua("return #document.tags .. document.tags[2]"), "2b");
    EXPECT_EQ(fixture.lua("return document.nested.deep.value"), "nil");

    // Unsigned integers beyond the Lua integers stay positive, and keys keep every byte.
    JsonConverter::push(L, haylen::core::Json::parse(R"({"huge": 18446744073709551615, "a\u0000b": 1})"));
    lua_setglobal(L, "wide");
    EXPECT_EQ(fixture.lua("return tostring(wide.huge > 0) .. ' ' .. tostring(wide['a\\0b']) .. ' ' .. tostring(wide.a)"), "true 1 nil");

    fixture.runLua("roundTrip ={list = {1, 2, 3}, map = {x = 1.5}, flag = false, text = 'hi', integer = 7, float = 2.0}");
    lua_getglobal(L, "roundTrip");
    const haylen::core::Json converted = JsonConverter::read(L, -1);
    lua_pop(L, 1);
    EXPECT_EQ(converted.at("list"), haylen::core::Json::parse("[1, 2, 3]"));
    EXPECT_EQ(converted.at("map").at("x"), 1.5);
    EXPECT_EQ(converted.at("flag"), false);
    EXPECT_EQ(converted.at("text"), "hi");
    EXPECT_TRUE(converted.at("integer").is_number_integer());
    EXPECT_TRUE(converted.at("float").is_number_float());

    fixture.runLua("emptyTable = {}");
    lua_getglobal(L, "emptyTable");
    EXPECT_TRUE(JsonConverter::read(L, -1).is_object());
    lua_pop(L, 1);

    // Arrays keep the marker of Varn's `json` module, so an empty one encodes and converts back as an array, and the markers of `json.array` and `json.object` decide the kind of a table.
    EXPECT_EQ(fixture.lua("return require('json').encode(document.empty) .. require('json').encode(document.tags)"), R"([]["a","b"])");
    lua_getglobal(L, "document");
    EXPECT_EQ(JsonConverter::read(L, -1).at("empty"), haylen::core::Json::array());
    lua_pop(L, 1);
    fixture.runLua("marked = {list = require('json').array(), map = require('json').object({1, 2})}");
    lua_getglobal(L, "marked");
    EXPECT_EQ(JsonConverter::read(L, -1), haylen::core::Json::parse(R"({"list": [], "map": {"1": 1, "2": 2}})"));
    lua_pop(L, 1);

    fixture.runLua("sparse = {[1] = 'a', [3] = 'c'}");
    lua_getglobal(L, "sparse");
    EXPECT_TRUE(JsonConverter::read(L, -1).is_object());
    lua_pop(L, 1);

    // The length of this table is 4 and it holds 4 keys, one of them past its length.
    fixture.runLua("holed = {'a', 'b', nil, 'd'} holed[7] = 'g'");
    lua_getglobal(L, "holed");
    EXPECT_EQ(JsonConverter::read(L, -1), haylen::core::Json::parse(R"({"1": "a", "2": "b", "4": "d", "7": "g"})"));
    EXPECT_THROW(static_cast<void>(VariantConverter::read(L, -1)), std::runtime_error);
    lua_pop(L, 1);

    fixture.runLua("mixed = {1, 2, name = 'three'}");
    lua_getglobal(L, "mixed");
    EXPECT_EQ(JsonConverter::read(L, -1), haylen::core::Json::parse(R"({"1": 1, "2": 2, "name": "three"})"));
    lua_pop(L, 1);

    fixture.runLua("counted = setmetatable({}, {__len = function() error('never called') end})");
    lua_getglobal(L, "counted");
    EXPECT_TRUE(JsonConverter::read(L, -1).is_object());
    lua_settop(L, 0);

    for (const char* invalid : {"return (function() local cyclic = {} cyclic.self = cyclic return cyclic end)()", "return {callback = print}", "return {[true] = 1}"}) {
        ASSERT_EQ(luaL_dostring(L, invalid), LUA_OK);
        EXPECT_THROW(static_cast<void>(JsonConverter::read(L, -1)), std::invalid_argument) << invalid;
        lua_settop(L, 0);
    }

    JsonConverter::push(L, haylen::core::Json::binary({1, 2}));
    std::size_t length = 0;
    const char* text = lua_tolstring(L, -1, &length);
    EXPECT_EQ(std::string_view(text, length), std::string_view("\x01\x02", 2));
    lua_settop(L, 0);

    const auto nested = [](int levels) { return haylen::core::Json::parse(std::string(static_cast<std::size_t>(levels), '[') + std::string(static_cast<std::size_t>(levels), ']')); };
    JsonConverter::push(L, nested(100));
    lua_settop(L, 0);
    EXPECT_THROW(JsonConverter::push(L, nested(100000)), std::invalid_argument);
    lua_settop(L, 0);
}

TEST(BindingTest, ChecksBoundTypesAndMembers) {
    test::LuaFixture fixture;
    fixture.runLua("math2 = require('haylen.math') point = math2.vec2(1, 2)");

    EXPECT_EQ(fixture.lua("point.x = 5 return point.x"), "5.0");
    EXPECT_NE(fixture.lua("return point.missing").find("Vec2\" has no member \"missing\""), std::string::npos);
    EXPECT_NE(fixture.lua("point.length = 1").find("Vec2\" has no writable property \"length\""), std::string::npos);
    EXPECT_NE(fixture.lua("point.x = 'text'").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("return point.length(42)").find("error: "), std::string::npos);
    EXPECT_EQ(fixture.lua("return point:length() > 0"), "true");
}

// A reader takes the keys of its own list in one pass, leaves the keys of the other readers of the table alone and rejects any other key.
TEST(TableTest, ReadsTheKeysAnOptionTableHoldsInOnePass) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    constexpr lua_CFunction read = [](lua_State* state) -> int {
        static constexpr std::array<std::string_view, 3> kOwn{"speed", "name", "visible"};
        static constexpr std::array<std::string_view, 1> kOther{"layer"};
        float speed = 1.0F;
        std::string name = "none";
        bool visible = true;
        Table::readFields(state, 1, kOwn, {kOther}, [state, &speed, &name, &visible](std::string_view key) {
            if (key == "speed") {
                Table::readValue(state, key, speed);
            } else if (key == "name") {
                Table::readValue(state, key, name);
            } else if (key == "visible") {
                Table::readValue(state, key, visible);
            }
        });
        lua_pushfstring(state, "%f %s %s", static_cast<double>(speed), name.c_str(), visible ? "true" : "false");
        return 1;
    };
    // clang-format on
    lua_register(L, "readOptions", &Binding::native<read>);

    EXPECT_EQ(fixture.lua("return readOptions({speed = 2.5, visible = false, layer = 3})"), "2.5 none false");
    EXPECT_EQ(fixture.lua("return readOptions({name = 'fast', speed = '4'})"), "4.0 fast true");
    EXPECT_NE(fixture.lua("return readOptions({sped = 2})").find("Unknown option \"sped\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return readOptions({2})").find("Option tables only accept string keys."), std::string::npos);
    EXPECT_NE(fixture.lua("return readOptions({speed = 'fast'})").find("The option \"speed\" of \"readOptions\" is invalid: number expected, got string."), std::string::npos);
}

// A reader that checks the keys first rejects every key it does not name, and an option whose converter throws names the option with the reason.
TEST(OptionsTest, ChecksTheKeysAndValuesOfAnOptionTable) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    constexpr lua_CFunction read = [](lua_State* state) -> int {
        static constexpr std::array<std::string_view, 2> kFields{"name", "data"};
        const Options fields(state, 1, {kFields});
        std::string name = "none";
        haylen::core::Json data;
        fields.read("name", name);
        fields.read("data", data);
        lua_pushfstring(state, "%s %s", name.c_str(), data.dump().c_str());
        return 1;
    };
    // clang-format on
    lua_register(L, "checkOptions", &Binding::native<read>);

    EXPECT_EQ(fixture.lua("return checkOptions({data = {1, 2}})"), "none [1,2]");
    EXPECT_NE(fixture.lua("return checkOptions({names = 'x'})").find("Unknown option \"names\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return checkOptions({'x'})").find("Option tables only accept string keys."), std::string::npos);
    EXPECT_NE(fixture.lua("return checkOptions({data = {callback = print}})").find("The option \"data\" of \"checkOptions\" is invalid: A function cannot be converted to JSON."), std::string::npos);
}

// Options that are missing or no table are an argument error, and those inside another table name the function, since their place on the stack tells a person nothing.
TEST(OptionsTest, RefusesAValueThatIsNoTable) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    constexpr lua_CFunction read = [](lua_State* state) -> int {
        static constexpr std::array<std::string_view, 1> kFields{"scale"};
        const Options outer(state, 1, {kFields});
        lua_getfield(state, 1, "scale");
        const Options inner(state, -1, {kFields});
        return 0;
    };
    // clang-format on
    lua_register(L, "nestOptions", &Binding::native<read>);

    EXPECT_NE(fixture.lua("return nestOptions()").find("bad argument #1 to 'nestOptions' (table expected, got no value)"), std::string::npos);
    EXPECT_NE(fixture.lua("return nestOptions({scale = 2})").find("A value of \"nestOptions\" is invalid: table expected, got number."), std::string::npos);
}

TEST(BindingTest, NamesTheMemberThatAWrongNameMeant) {
    test::LuaFixture fixture;
    fixture.runLua("m = require('haylen.math') ui = require('haylen.ui') nodes2d = require('haylen.nodes2d') tree = nodes2d.tree(require('haylen.nodes').newWorld())");

    EXPECT_NE(fixture.lua("return m.vec2(1, 2):getLenght()").find("The type \"haylen.Vec2\" has no member \"getLenght\". Did you mean \"length\"?"), std::string::npos);
    EXPECT_NE(fixture.lua("tree:add({}).positon = m.vec2(1, 2)").find("has no writable property \"positon\". Did you mean \"position\"?"), std::string::npos);
    EXPECT_NE(fixture.lua("return m.vector2(1, 2)").find("The module \"haylen.math\" has no member \"vector2\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return nodes2d.trees").find("The module \"haylen.nodes2d\" has no member \"trees\". Did you mean \"tree\"?"), std::string::npos);
    EXPECT_NE(fixture.lua("return ui.buton({})").find("The module \"haylen.ui\" has no member \"buton\". Did you mean \"button\"?"), std::string::npos);
    EXPECT_NE(fixture.lua("tree:add({rotaton = 1})").find("Unknown option \"rotaton\". Did you mean \"rotation\"?"), std::string::npos);
}

TEST(BindingTest, RefusesAModuleNameThatIsTaken) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    constexpr lua_CFunction open = [](lua_State* state) -> int {
        lua_pushliteral(state, "fresh");
        return 1;
    };
    // clang-format on

    Binding::preload(L, "app.fresh", open);
    EXPECT_EQ(fixture.lua("return require('app.fresh')"), "fresh");

    for (const char* taken : {"app.fresh", "haylen.graphics", "json"}) {
        try {
            Binding::preload(L, taken, open);
            ADD_FAILURE() << "The module \"" << taken << "\" should be refused.";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), "The Lua module \"" + std::string(taken) + "\" cannot be added, because a built-in module, such as \"json\", or another module of the engine already has its name. Give the module another name.");
        }
    }

    EXPECT_EQ(fixture.lua("return type(require('json').encode)"), "function");
}

// A name that a type has already stops the module that binds the type, since the second member would hide the first without a word.
TEST(ClassBuilderTest, RefusesANameThatTheTypeHasAlready) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const int top = lua_gettop(L);
    const lua_CFunction nothing = [](lua_State*) { return 0; };
    // clang-format off
    const auto expectRefusal = [&](const std::function<void()>& bind, std::string_view message) {
        try {
            bind();
            ADD_FAILURE() << "A repeated name should stop the binding.";
        } catch (const std::logic_error& error) {
            EXPECT_EQ(std::string_view(error.what()), message);
        }

        EXPECT_EQ(lua_gettop(L), top);
    };
    // clang-format on
    expectRefusal([&] { ClassBuilder<Probe>(L).function("play", nothing).function("stop", nothing).function("play", nothing).install(); }, "The type \"haylen.test.Probe\" has two members with the name \"play\". Give each member a name of its own.");
    expectRefusal([&] { ClassBuilder<Probe>(L).field<&Probe::speed>("speed").function("speed", nothing).install(); }, "The type \"haylen.test.Probe\" has two members with the name \"speed\". Give each member a name of its own.");

    ProbeLua::install(L);
    ClassExtension<Probe>(L).function("play", nothing);
    expectRefusal([&] { ClassExtension<Probe>(L).function("play", nothing); }, "The type \"haylen.test.Probe\" already has a member \"play\". Give the method that you add another name.");
    expectRefusal([&] { ClassExtension<Probe>(L).function("speed", nothing); }, "The type \"haylen.test.Probe\" already has a member \"speed\". Give the method that you add another name.");
}

// Fields, nested fields and accessors of numbers, `Vec2` and `Color` values are native properties, which tweens animate in C++ and which reach nothing once the object is released.
TEST(ClassBuilderTest, RecordsTheNativePropertiesThatTweensAnimate) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    ProbeLua::install(L);
    const auto probe = std::make_shared<Probe>();
    Stack::push(L, probe);
    lua_setglobal(L, "probe");

    EXPECT_EQ(fixture.lua("probe.speed = 2 probe.depth = 3 probe.layer = 4 probe.scale = 5 probe[2] = 6 return probe.speed + probe.depth + probe.layer + probe.scale + probe[2] + probeSpeed(probe)"), "22.0");
    EXPECT_EQ(probe->order.layer, 4);
    EXPECT_EQ(probe->values[1], 6.0F);
    EXPECT_NE(fixture.lua("probe.missing = 1").find("The type \"haylen.test.Probe\" has no writable property \"missing\"."), std::string::npos);
    EXPECT_NE(fixture.lua("probe[3] = 1").find("index out of range"), std::string::npos);

    fixture.runLua("require('haylen.tween').to(probe, 0.25, {speed = 8, depth = 10, scale = 2})");
    fixture.frames(30);
    EXPECT_FLOAT_EQ(probe->speed, 8.0F);
    EXPECT_FLOAT_EQ(probe->order.depth, 10.0F);
    EXPECT_FLOAT_EQ(probe->scale, 2.0F);

    lua_getglobal(L, "probe");
    const int userdata = lua_gettop(L);
    void* storage = lua_touserdata(L, userdata);
    const NativeProperty* speed = NativeProperty::find(L, userdata, "speed");
    const NativeProperty* position = NativeProperty::find(L, userdata, "position");
    const NativeProperty* tint = NativeProperty::find(L, userdata, "tint");
    const NativeProperty* depth = NativeProperty::find(L, userdata, "depth");
    const NativeProperty* scale = NativeProperty::find(L, userdata, "scale");
    ASSERT_TRUE(speed != nullptr && position != nullptr && tint != nullptr && depth != nullptr && scale != nullptr);
    EXPECT_EQ(position->kind, NativeProperty::Kind::Vector);
    EXPECT_EQ(tint->kind, NativeProperty::Kind::Color);
    EXPECT_EQ(depth->kind, NativeProperty::Kind::Number);
    EXPECT_EQ(NativeProperty::find(L, userdata, "visible"), nullptr);
    EXPECT_EQ(NativeProperty::find(L, userdata, "layer"), nullptr);

    NativeProperty::Values values{0.25F, 0.5F, 0.75F, 1.0F};
    ASSERT_TRUE(tint->write(storage, values));
    EXPECT_EQ(probe->tint, (haylen::math::Color{0.25F, 0.5F, 0.75F, 1.0F}));
    ASSERT_TRUE(position->write(storage, values));
    EXPECT_EQ(probe->position, (haylen::math::Vec2{0.25F, 0.5F}));

    // The userdata of a released object stays, and its properties no longer reach the object.
    static_cast<std::shared_ptr<Probe>*>(storage)->reset();

    for (const NativeProperty* property : {speed, depth, scale}) {
        EXPECT_FALSE(property->read(storage, values));
        EXPECT_FALSE(property->write(storage, values));
    }

    lua_pop(L, 1);
    EXPECT_NE(fixture.lua("return probeSpeed(probe)").find("This \"haylen.test.Probe\" was already released."), std::string::npos);

    // Values that are no userdata, and userdata of a type without native properties, have none.
    lua_newtable(L);
    EXPECT_EQ(NativeProperty::find(L, -1, "speed"), nullptr);
    lua_newuserdatauv(L, 0, 0);
    lua_newtable(L);
    lua_setmetatable(L, -2);
    EXPECT_EQ(NativeProperty::find(L, -1, "speed"), nullptr);
    lua_pop(L, 2);
}

// A finite number past the floats of the engine is an error wherever Lua hands it over, as an argument, an optional argument, an option or a field of a table, since converting it is undefined, while infinities convert as they are.
TEST(ConverterTest, RefusesNumbersPastTheRangeOfFloats) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    constexpr lua_CFunction readOption = [](lua_State* state) -> int {
        static constexpr std::array<std::string_view, 1> kFields{"size"};
        const Options fields(state, 1, {kFields});
        float size = 0.0F;
        fields.read("size", size);
        lua_pushnumber(state, size);
        return 1;
    };
    constexpr lua_CFunction readPoint = [](lua_State* state) -> int {
        Stack::push(state, Stack::read<haylen::math::Vec2>(state, 1).x);
        return 1;
    };
    // clang-format on
    lua_register(L, "readOption", &Binding::native<readOption>);
    lua_register(L, "readPoint", &Binding::native<readPoint>);

    EXPECT_NE(fixture.lua("return require('haylen.math').vec2(1e39, 0)").find("(number out of range)"), std::string::npos);
    EXPECT_NE(fixture.lua("return require('haylen.math').vec2(1, 2) * -1e39").find("(number out of range)"), std::string::npos);
    EXPECT_EQ(fixture.lua("return require('haylen.math').vec2(math.huge, 0).x == math.huge"), "true");
    EXPECT_NE(fixture.lua("return readOption({size = -1e39})").find("The option \"size\" of \"readOption\" is invalid: number out of range."), std::string::npos);
    EXPECT_EQ(fixture.lua("return readOption({size = 3e38}) > 2.9e38"), "true");
    EXPECT_NE(fixture.lua("return readPoint({x = 1e39, y = 0})").find("The number 1e+39 lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds."), std::string::npos);
    EXPECT_EQ(fixture.lua("return readPoint({x = -math.huge, y = 0}) == -math.huge"), "true");
}

// A list read into storage that the caller keeps, directly or as an option, fills it again without allocating once it has grown.
TEST(ConverterTest, ReadsListsIntoTheStorageTheCallerKeeps) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    ASSERT_EQ(luaL_dostring(L, "return {1, 2, 3}"), LUA_OK);
    std::vector<float> values{9.0F};
    Stack::readInto(L, -1, values);
    EXPECT_EQ(values, (std::vector<float>{1.0F, 2.0F, 3.0F}));

    const float* storage = values.data();
    const test::AllocationTracker tracker;
    Stack::readInto(L, -1, values);
    Table::readValue(L, "values", values);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(values.data(), storage);
    EXPECT_EQ(values.size(), 3U);
    lua_pop(L, 1);
}

// A binding tells which converter reads an argument, the way `intersects` tells a circle from a rectangle.
TEST(ConverterTest, TellsWhichValuesEachConverterReads) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    const int flag = lua_gettop(L) + 1;
    const int hex = flag + 1;
    const int number = flag + 2;
    const int table = flag + 3;
    const int rect = flag + 4;
    const int json = flag + 5;
    const int none = flag + 6;
    lua_pushboolean(L, 1);
    lua_pushliteral(L, "#FF8000");
    lua_pushnumber(L, 2.5);
    lua_newtable(L);
    Stack::push(L, haylen::math::Rect2D{1.0F, 2.0F, 3.0F, 4.0F});
    Stack::push(L, haylen::core::Json{{"days", 3}});

    EXPECT_TRUE(Stack::is<bool>(L, flag));
    EXPECT_FALSE(Stack::is<bool>(L, number));
    EXPECT_TRUE(Stack::is<std::string>(L, hex));
    EXPECT_FALSE(Stack::is<std::string>(L, number));
    EXPECT_TRUE(Stack::is<std::string_view>(L, hex));
    EXPECT_FALSE(Stack::is<std::string_view>(L, table));
    EXPECT_TRUE(Stack::is<haylen::math::Rect2D>(L, rect));
    EXPECT_TRUE(Stack::is<haylen::math::Rect2D>(L, table));
    EXPECT_FALSE(Stack::is<haylen::math::Rect2D>(L, hex));
    EXPECT_TRUE(Stack::is<haylen::math::Color>(L, hex));
    EXPECT_TRUE(Stack::is<haylen::math::Color>(L, table));
    EXPECT_FALSE(Stack::is<haylen::math::Color>(L, rect));
    EXPECT_TRUE(Stack::is<haylen::core::Json>(L, number));
    EXPECT_FALSE(Stack::is<haylen::core::Json>(L, none));
    EXPECT_TRUE(Stack::is<std::optional<bool>>(L, none));
    EXPECT_FALSE(Stack::is<std::optional<bool>>(L, hex));
    EXPECT_EQ(Stack::read<haylen::core::Json>(L, json), (haylen::core::Json{{"days", 3}}));
    lua_settop(L, flag - 1);
}

TEST(WeakReferenceTest, RefersOnlyToTablesAndUserdata) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    lua_newtable(L);
    const WeakReference table(L, -1);
    ASSERT_TRUE(table.push(L));
    EXPECT_TRUE(lua_rawequal(L, -1, -2));
    lua_pop(L, 2);

    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        lua_pushinteger(state, 7);
        const WeakReference number(state, -1);
        return 0;
    }>);
    // clang-format on
    ASSERT_NE(lua_pcall(L, 0, 0, 0), LUA_OK);
    EXPECT_STREQ(lua_tostring(L, -1), "Only a table or a userdata can be referenced weakly, not number.");
    lua_pop(L, 1);
}

TEST(OwnersTest, AReleaseEndsTheLifetimeOfTheOwnerAndACollectionEndsTheNextOne) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    lua_newtable(L);
    const haylen::core::Lifetime released = Owners::getLifetime(L, -1);
    Owners::release(L, -1);
    EXPECT_TRUE(released.isEnded());

    // What registers after the release belongs to a new lifetime, which ends when the owner is collected.
    const haylen::core::Lifetime collected = Owners::getLifetime(L, -1);
    EXPECT_FALSE(collected.isEnded());
    lua_pop(L, 1);
    lua_gc(L, LUA_GCCOLLECT, 0);
    EXPECT_TRUE(collected.isEnded());
}

// The collector calls a finalizer for each dead value of a type that has one, so a vector, which a frame makes by the thousand and which holds nothing to free, has none, while a type that shares its object frees it.
TEST(FinalizerTest, OnlyTypesWithSomethingToFreeHaveOne) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    const auto hasFinalizer = [L] {
        const bool found = luaL_getmetafield(L, -1, "__gc") != LUA_TNIL;
        lua_pop(L, found ? 2 : 1);
        return found;
    };
    // clang-format on
    for (const char* value : {"require('haylen.math').vec3(1, 2, 3)", "require('haylen.math').quat(0, 0, 0, 1)", "require('haylen.math').color('#FFFF0000')"}) {
        ASSERT_EQ(luaL_dostring(L, std::format("return {}", value).c_str()), LUA_OK) << value;
        EXPECT_FALSE(hasFinalizer()) << value;
    }

    ASSERT_EQ(luaL_dostring(L, "return require('haylen.signal').newSignal()"), LUA_OK);
    EXPECT_TRUE(hasFinalizer());
}

// A table of plain data becomes a list or a map and comes back as the same table, so values that Lua, C++ and plugins share hold what scripts pass.
TEST(VariantConverterTest, MovesListsAndMapsBetweenLuaAndValues) {
    test::LuaFixture fixture;
    lua_State* L = fixture.lua();
    // clang-format off
    lua_pushcfunction(L, &Binding::native<+[](lua_State* state) -> int {
        const haylen::core::Variant value = VariantConverter::read(state, 1);
        VariantConverter::push(state, value);
        lua::Stack::push(state, haylen::core::EnumNames<haylen::core::Variant::Kind>::name(value.getKind()));
        return 2;
    }>);
    // clang-format on
    lua_setglobal(L, "carry");

    EXPECT_EQ(fixture.lua("local value, kind = carry({3, 'gold', {true}}) return kind .. ' ' .. #value .. ' ' .. value[2] .. ' ' .. tostring(value[3][1])"), "list 3 gold true");
    EXPECT_EQ(fixture.lua("local value, kind = carry({level = 3, tags = {'fast'}}) return kind .. ' ' .. value.level .. ' ' .. value.tags[1]"), "map 3 fast");
    EXPECT_EQ(fixture.lua("local _, kind = carry({}) return kind"), "list");
    EXPECT_EQ(fixture.lua("local value, kind = carry(require('haylen.math').vec2(1, 2)) return kind .. ' ' .. value.y"), "vec2 2.0");

    EXPECT_NE(fixture.lua("carry({1, 2, name = 'mixed'})").find("A table that a value holds is a list with the keys 1 to its length or a map with string keys, not a mix of both."), std::string::npos);
    EXPECT_NE(fixture.lua("carry({action = print})").find("not a function"), std::string::npos);
    EXPECT_NE(fixture.lua("local loop = {} loop.self = loop carry(loop)").find("A value holds tables at most 64 levels deep"), std::string::npos);
}

} // namespace haylen::lua
