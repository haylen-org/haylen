#include "support/BenchmarkRays.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <utility>

#include "3d/graphics/TraceMeshes3D.hpp"
#include "3d/graphics/TraceScene3D.hpp"
#include "core/EmbeddedFiles.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/BenchmarkFrames.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::bench {

// The world of the rays with its trees on the GPU, which the drawings of the rows share, and the times that its frames took.
class BenchmarkRays::Room final {
  public:
    static constexpr int kStatues = 256;
    static constexpr float kWidth = 24.0F;
    static constexpr float kHeight = 5.0F;

    // The trees that the moving world makes while they are timed.
    static constexpr int kRemakes = 100;

    Room(core::Engine& running, std::span<const graphics3d::MeshData3D> statues) : device(running.getGraphics()), composer(running.getFrameComposer()), meshes(device, running.getJobs()), scene(device, composer, running.getJobs(), running.getService<graphics3d::Graphics3DPlugin>().getShaders(), meshes) {
        constexpr int kRow = 16;
        const std::vector<graphics3d::Material3D> stone{graphics3d::Material3D::create({.roughness = 0.7F})};
        const math::Mat4 middle = math::Mat4::compose({0.0F, kHeight * 0.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
        static_cast<void>(world.add({.mesh = graphics3d::Mesh3D::create(device, graphics3d::Primitives3D::box({.size = {kWidth, kHeight, kWidth}, .inward = true, .tangents = false})), .materials = stone, .transform = middle}));

        std::vector<graphics3d::Mesh3D> made;
        for (const graphics3d::MeshData3D& statue : statues) {
            made.push_back(graphics3d::Mesh3D::create(device, statue));
        }

        for (int index = 0; index < kStatues; ++index) {
            const math::Vec3 place{(static_cast<float>(index % kRow) - 7.5F) * 1.4F, 0.7F, (static_cast<float>(index / kRow) - 7.5F) * 1.4F};
            turning = world.add({.mesh = made[static_cast<std::size_t>(index) % made.size()], .materials = stone, .transform = placeStatue(place, static_cast<float>(index) * 0.7F)});
        }
    }

    // Plays a frame of the still world while its first tree is made.
    void build() {
        if (!began) {
            began = Clock::now();
        }

        update(false);
        if (scene.getState() == graphics3d::TraceScene3D::State::Ready && !built) {
            built = getMilliseconds(*began);
        }
    }

    // Plays a frame in which one statue turns. The first tree that follows the moving world lays the buffers out again, so the time counts from the one after it.
    void move() {
        turn += 0.02F;
        world.setTransform(turning, placeStatue({10.5F, 0.7F, 10.5F}, turn));
        const Clock::time_point before = Clock::now();
        update(true);
        updating += getMilliseconds(before);
        if (!scene.isStanding() || scene.getRoot() == root) {
            return;
        }

        root = scene.getRoot();
        if (++remakes == 1) {
            began = Clock::now();
            updating = 0.0;
        } else if (remakes == kRemakes + 1) {
            remade = getMilliseconds(*began) / kRemakes;
            updating /= kRemakes;
        }
    }

    // Whether the first tree stands, and whether the trees of the moving world were timed, or whether the device refused the world.
    [[nodiscard]] bool isBuilt() const {
        return built.has_value() || isRefused();
    }
    [[nodiscard]] bool isRemade() const {
        return remade.has_value() || isRefused();
    }

    [[nodiscard]] bool isRefused() const {
        return scene.getState() == graphics3d::TraceScene3D::State::Unsupported;
    }

    [[nodiscard]] const std::string& getReason() const {
        return scene.getReason();
    }

    // The milliseconds until the first tree stood, those between two trees of the moving world, and those that each of these took of the frame thread.
    [[nodiscard]] double getBuildTime() const {
        return built.value_or(0.0);
    }
    [[nodiscard]] double getRemakeTime() const {
        return remade.value_or(0.0);
    }
    [[nodiscard]] double getUpdateTime() const {
        return updating;
    }

    // Follows the rays of the list in a pass of the frame.
    void follow(const graphics::ComputeProgram& program, const graphics::Buffer& list, const graphics::Buffer& stops) {
        static_cast<void>(composer.getRenderGraph().addStep(kPass, [this, program, list, stops](const graphics::RenderGraph&) { dispatch(program, list, stops); }));
    }

    static constexpr std::string_view kPass = "haylen-benchmark-rays";

  private:
    using Clock = std::chrono::steady_clock;

    static constexpr std::size_t kRaysSlot = 6;
    static constexpr std::size_t kStopsSlot = 7;

    [[nodiscard]] static double getMilliseconds(Clock::time_point since) {
        return std::chrono::duration<double, std::milli>(Clock::now() - since).count();
    }

    [[nodiscard]] static math::Mat4 placeStatue(math::Vec3 place, float angle) {
        return math::Mat4::compose(place, math::Quat::fromAxisAngle(math::Vec3::up(), angle), {0.6F, 0.6F, 0.6F});
    }

    void update(bool moves) {
        const std::array<std::span<const lighting3d::Light3D>, 1> seen{world.getLights()};
        scene.update(world, seen, moves, moves, ++frame);
    }

    void dispatch(const graphics::ComputeProgram& program, const graphics::Buffer& list, const graphics::Buffer& stops) {
        gpu::Device::ComputeBindings bindings;
        scene.bind(bindings);
        bindings.storageBuffers[kRaysSlot] = list.getGpuBuffer();
        bindings.storageBuffers[kStopsSlot] = stops.getGpuBuffer();
        composer.beginComputePass(kPass);
        device.getGpu().applyComputePipeline(program.getPipeline(device));
        device.getGpu().applyComputeBindings(bindings);
        device.getGpu().dispatch(static_cast<int>(kRays) / program.getWorkgroupSize(device)[0], 1, 1);
        composer.endComputePass();
    }

    graphics::Device& device;
    graphics::FrameComposer& composer;
    graphics3d::RenderWorld3D world;
    graphics3d::MeshInstance3D turning{};
    graphics3d::TraceMeshes3D meshes;
    graphics3d::TraceScene3D scene;
    std::uint64_t frame = 0;
    std::uint32_t root = 0;
    float turn = 0.0F;
    int remakes = 0;
    std::optional<Clock::time_point> began;
    std::optional<double> built;
    std::optional<double> remade;
    double updating = 0.0;
};

BenchmarkRays::BenchmarkRays(core::Engine& measured, BenchmarkFrames& rows) noexcept : engine(measured), frames(rows) {}

void BenchmarkRays::measure() {
    if (!graphics3d::TraceScene3D::canTrace(engine.getGraphics().getGpu().getCapabilities())) {
        std::printf("The rays through a world of 3D have no rows. They need a device that runs compute programs with %zu storage buffers.\n", gpu::Device::kMaxStorageBuffers);
        return;
    }

    constexpr std::string_view kName = "Rays, room of 256 statues of 200 thousand triangles";
    const std::array<graphics3d::MeshData3D, 2> statues = makeStatues();
    const auto room = std::make_shared<Room>(engine, statues);
    if (!play(room, &Room::build, &Room::isBuilt) || room->isRefused()) {
        BenchmarkTable::printValue(kName, room->isRefused() ? room->getReason() : "Failed, the trees of the room never reached the GPU.");
        return;
    }

    measureRays(room, "Rays of a camera, nearest surface", makeCameraRays(), "benchmark_rays_nearest");
    measureRays(room, "Rays scattered off the floor, nearest surface", makeScatteredRays(), "benchmark_rays_nearest");
    measureRays(room, "Rays from the floor to a lamp, any surface", makeLampRays(), "benchmark_rays_any");
    BenchmarkTable::printValue(kName, std::format("{:.1f} ms until its first trees stand", room->getBuildTime()));

    // The rays start at the tree of the still world, so the world moves after them.
    if (!play(room, &Room::move, &Room::isRemade) || room->isRefused()) {
        BenchmarkTable::printValue("  While a statue turns", room->isRefused() ? room->getReason() : "Failed, the trees never followed the statue.");
        return;
    }

    BenchmarkTable::printValue("  While a statue turns", std::format("{:.2f} ms for each new tree, {:.3f} ms of them on the frame thread", room->getRemakeTime(), room->getUpdateTime()));
}

std::array<graphics3d::MeshData3D, 2> BenchmarkRays::makeStatues() {
    graphics3d::MeshData3D rock = graphics3d::Primitives3D::sphere({.radius = 1.0F, .widthSegments = 448, .heightSegments = 224, .tangents = false});
    for (math::Vec3& position : rock.positions) {
        position = position * (1.0F + 0.12F * std::sin(position.x * 5.0F) * std::sin(position.y * 7.0F + 1.0F) * std::sin(position.z * 6.0F));
    }

    rock.generateNormals(math::Math::kPi);
    rock.recomputeBounds();
    return {graphics3d::Primitives3D::torusKnot({.radius = 0.7F, .tube = 0.25F, .tubularSegments = 1000, .radialSegments = 100, .tangents = false}), std::move(rock)};
}

BenchmarkRays::Rays BenchmarkRays::makeCameraRays() {
    constexpr std::size_t kTile = 8;
    const math::Vec3 eye{-11.0F, 3.5F, 11.0F};
    const math::Vec3 ahead = (math::Vec3{0.0F, 0.5F, 0.0F} - eye).getNormalized();
    const math::Vec3 right = math::Vec3::cross(ahead, math::Vec3::up()).getNormalized();
    const math::Vec3 above = math::Vec3::cross(right, ahead);

    Rays rays;
    rays.reserve(kRays * 2);
    for (std::size_t ray = 0; ray < kRays; ++ray) {
        const std::size_t tile = ray / (kTile * kTile);
        const std::size_t x = tile % (kSide / kTile) * kTile + ray % kTile;
        const std::size_t y = tile / (kSide / kTile) * kTile + ray / kTile % kTile;
        const float across = (static_cast<float>(x) + 0.5F) / static_cast<float>(kSide) - 0.5F;
        const float down = (static_cast<float>(y) + 0.5F) / static_cast<float>(kSide) - 0.5F;
        rays.push_back(math::Vec4::fromVec3(eye, 1000.0F));
        rays.push_back(math::Vec4::fromVec3(ahead + right * across - above * down, 0.0F));
    }

    return rays;
}

BenchmarkRays::Rays BenchmarkRays::makeScatteredRays() {
    constexpr float kReach = Room::kWidth * 0.49F;
    math::Random random{85};
    Rays rays;
    rays.reserve(kRays * 2);
    for (std::size_t ray = 0; ray < kRays; ++ray) {
        const float x = random.range(-kReach, kReach);
        const float z = random.range(-kReach, kReach);
        rays.push_back({x, 0.001F, z, 1000.0F});
        rays.push_back(math::Vec4::fromVec3(random.onSphere() + math::Vec3::up(), 0.0F));
    }

    return rays;
}

BenchmarkRays::Rays BenchmarkRays::makeLampRays() {
    constexpr float kReach = Room::kWidth * 0.49F;
    const math::Vec3 lamp{0.0F, Room::kHeight - 0.5F, 0.0F};
    math::Random random{85};
    Rays rays;
    rays.reserve(kRays * 2);
    for (std::size_t ray = 0; ray < kRays; ++ray) {
        const float x = random.range(-kReach, kReach);
        const float z = random.range(-kReach, kReach);
        const math::Vec3 origin{x, 0.001F, z};
        rays.push_back(math::Vec4::fromVec3(origin, 0.999F));
        rays.push_back(math::Vec4::fromVec3(lamp + random.inSphere(0.3F) - origin, 0.0F));
    }

    return rays;
}

bool BenchmarkRays::play(const std::shared_ptr<Room>& room, void (Room::*step)(), bool (Room::*hasEnded)() const) {
    constexpr std::chrono::seconds kTimeout{120};
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([room, step](core::Engine&) { ((*room).*step)(); }));
    const auto started = std::chrono::steady_clock::now();
    while (!((*room).*hasEnded)()) {
        if (engine.getError() != nullptr || std::chrono::steady_clock::now() - started > kTimeout) {
            return false;
        }

        engine.frame(BenchmarkFrames::kFrameSeconds);
    }

    return true;
}

void BenchmarkRays::measureRays(const std::shared_ptr<Room>& room, std::string_view name, const Rays& rays, std::string_view program) {
    graphics::Device& device = engine.getGraphics();
    const graphics::ComputeProgram follower(device, graphics::Shader::parse(core::EmbeddedFiles::getBenchmarkRaysShader()), program);
    const graphics::Buffer list = device.createBuffer(std::as_bytes(std::span(rays)), {.usage = {.storage = true}, .label = "haylen-benchmark-rays"});
    const graphics::Buffer stops = device.createBuffer(kRays * sizeof(float), {.usage = {.storage = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-benchmark-stops"});
    const BenchmarkFrames::Draw draw = [room, follower, list, stops](core::Engine&) { room->follow(follower, list, stops); };
    frames.measure(name, draw);

    const std::optional<BenchmarkFrames::PassTimes> times = frames.measurePass(Room::kPass, draw);
    if (times && times->pass > 0.0) {
        BenchmarkTable::printValue("  Rays in a second", std::format("{:.1f} million, {} rays in {:.3f} ms of the GPU", static_cast<double>(kRays) / times->pass / 1000.0, kRays, times->pass));
    }
}

} // namespace haylen::bench
