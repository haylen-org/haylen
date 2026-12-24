#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/NurbsSurface.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/Layout.hpp"

namespace haylen::graphics3d {

// Makes the meshes of the primitives and of the generators of geometry on the CPU, in meters around the origin, with positions, normals, texture coordinates and, unless the options say otherwise, tangents in the MikkTSpace convention, and front faces that run counter-clockwise seen from outside. A primitive stands along `y` and a flat one lies on the ground facing `+y`, except the quad, which faces `+z`. The texture coordinates of a primitive run from 0 to 1 over each of its faces or around it, with `v` down the image, and those of a shape, an extrusion and a sweep are meters, so a texture tiles once in each meter. Every generator throws `std::invalid_argument` with a sentence for sizes that are not finite numbers above 0, for counts of segments below what it needs, and for a mesh past `kMaxVertices` vertices.
class Primitives3D final {
  public:
    // The most vertices that a generator makes, which bounds the memory that a count of segments asks for.
    static constexpr std::size_t kMaxVertices = std::size_t{1} << 24;

    struct BoxOptions {
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        int widthSegments = 1;
        int heightSegments = 1;
        int depthSegments = 1;

        // Whether the faces look into the box, as the walls of a room seen from inside.
        bool inward = false;
        bool tangents = true;
    };

    // A box whose edges and corners round with the radius, which reaches at most half of its smallest side, through the segments of each rounded edge.
    struct RoundedBoxOptions {
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        float radius = 0.1F;
        int segments = 4;
        bool tangents = true;
    };

    // A sphere of rings of latitude and segments of longitude, whose texture wraps once around it, or around the arc of `arc` radians of longitude centered on negative z, such as the half turn in front of a panorama of 180 degrees.
    struct SphereOptions {
        float radius = 0.5F;
        int widthSegments = 32;
        int heightSegments = 16;
        float arc = math::Math::kTau;

        // Whether the faces look into the sphere, with its texture running the other way around it, so an equirectangular panorama reads right from its middle, with the middle of the image along negative z, as a camera at the middle sees it.
        bool inward = false;
        bool tangents = true;
    };

    // A sphere of triangles of nearly equal size, an icosahedron whose edges split into one more segment than `subdivisions` says, so each face holds that count of segments squared in triangles.
    struct IcosphereOptions {
        float radius = 0.5F;
        int subdivisions = 3;
        bool tangents = true;
    };

    // A cylinder with half spheres at its ends, whose height runs from the bottom of one end to the top of the other, so it is at least twice the radius.
    struct CapsuleOptions {
        float radius = 0.5F;
        float height = 2.0F;
        int radialSegments = 32;
        int capSegments = 8;
        int heightSegments = 1;
        bool tangents = true;
    };

    // A cylinder whose radius runs from the bottom to the top, a cone with a top radius of 0 or a truncated cone otherwise, with discs that close its ends unless `capped` is false.
    struct CylinderOptions {
        float topRadius = 0.5F;
        float bottomRadius = 0.5F;
        float height = 1.0F;
        int radialSegments = 32;
        int heightSegments = 1;
        bool capped = true;
        bool tangents = true;
    };

    // A prism with flat sides around `y`, its corners on the circle of the radius.
    struct PrismOptions {
        int sides = 6;
        float radius = 0.5F;
        float height = 1.0F;
        bool tangents = true;
    };

    // A flat rectangle on the ground facing `+y`, split into a grid of segments.
    struct PlaneOptions {
        math::Vec2 size{1.0F, 1.0F};
        int widthSegments = 1;
        int depthSegments = 1;
        bool tangents = true;
    };

    // A rectangle facing `+z`.
    struct QuadOptions {
        math::Vec2 size{1.0F, 1.0F};
        bool tangents = true;
    };

    // A ring on the ground facing `+y` between its inner and outer radius, a disc when the inner radius is 0, over the arc from `thetaStart` that runs `thetaLength` radians around `+y`.
    struct RingOptions {
        float innerRadius = 0.25F;
        float outerRadius = 0.5F;
        int thetaSegments = 32;
        int radialSegments = 1;
        float thetaStart = 0.0F;
        float thetaLength = math::Math::kTau;
        bool tangents = true;
    };

    // A torus around `y`: a tube of the tube radius around the circle of the radius on the ground, over an arc of `arc` radians.
    struct TorusOptions {
        float radius = 0.5F;
        float tube = 0.2F;
        int radialSegments = 16;
        int tubularSegments = 48;
        float arc = math::Math::kTau;
        bool tangents = true;
    };

    // A tube along the knot that winds `p` times around `y` and `q` times through the hole of a torus of the radius.
    struct TorusKnotOptions {
        float radius = 0.5F;
        float tube = 0.15F;
        int tubularSegments = 128;
        int radialSegments = 16;
        int p = 2;
        int q = 3;
        bool tangents = true;
    };

    // The four regular solids besides the cube, with corners on the sphere of the radius, whose faces stay flat without subdivisions and otherwise split onto the sphere, each edge in one more segment than `subdivisions` says, where they shade smooth.
    struct PolyhedronOptions {
        float radius = 0.5F;
        int subdivisions = 0;
        bool tangents = true;
    };

    // The classic teapot of shading tests, one unit tall from its base to the top of its lid, its patches split into `segments` on each side.
    struct TeapotOptions {
        float size = 1.0F;
        int segments = 8;
        bool tangents = true;
    };

    // A solid of any faces: the corners and the faces, each a list of three or more corners that runs counter-clockwise seen from outside, split into triangles around their first corner, scaled so its farthest corner lies on the radius when `radius` is above 0 and projected onto the sphere when there are subdivisions.
    struct CustomPolyhedronOptions {
        std::vector<math::Vec3> vertices{};
        std::vector<std::vector<std::uint32_t>> faces{};
        float radius = 0.0F;
        int subdivisions = 0;
        bool tangents = true;
    };

    // A surface through a grid of points, `columns + 1` points along `u` in each of `rows + 1` rows along `v`, whose normals point where `u` crossed with `v` points, smoothed across edges below the smoothing angle.
    struct SurfaceOptions {
        int columns = 1;
        int rows = 1;
        float smoothingAngle = math::Math::kPi;
        bool tangents = true;
    };

    // A flat shape on the ground facing `+y` from outlines on the plane `x, -z`, which fill by the nonzero rule, so an outline wound against the outline around it cuts a hole.
    struct ShapeOptions {
        bool tangents = true;
    };

    // An extrusion of a shape from its outlines on the plane `x, y`, filled by the nonzero rule, along `+z` over the depth in `steps` steps, with the bevel of its thickness along `z` and its size into the shape, rounded through its segments, at both ends.
    struct ExtrudeOptions {
        float depth = 1.0F;
        int steps = 1;
        float bevelThickness = 0.0F;
        float bevelSize = 0.0F;
        int bevelSegments = 3;
        bool capped = true;
        float smoothingAngle = math::Math::kPi / 6.0F;
        bool tangents = true;
    };

    // Text raised into a mesh: its extrusion, the meters of one unit of its layout, the place of its block that sits at the origin, from `{0, 0}` at its top left to `{1, 1}` at its bottom right, and how far its curves stray from the font in meters, a two hundredth of the size of the letters for 0. Its texture coordinates are meters from the origin.
    struct TextOptions {
        ExtrudeOptions extrude{.depth = 0.1F};
        float scale = 0.01F;
        math::Vec2 anchor{0.5F, 0.5F};
        float tolerance = 0.0F;
    };

    // A vector image raised into a mesh: its extrusion, the meters of one unit of the document, the place of the image that sits at the origin, as in `TextOptions`, and how far its curves stray from the document in meters, a thousandth of its longer side for 0.
    struct VectorImageOptions {
        ExtrudeOptions extrude{.depth = 0.1F};
        float scale = 0.01F;
        math::Vec2 anchor{0.5F, 0.5F};
        float tolerance = 0.0F;
    };

    // The mesh of a vector image, whose submeshes take a material slot each, and the color in sRGB of each slot.
    struct RaisedImage {
        MeshData3D mesh{};
        std::vector<math::Color> colors{};
    };

    // The lines of a box, each edge split into the segments of its axis, such as for lines that take a color or a dash at every point.
    struct LineBoxOptions {
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        int widthSegments = 1;
        int heightSegments = 1;
        int depthSegments = 1;
    };

    // A solid of revolution: the outline of points on the plane `x, y`, at a distance `x` of 0 or more from the axis `y` and in the order that runs up the side seen from outside, turned around `y` over `phiLength` radians from `phiStart`, with discs that close the ends of the outline away from the axis when `capped` is true.
    struct LatheOptions {
        int segments = 32;
        float phiStart = 0.0F;
        float phiLength = math::Math::kTau;
        bool capped = false;
        float smoothingAngle = math::Math::kPi / 6.0F;
        bool tangents = true;
    };

    // A tube of the radius along a curve, whose frames parallel transport carries along it.
    struct TubeOptions {
        int tubularSegments = 64;
        float radius = 0.1F;
        int radialSegments = 12;
        bool capped = false;
        bool tangents = true;
    };

    // A profile, a closed outline on the plane of the normal and the binormal of each frame, carried along a curve, with the profile closing the ends when `capped` is true.
    struct SweepOptions {
        int segments = 64;
        bool capped = true;
        float smoothingAngle = math::Math::kPi / 6.0F;
        bool tangents = true;
    };

    // A skin through closed profiles of equal counts of points, each running counter-clockwise seen from the end of the loft, with the first and last profiles closing the ends when `capped` is true.
    struct LoftOptions {
        bool capped = true;
        float smoothingAngle = math::Math::kPi / 6.0F;
        bool tangents = true;
    };

    // The tessellation of a NURBS surface, `segmentsU` by `segmentsV`.
    struct NurbsOptions {
        int segmentsU = 32;
        int segmentsV = 32;
        bool tangents = true;
    };

    [[nodiscard]] static MeshData3D box(const BoxOptions& options);
    [[nodiscard]] static MeshData3D roundedBox(const RoundedBoxOptions& options);
    [[nodiscard]] static MeshData3D sphere(const SphereOptions& options);
    [[nodiscard]] static MeshData3D icosphere(const IcosphereOptions& options);
    [[nodiscard]] static MeshData3D capsule(const CapsuleOptions& options);
    [[nodiscard]] static MeshData3D cylinder(const CylinderOptions& options);
    [[nodiscard]] static MeshData3D prism(const PrismOptions& options);
    [[nodiscard]] static MeshData3D plane(const PlaneOptions& options);
    [[nodiscard]] static MeshData3D quad(const QuadOptions& options);
    [[nodiscard]] static MeshData3D ring(const RingOptions& options);
    [[nodiscard]] static MeshData3D torus(const TorusOptions& options);
    [[nodiscard]] static MeshData3D torusKnot(const TorusKnotOptions& options);
    [[nodiscard]] static MeshData3D tetrahedron(const PolyhedronOptions& options);
    [[nodiscard]] static MeshData3D octahedron(const PolyhedronOptions& options);
    [[nodiscard]] static MeshData3D dodecahedron(const PolyhedronOptions& options);
    [[nodiscard]] static MeshData3D icosahedron(const PolyhedronOptions& options);
    [[nodiscard]] static MeshData3D teapot(const TeapotOptions& options);

    // Throws `std::invalid_argument` also for fewer than 4 corners, a face of fewer than 3 corners or one that names a corner past the last.
    [[nodiscard]] static MeshData3D polyhedron(const CustomPolyhedronOptions& options);

    // Throws `std::invalid_argument` also for a count of points other than `(columns + 1) * (rows + 1)` or points that are not finite.
    [[nodiscard]] static MeshData3D surface(std::span<const math::Vec3> points, const SurfaceOptions& options);

    // Calls the function at every point of the grid with `u` and `v` from 0 to 1 and makes the surface through the points it returns.
    [[nodiscard]] static MeshData3D parametric(const std::function<math::Vec3(float u, float v)>& function, const SurfaceOptions& options);

    // Throws `std::invalid_argument` also for a shape without area or an outline of fewer than 3 points.
    [[nodiscard]] static MeshData3D shape(std::span<const std::vector<math::Vec2>> outlines, const ShapeOptions& options);
    [[nodiscard]] static MeshData3D extrude(std::span<const std::vector<math::Vec2>> outlines, const ExtrudeOptions& options);

    // Raise laid out text, or each color of an SVG document, along `+z`, standing upright on the plane `x, y`. The bevels cut into the letters and the shapes, so a bevel wider than half of a stroke folds it over. Throw `std::invalid_argument` also for text or an image that shows no outline, such as spaces, emoji or the color glyph of a font, and what `text::Outlines::make` and `graphics::VectorImage::getAreas` throw.
    [[nodiscard]] static MeshData3D text(const haylen::text::Layout& layout, const TextOptions& options);
    [[nodiscard]] static RaisedImage vectorImage(const graphics::VectorImage& image, const VectorImageOptions& options);

    // Throws `std::invalid_argument` also for fewer than 2 points or a distance below 0.
    [[nodiscard]] static MeshData3D lathe(std::span<const math::Vec2> points, const LatheOptions& options);
    [[nodiscard]] static MeshData3D tube(const math::Spline3D& curve, const TubeOptions& options);

    // Throws `std::invalid_argument` also for a profile of fewer than 3 points or without area.
    [[nodiscard]] static MeshData3D sweep(std::span<const math::Vec2> profile, const math::Spline3D& curve, const SweepOptions& options);

    // Throws `std::invalid_argument` also for fewer than 2 profiles, a profile of fewer than 3 points or profiles of different counts.
    [[nodiscard]] static MeshData3D loft(std::span<const std::vector<math::Vec3>> profiles, const LoftOptions& options);
    [[nodiscard]] static MeshData3D nurbs(const math::NurbsSurface& surface, const NurbsOptions& options);

    // The twelve edges of a box around the origin as the two ends of each segment one after another, which lines draw.
    [[nodiscard]] static std::vector<math::Vec3> lineBox(const LineBoxOptions& options);

    // The edges between faces that turn by more than the threshold angle, and the edges that only one face holds, as the two ends of each edge one after another, which lines draw. The faces meet where their corners share a position. Throws `std::invalid_argument` as `MeshData3D::validate` does and for an angle outside 0 to pi.
    [[nodiscard]] static std::vector<math::Vec3> edges(const MeshData3D& mesh, float thresholdAngle);

    // Every edge of the triangles once, as the two ends of each edge one after another.
    [[nodiscard]] static std::vector<math::Vec3> wireframe(const MeshData3D& mesh);

  private:
    // The corners of the teapot with `z` up and the sixteen corners of each of its bicubic patches.
    static const std::array<std::array<std::uint16_t, 16>, 32> kTeapotPatches;
    static const std::array<math::Vec3, 290> kTeapotVertices;

    // The vertices of a grid of `columns + 1` by `rows + 1` points and the two triangles of each of its cells, whose normal points where `u` crossed with `v` points. Cells whose corners meet at one point, as at the poles of a sphere, give only the triangle that has area.
    class Grid;

    // The corners and triangles of a regular solid on the unit sphere.
    struct Solid {
        std::vector<math::Vec3> vertices;
        std::vector<std::uint32_t> triangles;
    };

    static void checkSize(float value, const char* what);
    static void checkSegments(int value, int least, const char* what);
    static void checkVertices(std::uint64_t count, const char* what);
    static void checkOutlines(std::span<const std::vector<math::Vec2>> outlines, const char* what);
    static void finish(MeshData3D& mesh, bool tangents);
    static void appendFan(MeshData3D& mesh, std::span<const math::Vec3> points, math::Vec3 center, math::Vec3 normal, bool reversed);
    static void appendCap(MeshData3D& mesh, std::span<const std::vector<math::Vec2>> outlines, const std::function<math::Vec3(math::Vec2)>& place, math::Vec3 normal, bool reversed);
    [[nodiscard]] static std::vector<std::vector<math::Vec2>> orientOutlines(std::span<const std::vector<math::Vec2>> outlines);
    [[nodiscard]] static std::vector<std::vector<math::Vec2>> stand(std::span<const std::vector<math::Vec2>> outlines, math::Vec2 origin, float scale);
    [[nodiscard]] static std::vector<math::Vec2> insetOutline(std::span<const math::Vec2> outline, float inset);
    [[nodiscard]] static Solid tetrahedronSolid();
    [[nodiscard]] static Solid octahedronSolid();
    [[nodiscard]] static Solid icosahedronSolid();
    [[nodiscard]] static Solid dodecahedronSolid();
    [[nodiscard]] static MeshData3D solid(const Solid& base, float radius, int subdivisions, bool sphere, bool tangents);
    static void normalizeSolid(Solid& base);
    [[nodiscard]] static math::Vec2 sphericalUv(math::Vec3 direction) noexcept;
    [[nodiscard]] static float arcAngle(float start, float arc, int step, int steps) noexcept;
    [[nodiscard]] static math::Vec3 solidPoint(const Solid& base, std::span<const std::uint32_t, 3> corners, std::span<const std::size_t, 3> weights, std::size_t split);
};

} // namespace haylen::graphics3d
