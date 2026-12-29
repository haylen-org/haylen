#include <gtest/gtest.h>
#include <lua.hpp>

#include <cctype>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <ranges>
#include <set>
#include <string>
#include <string_view>

#include "haylen/lua/Stack.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua {

// Compares the modules of `haylen` and the types they bind with the reference of the Lua API in `docs/lua-api`, so every name that Lua offers is written in camelCase and documented.
class ReferenceTest : public ::testing::Test {
  protected:
    void SetUp() override;

    // The text of the page of a module, such as `docs/lua-api/hot-reload.md` for `haylen.hotReload`.
    [[nodiscard]] static std::string readPage(std::string_view module);

    // The text of every page of the reference.
    [[nodiscard]] static std::string readReference();

    [[nodiscard]] static std::string readFile(const std::filesystem::path& path);

    // The names that the text holds as the reference writes a member: after a dot, after a colon or in backticks.
    [[nodiscard]] static std::set<std::string> readMembers(std::string_view text);

    // The functions and methods that the headings of a page name with their arguments, such as `graphics2d.beginWorld` and `world:addBody`, without the names of the listeners of events, which stand alone.
    [[nodiscard]] static std::set<std::string> readCalls(std::string_view page);

    [[nodiscard]] static bool isCamelCase(std::string_view name);

    // Adds the names of every method that a type bound by `ClassBuilder` has.
    static void collectMethods(lua_State* L, std::set<std::string>& methods);

    // Adds the string keys of the table at the index that do not start with two underscores, the metamethods.
    static void collectNames(lua_State* L, int index, std::set<std::string>& names);

    // Adds the writable properties of the metatable at the top of the stack that are named after an event, such as `onChange`, as `<type>.<property>`.
    static void collectListenerProperties(lua_State* L, std::string_view type, std::set<std::string>& found);

    test::LuaFixture fixture;
};

void ReferenceTest::SetUp() {
    // clang-format off
    const std::string required = fixture.lua(R"(
        modules = {}
        for name in pairs(package.preload) do
            if name == 'haylen' or name:match('^haylen%.') then modules[#modules + 1] = name end
        end
        table.sort(modules)
        for _, name in ipairs(modules) do require(name) end
        return #modules
    )");
    // clang-format on
    ASSERT_EQ(required.find("error: "), std::string::npos) << required;
}

std::string ReferenceTest::readPage(std::string_view module) {
    const std::filesystem::path folder = test::TestPaths::getDocs() / "lua-api";
    if (module == "haylen") {
        return readFile(folder / "haylen.md");
    }

    std::string page;
    for (const char letter : module.substr(std::string_view("haylen.").size())) {
        if (std::isupper(static_cast<unsigned char>(letter)) != 0) {
            page += '-';
        }

        page += static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    }

    return readFile(folder / (page + ".md"));
}

std::string ReferenceTest::readReference() {
    std::string text;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(test::TestPaths::getDocs() / "lua-api")) {
        if (entry.path().extension() == ".md") {
            text += readFile(entry.path());
        }
    }

    return text;
}

std::string ReferenceTest::readFile(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        ADD_FAILURE() << std::format("The page \"{}\" of the reference does not exist.", path.generic_string());
        return {};
    }

    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

std::set<std::string> ReferenceTest::readMembers(std::string_view text) {
    std::set<std::string> names;
    std::size_t at = 0;
    while ((at = text.find_first_of(".:`", at)) != std::string_view::npos) {
        const std::size_t start = ++at;
        while (at < text.size() && (std::isalnum(static_cast<unsigned char>(text[at])) != 0 || text[at] == '_')) {
            ++at;
        }

        if (at > start) {
            names.emplace(text.substr(start, at - start));
        }
    }

    return names;
}

std::set<std::string> ReferenceTest::readCalls(std::string_view page) {
    std::set<std::string> calls;
    bool code = false;
    for (const auto line : std::views::split(page, '\n')) {
        const std::string_view text(line.begin(), line.end());
        code = text.starts_with("```") != code;
        if (code || !text.starts_with("##")) {
            continue;
        }

        for (std::size_t open = text.find('('); open != std::string_view::npos; open = text.find('(', open + 1)) {
            const std::size_t before = text.substr(0, open).find_last_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.:");
            const std::string_view name = text.substr(before + 1, open - before - 1);
            if (name.find_first_of(".:") != std::string_view::npos) {
                calls.emplace(name);
            }
        }
    }

    return calls;
}

bool ReferenceTest::isCamelCase(std::string_view name) {
    if (name.empty() || std::islower(static_cast<unsigned char>(name.front())) == 0) {
        return false;
    }

    for (const char letter : name) {
        if (std::isalnum(static_cast<unsigned char>(letter)) == 0) {
            return false;
        }
    }

    return true;
}

void ReferenceTest::collectNames(lua_State* L, int index, std::set<std::string>& names) {
    const int table = lua_absindex(L, index);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) == LUA_TSTRING) {
            const std::string_view name = Stack::read<std::string_view>(L, -2);
            if (!name.starts_with("__")) {
                names.emplace(name);
            }
        }

        lua_pop(L, 1);
    }
}

void ReferenceTest::collectMethods(lua_State* L, std::set<std::string>& methods) {
    lua_pushnil(L);
    while (lua_next(L, LUA_REGISTRYINDEX) != 0) {
        const int metatable = lua_gettop(L);
        const bool named = lua_type(L, -2) == LUA_TSTRING && Stack::read<std::string_view>(L, -2).starts_with("haylen.");
        if (named && lua_istable(L, metatable)) {
            lua_pushstring(L, "__index");
            if (lua_rawget(L, metatable) == LUA_TFUNCTION && lua_getupvalue(L, -1, 1) != nullptr && lua_istable(L, -1)) {
                collectNames(L, -1, methods);
            }
        }

        lua_settop(L, metatable - 1);
    }
}

void ReferenceTest::collectListenerProperties(lua_State* L, std::string_view type, std::set<std::string>& found) {
    lua_pushstring(L, "__writable");
    if (lua_rawget(L, -2) != LUA_TTABLE) {
        lua_pop(L, 1);
        return;
    }

    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        const std::string_view name = lua_type(L, -2) == LUA_TSTRING ? Stack::read<std::string_view>(L, -2) : std::string_view{};
        if (name.size() > 2 && name.starts_with("on") && std::isupper(static_cast<unsigned char>(name[2])) != 0) {
            found.insert(std::format("{}.{}", type, name));
        }

        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

TEST_F(ReferenceTest, NamesEveryFieldOfAModuleOnItsPageInCamelCase) {
    lua_State* L = fixture.lua();
    lua_getglobal(L, "modules");
    const int modules = lua_gettop(L);
    ASSERT_TRUE(lua_istable(L, modules));

    std::set<std::string> undocumented;
    std::set<std::string> misnamed;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, modules));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, modules, index);
        const std::string module = Stack::read<std::string>(L, -1);
        lua_pop(L, 1);

        lua_getglobal(L, "require");
        lua_pushstring(L, module.c_str());
        lua_call(L, 1, 1);
        if (!lua_istable(L, -1)) {
            lua_pop(L, 1);
            continue;
        }

        std::set<std::string> names;
        collectNames(L, -1, names);
        lua_pop(L, 1);

        const std::set<std::string> page = readMembers(readPage(module));
        for (const std::string& name : names) {
            const bool isType = std::isupper(static_cast<unsigned char>(name.front())) != 0;
            if (!isType && !isCamelCase(name)) {
                misnamed.insert(std::format("{}.{}", module, name));
            }

            if (!page.contains(name)) {
                undocumented.insert(std::format("{}.{}", module, name));
            }
        }
    }

    EXPECT_TRUE(misnamed.empty()) << "These fields of modules are not in camelCase: " << testing::PrintToString(misnamed);
    EXPECT_TRUE(undocumented.empty()) << "The pages of these modules in \"docs/lua-api\" leave out these fields: " << testing::PrintToString(undocumented);
}

// A page alone never keeps a name alive that Lua lost, so the recorded list of the public API, which reads the pages, holds only what an app can call.
TEST_F(ReferenceTest, NamesOnlyFunctionsAndMethodsThatLuaHas) {
    lua_State* L = fixture.lua();
    std::set<std::string> methods;
    collectMethods(L, methods);
    ASSERT_FALSE(methods.empty());

    lua_getglobal(L, "modules");
    const int modules = lua_gettop(L);
    ASSERT_TRUE(lua_istable(L, modules));

    std::set<std::string> missing;
    std::size_t checked = 0;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, modules));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, modules, index);
        const std::string module = Stack::read<std::string>(L, -1);
        lua_settop(L, modules);

        for (const std::string& call : readCalls(readPage(module))) {
            ++checked;
            if (const std::size_t colon = call.find(':'); colon != std::string::npos) {
                if (!methods.contains(call.substr(colon + 1))) {
                    missing.insert(std::format("{}: {}", module, call));
                }

                continue;
            }

            // The first word of a call is the name that the page gives the module, and the words after it lead through the tables of the module.
            lua_getglobal(L, "require");
            lua_pushstring(L, module.c_str());
            lua_call(L, 1, 1);
            for (const auto word : std::views::split(std::string_view(call).substr(call.find('.') + 1), '.')) {
                if (!lua_istable(L, -1)) {
                    lua_pushnil(L);
                    break;
                }

                lua_pushlstring(L, word.data(), word.size());
                lua_gettable(L, -2);
            }

            if (lua_isnil(L, -1)) {
                missing.insert(std::format("{}: {}", module, call));
            }

            lua_settop(L, modules);
        }
    }

    EXPECT_GT(checked, 0U) << "No heading of the reference names a function.";
    EXPECT_TRUE(missing.empty()) << "The reference in \"docs/lua-api\" names these functions and methods, which Lua does not have: " << testing::PrintToString(missing);
}

// A property that a method `setX` also sets would give one state two ways in, so a setter that takes more than the value is a method named after what it does, such as `reparent`, and the property stays read-only.
TEST_F(ReferenceTest, NamesEveryMemberOfABoundTypeInTheReferenceInCamelCaseAndOnce) {
    const std::set<std::string> reference = readMembers(readReference());
    lua_State* L = fixture.lua();

    std::set<std::string> undocumented;
    std::set<std::string> misnamed;
    std::set<std::string> twice;
    std::set<std::string> listeners;
    std::size_t types = 0;
    lua_pushnil(L);
    while (lua_next(L, LUA_REGISTRYINDEX) != 0) {
        const bool named = lua_type(L, -2) == LUA_TSTRING && Stack::read<std::string_view>(L, -2).starts_with("haylen.");
        if (!named || !lua_istable(L, -1)) {
            lua_pop(L, 1);
            continue;
        }

        // Every type that `ClassBuilder` binds keeps the getters of its properties under `__properties`.
        const std::string type = Stack::read<std::string>(L, -2);
        const int metatable = lua_gettop(L);
        collectListenerProperties(L, type, listeners);
        std::set<std::string> properties;
        std::set<std::string> methods;
        lua_pushstring(L, "__properties");
        if (lua_rawget(L, metatable) != LUA_TTABLE) {
            lua_pop(L, 2);
            continue;
        }

        ++types;
        collectNames(L, -1, properties);
        lua_pop(L, 1);

        // The methods of a bound type are the first upvalue of its `__index`.
        lua_pushstring(L, "__index");
        if (lua_rawget(L, metatable) == LUA_TFUNCTION && lua_getupvalue(L, -1, 1) != nullptr) {
            if (lua_istable(L, -1)) {
                collectNames(L, -1, methods);
            }

            lua_pop(L, 1);
        }

        lua_settop(L, metatable);
        for (const std::string& property : properties) {
            const std::string setter = std::format("set{}{}", static_cast<char>(std::toupper(static_cast<unsigned char>(property.front()))), property.substr(1));
            if (methods.contains(setter)) {
                twice.insert(std::format("{}.{} and {}:{}", type, property, type, setter));
            }
        }

        std::set<std::string> members = properties;
        members.insert(methods.begin(), methods.end());
        for (const std::string& member : members) {
            if (!isCamelCase(member)) {
                misnamed.insert(std::format("{}.{}", type, member));
            }

            if (!reference.contains(member)) {
                undocumented.insert(std::format("{}.{}", type, member));
            }
        }

        lua_pop(L, 1);
    }

    EXPECT_GT(types, 0U) << "No bound type was read.";
    EXPECT_TRUE(misnamed.empty()) << "These members of bound types are not in camelCase: " << testing::PrintToString(misnamed);
    EXPECT_TRUE(undocumented.empty()) << "The reference in \"docs/lua-api\" leaves out these members of bound types: " << testing::PrintToString(undocumented);
    EXPECT_TRUE(twice.empty()) << "These types set a property both as a property and with a method: " << testing::PrintToString(twice);
    EXPECT_TRUE(listeners.empty()) << "These properties take listeners, which an object takes through \"on\": " << testing::PrintToString(listeners);
}

} // namespace haylen::lua
