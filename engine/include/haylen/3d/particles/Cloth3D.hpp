#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
template <typename T> class TypeBuilder;
} // namespace haylen::core

namespace haylen::particles3d {

class ClothSolver3D;
class GpuCloth3D;
class ParticleKit3D;
struct ClothSettings3D;

// A cloth whose points hold each other by positions and constraints, for the eyes alone: the wind and the gravity move it, it hangs from its pinned vertices, lies on moving balls and capsules, a distance field and the walls of a box, and pushes none of them. It is a mesh of the app that takes a new shape in every update and draws with any material. The compute programs of the particles plugin move it on a device that runs them, where the CPU never reads it, and the task pool does the same everywhere else. A cloth that pushes bodies is a soft body of 3D physics. Places are in meters in the space of the mesh. `Particles3DPlugin::makeCloth` makes it.
class Cloth3D final : public std::enable_shared_from_this<Cloth3D> {
  public:
    struct Options {
        // The vertices that hold still or follow `setPose`, by their places in the data of the mesh. Vertices at one place move together, so one of them pins them all.
        std::vector<std::uint32_t> pinned{};

        // The box around more vertices to pin, in the data of the mesh, such as the top of a curtain.
        std::optional<math::Box3D> pinnedBox{};

        // Where the cloth starts, which places and turns the vertices of the mesh.
        math::Vec3 position{};
        math::Quat rotation{};
        EmitterConfig3D::Simulation simulation = EmitterConfig3D::Simulation::Gpu;

        // The parts of a step and the passes over the constraints in each part. More of either hold the cloth stiffer and cost more, and more parts hold it better than as many more passes.
        int substeps = 8;
        int iterations = 2;

        // The share of its stretch that a step takes back, and the share of its folds, from 0 for silk to 1 for a sheet that keeps its shape.
        float stiffness = 1.0F;
        float foldStiffness = 0.1F;

        // Whether the parts of the cloth that lie apart in its mesh stay apart where they meet, so folds pile up in layers instead of passing through each other. They keep about as far from each other as the points of the mesh lie, which a finer mesh makes less.
        bool selfCollision = true;

        // The share of its speed that a step takes away.
        float damping = 0.01F;

        // The push of the air for each meter that it blows through, about 0.6 over the kilograms of a square meter of the cloth.
        float drag = 3.0F;
        math::Vec3 gravity{0.0F, -math::Math::kStandardGravity, 0.0F};

        // The speed of the air, the share of it that its gusts sway to the sides, and the length of a gust in meters.
        math::Vec3 wind{};
        float gusts = 0.3F;
        float gustLength = 2.0F;

        // The distance that the cloth keeps from what it touches, and the friction there, the steepness of the slope that it still lies on, 0 for none.
        float thickness = 0.01F;
        float friction = 0.5F;

        // The walls that the cloth stays inside, which are its bounds too. A cloth whose every vertex hangs from a pinned one needs none and takes its bounds from its length.
        std::optional<math::Box3D> box{};

        // Whether the effects that follow the motion of the surfaces, such as temporal antialiasing and motion blur, follow the cloth as it bends. It costs nothing without such an effect, and it needs the feature of 3D `morphTargets`.
        bool motion = true;
    };

    // A ball that the cloth lies on, or a capsule from its position to its tip, such as an arm, whose velocity carries the cloth along.
    struct Obstacle {
        math::Vec3 position{};
        std::optional<math::Vec3> tip{};
        float radius = 0.25F;
        math::Vec3 velocity{};
    };

    static constexpr std::size_t kMaxVertices = std::size_t{1} << 18;
    static constexpr std::size_t kMaxObstacles = 16;
    static constexpr int kMaxSubsteps = 16;
    static constexpr int kMaxIterations = 16;

    // The seconds of a step, and the most steps of one update, past which a slow frame slows the cloth down.
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kMaxSteps = 4;

    static void describe(core::TypeBuilder<Cloth3D>& type);

    // Takes the vertices, the triangles and the submeshes of the data, and makes its normals new. The jobs outlive the cloth. Throws `std::invalid_argument` for data that does not hold together, more than `kMaxVertices` vertices, options out of their ranges, which the sentence names, the option `motion` in an app whose features of 3D leave `morphTargets` out, and a cloth without a box whose vertices do not all hang from a pinned one.
    Cloth3D(const graphics3d::MeshData3D& source, const Options& settings, core::JobSystem& workers, std::shared_ptr<ParticleKit3D> sharedKit);
    ~Cloth3D();

    Cloth3D(const Cloth3D&) = delete;
    Cloth3D& operator=(const Cloth3D&) = delete;

    // Moves the cloth in steps of `kStep` and shows it where it stands between two steps. The cloth waits while its programs compile. Throws `std::invalid_argument` for a time that is negative or not finite and `std::logic_error` once the frame renders.
    void update(float deltaSeconds);

    // Where the pinned vertices stand from the next update on, which draws the cloth after them. Throws `std::invalid_argument` for a number that is not finite and a rotation without a length.
    void setPose(math::Vec3 position, const math::Quat& rotation);
    [[nodiscard]] math::Vec3 getPosition() const noexcept {
        return target.position;
    }
    [[nodiscard]] const math::Quat& getRotation() const noexcept {
        return target.rotation;
    }

    // Lets go of the pinned vertices, so the cloth falls, until `restart` pins them again. Throws `std::logic_error` for a cloth without a box, which would fall forever.
    void release();
    [[nodiscard]] bool isHeld() const noexcept {
        return held;
    }

    // Puts the cloth back in the shape of its mesh at its pose, at rest and pinned, in the next update.
    void restart();

    // The balls and capsules that the cloth lies on from the next update on, which stand where they are until others take their place. Throws `std::invalid_argument` for more than `kMaxObstacles`, a radius that is not above zero or a number that is not finite.
    void setObstacles(std::span<const Obstacle> value);

    // The solid that the cloth lies on, such as a body or a table, or none without a field. Throws `std::invalid_argument` for a position that is not finite.
    void setCollisionField(const PlacedDistanceField3D& field);

    // Throw `std::invalid_argument` for a number that is not finite.
    void setGravity(math::Vec3 value);
    [[nodiscard]] math::Vec3 getGravity() const noexcept {
        return options.gravity;
    }
    void setWind(math::Vec3 value);
    [[nodiscard]] math::Vec3 getWind() const noexcept {
        return options.wind;
    }

    // Throws `std::invalid_argument` for a share outside 0 to 1.
    void setGusts(float value);
    [[nodiscard]] float getGusts() const noexcept {
        return options.gusts;
    }

    // The mesh of the cloth, whose every handle shows each update.
    [[nodiscard]] const graphics3d::Mesh3D& getMesh() const noexcept {
        return mesh;
    }

    // Writes where the vertices of the mesh stand, three floats each in the order of the mesh, and returns how many fit. Throws `graphics::UnsupportedError` for a cloth that moves on the GPU, whose vertices the CPU never reads.
    std::size_t readPositions(std::span<float> values) const;

    // The points that move, one for all the vertices at one place.
    [[nodiscard]] std::size_t getPointCount() const noexcept {
        return pointCount;
    }
    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Where the cloth moves, which is the CPU also for a cloth that asks for the GPU on a device without its programs.
    [[nodiscard]] EmitterConfig3D::Simulation getSimulation() const noexcept;

  private:
    struct Pose {
        math::Vec3 position{};
        math::Quat rotation{};
    };

    // The fastest speed of a point in meters per second.
    static constexpr float kMaxSpeed = 50.0F;

    // The turns of the slowest wave of the gusts after which all three of them stand as at the start.
    static constexpr float kGustTurns = 10.0F;

    // The share of the gusts that blows along the wind and up across it, where all of it sways to the sides.
    static constexpr float kGustRest = 0.5F;

    // The distance that the parts of a cloth keep from each other, as a share of the mean length between two points of its mesh. Less lets a point slip through between three others.
    static constexpr float kSelfShare = 0.8F;

    // How much of the wind goes up or down before its gusts sway to the side of the right instead of the ground.
    static constexpr float kUpright = 0.99F;

    static void check(const Options& settings);
    static void checkBox(const math::Box3D& box, std::string_view name);
    static void checkShare(float value, std::string_view name);
    static void checkAmount(float value, std::string_view name);
    static void checkCount(int value, int most, std::string_view name);
    static void checkFinite(math::Vec3 value, std::string_view name);
    [[nodiscard]] ClothSettings3D describePart() const;
    void makeMesh(const graphics3d::MeshData3D& source, bool compute);
    void start();
    void step(ClothSettings3D& settings, int left);
    void show(ClothSettings3D& settings);

    // The box around everywhere that the pinned vertices let the cloth reach, or the box of the options with the pinned vertices.
    [[nodiscard]] math::Box3D findBounds() const;

    Options options;
    core::JobSystem& jobs;
    std::shared_ptr<ParticleKit3D> kit;
    std::size_t pointCount = 0;

    // The box around the pinned vertices in the data of the mesh, and how far the cloth reaches from them.
    std::optional<math::Box3D> pins;
    float reach = 0.0F;

    // The distance that the parts of the cloth keep from each other, 0 without `selfCollision`.
    float selfDistance = 0.0F;

    // The simulation, one of the two, with the vertices that the CPU writes.
    std::unique_ptr<ClothSolver3D> solver;
    std::unique_ptr<GpuCloth3D> gpu;
    graphics3d::MeshData3D data;
    graphics3d::Mesh3D mesh;
    PlacedDistanceField3D solid;
    std::vector<Obstacle> obstacles;

    // Where the pinned vertices stood after the last step, and where they go.
    Pose pose;
    Pose target;
    bool held = true;

    // Whether the points go on from where the last update left them. Otherwise the next one lays them in the shape of the mesh.
    bool started = false;
    float pending = 0.0F;
    float gustPhase = 0.0F;

    // The restores of the device end with the cloth.
    core::LifetimeSource lifetime;
};

} // namespace haylen::particles3d
