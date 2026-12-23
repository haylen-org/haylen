#include "3d/procedural/CityLayout3DBinding.hpp"

#include <optional>
#include <utility>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Random.hpp"
#include "math/MathBinding.hpp"
#include "math/Polygon2DBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::procedural3d::BuildingMesher3D;
using haylen::procedural3d::CityLayout3D;

CityLayout3D CityLayout3DBinding::City::plan(haylen::math::Random& random) const {
    CityLayout3D::Options framed = options;
    framed.outline = outline;
    return CityLayout3D::plan(framed, random);
}

CityLayout3DBinding::City CityLayout3DBinding::readCity(lua_State* L, std::span<const std::string_view> extra) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kCityFields, kRandomFields, extra});
    City city;
    CityLayout3D::Options& options = city.options;
    fields.read("outline", city.outline);
    fields.read("blockArea", options.blockArea);
    fields.read("streetWidth", options.streetWidth);
    fields.read("avenueWidth", options.avenueWidth);
    fields.read("avenues", options.avenues);
    fields.read("sidewalk", options.sidewalk);
    fields.read("lotArea", options.lotArea);
    fields.read("minLotWidth", options.minLotWidth);
    fields.read("variation", options.variation);
    fields.read("irregularity", options.irregularity);
    return city;
}

CityLayout3D::GroundOptions CityLayout3DBinding::readGround(lua_State* L, std::span<const std::string_view> extra) {
    CityLayout3D::GroundOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kGroundFields, extra})) {
        fields->read("curb", options.curb);
    }
    return options;
}

BuildingMesher3D::Options CityLayout3DBinding::readBuilding(lua_State* L, std::span<const std::string_view> extra) {
    BuildingMesher3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kBuildingFields, extra});
    if (!fields) {
        return options;
    }

    fields->read("floors", options.floors);
    fields->read("floorHeight", options.floorHeight);
    fields->read("groundFloorHeight", options.groundFloorHeight);
    if (fields->push("windows")) {
        lua::Table::requireType(L, "windows", LUA_TTABLE);
        const lua::Options rows(L, lua_gettop(L), {kWindowFields});
        BuildingMesher3D::Windows& windows = options.windows.emplace(BuildingMesher3D::Windows{});
        rows.read("size", windows.size);
        rows.read("sill", windows.sill);
        rows.read("spacing", windows.spacing);
        rows.read("margin", windows.margin);
        rows.read("depth", windows.depth);
        rows.read("groundFloor", windows.groundFloor);
        lua_pop(L, 1);
    }
    if (fields->push("roof")) {
        lua::Table::requireType(L, "roof", LUA_TTABLE);
        const lua::Options cover(L, lua_gettop(L), {kRoofFields});
        BuildingMesher3D::Roof& roof = options.roof;
        cover.read("shape", roof.shape);
        cover.read("parapetHeight", roof.parapetHeight);
        cover.read("parapetWidth", roof.parapetWidth);
        cover.read("pitch", roof.pitch);
        cover.read("overhang", roof.overhang);
        cover.read("thickness", roof.thickness);
        lua_pop(L, 1);
    }
    return options;
}

int CityLayout3DBinding::cityLayout(lua_State* L) {
    const City city = readCity(L, {});
    haylen::math::Random local(0);
    lua::Userdata::emplace<CityLayout3D>(L, std::make_shared<CityLayout3D>(city.plan(lua::math::MathBinding::readGenerator(L, 1, local))));
    return 1;
}

int CityLayout3DBinding::cityLayoutAsync(lua_State* L) {
    City city = readCity(L, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua::math::MathBinding::readGenerator(L, 1, local);
    return lua::AsyncJob::share<CityLayout3D>(L, 1, "procedural3d.cityLayoutAsync", [city = std::move(city), random]() mutable { return city.plan(random); });
}

// Raises a building over a floor plan, an outline or a list of outlines, with `buildingMesh(plan, [{floors, floorHeight, groundFloorHeight, windows, roof}])`.
int CityLayout3DBinding::buildingMesh(lua_State* L) {
    const std::vector<std::vector<haylen::math::Vec2>> plan = lua::math::Polygon2DBinding::readShape(L, 1);
    Procedural3DBinding::pushMesh(L, Procedural3DBinding::makeMesh(BuildingMesher3D::build(plan, readBuilding(L, {}))));
    return 1;
}

int CityLayout3DBinding::buildingMeshAsync(lua_State* L) {
    std::vector<std::vector<haylen::math::Vec2>> plan = lua::math::Polygon2DBinding::readShape(L, 1);
    const BuildingMesher3D::Options options = readBuilding(L, lua::Promise::kTieOptions);
    return lua::AsyncJob::run(L, 2, "procedural3d.buildingMeshAsync", [plan = std::move(plan), options] { return Procedural3DBinding::makeMesh(BuildingMesher3D::build(plan, options)); }, &Procedural3DBinding::pushMesh);
}

int CityLayout3DBinding::groundMesh(lua_State* L) {
    const CityLayout3D& city = lua::Userdata::check<CityLayout3D>(L, 1);
    Procedural3DBinding::pushMesh(L, Procedural3DBinding::makeMesh(city.buildGround(readGround(L, {}))));
    return 1;
}

int CityLayout3DBinding::groundMeshAsync(lua_State* L) {
    std::shared_ptr<CityLayout3D> city = lua::Userdata::checkShared<CityLayout3D>(L, 1);
    const CityLayout3D::GroundOptions options = readGround(L, lua::Promise::kTieOptions);
    return lua::AsyncJob::run(L, 2, "procedural3d.groundMeshAsync", [city = std::move(city), options] { return Procedural3DBinding::makeMesh(city->buildGround(options)); }, &Procedural3DBinding::pushMesh);
}

int CityLayout3DBinding::streets(lua_State* L) {
    const CityLayout3D& city = lua::Userdata::check<CityLayout3D>(L, 1);
    lua_createtable(L, static_cast<int>(city.streets.size()), 0);
    lua_Integer count = 0;
    for (const CityLayout3D::Street& street : city.streets) {
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, street.from);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, street.to);
        lua_setfield(L, -2, "to");
        lua::Stack::push(L, street.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, street.outline);
        lua_setfield(L, -2, "outline");
        lua_rawseti(L, -2, ++count);
    }
    return 1;
}

int CityLayout3DBinding::blocks(lua_State* L) {
    const CityLayout3D& city = lua::Userdata::check<CityLayout3D>(L, 1);
    lua_createtable(L, static_cast<int>(city.blocks.size()), 0);
    lua_Integer count = 0;
    for (const CityLayout3D::Block& block : city.blocks) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, block.outline);
        lua_setfield(L, -2, "outline");
        lua::Stack::push(L, block.yard);
        lua_setfield(L, -2, "yard");
        lua_rawseti(L, -2, ++count);
    }
    return 1;
}

// Lists the lots, whose blocks and fronts are numbers from 1, as Lua counts its lists.
int CityLayout3DBinding::lots(lua_State* L) {
    const CityLayout3D& city = lua::Userdata::check<CityLayout3D>(L, 1);
    lua_createtable(L, static_cast<int>(city.lots.size()), 0);
    lua_Integer count = 0;
    for (const CityLayout3D::Lot& lot : city.lots) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, lot.outline);
        lua_setfield(L, -2, "outline");
        lua_pushinteger(L, static_cast<lua_Integer>(lot.block) + 1);
        lua_setfield(L, -2, "block");
        lua_pushinteger(L, static_cast<lua_Integer>(lot.front) + 1);
        lua_setfield(L, -2, "front");
        lua_rawseti(L, -2, ++count);
    }
    return 1;
}

void CityLayout3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"cityLayout", &lua::Binding::native<&cityLayout>},
        {"cityLayoutAsync", &lua::Binding::native<&cityLayoutAsync>},
        {"buildingMesh", &lua::Binding::native<&buildingMesh>},
        {"buildingMeshAsync", &lua::Binding::native<&buildingMeshAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void CityLayout3DBinding::install(lua_State* L) {
    lua::ClassBuilder<CityLayout3D>(L).function("streets", &lua::Binding::native<&streets>).function("blocks", &lua::Binding::native<&blocks>).function("lots", &lua::Binding::native<&lots>).function("groundMesh", &lua::Binding::native<&groundMesh>).function("groundMeshAsync", &lua::Binding::native<&groundMeshAsync>).install();
}

} // namespace haylen::lua::procedural3d
