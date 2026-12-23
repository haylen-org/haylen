#include "haylen/3d/graphics/MetaballMesh3D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/procedural/MarchingCases3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The programs of the package `metaballs3d` with the buffers that they read and write, which hold every cell of the box.
struct MetaballMesh3D::Programs {
    // The uniform block `metaballs3d_grid`.
    struct Grid {
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> first{};
        std::array<std::int32_t, 4> cells{};
        std::array<std::int32_t, 4> box{};
        math::Vec4 origin{};
        math::Vec4 levels{};
    };

    // The three texels of a ball in the storage buffer `metaballs3d_list`.
    using Ball = std::array<math::Vec4, 3>;

    // The places of the programs in their package.
    static constexpr std::size_t kField = 0;
    static constexpr std::size_t kCount = 1;
    static constexpr std::size_t kSurface = 2;

    static constexpr int kFieldGroup = 4;
    static constexpr int kSurfaceGroup = 64;
    static constexpr graphics::ComputePrograms::Needs kNeeds{.storageBuffers = 6, .invocations = kSurfaceGroup};

    // The words of a case, 8 edges in each one, whose last byte counts its triangles, since a case takes 30 edges at most.
    static constexpr std::size_t kCaseWords = 4;

    // The most triangles that marching cubes put into one cell.
    static constexpr std::size_t kCellTriangles = 5;

    Programs(graphics::Device& target, graphics::FrameComposer& frames, const Shaders3D& shaders, std::size_t cells, std::size_t samples, const Mesh3D& written);

    [[nodiscard]] static std::vector<std::uint32_t> packCases();
    [[nodiscard]] static int divide(std::size_t value, int size) noexcept {
        return static_cast<int>((value + static_cast<std::size_t>(size) - 1) / static_cast<std::size_t>(size));
    }

    void dispatch(std::size_t program, std::array<int, 3> groups);

    graphics::ComputePrograms programs;
    graphics::Buffer grid;
    graphics::Buffer balls;
    graphics::Buffer samples;
    graphics::Buffer cases;
    graphics::Buffer places;
    graphics::Buffer vertices;
    graphics::Buffer arguments;

    // The balls and the cells of the last update, and the byte of the places that holds the count of its triangles.
    std::vector<Ball> packed;
    Grid block;
    std::size_t countOffset = 0;
};

MetaballMesh3D::Programs::Programs(graphics::Device& target, graphics::FrameComposer& frames, const Shaders3D& shaders, std::size_t cellCount, std::size_t sampleCount, const Mesh3D& written) : programs(target, frames, "metaballs3d", {"field", "count", "surface"}, [&shaders] { return shaders.get("metaballs3d"); }), vertices(written.getVertexBuffers().front()), arguments(written.getDrawArguments()), countOffset((cellCount + 1) * sizeof(std::uint32_t)) {
    // clang-format off
    const auto make = [&target](std::size_t size, graphics::Buffer::Usage usage, std::string_view label) {
        return target.createBuffer(size, {.usage = usage, .update = graphics::Buffer::Update::Dynamic, .label = label, .announcesLoss = false});
    };
    // clang-format on
    grid = make(sizeof(Grid), {.uniform = true}, "haylen-metaballs3d-grid");
    balls = make(procedural3d::Metaballs3D::kMaxBalls * sizeof(Ball), {.storage = true}, "haylen-metaballs3d-balls");
    samples = make(sampleCount * sizeof(float), {.storage = true}, "haylen-metaballs3d-samples");
    places = make((cellCount + 2) * sizeof(std::uint32_t), {.storage = true, .copySource = true}, "haylen-metaballs3d-places");
    const std::vector<std::uint32_t> words = packCases();
    cases = target.createBuffer(std::as_bytes(std::span(words)), {.usage = {.storage = true}, .label = "haylen-metaballs3d-cases"});
}

std::vector<std::uint32_t> MetaballMesh3D::Programs::packCases() {
    std::vector<std::uint32_t> words;
    words.reserve(procedural3d::MarchingCases3D::getCases().size() * kCaseWords);
    for (const procedural3d::MarchingCases3D::Case& shape : procedural3d::MarchingCases3D::getCases()) {
        std::array<std::uint32_t, kCaseWords> packed{};
        for (std::size_t corner = 0; corner < static_cast<std::size_t>(shape.count); ++corner) {
            packed[corner / 8] |= static_cast<std::uint32_t>(shape.edges[corner]) << (corner % 8 * 4);
        }

        packed.back() |= static_cast<std::uint32_t>(shape.count / 3) << 24U;
        words.insert(words.end(), packed.begin(), packed.end());
    }

    return words;
}

void MetaballMesh3D::Programs::dispatch(std::size_t program, std::array<int, 3> groups) {
    // clang-format off
    programs.dispatch(programs.get(program), {
        {"metaballs3d_grid", {.buffer = grid}},
        {"metaballs3d_list", {.buffer = balls}},
        {"metaballs3d_samples", {.buffer = samples}},
        {"metaballs3d_cases", {.buffer = cases}},
        {"metaballs3d_places", {.buffer = places}},
        {"metaballs3d_vertices", {.buffer = vertices}},
        {"metaballs3d_arguments", {.buffer = arguments}},
    }, groups);
    // clang-format on
}

MetaballMesh3D::MetaballMesh3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& shaders, const Options& options) : device(graphics), composer(frames), jobs(workers), surface(options.surface), maxTriangles(chooseTriangles(options.maxTriangles)) {
    const bool computed = options.compute && runs(device.getGpu().getCapabilities());
    mesh = makeMesh(computed);
    if (!computed) {
        return;
    }

    const auto [x, y, z] = surface.getCells().end;
    const std::size_t cells = static_cast<std::size_t>(x) * static_cast<std::size_t>(y) * static_cast<std::size_t>(z);
    const std::size_t samples = static_cast<std::size_t>(x + 1) * static_cast<std::size_t>(y + 1) * static_cast<std::size_t>(z + 1);
    programs = std::make_unique<Programs>(device, composer, shaders, cells, samples, mesh);

    // clang-format off
    device.follow({.refill = [this] {
        if (!mesh.getDrawRange()) {
            dispatch();
        }
    }}, lifetime.getLifetime());
    // clang-format on
}

MetaballMesh3D::~MetaballMesh3D() = default;

// A closed surface puts two triangles into about every cell that it crosses.
std::size_t MetaballMesh3D::chooseTriangles(const std::optional<std::size_t>& asked) const {
    if (asked && (*asked < 1 || *asked > kMaxTriangles)) {
        throw std::invalid_argument(std::format("The mesh of metaballs holds from 1 to {} triangles.", kMaxTriangles));
    }

    const auto [x, y, z] = surface.getCells().end;
    const std::size_t sides = 2 * (static_cast<std::size_t>(x) * static_cast<std::size_t>(y) + static_cast<std::size_t>(y) * static_cast<std::size_t>(z) + static_cast<std::size_t>(z) * static_cast<std::size_t>(x));
    return asked.value_or(std::min(sides * 2, kMaxTriangles));
}

bool MetaballMesh3D::runs(const gpu::Device::Capabilities& capabilities) const noexcept {
    const std::size_t work = std::max(procedural3d::Metaballs3D::kMaxCells, kMaxTriangles) / static_cast<std::size_t>(Programs::kSurfaceGroup);
    return !graphics::GpuAlgorithms::getRefusal(capabilities) && !graphics::ComputePrograms::getRefusal(capabilities, Programs::kNeeds) && static_cast<std::size_t>(capabilities.maxWorkgroupCount) >= work && capabilities.maxStorageBufferSize >= std::max(maxTriangles * 3 * kVertexFloats, procedural3d::Metaballs3D::kMaxCells * 2) * sizeof(float);
}

Mesh3D MetaballMesh3D::makeMesh(bool computed) const {
    MeshData3D empty;
    empty.positions.resize(maxTriangles * 3, surface.getOptions().box.min);
    empty.normals.resize(empty.positions.size(), math::Vec3::up());
    empty.colors.resize(empty.positions.size(), math::Color::white());
    Mesh3D made = Mesh3D::create(device, empty, {.dynamic = true, .written = computed, .bounds = surface.getOptions().box, .label = "haylen-metaballs3d"});
    made.setDrawRange(Mesh3D::DrawRange{});
    return made;
}

math::Box3D MetaballMesh3D::getBounds(const Cells& cells) const noexcept {
    const math::Vec3 origin = surface.getOptions().box.min;
    const float spacing = surface.getOptions().spacing;
    // clang-format off
    const auto place = [origin, spacing](const spatial3d::Cell& cell) {
        return origin + math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)} * spacing;
    };
    // clang-format on
    return {.min = place(cells.first), .max = place(cells.end)};
}

void MetaballMesh3D::update(std::span<const procedural3d::Metaballs3D::Ball> balls) {
    const std::optional<Cells> cells = surface.findCells(balls);
    if (!cells) {
        mesh.setDrawRange(Mesh3D::DrawRange{});
        return;
    }

    if (programs && isReady()) {
        compute(balls, *cells);
    } else {
        build(balls);
    }

    mesh.setBounds(getBounds(*cells));
}

void MetaballMesh3D::compute(std::span<const procedural3d::Metaballs3D::Ball> balls, const Cells& cells) {
    const float reach = surface.getOptions().reach;
    programs->packed.clear();
    for (const procedural3d::Metaballs3D::Ball& ball : balls) {
        programs->packed.push_back({math::Vec4{ball.position.x, ball.position.y, ball.position.z, ball.radius * reach}, math::Vec4{ball.color.r, ball.color.g, ball.color.b, ball.color.a}, math::Vec4{ball.strength, 0.0F, 0.0F, 0.0F}});
    }

    const math::Vec3 origin = surface.getOptions().box.min;
    const std::array<int, 3> size{cells.end.x - cells.first.x, cells.end.y - cells.first.y, cells.end.z - cells.first.z};
    const spatial3d::Cell& box = surface.getCells().end;
    programs->block = {
        .counts = {static_cast<std::int32_t>(balls.size()), static_cast<std::int32_t>(maxTriangles)},
        .first = {cells.first.x, cells.first.y, cells.first.z},
        .cells = {size[0], size[1], size[2]},
        .box = {box.x, box.y, box.z},
        .origin = {origin.x, origin.y, origin.z, surface.getOptions().spacing},
        .levels = {surface.getThreshold(), 0.0F, 0.0F, 0.0F},
    };
    dispatch();
    mesh.setDrawRange(std::nullopt);
    watchCount();
}

// Both start to compile at the first call.
bool MetaballMesh3D::isReady() const {
    const std::array<bool, 2> ready{programs->programs.isReady(), composer.getAlgorithms().isReady()};
    return ready[0] && ready[1];
}

void MetaballMesh3D::dispatch() {
    device.writeBuffer(programs->balls, 0, std::as_bytes(std::span(programs->packed)));
    device.writeBuffer(programs->grid, 0, std::as_bytes(std::span(&programs->block, 1)));

    const std::array<std::int32_t, 4>& size = programs->block.cells;
    const std::size_t count = static_cast<std::size_t>(size[0]) * static_cast<std::size_t>(size[1]) * static_cast<std::size_t>(size[2]);
    const int group = Programs::kFieldGroup;
    programs->dispatch(Programs::kField, {size[0] / group + 1, size[1] / group + 1, size[2] / group + 1});
    programs->dispatch(Programs::kCount, {(size[0] + group - 1) / group, (size[1] + group - 1) / group, (size[2] + group - 1) / group});
    composer.getAlgorithms().scan(programs->places, {.count = count + 1});
    programs->dispatch(Programs::kSurface, {Programs::divide(std::max(count, maxTriangles), Programs::kSurfaceGroup), 1, 1});
    mesh.markWritten();
}

void MetaballMesh3D::watchCount() {
    const std::array<std::int32_t, 4>& size = programs->block.cells;
    const std::size_t most = static_cast<std::size_t>(size[0]) * static_cast<std::size_t>(size[1]) * static_cast<std::size_t>(size[2]) * Programs::kCellTriangles;
    if (warned || watching || most <= maxTriangles) {
        return;
    }

    watching = true;
    // clang-format off
    device.readBuffer(programs->places, programs->countOffset, sizeof(std::uint32_t), [this](const std::optional<std::vector<std::uint8_t>>& bytes, const std::string&) {
        watching = false;
        std::uint32_t made = 0;
        if (bytes) {
            std::memcpy(&made, bytes->data(), sizeof(made));
        }

        warnOf(made);
    }, lifetime.getLifetime());
    // clang-format on
}

void MetaballMesh3D::warnOf(std::size_t made) {
    if (made <= maxTriangles || warned) {
        return;
    }

    warned = true;
    core::Log::warning("The surface of the metaballs takes {} triangles and their mesh holds {}, so the last ones stay out. Give the mesh a larger \"maxTriangles\".", made, maxTriangles);
}

// The triangles of the walk name their vertices as they make them, so the first ones that the mesh holds name vertices that it holds too.
void MetaballMesh3D::build(std::span<const procedural3d::Metaballs3D::Ball> balls) {
    surface.build(balls, jobs, geometry);
    const std::size_t made = geometry.indices.size() / 3;
    const std::size_t capacity = maxTriangles * 3;
    std::size_t kept = std::min(geometry.indices.size(), capacity);
    if (geometry.positions.size() > capacity) {
        const auto past = std::ranges::find_if(geometry.indices, [capacity](std::uint32_t vertex) { return vertex >= capacity; });
        kept = std::min(kept, static_cast<std::size_t>(past - geometry.indices.begin()) / 3 * 3);
        geometry.positions.resize(capacity);
        geometry.normals.resize(capacity);
        geometry.colors.resize(capacity);
    }

    warnOf(made);
    mesh.setDrawRange(Mesh3D::DrawRange{.indexCount = static_cast<std::uint32_t>(kept)});
    if (kept == 0) {
        return;
    }

    if (mesh.isWritten()) {
        writeCorners(kept);
        return;
    }

    std::swap(data.positions, geometry.positions);
    std::swap(data.normals, geometry.normals);
    std::swap(data.colors, geometry.colors);
    mesh.updateVertices(device, data, 0);
    mesh.updateIndices(device, std::span(geometry.indices).first(kept), 0);
}

// The compute programs write three vertices for each triangle, so the indices of their mesh stay in order.
void MetaballMesh3D::writeCorners(std::size_t count) {
    data.positions.resize(count);
    data.normals.resize(count);
    data.colors.resize(count);
    for (std::size_t corner = 0; corner < count; ++corner) {
        const std::uint32_t vertex = geometry.indices[corner];
        data.positions[corner] = geometry.positions[vertex];
        data.normals[corner] = geometry.normals[vertex];
        data.colors[corner] = geometry.colors[vertex];
    }

    mesh.updateVertices(device, data, 0);
}

} // namespace haylen::graphics3d
