#include "text/RuleHighlighterBinding.hpp"

#include <lua.hpp>

#include <chrono>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "text/BufferBinding.hpp"
#include "text/DocumentBinding.hpp"

namespace haylen::lua::text {

// The userdata shares the holder, so the buffer that the highlighter follows outlives it.
int RuleHighlighterBinding::newHighlighter(lua_State* L) {
    std::shared_ptr<haylen::text::HighlightRules> rules;
    if (lua_type(L, 1) == LUA_TSTRING) {
        rules = std::make_shared<haylen::text::HighlightRules>(haylen::text::HighlightRules::getBuiltIn(lua::Stack::read<std::string_view>(L, 1)));
    } else {
        luaL_checktype(L, 1, LUA_TTABLE);
        rules = std::make_shared<haylen::text::HighlightRules>(haylen::text::HighlightRules::fromJson(lua::JsonConverter::read(L, 1), "the table of highlight rules"));
    }

    const std::shared_ptr<haylen::text::Buffer>& buffer = lua::Userdata::checkShared<haylen::text::Buffer>(L, 2);
    auto holder = std::make_shared<Holder>(buffer, std::move(rules));
    lua::Userdata::emplace<haylen::text::RuleHighlighter>(L, std::shared_ptr<haylen::text::RuleHighlighter>(holder, &holder->highlighter));
    return 1;
}

int RuleHighlighterBinding::name(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1).getRules().getName());
    return 1;
}

int RuleHighlighterBinding::tokenNames(lua_State* L) {
    const auto names = lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1).getRules().getTokens();
    lua_createtable(L, static_cast<int>(names.size()), 0);
    lua_Integer item = 1;
    for (const std::string& token : names) {
        lua::Stack::push(L, token);
        lua_rawseti(L, -2, item++);
    }

    return 1;
}

int RuleHighlighterBinding::done(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1).isDone());
    return 1;
}

// Highlights the lines that wait for at most `budget` seconds and tells whether every line is highlighted.
int RuleHighlighterBinding::update(lua_State* L) {
    haylen::text::RuleHighlighter& highlighter = lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1);
    const auto budget = lua::Stack::read<double>(L, 2);
    if (!std::isfinite(budget) || budget < 0.0) {
        throw std::invalid_argument("The budget of a highlighter must be zero or more seconds.");
    }

    lua::Stack::push(L, highlighter.update(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::duration<double>(budget))));
    return 1;
}

// Lists the tokens of a line, counted from 1, as `{from, to, token}` tables, where `token` is the name of the token.
int RuleHighlighterBinding::tokens(lua_State* L) {
    const haylen::text::RuleHighlighter& highlighter = lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1);
    const haylen::text::Document& document = highlighter.getDocument();
    const std::size_t line = DocumentBinding::readLine(L, 2, document, document.getLineCount());
    std::vector<haylen::text::RangeSet::Range> found;
    highlighter.findTokens(line, found);

    const auto names = highlighter.getRules().getTokens();
    lua_createtable(L, static_cast<int>(found.size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::RangeSet::Range& token : found) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, token.from);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, token.to);
        lua_setfield(L, -2, "to");
        lua::Stack::push(L, names[token.value]);
        lua_setfield(L, -2, "token");
        lua_rawseti(L, -2, item++);
    }

    return 1;
}

// Tells whether a region of the rules, such as a long comment, is open at the end of a line, counted from 1.
int RuleHighlighterBinding::regionOpen(lua_State* L) {
    const haylen::text::RuleHighlighter& highlighter = lua::Userdata::check<haylen::text::RuleHighlighter>(L, 1);
    const haylen::text::Document& document = highlighter.getDocument();
    lua::Stack::push(L, highlighter.isRegionOpen(DocumentBinding::readLine(L, 2, document, document.getLineCount())));
    return 1;
}

void RuleHighlighterBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::text::RuleHighlighter>(L)
        .property("name", &lua::Binding::native<&name>)
        .property("tokenNames", &lua::Binding::native<&tokenNames>)
        .property("done", &lua::Binding::native<&done>)
        .function("update", &lua::Binding::native<&update>)
        .function("tokens", &lua::Binding::native<&tokens>)
        .function("regionOpen", &lua::Binding::native<&regionOpen>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
