#include "text/DocumentBinding.hpp"

#include <lua.hpp>

#include <format>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/text/LineDiff.hpp"

namespace haylen::lua::text {

int DocumentBinding::newDocument(lua_State* L) {
    const std::string_view content = lua_isnoneornil(L, 1) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 1);
    lua::Userdata::emplace<haylen::text::Document>(L, content);
    return 1;
}

std::size_t DocumentBinding::readLine(lua_State* L, int index, const haylen::text::Document& document, std::size_t lineCount) {
    const auto line = lua::Stack::read<lua_Integer>(L, index);
    if (line < 1 || static_cast<std::size_t>(line) > lineCount) {
        throw std::out_of_range(std::format("Line {} lies outside the {} lines of the text. Lines count from 1.", line, document.getLineCount()));
    }

    return static_cast<std::size_t>(line) - 1;
}

void DocumentBinding::pushSelection(lua_State* L, const haylen::text::Selection& selection) {
    lua_createtable(L, 0, 2);
    lua_createtable(L, static_cast<int>(selection.size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::Selection::Range& range : selection.getRanges()) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, range.anchor);
        lua_setfield(L, -2, "anchor");
        lua::Stack::push(L, range.head);
        lua_setfield(L, -2, "head");
        if (range.goalColumn) {
            lua::Stack::push(L, *range.goalColumn);
            lua_setfield(L, -2, "goalColumn");
        }

        if (range.endsRow) {
            lua::Stack::push(L, true);
            lua_setfield(L, -2, "endsRow");
        }

        lua_rawseti(L, -2, item++);
    }

    lua_setfield(L, -2, "ranges");
    lua::Stack::push(L, selection.getMainIndex() + 1);
    lua_setfield(L, -2, "main");
}

haylen::text::Selection DocumentBinding::readSelection(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        return haylen::text::Selection::cursor(lua::Stack::read<std::size_t>(L, index));
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kSelectionFields});
    std::size_t main = 1;
    fields.read("main", main);
    lua_getfield(L, table, "ranges");
    lua::Table::requireType(L, "ranges", LUA_TTABLE);
    std::vector<haylen::text::Selection::Range> ranges;
    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(item));
        ranges.push_back(readRange(L, -1, item));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    if (main < 1 || main > ranges.size()) {
        throw std::out_of_range(std::format("The main range {} of a selection must be one of its {} ranges, counted from 1.", main, ranges.size()));
    }

    return haylen::text::Selection(std::move(ranges), main - 1);
}

haylen::text::Selection::Range DocumentBinding::readRange(lua_State* L, int index, std::size_t item) {
    lua::Table::requireItemType(L, "ranges", static_cast<lua_Integer>(item), LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kRangeFields});
    haylen::text::Selection::Range range;
    fields.read("anchor", range.anchor);
    range.head = range.anchor;
    fields.read("head", range.head);
    fields.read("goalColumn", range.goalColumn);
    fields.read("endsRow", range.endsRow);
    return range;
}

int DocumentBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Document>(L, 1).size());
    return 1;
}

int DocumentBinding::lineCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Document>(L, 1).getLineCount());
    return 1;
}

// Reads the whole text, or the range from `from` to `to`.
int DocumentBinding::text(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto from = lua_isnoneornil(L, 2) ? 0 : lua::Stack::read<std::size_t>(L, 2);
    const auto to = lua_isnoneornil(L, 3) ? document.size() : lua::Stack::read<std::size_t>(L, 3);
    const std::string content = document.getText(from, to);
    lua_pushlstring(L, content.data(), content.size());
    return 1;
}

int DocumentBinding::line(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const std::string content = document.getLine(readLine(L, 2, document, document.getLineCount()));
    lua_pushlstring(L, content.data(), content.size());
    return 1;
}

int DocumentBinding::lineStart(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    lua::Stack::push(L, document.getLineStart(readLine(L, 2, document, document.getLineCount())));
    return 1;
}

int DocumentBinding::lineEnd(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    lua::Stack::push(L, document.getLineEnd(readLine(L, 2, document, document.getLineCount())));
    return 1;
}

int DocumentBinding::lineOf(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    lua::Stack::push(L, document.getLineOf(lua::Stack::read<std::size_t>(L, 2)) + 1);
    return 1;
}

int DocumentBinding::count(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    lua::Stack::push(L, document.count(lua::Stack::read<haylen::text::Document::Unit>(L, 2)));
    return 1;
}

int DocumentBinding::convert(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto position = lua::Stack::read<std::size_t>(L, 2);
    const auto from = lua::Stack::read<haylen::text::Document::Unit>(L, 3);
    const auto to = lua::Stack::read<haylen::text::Document::Unit>(L, 4);
    lua::Stack::push(L, document.convert(position, from, to));
    return 1;
}

// Lists the hunks that turn this document into the other one, as `{beforeFirst, beforeCount, afterFirst, afterCount}` with lines from 1.
int DocumentBinding::compareLines(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const haylen::text::Document& other = lua::Userdata::check<haylen::text::Document>(L, 2);
    haylen::text::LineDiff diff;
    diff.setBefore(document);
    const std::span<const haylen::text::LineDiff::Hunk> hunks = diff.compare(other);
    lua_createtable(L, static_cast<int>(hunks.size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::LineDiff::Hunk& hunk : hunks) {
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, hunk.beforeFirst + 1);
        lua_setfield(L, -2, "beforeFirst");
        lua::Stack::push(L, hunk.beforeCount);
        lua_setfield(L, -2, "beforeCount");
        lua::Stack::push(L, hunk.afterFirst + 1);
        lua_setfield(L, -2, "afterFirst");
        lua::Stack::push(L, hunk.afterCount);
        lua_setfield(L, -2, "afterCount");
        lua_rawseti(L, -2, item++);
    }

    return 1;
}

int DocumentBinding::replace(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto from = lua::Stack::read<std::size_t>(L, 2);
    const auto to = lua::Stack::read<std::size_t>(L, 3);
    const auto content = lua::Stack::read<std::string_view>(L, 4);
    lua::Userdata::emplace<haylen::text::Document>(L, document.replace(from, to, content));
    return 1;
}

void DocumentBinding::pushMatch(lua_State* L, const haylen::text::Search::Match& match) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, match.from);
    lua_setfield(L, -2, "from");
    lua::Stack::push(L, match.to);
    lua_setfield(L, -2, "to");
}

// Finds a match with `find(query, {from, backward, wrap, matchCase, wholeWord, regex})`, the next one from `from` or the previous one before it with `backward`, and returns where it starts and ends as `{from, to}`, or `nil`.
int DocumentBinding::find(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto query = lua::Stack::read<std::string_view>(L, 2);
    haylen::text::Search::Options options;
    std::size_t from = 0;
    bool backward = false;
    bool wrap = true;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kFindFields});
        fields.read("from", from);
        fields.read("backward", backward);
        fields.read("wrap", wrap);
        fields.read("matchCase", options.matchCase);
        fields.read("wholeWord", options.wholeWord);
        fields.read("regex", options.regex);
    }

    const std::optional<haylen::text::Search::Match> match = backward ? haylen::text::Search::findPrevious(document, query, from, options, wrap) : haylen::text::Search::findNext(document, query, from, options, wrap);
    if (!match) {
        lua_pushnil(L);
        return 1;
    }

    pushMatch(L, *match);
    return 1;
}

// Lists the matches with `findAll(query, {from, to, limit, matchCase, wholeWord, regex})` as `{from, to}` tables, at most `limit` of them.
int DocumentBinding::findAll(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto query = lua::Stack::read<std::string_view>(L, 2);
    haylen::text::Search::Options options;
    std::size_t from = 0;
    std::size_t to = document.size();
    std::size_t limit = std::numeric_limits<std::size_t>::max();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kFindAllFields});
        fields.read("from", from);
        fields.read("to", to);
        fields.read("limit", limit);
        fields.read("matchCase", options.matchCase);
        fields.read("wholeWord", options.wholeWord);
        fields.read("regex", options.regex);
    }

    std::vector<haylen::text::Search::Match> matches;
    haylen::text::Search::findAll(document, query, options, matches, from, to, limit);
    lua_createtable(L, static_cast<int>(matches.size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::Search::Match& match : matches) {
        pushMatch(L, match);
        lua_rawseti(L, -2, item++);
    }

    return 1;
}

// The text that replaces the match from `from` to `to`, with the groups of a regular expression in place of their references.
int DocumentBinding::expand(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto query = lua::Stack::read<std::string_view>(L, 2);
    const auto from = lua::Stack::read<std::size_t>(L, 3);
    const auto to = lua::Stack::read<std::size_t>(L, 4);
    const auto replacement = lua::Stack::read<std::string_view>(L, 5);
    haylen::text::Search::Options options;
    if (!lua_isnoneornil(L, 6)) {
        luaL_checktype(L, 6, LUA_TTABLE);
        const lua::Options fields(L, 6, {kExpandFields});
        fields.read("matchCase", options.matchCase);
        fields.read("wholeWord", options.wholeWord);
        fields.read("regex", options.regex);
    }

    lua::Stack::push(L, haylen::text::Search::expand(document, query, options, {.from = from, .to = to}, replacement));
    return 1;
}

// The column of an offset, counted from 1, where a tab reaches the next stop of `tabSize` columns.
int DocumentBinding::column(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const auto offset = lua::Stack::read<std::size_t>(L, 2);
    lua::Stack::push(L, haylen::text::Selection::getColumn(document, offset, readTabSize(L, 3)) + 1);
    return 1;
}

// A rectangular selection between two lines and two columns, all counted from 1.
int DocumentBinding::rectangle(lua_State* L) {
    const haylen::text::Document& document = lua::Userdata::check<haylen::text::Document>(L, 1);
    const std::size_t lines = document.getLineCount();
    const std::size_t anchorLine = readLine(L, 2, document, lines);
    const auto anchorColumn = lua::Stack::read<std::size_t>(L, 3);
    const std::size_t headLine = readLine(L, 4, document, lines);
    const auto headColumn = lua::Stack::read<std::size_t>(L, 5);
    if (anchorColumn < 1 || headColumn < 1) {
        throw std::out_of_range("Columns count from 1.");
    }

    pushSelection(L, haylen::text::Selection::rectangle(document, anchorLine, anchorColumn - 1, headLine, headColumn - 1, readTabSize(L, 6)));
    return 1;
}

std::size_t DocumentBinding::readTabSize(lua_State* L, int index) {
    std::size_t tabSize = 4;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kColumnFields});
        fields.read("tabSize", tabSize);
    }

    if (tabSize < 1) {
        throw std::invalid_argument("A tab needs a size of 1 column or more.");
    }

    return tabSize;
}

void DocumentBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::text::Document>(L)
        .property("size", &lua::Binding::native<&size>)
        .property("lineCount", &lua::Binding::native<&lineCount>)
        .function("text", &lua::Binding::native<&text>)
        .function("line", &lua::Binding::native<&line>)
        .function("lineStart", &lua::Binding::native<&lineStart>)
        .function("lineEnd", &lua::Binding::native<&lineEnd>)
        .function("lineOf", &lua::Binding::native<&lineOf>)
        .function("count", &lua::Binding::native<&count>)
        .function("convert", &lua::Binding::native<&convert>)
        .function("replace", &lua::Binding::native<&replace>)
        .function("compareLines", &lua::Binding::native<&compareLines>)
        .function("find", &lua::Binding::native<&find>)
        .function("findAll", &lua::Binding::native<&findAll>)
        .function("expand", &lua::Binding::native<&expand>)
        .function("column", &lua::Binding::native<&column>)
        .function("rectangle", &lua::Binding::native<&rectangle>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
