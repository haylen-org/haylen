#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/lighting/Light2D.hpp"
#include "haylen/2d/particles/EmitterConfig2D.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {
class DistanceField2D;
class Renderer2D;
} // namespace haylen::graphics2d

namespace haylen::physics2d {
class PhysicsWorld2D;
}

namespace haylen::particles2d {

// The particles of one emitter on the GPU, which the compute programs of `GpuSimulation2D` move, spawn and draw in the dispatches of the frame, in the order the emitter asks for them, so the CPU never reads a particle. The emitter keeps the emission cycle and asks each step for the particles of its bursts and of its rate, and it counts its particles through reads of the GPU, which arrive some frames later. Every step, burst and birth counts as a change, and a read covers the changes before it was asked for.
class GpuEmitter2D final {
  public:
    // The bytes of a particle, and the vertices across each point of its trail.
    static constexpr std::size_t kParticleBytes = 64;
    static constexpr std::size_t kTrailVertices = 4;

    // Where the emitter stands as it steps or draws: its position, scale, rotation and mirror, the way that the noise of its turbulence slid to the right with its clock, its position in the space of its particles and the point of the world that the positions of its particles are relative to.
    struct Place {
        math::Vec2 position{};
        float scale = 1.0F;
        float rotation = 0.0F;
        bool mirrored = false;
        math::Noise2D::Slide slide{};
        math::Vec2 center{};
        math::Vec2 origin{};
    };

    // The particles that one emission of a step asks for, spread along the segment from `from` to `to` and over the last `span` seconds before the final `rest` seconds of the step, with the velocity they inherit.
    struct Request {
        std::size_t count = 0;
        math::Vec2 from{};
        math::Vec2 to{};
        math::Vec2 inherited{};
        float span = 0.0F;
        float rest = 0.0F;
    };

    // What the emitter derives from its configuration: the sources of its frames, the weights of its spawn area, the shortening of its tilt and the seed of its noise.
    struct Derived {
        std::span<const math::Rect2D> frames;
        std::span<const float> shapeWeights;
        float flatten = 1.0F;
        std::uint64_t seed = 0;
    };

    // Throws what `configure` throws.
    GpuEmitter2D(GpuSimulation2D& gpu, const EmitterConfig2D& config, const Derived& derived);

    GpuEmitter2D(const GpuEmitter2D&) = delete;
    GpuEmitter2D& operator=(const GpuEmitter2D&) = delete;
    ~GpuEmitter2D();

    // Takes a configuration, which keeps the live particles while it keeps the room of the particles, of the trails, of the lights and of the sub-emitters. Throws `std::invalid_argument` for a module that gives no compute program or runs other workgroups.
    void configure(const EmitterConfig2D& config, const Derived& derived);

    // Writes the settings again after a change of the attractors or of the shape points.
    void writeInputs(const EmitterConfig2D& config, const Derived& derived);

    // Gives world collision the shapes of a physics world whose categories the mask holds, or none, and field collision a distance field, or none.
    void setCollisionWorld(const physics2d::PhysicsWorld2D* world, std::uint32_t mask) noexcept;
    void setCollisionField(const graphics2d::DistanceField2D* field) noexcept;

    // Whether every program that the steps and the draws run compiled, the ones of the modules too. The first call starts the compiles in the background. Throws `std::runtime_error` with the sentence of a program that does not compile.
    [[nodiscard]] bool isReady();

    // Places the emitter for the steps and the draws that follow.
    void setPlace(const Place& value) noexcept {
        place = value;
    }

    // Moves the particles for the seconds, runs the modules, removes the particles whose lives ended with the records they fire for the sub-emitters, spawns the particles of the requests, whose tints of the cycle time read the share of the cycle, and writes the points of every trail that came due. Throws `std::invalid_argument` for a distance field that was not uploaded.
    void step(float deltaSeconds, const std::array<Request, 2>& requests, float cycle, std::uint32_t seed, std::size_t trailPoints);

    // Spawns the particles of a burst between two steps, which fire the sub-emitters of births as the particles of a step do.
    void burst(const Request& request, float cycle, std::uint32_t seed);

    // Spawns the particles that the records of the sub-emitter at the index of the parent ask for, after the parent wrote them.
    void spawnFrom(const GpuEmitter2D& parent, std::size_t subEmitter, float cycle, std::uint32_t seed);

    // Ends every particle, or also numbers the next particle as the first one for a restart, in the next dispatches that the emitter makes.
    void clear(bool restart) noexcept;

    // Draws the sprites, the trails and, in a lit canvas, the lights of the particles, which the first draw of a frame writes.
    void draw(graphics2d::Renderer2D& renderer, const EmitterConfig2D& config);

    // The count of live particles that the last read of the GPU gave.
    [[nodiscard]] std::size_t getCount() const noexcept {
        return count;
    }

    // Whether particles may live: the last read counted some, or a spawn came after the read was asked for.
    [[nodiscard]] bool mayHaveParticles() const noexcept {
        return count > 0 || lastSpawn > readChange;
    }

  private:
    // The uniform block of a dispatch, as `particles2d_params` lays it out.
    struct Block {
        std::array<float, 4> update{};
        std::array<float, 4> place{};
        std::array<float, 4> origin{};
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> births{};
        std::array<std::array<float, 4>, 2> spawnFrom{};
        std::array<std::array<float, 4>, 2> spawnMotion{};
        std::array<std::array<float, 4>, 2> spawnTint{};
        std::array<std::int32_t, 4> spawnCounts{};
        std::array<float, 4> spawnCycle{};
        std::array<float, 4> fieldArea{};
        std::array<std::int32_t, 4> fieldCells{};
        std::array<float, 4> slide{};
    };

    // The room that a configuration takes on the GPU and where the parts of the state lie, in words.
    struct Layout {
        std::size_t capacity = 0;
        std::size_t trailLength = 0;
        std::size_t lights = 0;
        std::vector<std::size_t> subCapacities;
        std::size_t groups = 0;
        std::size_t blocks = 0;
        std::size_t records = 0;
        std::size_t trails = 0;
        std::size_t words = 0;

        [[nodiscard]] bool operator==(const Layout& other) const noexcept = default;
    };

    using Named = graphics::ComputePrograms::Named;

    // The words of the state, the arguments and the inputs that the CPU writes or reads, as `particles2d_settings` names them.
    static constexpr std::size_t kTrails = 7;
    static constexpr std::size_t kBlocks = 8;
    static constexpr std::size_t kGroups = 9;
    static constexpr std::size_t kRecords = 10;
    static constexpr std::size_t kSubCount = 11;
    static constexpr std::size_t kTriggerCounts = 12;
    static constexpr std::size_t kParticleGroups = 0;
    static constexpr std::size_t kBirthGroups = 3;
    static constexpr std::size_t kSpriteDraw = 6;
    static constexpr std::size_t kLightDraw = 10;
    static constexpr std::size_t kTrailDraw = 14;
    static constexpr std::size_t kLightGroups = 19;
    static constexpr std::size_t kLiveGroups = 22;
    static constexpr std::size_t kArgumentWords = 25;
    static constexpr std::size_t kFixedInputs = 136;
    static constexpr std::size_t kLightRecord = 100;

    static constexpr std::size_t kRecordWords = 8;
    static constexpr std::size_t kTrailSegmentIndices = 18;
    static constexpr std::size_t kCurveSamples = 64;

    // The grid of the shapes of the world: its header of ten words and the twenty words of each part, over at most 64 cells along each side.
    static constexpr std::size_t kWorldHeader = 10;
    static constexpr std::size_t kPartWords = 20;
    static constexpr float kMaxCells = 64.0F;

    [[nodiscard]] Layout plan(const EmitterConfig2D& config) const;
    [[nodiscard]] static std::vector<std::uint32_t> makeInputs(const EmitterConfig2D& config, const Derived& derived, const Layout& planned);
    [[nodiscard]] static std::vector<std::uint32_t> makeTrailIndices(std::size_t capacity, std::size_t length);
    [[nodiscard]] static std::uint32_t append(std::vector<std::uint32_t>& words, std::span<const float> values);
    [[nodiscard]] static std::uint32_t appendCurve(std::vector<std::uint32_t>& words, const math::EasingCurve& curve);
    [[nodiscard]] static std::uint32_t appendColors(std::vector<std::uint32_t>& words, std::span<const math::Color> colors);
    static void setFloat(std::vector<std::uint32_t>& words, std::size_t index, float value) noexcept;
    static void setRange(std::vector<std::uint32_t>& words, std::size_t index, math::FloatRange range) noexcept;
    static void setPair(std::vector<std::uint32_t>& words, std::size_t index, math::Vec2 value) noexcept;
    [[nodiscard]] static graphics::ComputeProgram::Resource bound(const graphics::Buffer& buffer) noexcept;
    [[nodiscard]] static std::size_t cellOf(float value, float start, float size, std::size_t cells) noexcept;

    void build(const Layout& planned);
    void refill();
    void prepareModules(const EmitterConfig2D& config);
    void writeCollision();
    void runClear();
    [[nodiscard]] Block makeBlock() const;
    [[nodiscard]] graphics::ComputeProgram::Resource writeBlock(const Block& block);
    [[nodiscard]] graphics::ComputeProgram::Resource getField() const;
    [[nodiscard]] std::size_t getRecordsWord(std::size_t subEmitter) const noexcept;
    void dispatch(const graphics::ComputeProgram& program, std::initializer_list<Named> named, std::optional<std::size_t> groupsWord);
    void dispatch(GpuSimulation2D::Program program, std::initializer_list<Named> named, std::optional<std::size_t> groupsWord);
    void writeDraws(graphics2d::Renderer2D& renderer);
    void readCount();

    GpuSimulation2D& gpu;
    graphics::ComputePrograms& programs;
    Place place;
    Layout layout;
    bool hasBirthSubs = false;
    bool usesWorld = false;
    bool usesField = false;
    std::vector<graphics::ComputeProgram> modules;

    // The options of each module as the uniform block of its program holds them, empty for a program without the block.
    std::vector<std::vector<HaylenVec4>> moduleOptions;
    std::array<graphics::Buffer, 2> particles;
    std::size_t current = 0;
    graphics::Buffer state;
    graphics::ComputePrograms::Words inputs;
    graphics::Buffer arguments;
    graphics::ComputePrograms::Words collision;
    graphics::Buffer instances;
    graphics::Buffer lights;
    graphics::Buffer trailVertices;
    graphics::Buffer trailIndices;
    lighting2d::Light2D lightTemplate;
    std::vector<std::uint32_t> collisionWords;
    std::vector<std::uint32_t> writtenCollision;
    std::vector<physics2d::Simulation2D::Part> parts;
    std::vector<std::uint32_t> cellCounts;
    const physics2d::PhysicsWorld2D* collisionWorld = nullptr;
    std::uint32_t collisionMask = ~std::uint32_t{0};
    const graphics2d::DistanceField2D* collisionField = nullptr;
    std::uint32_t trailRegion = 0;
    std::uint32_t trailSlot = 0;
    std::optional<bool> pendingClear;
    std::vector<std::uint32_t> inputWords;
    bool simulated = false;
    std::optional<std::uint64_t> drawnFrame;
    std::size_t count = 0;
    std::uint64_t changes = 0;
    std::uint64_t lastSpawn = 0;
    std::uint64_t readChange = 0;
    std::uint64_t generation = 0;
    bool reading = false;
    core::LifetimeSource reads;
};

} // namespace haylen::particles2d
