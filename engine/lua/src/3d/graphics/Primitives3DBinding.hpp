#pragma once

#include <array>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs the table `primitives` of `haylen.graphics3d`, whose functions make the data of primitives and generated shapes as `MeshData3D`, which `newMesh` takes to the GPU.
class Primitives3DBinding final {
  public:
    // Pushes the table of the functions.
    static void push(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kBoxFields{"size", "widthSegments", "heightSegments", "depthSegments", "inward", "tangents"};
    static constexpr std::array<std::string_view, 4> kRoundedBoxFields{"size", "radius", "segments", "tangents"};
    static constexpr std::array<std::string_view, 6> kSphereFields{"radius", "widthSegments", "heightSegments", "arc", "inward", "tangents"};
    static constexpr std::array<std::string_view, 3> kIcosphereFields{"radius", "subdivisions", "tangents"};
    static constexpr std::array<std::string_view, 6> kCapsuleFields{"radius", "height", "radialSegments", "capSegments", "heightSegments", "tangents"};
    static constexpr std::array<std::string_view, 7> kCylinderFields{"topRadius", "bottomRadius", "height", "radialSegments", "heightSegments", "capped", "tangents"};
    static constexpr std::array<std::string_view, 4> kPrismFields{"sides", "radius", "height", "tangents"};
    static constexpr std::array<std::string_view, 4> kPlaneFields{"size", "widthSegments", "depthSegments", "tangents"};
    static constexpr std::array<std::string_view, 2> kQuadFields{"size", "tangents"};
    static constexpr std::array<std::string_view, 7> kRingFields{"innerRadius", "outerRadius", "thetaSegments", "radialSegments", "thetaStart", "thetaLength", "tangents"};
    static constexpr std::array<std::string_view, 6> kTorusFields{"radius", "tube", "radialSegments", "tubularSegments", "arc", "tangents"};
    static constexpr std::array<std::string_view, 7> kTorusKnotFields{"radius", "tube", "tubularSegments", "radialSegments", "p", "q", "tangents"};
    static constexpr std::array<std::string_view, 3> kPolyhedronFields{"radius", "subdivisions", "tangents"};
    static constexpr std::array<std::string_view, 3> kTeapotFields{"size", "segments", "tangents"};
    static constexpr std::array<std::string_view, 4> kSurfaceFields{"columns", "rows", "smoothingAngle", "tangents"};
    static constexpr std::array<std::string_view, 1> kShapeFields{"tangents"};
    static constexpr std::array<std::string_view, 8> kExtrudeFields{"depth", "steps", "bevelThickness", "bevelSize", "bevelSegments", "capped", "smoothingAngle", "tangents"};
    static constexpr std::array<std::string_view, 4> kTextFields{"size", "style", "anchor", "tolerance"};
    static constexpr std::array<std::string_view, 3> kVectorImageFields{"scale", "anchor", "tolerance"};
    static constexpr std::array<std::string_view, 4> kLineBoxFields{"size", "widthSegments", "heightSegments", "depthSegments"};
    static constexpr std::array<std::string_view, 6> kLatheFields{"segments", "phiStart", "phiLength", "capped", "smoothingAngle", "tangents"};
    static constexpr std::array<std::string_view, 5> kTubeFields{"tubularSegments", "radius", "radialSegments", "capped", "tangents"};
    static constexpr std::array<std::string_view, 4> kSweepFields{"segments", "capped", "smoothingAngle", "tangents"};
    static constexpr std::array<std::string_view, 3> kLoftFields{"capped", "smoothingAngle", "tangents"};
    static constexpr std::array<std::string_view, 3> kNurbsFields{"segmentsU", "segmentsV", "tangents"};

    static int pushData(lua_State* L, haylen::graphics3d::MeshData3D data);
    static void pushSegments(lua_State* L, std::span<const haylen::math::Vec3> points);

    static int box(lua_State* L);
    static int roundedBox(lua_State* L);
    static int sphere(lua_State* L);
    static int icosphere(lua_State* L);
    static int capsule(lua_State* L);
    static int cylinder(lua_State* L);
    static int prism(lua_State* L);
    static int plane(lua_State* L);
    static int quad(lua_State* L);
    static int ring(lua_State* L);
    static int torus(lua_State* L);
    static int torusKnot(lua_State* L);
    template <auto Make> static int solid(lua_State* L);
    static int teapot(lua_State* L);
    static int polyhedron(lua_State* L);
    static int surface(lua_State* L);
    static int parametric(lua_State* L);
    static int shape(lua_State* L);
    static int extrude(lua_State* L);
    static int text(lua_State* L);
    static int vectorImage(lua_State* L);
    static int lathe(lua_State* L);
    static int tube(lua_State* L);
    static int sweep(lua_State* L);
    static int loft(lua_State* L);
    static int nurbs(lua_State* L);
    static int lineBox(lua_State* L);
    static int edges(lua_State* L);
    static int wireframe(lua_State* L);
    static void readExtrude(const lua::Options& fields, haylen::graphics3d::Primitives3D::ExtrudeOptions& options);
    [[nodiscard]] static haylen::graphics3d::Primitives3D::SurfaceOptions readSurface(lua_State* L, int index);
};

} // namespace haylen::lua::graphics3d
