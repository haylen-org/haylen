// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7bb9e40dad392f6d1c72fa5c4204dfa2ac78eab2f3eb86d3e1c1291ad9195db7`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/2d/tiled/Maps2DProvider.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::tiled {

// The provider of the service `haylen.tiled.Maps2D` that a Lua table gives, calling the method of the table with the name of each function. The maps that plugins hold, each one an asset of the type `tiled` that the cache shares with every other load of its file and that stays loaded until it is released or its owner ends.
class ScriptedMaps2DProvider final : public haylen::tiled::Maps2DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMaps2DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tiled.Maps2D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"load", "release", "getInstance", "getInfo", "getTile", "setTile", "getObjects", "getProperty", "cellToWorld", "worldToCell"});
    }

    [[nodiscard]] HaylenHandle load(std::string_view path, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release(HaylenHandle map) override {
        // clang-format off
        runMethod("release", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override {
        HaylenInstance result{};
        // clang-format off
        runMethod("getInstance", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readInstance(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::tiled::Maps2DClient::Info getInfo(HaylenHandle map) override {
        haylen::tiled::Maps2DClient::Info result{};
        // clang-format off
        runMethod("getInfo", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            callMethod(L, 1, 1);
            result = readTiledMaps2DInfo(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) override {
        std::uint32_t result{};
        // clang-format off
        runMethod("getTile", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, layer);
            haylen::lua::Stack::push(L, column);
            haylen::lua::Stack::push(L, row);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        });
        // clang-format on
        return result;
    }

    void setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) override {
        // clang-format off
        runMethod("setTile", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, layer);
            haylen::lua::Stack::push(L, column);
            haylen::lua::Stack::push(L, row);
            haylen::lua::Stack::push(L, gid);
            callMethod(L, 5, 0);
        });
        // clang-format on
    }

    void getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getObjects", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, layer);
            haylen::lua::ContractValues::pushSink(L, objects, &writeTiledMaps2DObject, lent);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] const haylen::core::Variant& getProperty(HaylenHandle map, std::string_view name) override {
        // clang-format off
        runMethod("getProperty", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, name);
            callMethod(L, 2, 1);
            getPropertyResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return getPropertyResult;
    }

    [[nodiscard]] haylen::math::Vec2 cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) override {
        haylen::math::Vec2 result{};
        // clang-format off
        runMethod("cellToWorld", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, column);
            haylen::lua::Stack::push(L, row);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::tiled::Maps2DClient::Cell worldToCell(HaylenHandle map, haylen::math::Vec2 position) override {
        haylen::tiled::Maps2DClient::Cell result{};
        // clang-format off
        runMethod("worldToCell", [&](lua_State* L) {
            haylen::lua::Stack::push(L, map);
            haylen::lua::Stack::push(L, position);
            callMethod(L, 2, 1);
            result = readTiledMaps2DCell(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::tiled::Maps2DClient::Cell readTiledMaps2DCell(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tiled::Maps2DClient::Cell result;
        haylen::lua::ContractValues::readField(L, table, "column", [&] { result.column = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "row", [&] { result.row = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::tiled::Maps2DClient::Info readTiledMaps2DInfo(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tiled::Maps2DClient::Info result;
        haylen::lua::ContractValues::readField(L, table, "columns", [&] { result.columns = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rows", [&] { result.rows = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tileSize", [&] { result.tileSize = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "infinite", [&] { result.infinite = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "revision", [&] { result.revision = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::tiled::Maps2DClient::Object readTiledMaps2DObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::tiled::Maps2DClient::Object result;
        haylen::lua::ContractValues::readField(L, table, "id", [&] { result.id = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "size", [&] { result.size = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotation", [&] { result.rotation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gid", [&] { result.gid = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visible", [&] { result.visible = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "properties", [&] { result.properties = haylen::lua::VariantConverter::read(L, -1); });
        return result;
    }

    static void writeTiledMaps2DObject(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::tiled::Maps2DClient::Object value = readTiledMaps2DObject(L, index, storage);
        const HaylenTiledMaps2DObject converted = haylen::tiled::Maps2DClient::Object::toC(value);
        sink.write(sink.user, &converted);
    }

    haylen::core::Variant getPropertyResult;
};

} // namespace haylen::lua::tiled
