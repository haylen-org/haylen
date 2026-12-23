#pragma once

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/lua/Reference.hpp"

namespace haylen::lua::core {

// A part of the snapshots that keeps the state of the game in a plain Lua table, which the app marks with `snapshots.addTable`. Each save writes the table into bytes that the part keeps for the step, with its keys in one order on every machine, so the hash of equal states is equal everywhere, and a restore writes the values back into the tables that exist, so the code that holds one of them reads the restored state. A state holds booleans, numbers, strings, the vectors, quaternions and colors of the math module, and tables of them without metatables, each at one place.
class ScriptedTablePart final : public haylen::core::SnapshotPartProvider {
  public:
    // Tables nest at most this deep, so a table that holds itself fails instead of filling the stack.
    static constexpr std::size_t kMaxDepth = 32;

    ScriptedTablePart(lua_State* L, int table, std::string_view name);

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override;
    void restore(std::uint64_t step) override;
    void discard(std::uint64_t before) noexcept override;

  private:
    enum class Tag : std::uint8_t { False, True, Integer, Number, Text, Table, Vec2, Vec3, Vec4, Quat, Color };

    // A key of a table in the order that every machine shares: booleans, then integers, then other numbers and then strings by their bytes.
    struct Key {
        Tag tag = Tag::False;
        lua_Integer integer = 0;
        lua_Number number = 0.0;
        std::string_view text{};

        friend bool operator<(const Key& left, const Key& right) noexcept {
            return left.isBefore(right);
        }

        [[nodiscard]] bool isBefore(const Key& other) const noexcept {
            if (tag != other.tag) {
                return tag < other.tag;
            }

            if (tag == Tag::Integer) {
                return integer < other.integer;
            }

            if (tag == Tag::Number) {
                return number < other.number;
            }

            return text < other.text;
        }
    };

    // A key that a restore reads with the place of its value in the bytes.
    struct Entry {
        Key key;
        std::size_t value = 0;
    };

    struct State {
        std::uint64_t step = 0;
        haylen::core::ByteWriter bytes;
        bool used = false;
    };

    [[nodiscard]] State& take(std::uint64_t step);

    // Reads the key at the index, or returns nothing for a key that a state cannot hold.
    [[nodiscard]] static bool readKey(lua_State* L, int index, Key& key);
    static void pushKey(lua_State* L, const Key& key);
    static void writeKey(haylen::core::ByteWriter& bytes, const Key& key);
    [[nodiscard]] static Key decodeKey(haylen::core::ByteReader& reader);
    static void skipValue(haylen::core::ByteReader& reader);
    [[nodiscard]] static Tag readTag(haylen::core::ByteReader& reader);

    // Reads the length and the bytes of a text, which stays valid while the bytes that the reader reads do.
    [[nodiscard]] static std::string_view readText(haylen::core::ByteReader& reader);

    void writeTable(lua_State* L, int index, haylen::core::ByteWriter& bytes, std::size_t depth);
    void writeValue(lua_State* L, int index, haylen::core::ByteWriter& bytes, std::size_t depth);
    void readTable(lua_State* L, int index, haylen::core::ByteReader& reader);
    void pushValue(lua_State* L, haylen::core::ByteReader& reader);

    // Pushes the value that the table at the index holds under the key at the top of the stack and returns whether it is a plain table, or pushes nothing and returns `false`.
    [[nodiscard]] static bool pushPlainTable(lua_State* L, int index);

    // The keys from the state table to the value that a save visits, which the sentence of a failure names.
    [[nodiscard]] std::string describePath() const;

    lua::Reference table;
    std::string name;
    std::vector<State> states;

    // What a save and a restore visit, which every step reuses.
    std::vector<Key> keys;
    std::vector<Entry> entries;
    std::vector<std::size_t> path;
    std::vector<const void*> tables;
};

} // namespace haylen::lua::core
