#include "haylen/3d/graphics/MetaballMesh3D.hpp"

#include <array>
#include <vector>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The programs of the package `metaballs3d` with the balls that they read.
struct MetaballMesh3D::Programs {
    // The three texels of a ball in the storage buffer `metaballs3d_list`.
    using Ball = std::array<math::Vec4, 3>;

    // The places of the programs in their package.
    static constexpr std::size_t kField = 0;
    static constexpr std::size_t kCount = 1;
    static constexpr std::size_t kSurface = 2;

    static constexpr int kFieldGroup = 4;
    static constexpr graphics::ComputePrograms::Needs kNeeds{.storageBuffers = 6, .invocations = 64};

    Programs(graphics::Device& target, graphics::FrameComposer& frames, const Shaders3D& packages) : shaders(packages), programs(target, frames, "metaballs3d", {"field", "count", "surface"}, [&packages] { return packages.get("metaballs3d"); }), balls(target.createBuffer(procedural3d::Metaballs3D::kMaxBalls * sizeof(Ball), {.usage = {.storage = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-metaballs3d-balls", .announcesLoss = false})) {}

    const Shaders3D& shaders;
    graphics::ComputePrograms programs;
    graphics::Buffer balls;

    // The balls and the cells of the last update.
    std::vector<Ball> packed;
    MarchingMesh3D::Field field;
};

MetaballMesh3D::MetaballMesh3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& shaders, const Options& options) : device(graphics), jobs(workers), surface(options.surface), mesh(graphics, frames, describe(options)) {
    if (!mesh.getMesh().isWritten()) {
        return;
    }

    programs = std::make_unique<Programs>(device, frames, shaders);

    // clang-format off
    device.follow({.refill = [this] {
        if (mesh.isMarched()) {
            dispatch();
        }
    }}, lifetime.getLifetime());
    // clang-format on
}

MetaballMesh3D::~MetaballMesh3D() = default;

MarchingMesh3D::Options MetaballMesh3D::describe(const Options& options) const {
    const procedural3d::Metaballs3D::Options& placed = surface.getOptions();
    MarchingMesh3D::Options described{.name = "metaballs", .cells = surface.getCells().end, .origin = placed.box.min, .spacing = placed.spacing, .bounds = placed.box, .maxTriangles = options.maxTriangles};
    const gpu::Device::Capabilities& capabilities = device.getGpu().getCapabilities();
    described.compute = options.compute && !graphics::ComputePrograms::getRefusal(capabilities, Programs::kNeeds) && MarchingMesh3D::runs(capabilities, described);
    return described;
}

void MetaballMesh3D::update(std::span<const procedural3d::Metaballs3D::Ball> balls) {
    const std::optional<Cells> cells = surface.findCells(balls);
    if (!cells) {
        mesh.clear();
        return;
    }

    if (programs && isReady()) {
        compute(balls, *cells);
        return;
    }

    surface.build(balls, jobs, geometry);
    mesh.show(geometry, *cells);
}

void MetaballMesh3D::compute(std::span<const procedural3d::Metaballs3D::Ball> balls, const Cells& cells) {
    const float reach = surface.getOptions().reach;
    programs->packed.clear();
    for (const procedural3d::Metaballs3D::Ball& ball : balls) {
        programs->packed.push_back({math::Vec4{ball.position.x, ball.position.y, ball.position.z, ball.radius * reach}, math::Vec4{ball.color.r, ball.color.g, ball.color.b, ball.color.a}, math::Vec4{ball.strength, 0.0F, 0.0F, 0.0F}});
    }

    programs->field = {.cells = cells, .sources = static_cast<int>(balls.size()), .levels = {surface.getThreshold(), 0.0F, 0.0F, 0.0F}};
    dispatch();
}

// Both start to compile at the first call, and no frame waits for the read of the shaders.
bool MetaballMesh3D::isReady() const {
    programs->shaders.preload();
    const std::array<bool, 2> ready{programs->shaders.isLoaded() && programs->programs.isReady(), mesh.isReady()};
    return ready[0] && ready[1];
}

void MetaballMesh3D::dispatch() {
    device.writeBuffer(programs->balls, 0, std::as_bytes(std::span(programs->packed)));
    mesh.prepare(programs->field);

    const auto& [first, end] = programs->field.cells;
    const int group = Programs::kFieldGroup;
    const graphics::ComputePrograms::Named balls{.name = "metaballs3d_list", .resource = {.buffer = programs->balls}};
    programs->programs.dispatch(programs->programs.get(Programs::kField), {mesh.getGrid(), mesh.getSamples(), balls}, {(end.x - first.x) / group + 1, (end.y - first.y) / group + 1, (end.z - first.z) / group + 1});
    mesh.march(programs->programs, Programs::kCount, Programs::kSurface, std::span(&balls, 1));
}

} // namespace haylen::graphics3d
