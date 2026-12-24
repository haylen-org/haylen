#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The template of 3D soft bodies in meters and kilograms, which the backend of the worlds makes from `SoftBodyShape3D::Settings`: the vertices of a cloth, a rope or a soft volume, the faces that collide and catch the pressure and the wind, and the constraints that hold the vertices together. A template never changes once it is made, so many soft bodies of any world of its backend share one.
class SoftBodyShape3D {
  public:
    // How the faces resist folding along the edges they share: not at all, through an edge across each pair of faces, or through the angle between them, which costs the most and also holds faces that start bent.
    enum class Bend : std::uint8_t {
        None,
        Distance,
        Dihedral,
    };

    // A tether keeps each vertex within its rest distance of the nearest pinned vertex, or of each pinned vertex that lies as far, in a straight line or along the edges, so a long cloth or rope never stretches under its own weight.
    enum class Tether : std::uint8_t {
        None,
        Straight,
        Geodesic,
    };

    // An edge keeps its two vertices at their rest distance. An edge of a bend holds a fold, such as the edge across two links of a rope, and takes the bend compliance.
    struct Edge {
        std::uint32_t first = 0;
        std::uint32_t second = 0;
        bool bend = false;
    };

    struct SkinWeight {
        std::uint32_t joint = 0;
        float weight = 0.0F;
    };

    // A vertex that follows the joints of a skeleton by its weights, such as the cloth of a character, and moves away from its skinned place by at most `maxDistance` meters, so 0 holds it there. A back stop keeps it out of a sphere of `backStopRadius` that starts `backStopDistance` meters behind its skinned place, against the normal of its faces, which approximates the body under the cloth.
    struct SkinnedVertex {
        std::uint32_t vertex = 0;
        std::array<SkinWeight, 4> weights{};
        float maxDistance = 0.0F;
        std::optional<float> backStopDistance{};
        float backStopRadius = 40.0F;
    };

    // A cloth of `columns` by `rows` vertices that spans `width` meters along `x` and `height` along `y`, centered on the origin and facing `+z`. Its vertices go row by row from the top left corner, so the top row holds the first `columns` vertices. The pin holds its top edge, its two top corners, its four corners or its left edge.
    struct Cloth {
        enum class Pin : std::uint8_t {
            None,
            TopEdge,
            TopCorners,
            Corners,
            LeftEdge,
        };

        float width = 1.0F;
        float height = 1.0F;
        int columns = 11;
        int rows = 11;
        Pin pin = Pin::None;
    };

    // A rope from `start` to `end` in `segments` links, whose vertices go from the start to the end.
    struct Rope {
        math::Vec3 start{};
        math::Vec3 end{0.0F, -1.0F, 0.0F};
        int segments = 10;
        bool pinStart = true;
        bool pinEnd = false;
    };

    // A soft box of `size` meters filled with tetrahedra between `resolution` vertices along each side.
    struct Box {
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        int resolution = 4;
    };

    // A closed sphere of `rings` rings of `segments` vertices between its poles, which the pressure of its soft body fills like a balloon.
    struct Sphere {
        float radius = 0.5F;
        int rings = 12;
        int segments = 24;
    };

    // The vertices of the soft body at rest in its own space, the faces whose corners run counter-clockwise on their front, outward on a closed surface, the edges beside those the faces give, the tetrahedra that keep the volume of a solid, and the pinned vertices, which no force moves and the app moves itself. The mass in kilograms spreads over the vertices that are not pinned. The compliance of each kind of constraint is how much it gives under a force, in meters per newton, so 0 holds it rigid. The faces give an edge for each of their sides, which takes `stretchCompliance`, an edge across each quad of two faces, which takes `shearCompliance`, and the bend of each pair of faces, which takes `bendCompliance`. The inverse binds take the skinned vertices from the space of the soft body into the space of each joint.
    struct Settings {
        std::vector<math::Vec3> vertices{};
        std::vector<std::array<std::uint32_t, 3>> faces{};
        std::vector<Edge> edges{};
        std::vector<std::array<std::uint32_t, 4>> tetrahedra{};
        std::vector<std::uint32_t> pinned{};
        float mass = 1.0F;
        float stretchCompliance = 0.0F;
        float shearCompliance = 0.0F;
        Bend bend = Bend::Distance;
        float bendCompliance = 0.0F;
        float volumeCompliance = 0.0F;
        Tether tether = Tether::None;
        float tetherStretch = 1.0F;
        std::vector<math::Mat4> inverseBinds{};
        std::vector<SkinnedVertex> skinned{};

        // The settings of a cloth, a rope, a soft box and a balloon. A cloth or a rope with a pinned vertex takes a tether, geodesic for a cloth and straight for a rope, and a rope bends through an edge across each two links. A soft box has no bends, and a balloon has no bends and edges whose stretch and shear give 0.0001 meters per newton, so its pressure comes to rest against them.
        [[nodiscard]] static Settings cloth(const Cloth& cloth);
        [[nodiscard]] static Settings rope(const Rope& rope);
        [[nodiscard]] static Settings box(const Box& box);
        [[nodiscard]] static Settings sphere(const Sphere& sphere);

        // Throws `std::invalid_argument` with a sentence that says what the template takes: vertices that are not finite, more than `kMaxVertices` of them, a face, an edge or a tetrahedron whose vertices repeat, pass the last vertex or lie at one place, a tetrahedron that lies flat, a pinned or skinned vertex past the last one, a mass that is not positive, a compliance below zero, a tether without a pinned vertex or whose stretch is below 1, an inverse bind that is not finite, and a skinned vertex without a weight above zero or with a weight that names a joint without an inverse bind or that is negative.
        void validate() const;
    };

    // The most vertices of a template, far beyond what a device simulates.
    static constexpr std::size_t kMaxVertices = std::size_t{1} << 20;

    SoftBodyShape3D(std::vector<math::Vec3> restVertices, std::vector<std::array<std::uint32_t, 3>> restFaces, std::vector<std::uint32_t> pinnedVertices, std::size_t jointCount) noexcept;
    virtual ~SoftBodyShape3D() = default;

    SoftBodyShape3D(const SoftBodyShape3D&) = delete;
    SoftBodyShape3D& operator=(const SoftBodyShape3D&) = delete;

    [[nodiscard]] virtual std::string_view getBackendName() const noexcept = 0;

    [[nodiscard]] std::size_t getVertexCount() const noexcept {
        return vertices.size();
    }

    // The vertices at rest, the faces and the pinned vertices that the template was made with, which a mesh that draws the soft body takes as its indices.
    [[nodiscard]] std::span<const math::Vec3> getVertices() const noexcept {
        return vertices;
    }
    [[nodiscard]] std::span<const std::array<std::uint32_t, 3>> getFaces() const noexcept {
        return faces;
    }
    [[nodiscard]] std::span<const std::uint32_t> getPinned() const noexcept {
        return pinned;
    }

    // The joints that the skinned vertices follow, as many as the inverse binds.
    [[nodiscard]] std::size_t getJointCount() const noexcept {
        return joints;
    }

    // The box that holds the vertices at rest.
    [[nodiscard]] math::Box3D getBounds() const noexcept;

  private:
    // The fewest vertices along a side of a cloth, a box or a sphere, and the most, which keep a template within `kMaxVertices`.
    static constexpr int kMinSide = 2;
    static constexpr int kMaxSide = 1024;

    // The pressure of a balloon pushes every vertex out in each step, so its edges give this much and it has no bends, which lets the pressure settle against the edges instead of shaking a surface that cannot give.
    static constexpr float kSphereCompliance = 1.0e-4F;

    static void requireSide(std::string_view what, int value, int least);
    static void requireVertex(std::string_view what, std::uint32_t vertex, std::size_t count);
    static void requireApart(std::string_view what, const std::vector<math::Vec3>& vertices, std::uint32_t first, std::uint32_t second);
    template <std::size_t Count> static void requireDistinct(std::string_view what, const std::array<std::uint32_t, Count>& vertices, std::size_t count);

    // Adds the two faces of a quad whose corners run counter-clockwise on its front.
    static void addQuad(Settings& settings, std::uint32_t first, std::uint32_t second, std::uint32_t third, std::uint32_t fourth);

    std::vector<math::Vec3> vertices;
    std::vector<std::array<std::uint32_t, 3>> faces;
    std::vector<std::uint32_t> pinned;
    std::size_t joints = 0;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Bend> : EnumTable<haylen::physics3d::SoftBodyShape3D::Bend> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"distance", Value::Distance}, {"dihedral", Value::Dihedral}}};
};

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Tether> : EnumTable<haylen::physics3d::SoftBodyShape3D::Tether> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"straight", Value::Straight}, {"geodesic", Value::Geodesic}}};
};

template <> struct EnumNames<haylen::physics3d::SoftBodyShape3D::Cloth::Pin> : EnumTable<haylen::physics3d::SoftBodyShape3D::Cloth::Pin> {
    static constexpr std::array<Entry, 5> kNames{{{"none", Value::None}, {"topEdge", Value::TopEdge}, {"topCorners", Value::TopCorners}, {"corners", Value::Corners}, {"leftEdge", Value::LeftEdge}}};
};

} // namespace haylen::core
