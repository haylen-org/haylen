#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gltf {
struct GltfDocument3D;
}

namespace haylen::physics3d {

class Backend3D;
class PhysicsWorld3D;

// Breaks dynamic bodies of a 3D world into pieces when a hit carries enough energy, in C++ after every step. A body breaks into the pieces it was given, such as the pieces that `haylen app bake fracture` wrote into a glTF file, or into convex pieces cut through the point of the hit. The pieces take the place, the velocity and the spin of the body with its motion locks, its flags and its events besides those of hits, so those of a sensor are sensors and those of a body that is off are off. The fracture keeps no more than `maxPieces` at once, destroying the oldest first, and destroys each piece once it lived `pieceLifetime` seconds. The fracture acts every step of its world until it is destroyed, so it must go before its world.
class Fracture3D final {
  public:
    // A piece of a body, its shape and its place in the space of the body.
    struct Piece {
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
    };

    // An infinite lifetime keeps every piece until `maxPieces` asks for room. The seed makes the cuts of each break, so the same breaks in the same order cut the same pieces. A cut that would leave a piece thinner than `minPieceSize` meters across one of its faces is not made, while a body that is thinner itself breaks into pieces as thick as the body.
    struct Options {
        std::size_t maxPieces = 256;
        float pieceLifetime = 10.0F;
        std::uint64_t seed = 1;
        float minPieceSize = 0.05F;
    };

    // A body breaks when the energy of one hit, in joules, reaches `energy`. Without pieces it breaks into convex pieces cut by `cuts` planes through the point of the hit, which takes a solid convex shape: a sphere, a box, a capsule, a cylinder, their tapered forms or a convex hull.
    struct Breakable {
        float energy = 200.0F;
        int cuts = 3;
        std::vector<Piece> pieces{};
    };

    // A body that broke in the last step, which is destroyed, the pieces that took its place, the point of the hit and its energy.
    struct Break {
        Body3D body{};
        std::vector<Body3D> pieces{};
        math::Vec3 point{};
        float energy = 0.0F;
    };

    static constexpr int kMaxCuts = 8;
    static constexpr std::size_t kMaxVoronoiPieces = 256;

    // Throws `std::invalid_argument` for options out of their ranges and `std::logic_error` once the world is destroyed.
    Fracture3D(PhysicsWorld3D& owner, const Options& settings);
    ~Fracture3D();

    Fracture3D(const Fracture3D&) = delete;
    Fracture3D& operator=(const Fracture3D&) = delete;

    // Stops the fracture at once. The bodies and pieces stay in the world. Destroying a destroyed fracture does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Makes a dynamic body of the world breakable, replacing what it had. Throws `std::invalid_argument` for a body that is not a live dynamic body of the world, an energy that is not positive and finite, cuts outside 1 to `kMaxCuts`, pieces without a shape, of another backend or not finite, and a body without pieces whose shape cannot be cut.
    void add(const Body3D& body, Breakable breakable);
    void remove(const Body3D& body) noexcept;
    [[nodiscard]] bool contains(const Body3D& body) const noexcept;

    // Breaks a breakable body at once at a point of the world, such as where a bullet struck, and returns its pieces. Throws `std::invalid_argument` for a body that the fracture does not hold or a point that is not finite.
    std::vector<Body3D> shatter(const Body3D& body, math::Vec3 point);

    [[nodiscard]] const std::vector<Break>& getBreaks() const noexcept {
        return breaks;
    }
    [[nodiscard]] std::size_t getPieceCount() const noexcept {
        return pieces.size();
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws as the constructor does.
    void setOptions(const Options& value);

    // Cuts a solid convex shape by planes through a point of its space and returns the convex pieces, centered on their own middles, which fill the shape. Planes that would leave a piece thinner than `minPieceSize` are skipped. Throws `std::invalid_argument` for a shape that is not solid and convex, a point that is not finite or cuts outside 1 to `kMaxCuts`.
    [[nodiscard]] static std::vector<Piece> cut(const Backend3D& backend, const CollisionShape3D& shape, math::Vec3 point, int cuts, std::uint64_t seed, float minPieceSize = 0.05F);

    // Splits a solid convex shape into the cells of `count` random points inside it, each the part of the shape nearer its point than any other, as stone and glass break. Throws as `cut` does, and for a count outside 2 to `kMaxVoronoiPieces`.
    [[nodiscard]] static std::vector<Piece> splitVoronoi(const Backend3D& backend, const CollisionShape3D& shape, std::size_t count, std::uint64_t seed, float minPieceSize = 0.05F);

    // Returns the pieces of a node that `haylen app bake fracture` wrote into a glTF file: the root nodes of the scene whose `extras` name the node in `fracture.node`, as convex hulls of their meshes placed by their transforms. Throws `std::invalid_argument` with a sentence that names the file and the node for a file without pieces of the node.
    [[nodiscard]] static std::vector<Piece> piecesFromGltf(const Backend3D& backend, const gltf::GltfDocument3D& document, std::size_t node);

    // Keeps the part of a convex solid, given by the triangles of its surface, behind a plane, and returns its corners: the corners behind the plane and the points where its edges cross it.
    [[nodiscard]] static std::vector<math::Vec3> clip(std::span<const math::Vec3> triangles, const math::Plane3D& plane);

  private:
    // A rotation of a piece may be off a length of one by this much.
    static constexpr float kRotationTolerance = 1.0e-3F;
    // A piece that the spin of its body throws faster than its `maxLinearSpeed` leaves at this share of it, which rounding never lifts past the limit.
    static constexpr float kSpeedShare = 0.999F;
    // The pieces of a thin shape may measure less than the shape by this much of it, which is the rounding of their corners.
    static constexpr float kThicknessShare = 0.99F;

    struct Entry {
        Body3D body{};
        Breakable breakable{};
    };

    struct LivePiece {
        Body3D body{};
        float age = 0.0F;
    };

    static void check(const Options& value);
    static void checkCuttable(const CollisionShape3D& shape);
    [[nodiscard]] static std::shared_ptr<const CollisionShape3D> makeHull(const Backend3D& backend, std::vector<math::Vec3> points, math::Vec3& middle);
    [[nodiscard]] static float getThickness(std::span<const math::Vec3> points, const math::Plane3D& plane) noexcept;
    [[nodiscard]] static float getThickness(std::span<const math::Vec3> triangles);
    [[nodiscard]] static float getLeastThickness(const CollisionShape3D& shape, float minPieceSize);
    [[nodiscard]] static std::vector<math::Vec3> weld(std::vector<math::Vec3> points);

    void update(float deltaSeconds);
    void breakAt(std::size_t entry, math::Vec3 point, float energy);
    void ageAndTrim(float deltaSeconds);
    [[nodiscard]] std::optional<std::size_t> find(const Body3D& body) const noexcept;

    PhysicsWorld3D& world;
    Options options;
    core::Connection hook;
    bool destroyed = false;
    math::Random random;
    std::vector<Entry> entries;
    std::vector<LivePiece> pieces;
    std::vector<Break> breaks;
};

} // namespace haylen::physics3d
