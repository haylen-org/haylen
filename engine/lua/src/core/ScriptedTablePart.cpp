#include "core/ScriptedTablePart.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::lua::core {

ScriptedTablePart::ScriptedTablePart(lua_State* L, int index, std::string_view partName) : table(L, index), name(partName) {}

ScriptedTablePart::State& ScriptedTablePart::take(std::uint64_t step) {
    const auto same = std::ranges::find_if(states, [step](const State& state) { return state.used && state.step == step; });
    if (same != states.end()) {
        return *same;
    }

    const auto free = std::ranges::find_if(states, [](const State& state) { return !state.used; });
    if (free != states.end()) {
        return *free;
    }

    if (states.size() == haylen::core::Snapshots::kMaxSteps) {
        throw std::length_error(std::format("The state \"{}\" of the snapshots keeps at most {} steps. Discard the steps that no restore needs.", name, haylen::core::Snapshots::kMaxSteps));
    }

    return states.emplace_back();
}

std::uint64_t ScriptedTablePart::save(std::uint64_t step) {
    State& state = take(step);
    state.used = false;
    state.step = step;
    state.bytes.clear();
    keys.clear();
    path.clear();
    tables.clear();

    // clang-format off
    lua::Runtime::protectedRun(table.getState(), [this, &state](lua_State* L) {
        table.push(L);
        writeTable(L, lua_gettop(L), state.bytes, 0);
        lua_pop(L, 1);
    });
    // clang-format on

    // A table at two places would come back as two tables, so the state keeps each table once.
    std::ranges::sort(tables);
    if (std::ranges::adjacent_find(tables) != tables.end()) {
        throw std::invalid_argument(std::format("The state \"{}\" of the snapshots holds one table at two places, which a restore would split in two. Keep each table of a state at one place.", name));
    }

    const std::span<const std::byte> bytes = state.bytes.getBytes();
    haylen::core::Fnv1a<std::uint64_t> hash;
    hash.mix(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
    state.used = true;
    return hash.getValue();
}

void ScriptedTablePart::restore(std::uint64_t step) {
    const auto found = std::ranges::find_if(states, [step](const State& state) { return state.used && state.step == step; });
    if (found == states.end()) {
        throw haylen::core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The state \"{}\" of the snapshots keeps nothing of the step {}.", name, step));
    }

    entries.clear();
    haylen::core::ByteReader reader(found->bytes.getBytes());
    // clang-format off
    lua::Runtime::protectedRun(table.getState(), [this, &reader](lua_State* L) {
        table.push(L);
        static_cast<void>(readTag(reader));
        readTable(L, lua_gettop(L), reader);
        lua_pop(L, 1);
    });
    // clang-format on
}

void ScriptedTablePart::discard(std::uint64_t before) noexcept {
    for (State& state : states) {
        state.used = state.used && state.step >= before;
    }
}

bool ScriptedTablePart::readKey(lua_State* L, int index, Key& key) {
    switch (lua_type(L, index)) {
    case LUA_TBOOLEAN:
        key = {.tag = lua_toboolean(L, index) != 0 ? Tag::True : Tag::False};
        return true;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index) != 0) {
            key = {.tag = Tag::Integer, .integer = lua_tointeger(L, index)};
        } else {
            key = {.tag = Tag::Number, .number = lua_tonumber(L, index)};
        }

        return true;
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        key = {.tag = Tag::Text, .text = std::string_view(text, length)};
        return true;
    }
    default:
        return false;
    }
}

void ScriptedTablePart::pushKey(lua_State* L, const Key& key) {
    switch (key.tag) {
    case Tag::False:
    case Tag::True:
        lua_pushboolean(L, key.tag == Tag::True ? 1 : 0);
        return;
    case Tag::Integer:
        lua_pushinteger(L, key.integer);
        return;
    case Tag::Number:
        lua_pushnumber(L, key.number);
        return;
    default:
        lua_pushlstring(L, key.text.data(), key.text.size());
        return;
    }
}

void ScriptedTablePart::writeKey(haylen::core::ByteWriter& bytes, const Key& key) {
    bytes.writeInteger(static_cast<std::uint8_t>(key.tag));
    if (key.tag == Tag::Integer) {
        bytes.writeInteger(static_cast<std::int64_t>(key.integer));
    } else if (key.tag == Tag::Number) {
        bytes.writeDouble(key.number);
    } else if (key.tag == Tag::Text) {
        bytes.writeVarint(key.text.size());
        bytes.writeBytes(std::as_bytes(std::span<const char>(key.text.data(), key.text.size())));
    }
}

ScriptedTablePart::Tag ScriptedTablePart::readTag(haylen::core::ByteReader& reader) {
    return static_cast<Tag>(reader.readInteger<std::uint8_t>());
}

std::string_view ScriptedTablePart::readText(haylen::core::ByteReader& reader) {
    const auto size = static_cast<std::size_t>(reader.readVarint());
    const std::span<const std::byte> text = reader.readBytes(size);
    return {reinterpret_cast<const char*>(text.data()), text.size()};
}

ScriptedTablePart::Key ScriptedTablePart::decodeKey(haylen::core::ByteReader& reader) {
    const Tag tag = readTag(reader);
    if (tag == Tag::Integer) {
        return {.tag = tag, .integer = reader.readInteger<std::int64_t>()};
    }

    if (tag == Tag::Number) {
        return {.tag = tag, .number = reader.readDouble()};
    }

    if (tag == Tag::Text) {
        return {.tag = tag, .text = readText(reader)};
    }

    return {.tag = tag};
}

void ScriptedTablePart::skipValue(haylen::core::ByteReader& reader) {
    const Tag tag = readTag(reader);
    switch (tag) {
    case Tag::Integer:
    case Tag::Number:
        reader.skip(8);
        return;
    case Tag::Text:
        static_cast<void>(readText(reader));
        return;
    case Tag::Vec2:
        reader.skip(8);
        return;
    case Tag::Vec3:
        reader.skip(12);
        return;
    case Tag::Vec4:
    case Tag::Quat:
    case Tag::Color:
        reader.skip(16);
        return;
    case Tag::Table: {
        const std::uint64_t count = reader.readVarint();
        for (std::uint64_t entry = 0; entry < count; ++entry) {
            static_cast<void>(decodeKey(reader));
            skipValue(reader);
        }

        return;
    }
    default:
        return;
    }
}

std::string ScriptedTablePart::describePath() const {
    std::string text;
    for (const std::size_t place : path) {
        const Key& key = keys[place];
        if (!text.empty()) {
            text += '.';
        }

        if (key.tag == Tag::Text) {
            text += key.text;
        } else if (key.tag == Tag::Integer) {
            text += std::to_string(key.integer);
        } else if (key.tag == Tag::Number) {
            text += std::format("{}", key.number);
        } else {
            text += key.tag == Tag::True ? "true" : "false";
        }
    }

    return text;
}

void ScriptedTablePart::writeTable(lua_State* L, int index, haylen::core::ByteWriter& bytes, std::size_t depth) {
    if (depth > kMaxDepth) {
        throw std::invalid_argument(std::format("The state \"{}\" of the snapshots nests its tables deeper than {} levels at \"{}\", or holds a table inside itself.", name, kMaxDepth, describePath()));
    }

    if (lua_getmetatable(L, index) != 0) {
        lua_pop(L, 1);
        throw std::invalid_argument(std::format("The state \"{}\" of the snapshots holds a table with a metatable at \"{}\". A state holds plain tables, which a restore can make again.", name, describePath()));
    }

    luaL_checkstack(L, 4, "The snapshots need room on the Lua stack for a state.");
    tables.push_back(lua_topointer(L, index));

    // The keys are sorted, so the bytes and the hash of a state are the same on every machine whatever order the table holds them in.
    const std::size_t base = keys.size();
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        Key key;
        if (!readKey(L, -2, key)) {
            const std::string where = describePath();
            throw std::invalid_argument(std::format("The state \"{}\" of the snapshots has a key of the type {} in \"{}\". A state takes booleans, numbers and strings as keys.", name, luaL_typename(L, -2), where.empty() ? name : where));
        }

        keys.push_back(key);
        lua_pop(L, 1);
    }

    std::sort(keys.begin() + static_cast<std::ptrdiff_t>(base), keys.end());
    const std::size_t end = keys.size();
    bytes.writeInteger(static_cast<std::uint8_t>(Tag::Table));
    bytes.writeVarint(end - base);
    for (std::size_t place = base; place < end; ++place) {
        writeKey(bytes, keys[place]);
        pushKey(L, keys[place]);
        lua_rawget(L, index);
        path.push_back(place);
        writeValue(L, lua_gettop(L), bytes, depth);
        path.pop_back();
        lua_pop(L, 1);
    }

    keys.resize(base);
}

void ScriptedTablePart::writeValue(lua_State* L, int index, haylen::core::ByteWriter& bytes, std::size_t depth) {
    switch (lua_type(L, index)) {
    case LUA_TBOOLEAN:
        bytes.writeInteger(static_cast<std::uint8_t>(lua_toboolean(L, index) != 0 ? Tag::True : Tag::False));
        return;
    case LUA_TNUMBER:
        if (lua_isinteger(L, index) != 0) {
            bytes.writeInteger(static_cast<std::uint8_t>(Tag::Integer));
            bytes.writeInteger(static_cast<std::int64_t>(lua_tointeger(L, index)));
        } else {
            bytes.writeInteger(static_cast<std::uint8_t>(Tag::Number));
            bytes.writeDouble(lua_tonumber(L, index));
        }

        return;
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Text));
        bytes.writeVarint(length);
        bytes.writeBytes(std::as_bytes(std::span<const char>(text, length)));
        return;
    }
    case LUA_TTABLE:
        writeTable(L, index, bytes, depth + 1);
        return;
    default:
        break;
    }

    if (const auto* vector = lua::Userdata::test<haylen::math::Vec2>(L, index)) {
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Vec2));
        bytes.writeFloat(vector->x);
        bytes.writeFloat(vector->y);
        return;
    }

    if (const auto* vector = lua::Userdata::test<haylen::math::Vec3>(L, index)) {
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Vec3));
        bytes.writeFloat(vector->x);
        bytes.writeFloat(vector->y);
        bytes.writeFloat(vector->z);
        return;
    }

    if (const auto* vector = lua::Userdata::test<haylen::math::Vec4>(L, index)) {
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Vec4));
        bytes.writeFloat(vector->x);
        bytes.writeFloat(vector->y);
        bytes.writeFloat(vector->z);
        bytes.writeFloat(vector->w);
        return;
    }

    if (const auto* rotation = lua::Userdata::test<haylen::math::Quat>(L, index)) {
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Quat));
        bytes.writeFloat(rotation->x);
        bytes.writeFloat(rotation->y);
        bytes.writeFloat(rotation->z);
        bytes.writeFloat(rotation->w);
        return;
    }

    if (const auto* color = lua::Userdata::test<haylen::math::Color>(L, index)) {
        bytes.writeInteger(static_cast<std::uint8_t>(Tag::Color));
        bytes.writeFloat(color->r);
        bytes.writeFloat(color->g);
        bytes.writeFloat(color->b);
        bytes.writeFloat(color->a);
        return;
    }

    throw std::invalid_argument(std::format("The state \"{}\" of the snapshots holds a value of the type {} at \"{}\". A state holds booleans, numbers, strings, plain tables and the \"Vec2\", \"Vec3\", \"Vec4\", \"Quat\" and \"Color\" values of the math module.", name, luaL_typename(L, index), describePath()));
}

// The keys of the table that the state does not hold leave first, and the tables that both hold take their values in place, so whoever holds one of them reads the restored values.
void ScriptedTablePart::readTable(lua_State* L, int index, haylen::core::ByteReader& reader) {
    luaL_checkstack(L, 4, "The snapshots need room on the Lua stack for a state.");
    const std::uint64_t count = reader.readVarint();
    const std::size_t base = entries.size();
    for (std::uint64_t entry = 0; entry < count; ++entry) {
        const Key key = decodeKey(reader);
        entries.push_back({.key = key, .value = reader.getPosition()});
        skipValue(reader);
    }

    const std::size_t end = entries.size();
    const auto begin = entries.begin() + static_cast<std::ptrdiff_t>(base);
    const auto finish = entries.begin() + static_cast<std::ptrdiff_t>(end);
    const auto byKey = [](const Entry& entry) -> const Key& { return entry.key; };
    lua_pushnil(L);
    while (lua_next(L, index) != 0) {
        lua_pop(L, 1);
        Key key;
        if (!readKey(L, -1, key) || !std::ranges::binary_search(begin, finish, key, std::less<>{}, byKey)) {
            lua_pushvalue(L, -1);
            lua_pushnil(L);
            lua_rawset(L, index);
        }
    }

    // A table of the state that the table holds already takes its values in place, and any other value replaces what the key held.
    const std::size_t after = reader.getPosition();
    for (std::size_t place = base; place < end; ++place) {
        const Entry entry = entries[place];
        reader.setPosition(entry.value);
        pushKey(L, entry.key);
        if (readTag(reader) == Tag::Table && pushPlainTable(L, index)) {
            readTable(L, lua_gettop(L), reader);
            lua_pop(L, 2);
            continue;
        }

        reader.setPosition(entry.value);
        pushValue(L, reader);
        lua_rawset(L, index);
    }

    entries.resize(base);
    reader.setPosition(after);
}

void ScriptedTablePart::pushValue(lua_State* L, haylen::core::ByteReader& reader) {
    switch (readTag(reader)) {
    case Tag::False:
        lua_pushboolean(L, 0);
        return;
    case Tag::True:
        lua_pushboolean(L, 1);
        return;
    case Tag::Integer:
        lua_pushinteger(L, static_cast<lua_Integer>(reader.readInteger<std::int64_t>()));
        return;
    case Tag::Number:
        lua_pushnumber(L, reader.readDouble());
        return;
    case Tag::Text: {
        const std::string_view text = readText(reader);
        lua_pushlstring(L, text.data(), text.size());
        return;
    }
    case Tag::Vec2: {
        haylen::math::Vec2& vector = lua::Userdata::emplace<haylen::math::Vec2>(L);
        vector.x = reader.readFloat();
        vector.y = reader.readFloat();
        return;
    }
    case Tag::Vec3: {
        haylen::math::Vec3& vector = lua::Userdata::emplace<haylen::math::Vec3>(L);
        vector.x = reader.readFloat();
        vector.y = reader.readFloat();
        vector.z = reader.readFloat();
        return;
    }
    case Tag::Vec4: {
        haylen::math::Vec4& vector = lua::Userdata::emplace<haylen::math::Vec4>(L);
        vector.x = reader.readFloat();
        vector.y = reader.readFloat();
        vector.z = reader.readFloat();
        vector.w = reader.readFloat();
        return;
    }
    case Tag::Quat: {
        haylen::math::Quat& rotation = lua::Userdata::emplace<haylen::math::Quat>(L);
        rotation.x = reader.readFloat();
        rotation.y = reader.readFloat();
        rotation.z = reader.readFloat();
        rotation.w = reader.readFloat();
        return;
    }
    case Tag::Color: {
        haylen::math::Color& color = lua::Userdata::emplace<haylen::math::Color>(L);
        color.r = reader.readFloat();
        color.g = reader.readFloat();
        color.b = reader.readFloat();
        color.a = reader.readFloat();
        return;
    }
    case Tag::Table:
        lua_newtable(L);
        readTable(L, lua_gettop(L), reader);
        return;
    }
}

bool ScriptedTablePart::pushPlainTable(lua_State* L, int index) {
    lua_pushvalue(L, -1);
    lua_rawget(L, index);
    if (lua_type(L, -1) != LUA_TTABLE) {
        lua_pop(L, 1);
        return false;
    }

    if (lua_getmetatable(L, -1) != 0) {
        lua_pop(L, 2);
        return false;
    }

    return true;
}

} // namespace haylen::lua::core
