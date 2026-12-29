#pragma once

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Search.hpp"
#include "haylen/text/Selection.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::Document> {
    static constexpr const char* kName = "haylen.TextDocument";
    using Storage = haylen::text::Document;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `TextDocument` class of `haylen.text`, a text that never changes, whose edits return new documents. Offsets count bytes from 0, and lines count from 1.
class DocumentBinding final {
  public:
    static void install(lua_State* L);

    // Makes a document with `newDocument(text)`.
    static int newDocument(lua_State* L);

    // Reads a line counted from 1 at the index into a line counted from 0, raising an error for a line outside the document.
    [[nodiscard]] static std::size_t readLine(lua_State* L, int index, const haylen::text::Document& document, std::size_t lineCount);

    // Pushes a selection as `{ranges = {{anchor, head, goalColumn, endsRow}, ...}, main}`, where `main` counts from 1.
    static void pushSelection(lua_State* L, const haylen::text::Selection& selection);

    // Reads a selection from such a table, or from a number that places one caret.
    [[nodiscard]] static haylen::text::Selection readSelection(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 6> kFindFields{"from", "backward", "wrap", "matchCase", "wholeWord", "regex"};
    static constexpr std::array<std::string_view, 6> kFindAllFields{"from", "to", "limit", "matchCase", "wholeWord", "regex"};
    static constexpr std::array<std::string_view, 3> kExpandFields{"matchCase", "wholeWord", "regex"};
    static constexpr std::array<std::string_view, 1> kColumnFields{"tabSize"};
    static constexpr std::array<std::string_view, 2> kSelectionFields{"ranges", "main"};
    static constexpr std::array<std::string_view, 4> kRangeFields{"anchor", "head", "goalColumn", "endsRow"};

    static int size(lua_State* L);
    static int lineCount(lua_State* L);
    static int text(lua_State* L);
    static int line(lua_State* L);
    static int lineStart(lua_State* L);
    static int lineEnd(lua_State* L);
    static int lineOf(lua_State* L);
    static int count(lua_State* L);
    static int convert(lua_State* L);
    static int replace(lua_State* L);
    static int compareLines(lua_State* L);

    // Pushes a match as `{from, to}`.
    static void pushMatch(lua_State* L, const haylen::text::Search::Match& match);
    static int find(lua_State* L);
    static int findAll(lua_State* L);
    static int expand(lua_State* L);
    static int column(lua_State* L);
    static int rectangle(lua_State* L);

    [[nodiscard]] static std::size_t readTabSize(lua_State* L, int index);
    [[nodiscard]] static haylen::text::Selection::Range readRange(lua_State* L, int index, std::size_t item);
};

} // namespace haylen::lua::text
