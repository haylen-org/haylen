#include "3d/graphics/Primitives3DBinding.hpp"

#include <lua.hpp>

#include <limits>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "math/Curve3DBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::Primitives3D;

bool Primitives3DBinding::takeOptions(lua_State* L, int index, std::span<const std::string_view> fields) {
    if (lua_isnoneornil(L, index)) {
        return false;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {fields});
    return true;
}

int Primitives3DBinding::pushData(lua_State* L, MeshData3D data) {
    lua::Userdata::emplace<MeshData3D>(L, std::move(data));
    return 1;
}

// Pushes the ends of the segments as one list of points, two for each segment.
void Primitives3DBinding::pushSegments(lua_State* L, std::span<const haylen::math::Vec3> points) {
    lua_createtable(L, static_cast<int>(points.size()), 0);
    for (std::size_t point = 0; point < points.size(); ++point) {
        lua::Stack::push(L, points[point]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(point + 1));
    }
}

int Primitives3DBinding::box(lua_State* L) {
    Primitives3D::BoxOptions options;
    if (takeOptions(L, 1, kBoxFields)) {
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "widthSegments", options.widthSegments);
        lua::Table::readField(L, 1, "heightSegments", options.heightSegments);
        lua::Table::readField(L, 1, "depthSegments", options.depthSegments);
        lua::Table::readField(L, 1, "inward", options.inward);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::box(options));
}

int Primitives3DBinding::roundedBox(lua_State* L) {
    Primitives3D::RoundedBoxOptions options;
    if (takeOptions(L, 1, kRoundedBoxFields)) {
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "segments", options.segments);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::roundedBox(options));
}

int Primitives3DBinding::sphere(lua_State* L) {
    Primitives3D::SphereOptions options;
    if (takeOptions(L, 1, kSphereFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "widthSegments", options.widthSegments);
        lua::Table::readField(L, 1, "heightSegments", options.heightSegments);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::sphere(options));
}

int Primitives3DBinding::icosphere(lua_State* L) {
    Primitives3D::IcosphereOptions options;
    if (takeOptions(L, 1, kIcosphereFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "subdivisions", options.subdivisions);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::icosphere(options));
}

int Primitives3DBinding::capsule(lua_State* L) {
    Primitives3D::CapsuleOptions options;
    if (takeOptions(L, 1, kCapsuleFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "height", options.height);
        lua::Table::readField(L, 1, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 1, "capSegments", options.capSegments);
        lua::Table::readField(L, 1, "heightSegments", options.heightSegments);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::capsule(options));
}

int Primitives3DBinding::cylinder(lua_State* L) {
    Primitives3D::CylinderOptions options;
    if (takeOptions(L, 1, kCylinderFields)) {
        lua::Table::readField(L, 1, "topRadius", options.topRadius);
        lua::Table::readField(L, 1, "bottomRadius", options.bottomRadius);
        lua::Table::readField(L, 1, "height", options.height);
        lua::Table::readField(L, 1, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 1, "heightSegments", options.heightSegments);
        lua::Table::readField(L, 1, "capped", options.capped);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::cylinder(options));
}

int Primitives3DBinding::prism(lua_State* L) {
    Primitives3D::PrismOptions options;
    if (takeOptions(L, 1, kPrismFields)) {
        lua::Table::readField(L, 1, "sides", options.sides);
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "height", options.height);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::prism(options));
}

int Primitives3DBinding::plane(lua_State* L) {
    Primitives3D::PlaneOptions options;
    if (takeOptions(L, 1, kPlaneFields)) {
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "widthSegments", options.widthSegments);
        lua::Table::readField(L, 1, "depthSegments", options.depthSegments);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::plane(options));
}

int Primitives3DBinding::quad(lua_State* L) {
    Primitives3D::QuadOptions options;
    if (takeOptions(L, 1, kQuadFields)) {
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::quad(options));
}

int Primitives3DBinding::ring(lua_State* L) {
    Primitives3D::RingOptions options;
    if (takeOptions(L, 1, kRingFields)) {
        lua::Table::readField(L, 1, "innerRadius", options.innerRadius);
        lua::Table::readField(L, 1, "outerRadius", options.outerRadius);
        lua::Table::readField(L, 1, "thetaSegments", options.thetaSegments);
        lua::Table::readField(L, 1, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 1, "thetaStart", options.thetaStart);
        lua::Table::readField(L, 1, "thetaLength", options.thetaLength);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::ring(options));
}

int Primitives3DBinding::torus(lua_State* L) {
    Primitives3D::TorusOptions options;
    if (takeOptions(L, 1, kTorusFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "tube", options.tube);
        lua::Table::readField(L, 1, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 1, "tubularSegments", options.tubularSegments);
        lua::Table::readField(L, 1, "arc", options.arc);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::torus(options));
}

int Primitives3DBinding::torusKnot(lua_State* L) {
    Primitives3D::TorusKnotOptions options;
    if (takeOptions(L, 1, kTorusKnotFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "tube", options.tube);
        lua::Table::readField(L, 1, "tubularSegments", options.tubularSegments);
        lua::Table::readField(L, 1, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 1, "p", options.p);
        lua::Table::readField(L, 1, "q", options.q);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::torusKnot(options));
}

template <auto Make> int Primitives3DBinding::solid(lua_State* L) {
    Primitives3D::PolyhedronOptions options;
    if (takeOptions(L, 1, kPolyhedronFields)) {
        lua::Table::readField(L, 1, "radius", options.radius);
        lua::Table::readField(L, 1, "subdivisions", options.subdivisions);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Make(options));
}

int Primitives3DBinding::teapot(lua_State* L) {
    Primitives3D::TeapotOptions options;
    if (takeOptions(L, 1, kTeapotFields)) {
        lua::Table::readField(L, 1, "size", options.size);
        lua::Table::readField(L, 1, "segments", options.segments);
        lua::Table::readField(L, 1, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::teapot(options));
}

// Takes `polyhedron(vertices, faces[, options])`, whose faces list the vertices of each face counting from 1.
int Primitives3DBinding::polyhedron(lua_State* L) {
    Primitives3D::CustomPolyhedronOptions options;
    options.vertices = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1);
    const auto faces = lua::Stack::read<std::vector<std::vector<lua_Integer>>>(L, 2);
    for (const std::vector<lua_Integer>& face : faces) {
        std::vector<std::uint32_t> corners{};
        for (const lua_Integer corner : face) {
            if (corner < 1 || corner > std::numeric_limits<std::uint32_t>::max()) {
                throw std::invalid_argument("The faces of a polyhedron name its vertices counting from 1.");
            }
            corners.push_back(static_cast<std::uint32_t>(corner - 1));
        }
        options.faces.push_back(std::move(corners));
    }

    if (takeOptions(L, 3, kPolyhedronFields)) {
        lua::Table::readField(L, 3, "radius", options.radius);
        lua::Table::readField(L, 3, "subdivisions", options.subdivisions);
        lua::Table::readField(L, 3, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::polyhedron(options));
}

Primitives3D::SurfaceOptions Primitives3DBinding::readSurface(lua_State* L, int index) {
    Primitives3D::SurfaceOptions options;
    if (takeOptions(L, index, kSurfaceFields)) {
        lua::Table::readField(L, index, "columns", options.columns);
        lua::Table::readField(L, index, "rows", options.rows);
        lua::Table::readField(L, index, "smoothingAngle", options.smoothingAngle);
        lua::Table::readField(L, index, "tangents", options.tangents);
    }
    return options;
}

int Primitives3DBinding::surface(lua_State* L) {
    const auto points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1);
    return pushData(L, Primitives3D::surface(points, readSurface(L, 2)));
}

// Calls the function once with a float buffer of every pair of texture coordinates of the grid, rows from the first, and a float buffer of three floats for each point that it fills, so a surface of any size takes one call into Lua.
int Primitives3DBinding::parametric(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    const Primitives3D::SurfaceOptions options = readSurface(L, 2);
    if (options.columns < 1 || options.rows < 1 || static_cast<std::size_t>(options.columns + 1) * static_cast<std::size_t>(options.rows + 1) > Primitives3D::kMaxVertices) {
        throw std::invalid_argument("A parametric surface needs 1 or more columns and rows, and at most 16777216 points.");
    }

    const std::size_t count = static_cast<std::size_t>(options.columns + 1) * static_cast<std::size_t>(options.rows + 1);
    lua_pushvalue(L, 1);
    haylen::core::FloatBuffer& uvs = *lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::make_shared<haylen::core::FloatBuffer>(count * 2));
    haylen::core::FloatBuffer& positions = *lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::make_shared<haylen::core::FloatBuffer>(count * 3));
    lua_pushvalue(L, -1);
    lua_insert(L, -4);
    const std::span<float> pairs = uvs.getValues();
    for (int row = 0; row <= options.rows; ++row) {
        for (int column = 0; column <= options.columns; ++column) {
            const std::size_t point = static_cast<std::size_t>(row) * static_cast<std::size_t>(options.columns + 1) + static_cast<std::size_t>(column);
            pairs[point * 2] = static_cast<float>(column) / static_cast<float>(options.columns);
            pairs[point * 2 + 1] = static_cast<float>(row) / static_cast<float>(options.rows);
        }
    }

    lua_call(L, 2, 0);
    const std::span<const float> values = positions.getValues();
    std::vector<haylen::math::Vec3> points(count);
    for (std::size_t point = 0; point < count; ++point) {
        points[point] = {values[point * 3], values[point * 3 + 1], values[point * 3 + 2]};
    }
    return pushData(L, Primitives3D::surface(points, options));
}

int Primitives3DBinding::shape(lua_State* L) {
    const auto outlines = lua::Stack::read<std::vector<std::vector<haylen::math::Vec2>>>(L, 1);
    Primitives3D::ShapeOptions options;
    if (takeOptions(L, 2, kShapeFields)) {
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::shape(outlines, options));
}

int Primitives3DBinding::extrude(lua_State* L) {
    const auto outlines = lua::Stack::read<std::vector<std::vector<haylen::math::Vec2>>>(L, 1);
    Primitives3D::ExtrudeOptions options;
    if (takeOptions(L, 2, kExtrudeFields)) {
        lua::Table::readField(L, 2, "depth", options.depth);
        lua::Table::readField(L, 2, "steps", options.steps);
        lua::Table::readField(L, 2, "bevelThickness", options.bevelThickness);
        lua::Table::readField(L, 2, "bevelSize", options.bevelSize);
        lua::Table::readField(L, 2, "bevelSegments", options.bevelSegments);
        lua::Table::readField(L, 2, "capped", options.capped);
        lua::Table::readField(L, 2, "smoothingAngle", options.smoothingAngle);
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::extrude(outlines, options));
}

int Primitives3DBinding::lathe(lua_State* L) {
    const auto points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1);
    Primitives3D::LatheOptions options;
    if (takeOptions(L, 2, kLatheFields)) {
        lua::Table::readField(L, 2, "segments", options.segments);
        lua::Table::readField(L, 2, "phiStart", options.phiStart);
        lua::Table::readField(L, 2, "phiLength", options.phiLength);
        lua::Table::readField(L, 2, "capped", options.capped);
        lua::Table::readField(L, 2, "smoothingAngle", options.smoothingAngle);
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::lathe(points, options));
}

int Primitives3DBinding::tube(lua_State* L) {
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 1);
    Primitives3D::TubeOptions options;
    if (takeOptions(L, 2, kTubeFields)) {
        lua::Table::readField(L, 2, "tubularSegments", options.tubularSegments);
        lua::Table::readField(L, 2, "radius", options.radius);
        lua::Table::readField(L, 2, "radialSegments", options.radialSegments);
        lua::Table::readField(L, 2, "capped", options.capped);
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::tube(curve, options));
}

int Primitives3DBinding::sweep(lua_State* L) {
    const auto profile = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1);
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 2);
    Primitives3D::SweepOptions options;
    if (takeOptions(L, 3, kSweepFields)) {
        lua::Table::readField(L, 3, "segments", options.segments);
        lua::Table::readField(L, 3, "capped", options.capped);
        lua::Table::readField(L, 3, "smoothingAngle", options.smoothingAngle);
        lua::Table::readField(L, 3, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::sweep(profile, curve, options));
}

int Primitives3DBinding::loft(lua_State* L) {
    const auto profiles = lua::Stack::read<std::vector<std::vector<haylen::math::Vec3>>>(L, 1);
    Primitives3D::LoftOptions options;
    if (takeOptions(L, 2, kLoftFields)) {
        lua::Table::readField(L, 2, "capped", options.capped);
        lua::Table::readField(L, 2, "smoothingAngle", options.smoothingAngle);
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::loft(profiles, options));
}

int Primitives3DBinding::nurbs(lua_State* L) {
    const haylen::math::NurbsSurface& source = lua::Userdata::check<haylen::math::NurbsSurface>(L, 1);
    Primitives3D::NurbsOptions options;
    if (takeOptions(L, 2, kNurbsFields)) {
        lua::Table::readField(L, 2, "segmentsU", options.segmentsU);
        lua::Table::readField(L, 2, "segmentsV", options.segmentsV);
        lua::Table::readField(L, 2, "tangents", options.tangents);
    }
    return pushData(L, Primitives3D::nurbs(source, options));
}

int Primitives3DBinding::edges(lua_State* L) {
    const MeshData3D& data = lua::Userdata::check<MeshData3D>(L, 1);
    const auto threshold = static_cast<float>(luaL_optnumber(L, 2, 0.0174533));
    pushSegments(L, Primitives3D::edges(data, threshold));
    return 1;
}

int Primitives3DBinding::wireframe(lua_State* L) {
    pushSegments(L, Primitives3D::wireframe(lua::Userdata::check<MeshData3D>(L, 1)));
    return 1;
}

void Primitives3DBinding::push(lua_State* L) {
    const luaL_Reg functions[] = {
        {"box", &lua::Binding::native<&box>}, {"roundedBox", &lua::Binding::native<&roundedBox>}, {"sphere", &lua::Binding::native<&sphere>}, {"icosphere", &lua::Binding::native<&icosphere>}, {"capsule", &lua::Binding::native<&capsule>}, {"cylinder", &lua::Binding::native<&cylinder>}, {"prism", &lua::Binding::native<&prism>}, {"plane", &lua::Binding::native<&plane>}, {"quad", &lua::Binding::native<&quad>}, {"ring", &lua::Binding::native<&ring>}, {"torus", &lua::Binding::native<&torus>}, {"torusKnot", &lua::Binding::native<&torusKnot>}, {"tetrahedron", &lua::Binding::native<&solid<&Primitives3D::tetrahedron>>}, {"octahedron", &lua::Binding::native<&solid<&Primitives3D::octahedron>>}, {"dodecahedron", &lua::Binding::native<&solid<&Primitives3D::dodecahedron>>}, {"icosahedron", &lua::Binding::native<&solid<&Primitives3D::icosahedron>>}, {"teapot", &lua::Binding::native<&teapot>}, {"polyhedron", &lua::Binding::native<&polyhedron>}, {"surface", &lua::Binding::native<&surface>}, {"parametric", &lua::Binding::native<&parametric>}, {"shape", &lua::Binding::native<&shape>}, {"extrude", &lua::Binding::native<&extrude>}, {"lathe", &lua::Binding::native<&lathe>}, {"tube", &lua::Binding::native<&tube>}, {"sweep", &lua::Binding::native<&sweep>}, {"loft", &lua::Binding::native<&loft>}, {"nurbs", &lua::Binding::native<&nurbs>}, {"edges", &lua::Binding::native<&edges>}, {"wireframe", &lua::Binding::native<&wireframe>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
}

} // namespace haylen::lua::graphics3d
