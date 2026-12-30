#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "3d/particles/BirthLog3D.hpp"
#include "3d/particles/EmitterPlace3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "3d/particles/ParticleMotion3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

class HeightField3D;

// The particles of one emitter on the GPU, which the compute programs of `GpuSimulation3D` move, spawn and draw in the dispatches of the frame, so the CPU never reads a particle. The emitter keeps the emission cycle and asks each step for the particles of its bursts and of its rate. It counts its particles and places the lights of them through reads of the GPU, which arrive some frames later, and knows by the log of its births whether particles may live and the box that holds them.
class GpuEmitter3D final {
  public:
    // The particles that one emission asks for, spread along the way between two points of the world and over the last `span` seconds before the final `rest` seconds of the step, with the velocity of the world that they inherit and a tint over their colors.
    struct Request {
        std::size_t count = 0;
        math::Vec3 from{};
        math::Vec3 to{};
        math::Vec3 inherited{};
        math::Color tint = math::Color::white();
        float span = 0.0F;
        float rest = 0.0F;
    };

    // The emitter as it steps: where it stands, the forces that push its particles, the clock of its turbulence, the share of its emission cycle and the seed of the random numbers of the step.
    struct Moment {
        EmitterPlace3D place{};
        ParticleMotion3D::Forces forces{};
        double clock = 0.0;
        float cycle = 0.0F;
        std::uint32_t seed = 0;
    };

    // A particle that shines, in the world, with its color.
    struct Shining {
        math::Vec3 position{};
        math::Color color{};
    };

    // The ribbons that a frame draws from the first one on, and the box in the world that holds them.
    struct WrittenTrails {
        std::size_t count = 0;
        math::Box3D bounds{};
    };

    // Reads the configuration and the frames of the emitter that owns it.
    GpuEmitter3D(GpuSimulation3D& simulation, const EmitterConfig3D& settings, const std::vector<math::Vec4>& frameRegions, std::uint64_t noiseSeed);
    ~GpuEmitter3D();

    GpuEmitter3D(const GpuEmitter3D&) = delete;
    GpuEmitter3D& operator=(const GpuEmitter3D&) = delete;

    // Whether every program that the steps and the draws of the emitter run compiled, the ones of the modules too, which the first call starts in the background.
    [[nodiscard]] bool isReady();

    // Takes the configuration again after a change, which keeps the live particles while it keeps the room of the particles, of their trails, of the lights and of the sub-emitters. Throws `std::invalid_argument` for a module whose compute program does not read or runs other workgroups.
    void configure();

    // Hands the attractors to the kernels again with the next particles that move or are born, since the dispatches that the frame already holds read the places from before.
    void followAttractors() noexcept {
        attractorsMoved = true;
    }
    void setCollisionHeights(const std::shared_ptr<const HeightField3D>& value);
    void setCollisionField(const PlacedDistanceField3D& value);
    void setVectorField(const PlacedVectorField3D& value);

    // Takes the depth of the world that shows the emitter, whose surfaces the particles of the collision type `Depth` hit, or null for none.
    void setSceneDepth(std::shared_ptr<const graphics3d::SceneDepth3D> value) noexcept {
        sceneDepth = std::move(value);
    }

    // Moves the particles that live in the world to an origin that moved by the offset, in the next dispatches that the emitter makes, with the places that the frame before drew them from, the box that holds them and the lights.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    // Moves the particles for the seconds, runs the modules, removes the ones whose lives ended with the records they fire for the sub-emitters and spawns the particles of the requests. A step of an emitter without any runs nothing.
    void step(float deltaSeconds, const std::array<Request, 2>& requests, const Moment& moment);

    // Spawns the particles of a request between two steps, which fire the sub-emitters of births as the particles of a step do.
    void burst(const Request& request, const Moment& moment);

    // Spawns the particles that the records of the sub-emitter at the index of the parent ask for, after the parent wrote them. The particles of the parent may still live.
    void spawnFrom(const GpuEmitter3D& parent, std::size_t subEmitter, const Moment& moment);

    // Adds the points that came due to the trail of every particle, the newest one where the particle is now.
    void sampleTrails(std::size_t points);

    // Ends every particle, or also numbers the next particle as the first one for a restart, in the next dispatches that the emitter makes.
    void clear(bool restart) noexcept;

    // Writes the particles as the copies of a batch where they stand now and where they stood as they were written before, sorted for the viewer when there is one, and returns them, or nothing when no particle may live.
    [[nodiscard]] std::optional<graphics3d::WrittenCopies3D> writeCopies(const EmitterPlace3D& place, const std::optional<math::Vec3>& viewer);

    // Writes the trails of the particles as ribbons into the vertices of a mesh that `RibbonMesh3D` made for them, or nothing while no particle may have a trail.
    [[nodiscard]] std::optional<WrittenTrails> writeTrails(const EmitterPlace3D& place, const graphics::Buffer& vertices);

    // Whether the last copies stood somewhere else before, so a frame that changes nothing writes them once more, at rest.
    [[nodiscard]] bool hasMovingCopies() const noexcept {
        return movingCopies;
    }

    // The count of live particles that the last read of the GPU gave, which is 0 at once when no particle may live.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return births.isEmpty() ? 0 : count;
    }
    [[nodiscard]] bool mayHaveParticles() const noexcept {
        return !births.isEmpty();
    }

    // The particles that shone in the last read of the GPU, none once no particle may live, and how many reads and losses of the device changed what the emitter shows without a step.
    [[nodiscard]] std::span<const Shining> getShining() const noexcept {
        return births.isEmpty() ? std::span<const Shining>{} : shining;
    }
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The box in the world that holds the copies of the particles that may live, with the emitter at the place.
    [[nodiscard]] math::Box3D getBounds(const EmitterPlace3D& place) const;

  private:
    // The uniform block of a dispatch, as `particles3d_params` lays it out.
    struct Block {
        std::array<float, 4> update{};
        std::array<float, 4> place{};
        std::array<float, 4> turn{};
        std::array<float, 4> beforePlace{};
        std::array<float, 4> beforeTurn{};
        std::array<float, 4> gravity{};
        std::array<float, 4> turbulence{};
        std::array<float, 4> viewer{};
        std::array<std::int32_t, 4> words{};
        std::array<std::int32_t, 4> births{};
        std::array<std::array<float, 4>, 2> spawnFrom{};
        std::array<std::array<float, 4>, 2> spawnTo{};
        std::array<std::array<float, 4>, 2> spawnMotion{};
        std::array<std::array<float, 4>, 2> spawnTint{};
        std::array<std::int32_t, 4> spawnWords{};
        std::array<float, 4> fieldPlace{};
        std::array<float, 4> vectorLow{};
        std::array<float, 4> vectorSize{};
        std::array<float, 4> vectorPlace{};
        std::array<float, 4> depthEye{};
        std::array<std::array<float, 4>, 3> depthAxes{};
        std::array<float, 4> depthProjection{};
        std::array<float, 4> depthOffsets{};
    };

    // The room that a configuration takes on the GPU and where the parts of the state lie, in words.
    struct Layout {
        std::size_t capacity = 0;
        std::size_t trailLength = 0;
        std::size_t lights = 0;
        std::vector<std::size_t> subCapacities;
        std::size_t groups = 0;
        std::size_t reports = 0;
        std::size_t blocks = 0;
        std::size_t records = 0;
        std::size_t words = 0;

        [[nodiscard]] bool operator==(const Layout& other) const noexcept = default;
    };

    // What the particles of the configuration reach at most at a scale of 1: how far from the emitter they are born, their speed as they leave, the push of the forces that no step changes, the reach of their copies and the share of their velocity that the curve of the speed passes on.
    struct Reach {
        float birth = 0.0F;
        float speed = 0.0F;
        float acceleration = 0.0F;
        float extent = 0.0F;
        float gain = 1.0F;
    };

    using Named = graphics::ComputePrograms::Named;
    using Resource = graphics::ComputeProgram::Resource;

    // The words of the state, the arguments and the inputs that the CPU writes or reads, as `particles3d_settings` names them.
    static constexpr std::size_t kBlocks = 8;
    static constexpr std::size_t kGroups = 9;
    static constexpr std::size_t kRecords = 10;
    static constexpr std::size_t kSubCount = 11;
    static constexpr std::size_t kTriggerCounts = 12;
    static constexpr std::size_t kParticleGroups = 0;
    static constexpr std::size_t kBirthGroups = 3;
    static constexpr std::size_t kLiveGroups = 6;
    static constexpr std::size_t kArgumentWords = 9;
    static constexpr std::size_t kFixedInputs = 87;

    static constexpr std::size_t kParticleBytes = 80;
    static constexpr std::size_t kTrailPointBytes = 12;
    static constexpr std::size_t kRecordWords = 9;
    static constexpr std::size_t kReportWords = 7;
    static constexpr std::size_t kCurveSamples = 64;

    // How far the box of an emitter reaches in meters, and how fast its particles are taken to be in meters per second, where nothing bounds them.
    static constexpr float kFar = graphics3d::RenderWorld3D::kBoundless;

    void prepareModules();
    [[nodiscard]] Layout plan() const;
    [[nodiscard]] static Resource bound(const graphics::Buffer& buffer) noexcept;

    // The ground or the solid that the particles collide with, and the vectors that push them.
    [[nodiscard]] Resource getGround();
    [[nodiscard]] Resource getVectors();

    // The depth of the view that the particles collide with, or an image without surfaces until a view drew one.
    [[nodiscard]] bool seesDepth() const noexcept;
    [[nodiscard]] Resource getDepth();
    [[nodiscard]] static std::array<float, 4> pack(math::Vec3 value, float last) noexcept;
    [[nodiscard]] static std::array<float, 4> pack(const math::Quat& value) noexcept;
    [[nodiscard]] static float getLargest(math::FloatRange range) noexcept;

    void setFloat(std::size_t index, float value) noexcept;
    void setRange(std::size_t index, math::FloatRange range) noexcept;
    void setTriple(std::size_t index, math::Vec3 value) noexcept;

    // Starts a list after the words so far, with its count at the place and its first word after it.
    void startList(std::size_t index, std::size_t size);
    void append(std::span<const float> values);
    void appendColors(std::span<const math::Color> colors);
    void appendCurve(std::size_t index, const math::EasingCurve& curve);
    void appendShape();
    void appendSubEmitters();
    void writeInputs();
    void measure();

    // The largest size that a particle draws at while its life goes on, without the scale of the emitter.
    [[nodiscard]] float measureSize() const noexcept;

    void build(const Layout& planned);
    void refill();
    void runPending();
    void followSettings();
    [[nodiscard]] Block makeBlock(const Moment& moment) const;
    [[nodiscard]] Resource writeBlock(const Block& block);
    static void setRequest(Block& block, std::size_t index, const Request& request, const Moment& moment, std::size_t room) noexcept;
    [[nodiscard]] std::size_t getRecordsWord(std::size_t subEmitter) const noexcept;
    void dispatch(GpuSimulation3D::Program program, std::initializer_list<Named> named, std::size_t groupsWord);
    void dispatch(GpuSimulation3D::Program program, std::initializer_list<Named> named, int groups);
    [[nodiscard]] static int getGroups(std::size_t invocations, int size = GpuSimulation3D::kWorkgroupSize) noexcept;

    // Spawns what the plan before it counted, from the requests of the block or from the records of a parent, and once more for the records of the newborn where sub-emitters follow births.
    void spawnPlanned(Block block, const GpuEmitter3D* parent);
    void readBack(const Block& block);
    void takeReport(std::span<const std::uint8_t> bytes, std::uint64_t born, const math::DVec3& origin);
    [[nodiscard]] BirthLog3D::Motion getMotion(const Moment& moment) const noexcept;

    // Notes particles that are born in the box of the world with at most the inherited speed.
    void noteBirths(std::size_t made, const math::Box3D& from, float inherited, const Moment& moment);

    // Joins a box of the space of the particles with the bounds that bring the particles that leave them back on the other side.
    [[nodiscard]] math::Box3D addWrap(const math::Box3D& box, const EmitterPlace3D& place) const;

    // Joins a box of the space of the particles with where the surfaces and the bounds of the emitter at the place set down what it holds.
    [[nodiscard]] math::Box3D addSurfaces(const math::Box3D& moved, const EmitterPlace3D& place) const;

    // The box in the world of the particles that may live, with their whole way from their birth on, with the emitter at the place.
    [[nodiscard]] math::Box3D getPlaces(const EmitterPlace3D& place) const;
    [[nodiscard]] bool isBoundless() const noexcept;

    // The box in the world of particles that nothing but the bounds of the emitter holds, with the reach around each one.
    [[nodiscard]] math::Box3D getLimits(const EmitterPlace3D& place, float extent) const;

    // The highest speed that the particles may have.
    [[nodiscard]] float getFastest() const noexcept;
    [[nodiscard]] bool stretches() const noexcept;

    // The ways from the space of an emitter without its scale to the world and back.
    [[nodiscard]] static math::Mat4 getToWorld(const EmitterPlace3D& place) noexcept;
    [[nodiscard]] static math::Mat4 getFromWorld(const EmitterPlace3D& place);

    // Lays the particles out from the farthest to the nearest to the viewer of the block in the buffer that the next step overwrites.
    void sort(const Resource& block, std::size_t drawn, int groups);

    GpuSimulation3D& gpu;
    graphics::ComputePrograms& programs;
    const EmitterConfig3D& config;
    const std::vector<math::Vec4>& frames;
    std::uint64_t seed = 0;

    Layout layout;
    Reach reach;
    BirthLog3D births;
    bool hasBirthSubs = false;
    std::array<graphics::Buffer, 2> particles;
    std::size_t current = 0;
    std::array<graphics::Buffer, 2> trails;
    graphics::Buffer state;
    graphics::ComputePrograms::Words inputs;
    graphics::Buffer arguments;
    graphics::Buffer copies;
    graphics::Buffer keys;
    graphics::Buffer order;
    std::vector<graphics::ComputeProgram> modules;

    // The options of each module as the uniform block of its program holds them, empty for a program without the block.
    std::vector<std::vector<HaylenVec4>> moduleOptions;
    std::vector<std::uint32_t> inputWords;
    std::vector<float> shapeValues;
    std::uint64_t poseRevision = 0;
    bool attractorsMoved = false;
    std::shared_ptr<const HeightField3D> heights;
    PlacedDistanceField3D collisionField;
    PlacedVectorField3D vectorField;
    std::shared_ptr<const graphics3d::SceneDepth3D> sceneDepth;
    float highestSample = 0.0F;

    // The slot of the newest point of every trail, and whether a particle may have a trail since the last clear.
    std::size_t trailSlot = 0;
    bool sampled = false;

    // What the next dispatches do first: a clear, which tells whether it restarts the numbers of the particles, or a move of the origin.
    std::optional<bool> pendingClear;
    math::DVec3 pendingShift{};
    bool simulated = false;

    // Where the emitter stood as its copies were written, and the seconds that its particles moved since.
    std::optional<EmitterPlace3D> drawnPlace;
    float sinceDrawn = 0.0F;
    bool movingCopies = false;

    std::size_t count = 0;
    std::vector<Shining> shining;
    std::uint64_t revision = 0;

    // How far the origin moved since the emitter began, which a read that arrives later measures its places from, and the number of the clears, whose reads arrive into nothing.
    math::DVec3 shifted{};
    std::uint64_t generation = 0;
    bool reading = false;
    core::LifetimeSource reads;
};

} // namespace haylen::particles3d
