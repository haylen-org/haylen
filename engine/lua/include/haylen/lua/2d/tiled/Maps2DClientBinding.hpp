// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1717147d390c84591ac8c40caf1de848edfc54ee39a99253dd318233a0ac95ca`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"

namespace haylen::lua::tiled {

// The client of the service `haylen.tiled.Maps2D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The maps that plugins hold, each one an asset of the type `tiled` that the cache shares with every other load of its file and that stays loaded until it is released or its owner ends.
class Maps2DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.tiled.Maps2D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 11> methods{{
            {"load", &load},
            {"release", &release},
            {"getInstance", &getInstance},
            {"getInfo", &getInfo},
            {"getTile", &getTile},
            {"setTile", &setTile},
            {"getObjects", &getObjects},
            {"getProperty", &getProperty},
            {"cellToWorld", &cellToWorld},
            {"worldToCell", &worldToCell},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int load(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.load(path, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.release(map);
            return 0;
        });
        // clang-format on
    }

    static int getInstance(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getInstance(map);
            haylen::lua::ContractValues::pushInstance(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInfo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getInfo(map);
            pushTiledMaps2DInfo(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTile(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto layer = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto column = haylen::lua::Stack::read<std::int32_t>(L, 4);
            const auto row = haylen::lua::Stack::read<std::int32_t>(L, 5);
            const auto result = client.getTile(map, layer, column, row);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setTile(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto layer = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto column = haylen::lua::Stack::read<std::int32_t>(L, 4);
            const auto row = haylen::lua::Stack::read<std::int32_t>(L, 5);
            const auto gid = haylen::lua::Stack::read<std::uint32_t>(L, 6);
            client.setTile(map, layer, column, row, gid);
            return 0;
        });
        // clang-format on
    }

    static int getObjects(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto layer = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto objects = haylen::lua::ContractValues::readSink(L, 4, &pushCTiledMaps2DObject, storage);
            client.getObjects(map, layer, objects);
            return 0;
        });
        // clang-format on
    }

    static int getProperty(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getProperty(map, name);
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cellToWorld(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto column = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto row = haylen::lua::Stack::read<std::int32_t>(L, 4);
            const auto result = client.cellToWorld(map, column, row);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int worldToCell(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::tiled::Maps2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto map = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto position = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto result = client.worldToCell(map, position);
            pushTiledMaps2DCell(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCTiledMaps2DObject(lua_State* L, const void* value) {
        pushTiledMaps2DObject(L, haylen::core::ContractStruct::read<haylen::tiled::Maps2DClient::Object>(value));
    }

    static void pushTiledMaps2DCell(lua_State* L, const haylen::tiled::Maps2DClient::Cell& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.column);
        lua_setfield(L, -2, "column");
        haylen::lua::Stack::push(L, value.row);
        lua_setfield(L, -2, "row");
    }

    static void pushTiledMaps2DInfo(lua_State* L, const haylen::tiled::Maps2DClient::Info& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.columns);
        lua_setfield(L, -2, "columns");
        haylen::lua::Stack::push(L, value.rows);
        lua_setfield(L, -2, "rows");
        haylen::lua::Stack::push(L, value.tileSize);
        lua_setfield(L, -2, "tileSize");
        haylen::lua::Stack::push(L, value.infinite);
        lua_setfield(L, -2, "infinite");
        haylen::lua::Stack::push(L, value.revision);
        lua_setfield(L, -2, "revision");
    }

    static void pushTiledMaps2DObject(lua_State* L, const haylen::tiled::Maps2DClient::Object& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
        haylen::lua::Stack::push(L, value.gid);
        lua_setfield(L, -2, "gid");
        haylen::lua::Stack::push(L, value.visible);
        lua_setfield(L, -2, "visible");
        haylen::lua::VariantConverter::push(L, value.properties);
        lua_setfield(L, -2, "properties");
    }
};

} // namespace haylen::lua::tiled
