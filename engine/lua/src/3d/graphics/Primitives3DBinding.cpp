#include "3d/graphics/Primitives3DBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Style.hpp"
#include "math/Curve3DBinding.hpp"
#include "text/FontBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::Primitives3D;

int Primitives3DBinding::pushData(lua_State* L, MeshData3D data) {
    lua::Userdata::emplace<MeshData3D>(L, std::make_shared<MeshData3D>(std::move(data)));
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
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kBoxFields})) {
        fields->read("size", options.size);
        fields->read("widthSegments", options.widthSegments);
        fields->read("heightSegments", options.heightSegments);
        fields->read("depthSegments", options.depthSegments);
        fields->read("inward", options.inward);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::box(options));
}

int Primitives3DBinding::roundedBox(lua_State* L) {
    Primitives3D::RoundedBoxOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kRoundedBoxFields})) {
        fields->read("size", options.size);
        fields->read("radius", options.radius);
        fields->read("segments", options.segments);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::roundedBox(options));
}

int Primitives3DBinding::sphere(lua_State* L) {
    Primitives3D::SphereOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kSphereFields})) {
        fields->read("radius", options.radius);
        fields->read("widthSegments", options.widthSegments);
        fields->read("heightSegments", options.heightSegments);
        fields->read("arc", options.arc);
        fields->read("inward", options.inward);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::sphere(options));
}

int Primitives3DBinding::icosphere(lua_State* L) {
    Primitives3D::IcosphereOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kIcosphereFields})) {
        fields->read("radius", options.radius);
        fields->read("subdivisions", options.subdivisions);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::icosphere(options));
}

int Primitives3DBinding::capsule(lua_State* L) {
    Primitives3D::CapsuleOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kCapsuleFields})) {
        fields->read("radius", options.radius);
        fields->read("height", options.height);
        fields->read("radialSegments", options.radialSegments);
        fields->read("capSegments", options.capSegments);
        fields->read("heightSegments", options.heightSegments);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::capsule(options));
}

int Primitives3DBinding::cylinder(lua_State* L) {
    Primitives3D::CylinderOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kCylinderFields})) {
        fields->read("topRadius", options.topRadius);
        fields->read("bottomRadius", options.bottomRadius);
        fields->read("height", options.height);
        fields->read("radialSegments", options.radialSegments);
        fields->read("heightSegments", options.heightSegments);
        fields->read("capped", options.capped);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::cylinder(options));
}

int Primitives3DBinding::prism(lua_State* L) {
    Primitives3D::PrismOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kPrismFields})) {
        fields->read("sides", options.sides);
        fields->read("radius", options.radius);
        fields->read("height", options.height);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::prism(options));
}

int Primitives3DBinding::plane(lua_State* L) {
    Primitives3D::PlaneOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kPlaneFields})) {
        fields->read("size", options.size);
        fields->read("widthSegments", options.widthSegments);
        fields->read("depthSegments", options.depthSegments);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::plane(options));
}

int Primitives3DBinding::quad(lua_State* L) {
    Primitives3D::QuadOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kQuadFields})) {
        fields->read("size", options.size);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::quad(options));
}

int Primitives3DBinding::ring(lua_State* L) {
    Primitives3D::RingOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kRingFields})) {
        fields->read("innerRadius", options.innerRadius);
        fields->read("outerRadius", options.outerRadius);
        fields->read("thetaSegments", options.thetaSegments);
        fields->read("radialSegments", options.radialSegments);
        fields->read("thetaStart", options.thetaStart);
        fields->read("thetaLength", options.thetaLength);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::ring(options));
}

int Primitives3DBinding::torus(lua_State* L) {
    Primitives3D::TorusOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTorusFields})) {
        fields->read("radius", options.radius);
        fields->read("tube", options.tube);
        fields->read("radialSegments", options.radialSegments);
        fields->read("tubularSegments", options.tubularSegments);
        fields->read("arc", options.arc);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::torus(options));
}

int Primitives3DBinding::torusKnot(lua_State* L) {
    Primitives3D::TorusKnotOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTorusKnotFields})) {
        fields->read("radius", options.radius);
        fields->read("tube", options.tube);
        fields->read("tubularSegments", options.tubularSegments);
        fields->read("radialSegments", options.radialSegments);
        fields->read("p", options.p);
        fields->read("q", options.q);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::torusKnot(options));
}

template <auto Make> int Primitives3DBinding::solid(lua_State* L) {
    Primitives3D::PolyhedronOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kPolyhedronFields})) {
        fields->read("radius", options.radius);
        fields->read("subdivisions", options.subdivisions);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Make(options));
}

int Primitives3DBinding::teapot(lua_State* L) {
    Primitives3D::TeapotOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kTeapotFields})) {
        fields->read("size", options.size);
        fields->read("segments", options.segments);
        fields->read("tangents", options.tangents);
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

    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kPolyhedronFields})) {
        fields->read("radius", options.radius);
        fields->read("subdivisions", options.subdivisions);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::polyhedron(options));
}

Primitives3D::SurfaceOptions Primitives3DBinding::readSurface(lua_State* L, int index) {
    Primitives3D::SurfaceOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kSurfaceFields})) {
        fields->read("columns", options.columns);
        fields->read("rows", options.rows);
        fields->read("smoothingAngle", options.smoothingAngle);
        fields->read("tangents", options.tangents);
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
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kShapeFields})) {
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::shape(outlines, options));
}

int Primitives3DBinding::extrude(lua_State* L) {
    const auto outlines = lua::Stack::read<std::vector<std::vector<haylen::math::Vec2>>>(L, 1);
    Primitives3D::ExtrudeOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kExtrudeFields})) {
        readExtrude(*fields, options);
    }
    return pushData(L, Primitives3D::extrude(outlines, options));
}

void Primitives3DBinding::readExtrude(const lua::Options& fields, Primitives3D::ExtrudeOptions& options) {
    fields.read("depth", options.depth);
    fields.read("steps", options.steps);
    fields.read("bevelThickness", options.bevelThickness);
    fields.read("bevelSize", options.bevelSize);
    fields.read("bevelSegments", options.bevelSegments);
    fields.read("capped", options.capped);
    fields.read("smoothingAngle", options.smoothingAngle);
    fields.read("tangents", options.tangents);
}

// Raises a text with `text(font or family, text, {size = 1, style, anchor, tolerance} and the options of extrude)`, whose size is the meters that the size of the style takes.
int Primitives3DBinding::text(lua_State* L) {
    const std::shared_ptr<haylen::text::FontFamily> family = text::FontBinding::readFamily(L, 1);
    Primitives3D::TextOptions options;
    haylen::text::Style style;
    float size = 1.0F;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kTextFields, kExtrudeFields})) {
        fields->read("size", size);
        fields->read("anchor", options.anchor);
        fields->read("tolerance", options.tolerance);
        readExtrude(*fields, options.extrude);
        if (fields->push("style")) {
            style = lua::TypeConverter::readTextStyle(L, -1);
            lua_pop(L, 1);
        }
    }

    options.scale = size / style.size;
    return pushData(L, Primitives3D::text(*family->layout(lua::Stack::read<std::string_view>(L, 2), style), options));
}

// Raises an SVG document with `vectorImage(image, {scale = 0.01, anchor, tolerance} and the options of extrude)` and returns the data of its mesh and the color of each of its material slots.
int Primitives3DBinding::vectorImage(lua_State* L) {
    Primitives3D::VectorImageOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kVectorImageFields, kExtrudeFields})) {
        fields->read("scale", options.scale);
        fields->read("anchor", options.anchor);
        fields->read("tolerance", options.tolerance);
        readExtrude(*fields, options.extrude);
    }

    Primitives3D::RaisedImage raised = Primitives3D::vectorImage(lua::Userdata::check<haylen::graphics::VectorImage>(L, 1), options);
    pushData(L, std::move(raised.mesh));
    lua::Stack::push(L, raised.colors);
    return 2;
}

int Primitives3DBinding::lathe(lua_State* L) {
    const auto points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1);
    Primitives3D::LatheOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kLatheFields})) {
        fields->read("segments", options.segments);
        fields->read("phiStart", options.phiStart);
        fields->read("phiLength", options.phiLength);
        fields->read("capped", options.capped);
        fields->read("smoothingAngle", options.smoothingAngle);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::lathe(points, options));
}

int Primitives3DBinding::tube(lua_State* L) {
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 1);
    Primitives3D::TubeOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kTubeFields})) {
        fields->read("tubularSegments", options.tubularSegments);
        fields->read("radius", options.radius);
        fields->read("radialSegments", options.radialSegments);
        fields->read("capped", options.capped);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::tube(curve, options));
}

int Primitives3DBinding::sweep(lua_State* L) {
    const auto profile = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 1);
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 2);
    Primitives3D::SweepOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kSweepFields})) {
        fields->read("segments", options.segments);
        fields->read("capped", options.capped);
        fields->read("smoothingAngle", options.smoothingAngle);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::sweep(profile, curve, options));
}

int Primitives3DBinding::loft(lua_State* L) {
    const auto profiles = lua::Stack::read<std::vector<std::vector<haylen::math::Vec3>>>(L, 1);
    Primitives3D::LoftOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kLoftFields})) {
        fields->read("capped", options.capped);
        fields->read("smoothingAngle", options.smoothingAngle);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::loft(profiles, options));
}

int Primitives3DBinding::nurbs(lua_State* L) {
    const haylen::math::NurbsSurface& source = lua::Userdata::check<haylen::math::NurbsSurface>(L, 1);
    Primitives3D::NurbsOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kNurbsFields})) {
        fields->read("segmentsU", options.segmentsU);
        fields->read("segmentsV", options.segmentsV);
        fields->read("tangents", options.tangents);
    }
    return pushData(L, Primitives3D::nurbs(source, options));
}

int Primitives3DBinding::lineBox(lua_State* L) {
    Primitives3D::LineBoxOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kLineBoxFields})) {
        fields->read("size", options.size);
        fields->read("widthSegments", options.widthSegments);
        fields->read("heightSegments", options.heightSegments);
        fields->read("depthSegments", options.depthSegments);
    }

    pushSegments(L, Primitives3D::lineBox(options));
    return 1;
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
    const auto functions = std::to_array<luaL_Reg>({
        {"box", &lua::Binding::native<&box>}, {"roundedBox", &lua::Binding::native<&roundedBox>}, {"sphere", &lua::Binding::native<&sphere>}, {"icosphere", &lua::Binding::native<&icosphere>}, {"capsule", &lua::Binding::native<&capsule>}, {"cylinder", &lua::Binding::native<&cylinder>}, {"prism", &lua::Binding::native<&prism>}, {"plane", &lua::Binding::native<&plane>}, {"quad", &lua::Binding::native<&quad>}, {"ring", &lua::Binding::native<&ring>}, {"torus", &lua::Binding::native<&torus>}, {"torusKnot", &lua::Binding::native<&torusKnot>}, {"tetrahedron", &lua::Binding::native<&solid<&Primitives3D::tetrahedron>>}, {"octahedron", &lua::Binding::native<&solid<&Primitives3D::octahedron>>}, {"dodecahedron", &lua::Binding::native<&solid<&Primitives3D::dodecahedron>>}, {"icosahedron", &lua::Binding::native<&solid<&Primitives3D::icosahedron>>}, {"teapot", &lua::Binding::native<&teapot>}, {"polyhedron", &lua::Binding::native<&polyhedron>}, {"surface", &lua::Binding::native<&surface>}, {"parametric", &lua::Binding::native<&parametric>}, {"shape", &lua::Binding::native<&shape>}, {"extrude", &lua::Binding::native<&extrude>}, {"text", &lua::Binding::native<&text>}, {"vectorImage", &lua::Binding::native<&vectorImage>}, {"lathe", &lua::Binding::native<&lathe>}, {"tube", &lua::Binding::native<&tube>}, {"sweep", &lua::Binding::native<&sweep>}, {"loft", &lua::Binding::native<&loft>}, {"nurbs", &lua::Binding::native<&nurbs>}, {"lineBox", &lua::Binding::native<&lineBox>}, {"edges", &lua::Binding::native<&edges>}, {"wireframe", &lua::Binding::native<&wireframe>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
}

} // namespace haylen::lua::graphics3d
