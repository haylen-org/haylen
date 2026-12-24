#include "text/SegmenterBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/text/ScriptedLanguageSegmenterProvider.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmentersClient.hpp"
#include "haylen/text/Typesetter.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::text {

haylen::text::Segmenter& SegmenterBinding::getSegmenter(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kSegmenter) != LUA_TUSERDATA) {
        lua_pop(L, 1);
        lua::Userdata::emplace<haylen::text::Segmenter>(L, haylen::text::Typesetter::shareSegmenters(lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getTypesetter()));
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, kSegmenter);
    }

    haylen::text::Segmenter& segmenter = lua::Userdata::check<haylen::text::Segmenter>(L, -1);
    lua_pop(L, 1);
    return segmenter;
}

SegmenterBinding::Decoded SegmenterBinding::decode(std::string_view text) {
    Decoded decoded;
    std::size_t offset = 0;
    while (offset < text.size()) {
        decoded.offsets.push_back(offset);
        decoded.codePoints.push_back(haylen::core::Utf8::decode(text, offset));
    }

    decoded.offsets.push_back(text.size());
    return decoded;
}

// Returns the byte offsets where the grapheme clusters of a text start with `graphemes(text)`, such as a letter with its marks or a whole emoji sequence, so a caret or a cut never splits one.
int SegmenterBinding::graphemes(lua_State* L) {
    const Decoded decoded = decode(lua::Stack::read<std::string_view>(L, 1));
    std::vector<bool> starts;
    getSegmenter(L).findGraphemeStarts(decoded.codePoints, starts);

    lua_createtable(L, static_cast<int>(starts.size()), 0);
    lua_Integer count = 0;
    for (std::size_t index = 0; index < starts.size(); ++index) {
        if (starts[index]) {
            lua::Stack::push(L, decoded.offsets[index]);
            lua_rawseti(L, -2, ++count);
        }
    }

    return 1;
}

// Returns the places where a line of a text may start with `lineBreaks(text[, {language}])`, each as `{offset, kind}` after the code point that ends the line before it.
int SegmenterBinding::lineBreaks(lua_State* L) {
    const Decoded decoded = decode(lua::Stack::read<std::string_view>(L, 1));
    std::string language;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kLineBreakFields});
        fields.read("language", language);
    }

    std::vector<haylen::text::Segmenter::Break> found;
    getSegmenter(L).findLineBreaks(decoded.codePoints, language, found);

    lua_newtable(L);
    lua_Integer count = 0;
    for (std::size_t index = 0; index < found.size(); ++index) {
        if (found[index] == haylen::text::Segmenter::Break::Never) {
            continue;
        }

        lua_createtable(L, 0, 2);
        lua::Stack::push(L, decoded.offsets[index + 1]);
        lua_setfield(L, -2, "offset");
        lua::Stack::push(L, found[index]);
        lua_setfield(L, -2, "kind");
        lua_rawseti(L, -2, ++count);
    }

    return 1;
}

// Returns the runs of the scripts of a text with `scripts(text)`, each as `{from, to, script}` with the ISO 15924 tag of its script, such as `Latn` or `Arab`, where punctuation, digits and marks take the script of the run around them.
int SegmenterBinding::scripts(lua_State* L) {
    const Decoded decoded = decode(lua::Stack::read<std::string_view>(L, 1));
    std::vector<std::uint32_t> tags;
    getSegmenter(L).findScripts(decoded.codePoints, tags);

    lua_newtable(L);
    lua_Integer count = 0;
    std::size_t first = 0;
    for (std::size_t index = 1; index <= tags.size(); ++index) {
        if (index < tags.size() && tags[index] == tags[first]) {
            continue;
        }

        const std::uint32_t tag = tags[first];
        const std::string script{static_cast<char>(tag >> 24U), static_cast<char>((tag >> 16U) & 0xFFU), static_cast<char>((tag >> 8U) & 0xFFU), static_cast<char>(tag & 0xFFU)};
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, decoded.offsets[first]);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, decoded.offsets[index]);
        lua_setfield(L, -2, "to");
        lua::Stack::push(L, script);
        lua_setfield(L, -2, "script");
        lua_rawseti(L, -2, ++count);
        first = index;
    }

    return 1;
}

// Adds a language segmenter with `addLanguageSegmenter(segmenter[, {owner}])`, a table with one or more of the methods `segmentScripts(text, found, write)`, `segmentCharacters(text, found, write)` and `segmentLines(text, language, found, write)`, and returns the connection that removes it.
int SegmenterBinding::addLanguageSegmenter(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    bool known = false;
    for (const char* method : kSegmentMethods) {
        known = lua_getfield(L, 1, method) == LUA_TFUNCTION || known;
        lua_pop(L, 1);
    }

    if (!known) {
        throw std::runtime_error("The language segmenter needs one of the methods \"segmentScripts\", \"segmentCharacters\" and \"segmentLines\".");
    }

    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kOwnerOptions});
    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    auto segmenter = std::make_unique<ScriptedLanguageSegmenterProvider>();
    segmenter->bindTable(lua::Reference(L, 1));
    const haylen::text::LanguageSegmenterClient object(segmenter->getProvidedObject());

    lua::ContractValues::Storage storage;
    storage.keepProvider(std::move(segmenter));
    storage.keepUntilEnd(L, owner);
    try {
        static_cast<void>(lua::Runtime::getEngine(L).getClient<haylen::text::LanguageSegmentersClient>().add(object, owner));
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

void SegmenterBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::text::Segmenter>(L).install();
}

} // namespace haylen::lua::text
