#include "3d/navigation/SourceGeometry3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/navigation/NavigationOptions3D.hpp"
#include "3d/spatial/MeshBvh3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::navigation3d {

haylen::navigation3d::SourceGeometry3D& SourceGeometry3DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 1);
}

std::string SourceGeometry3DBinding::readArea(lua_State* L, int index) {
    std::string area(haylen::navigation3d::SourceGeometry3D::kGround);
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kAreaField});
        fields.read("area", area);
    }

    return area;
}

std::vector<haylen::math::Vec3> SourceGeometry3DBinding::readPoints(lua_State* L, int index) {
    const std::vector<float> values = lua::spatial3d::MeshBvh3DBinding::readPositions(L, index);
    std::vector<haylen::math::Vec3> points;
    points.reserve(values.size() / 3);
    for (std::size_t point = 0; point + 2 < values.size(); point += 3) {
        points.push_back({values[point], values[point + 1], values[point + 2]});
    }

    return points;
}

int SourceGeometry3DBinding::create(lua_State* L) {
    lua::Userdata::emplace<haylen::navigation3d::SourceGeometry3D>(L, std::make_shared<haylen::navigation3d::SourceGeometry3D>());
    return 1;
}

// Adds a mesh with `addMesh(positions[, indices][, options])`, whose options are `transform` and `area`.
int SourceGeometry3DBinding::addMesh(lua_State* L) {
    haylen::navigation3d::SourceGeometry3D& self = check(L);
    const std::vector<haylen::math::Vec3> positions = readPoints(L, 2);
    const std::vector<std::uint32_t> indices = lua::spatial3d::MeshBvh3DBinding::readIndices(L, 3, positions.size());
    haylen::math::Mat4 transform = haylen::math::Mat4::identity();
    std::string area(haylen::navigation3d::SourceGeometry3D::kGround);
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kMeshFields});
        fields.read("transform", transform);
        fields.read("area", area);
    }

    self.addMesh(positions, indices, transform, area);
    return 0;
}

int SourceGeometry3DBinding::addBox(lua_State* L) {
    check(L).addBox(lua::Stack::read<haylen::math::Obb3D>(L, 2), readArea(L, 3));
    return 0;
}

int SourceGeometry3DBinding::addSphere(lua_State* L) {
    check(L).addSphere(lua::Stack::read<haylen::math::Sphere3D>(L, 2), readArea(L, 3));
    return 0;
}

int SourceGeometry3DBinding::addCapsule(lua_State* L) {
    check(L).addCapsule(lua::Stack::read<haylen::math::Capsule3D>(L, 2), readArea(L, 3));
    return 0;
}

// Adds a cylinder between the centers of its caps with `addCylinder(start, end, radius[, options])`.
int SourceGeometry3DBinding::addCylinder(lua_State* L) {
    check(L).addCylinder(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), readArea(L, 5));
    return 0;
}

// Adds terrain with `addHeightfield(heights, columns, rows[, options])`, whose heights are a float buffer or a list of numbers, row by row, and whose options are `origin`, `spacing` and `area`.
int SourceGeometry3DBinding::addHeightfield(lua_State* L) {
    haylen::navigation3d::SourceGeometry3D& self = check(L);
    haylen::navigation3d::SourceGeometry3D::Heightfield terrain;
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        const std::span<const float> values = buffer->getValues();
        terrain.heights.assign(values.begin(), values.end());
    } else {
        terrain.heights = lua::Stack::read<std::vector<float>>(L, 2);
    }

    terrain.columns = lua::Stack::read<std::size_t>(L, 3);
    terrain.rows = lua::Stack::read<std::size_t>(L, 4);
    std::string area(haylen::navigation3d::SourceGeometry3D::kGround);
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kHeightfieldFields});
        fields.read("origin", terrain.origin);
        fields.read("spacing", terrain.spacing);
        fields.read("area", area);
    }

    self.addHeightfield(terrain, area);
    return 0;
}

// Marks an area with `addVolume(outline, bottom, top[, options])`, whose outline is a list of points on the ground.
int SourceGeometry3DBinding::addVolume(lua_State* L) {
    haylen::navigation3d::SourceGeometry3D& self = check(L);
    haylen::navigation3d::SourceGeometry3D::Volume volume{.outline = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 2), .bottom = lua::Stack::read<float>(L, 3), .top = lua::Stack::read<float>(L, 4), .area = readArea(L, 5)};
    self.addVolume(volume);
    return 0;
}

// Adds a link with `addLink(start, end[, options])`, whose options are `radius`, `bidirectional`, `kind` and `area`.
int SourceGeometry3DBinding::addLink(lua_State* L) {
    check(L).addLink(NavigationOptions3D::readLink(L, 2, 3, 4));
    return 0;
}

int SourceGeometry3DBinding::areas(lua_State* L) {
    lua::Stack::push(L, check(L).getAreas());
    return 1;
}

int SourceGeometry3DBinding::bounds(lua_State* L) {
    const haylen::navigation3d::SourceGeometry3D& self = check(L);
    if (self.isEmpty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, self.getBounds());
    return 1;
}

int SourceGeometry3DBinding::triangleCount(lua_State* L) {
    lua::Stack::push(L, check(L).getTriangleCount());
    return 1;
}

int SourceGeometry3DBinding::vertexCount(lua_State* L) {
    lua::Stack::push(L, check(L).getVertices().size() / 3);
    return 1;
}

// Copies the vertices into a float buffer with `readVertices(buffer[, first])`, three floats for each vertex.
int SourceGeometry3DBinding::readVertices(lua_State* L) {
    const std::vector<float>& vertices = check(L).getVertices();
    const std::span<float> values = lua::core::FloatBufferBinding::readRange(L, 2);
    if (values.size() < vertices.size()) {
        throw std::invalid_argument(std::format("The vertices of the geometry take {} floats, three for each vertex, and the values hold {}.", vertices.size(), values.size()));
    }

    std::ranges::copy(vertices, values.begin());
    return 0;
}

// Returns the vertices of every triangle with `triangles()`, three numbers from 1 for each triangle in one list.
int SourceGeometry3DBinding::triangles(lua_State* L) {
    const std::vector<std::int32_t>& corners = check(L).getTriangles();
    lua_createtable(L, static_cast<int>(corners.size()), 0);
    for (std::size_t place = 0; place < corners.size(); ++place) {
        lua_pushinteger(L, static_cast<lua_Integer>(corners[place]) + 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int SourceGeometry3DBinding::triangleAreas(lua_State* L) {
    const haylen::navigation3d::SourceGeometry3D& self = check(L);
    const std::vector<std::uint8_t>& areas = self.getTriangleAreas();
    lua_createtable(L, static_cast<int>(areas.size()), 0);
    for (std::size_t place = 0; place < areas.size(); ++place) {
        pushArea(L, self, areas[place]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

// Returns every volume with `volumes()` as `{outline, bottom, top, area}`, whose outline holds its points at its bottom.
int SourceGeometry3DBinding::volumes(lua_State* L) {
    const haylen::navigation3d::SourceGeometry3D& self = check(L);
    const std::vector<haylen::navigation3d::SourceGeometry3D::MarkedVolume>& marked = self.getVolumes();
    lua_createtable(L, static_cast<int>(marked.size()), 0);
    for (std::size_t place = 0; place < marked.size(); ++place) {
        const haylen::navigation3d::SourceGeometry3D::MarkedVolume& volume = marked[place];
        lua_createtable(L, 0, 4);
        lua_createtable(L, static_cast<int>(volume.outline.size() / 3), 0);
        for (std::size_t point = 0; point + 2 < volume.outline.size(); point += 3) {
            lua::Stack::push(L, haylen::math::Vec3{volume.outline[point], volume.outline[point + 1], volume.outline[point + 2]});
            lua_rawseti(L, -2, static_cast<lua_Integer>(point / 3 + 1));
        }

        lua_setfield(L, -2, "outline");
        lua::Stack::push(L, volume.bottom);
        lua_setfield(L, -2, "bottom");
        lua::Stack::push(L, volume.top);
        lua_setfield(L, -2, "top");
        pushArea(L, self, volume.area);
        lua_setfield(L, -2, "area");
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

int SourceGeometry3DBinding::links(lua_State* L) {
    const std::vector<haylen::navigation3d::NavLink3D>& found = check(L).getLinks();
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t place = 0; place < found.size(); ++place) {
        NavigationOptions3D::pushLink(L, found[place]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

// Pushes the name of an area, `none` for the area that agents never walk.
void SourceGeometry3DBinding::pushArea(lua_State* L, const haylen::navigation3d::SourceGeometry3D& self, std::uint8_t area) {
    if (area == haylen::navigation3d::SourceGeometry3D::kNoneArea) {
        lua::Stack::push(L, haylen::navigation3d::SourceGeometry3D::kNone);
        return;
    }

    lua::Stack::push(L, std::string_view(self.getAreas()[area - 1]));
}

void SourceGeometry3DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::navigation3d::SourceGeometry3D>(L).function("addMesh", &lua::Binding::native<&addMesh>).function("addBox", &lua::Binding::native<&addBox>).function("addSphere", &lua::Binding::native<&addSphere>).function("addCapsule", &lua::Binding::native<&addCapsule>).function("addCylinder", &lua::Binding::native<&addCylinder>).function("addHeightfield", &lua::Binding::native<&addHeightfield>).function("addVolume", &lua::Binding::native<&addVolume>).function("addLink", &lua::Binding::native<&addLink>).property("areas", &lua::Binding::native<&areas>).property("bounds", &lua::Binding::native<&bounds>).property("triangleCount", &lua::Binding::native<&triangleCount>).property("vertexCount", &lua::Binding::native<&vertexCount>).function("readVertices", &lua::Binding::native<&readVertices>).function("triangles", &lua::Binding::native<&triangles>).function("triangleAreas", &lua::Binding::native<&triangleAreas>).function("volumes", &lua::Binding::native<&volumes>).function("links", &lua::Binding::native<&links>).install();
}

} // namespace haylen::lua::navigation3d
