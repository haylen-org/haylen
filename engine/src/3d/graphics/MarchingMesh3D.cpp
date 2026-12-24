#include "haylen/3d/graphics/MarchingMesh3D.hpp"

#include <algorithm>
#include <cstring>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/procedural/MarchingCases3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

namespace haylen::graphics3d {

MarchingMesh3D::MarchingMesh3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Options& asked) : device(graphics), composer(frames), options(asked), maxTriangles(chooseTriangles(asked)), mesh(makeMesh()) {
    if (options.compute) {
        makeBuffers();
    }
}

std::size_t MarchingMesh3D::countCells(const spatial3d::Cell3D& cells) noexcept {
    return static_cast<std::size_t>(cells.x) * static_cast<std::size_t>(cells.y) * static_cast<std::size_t>(cells.z);
}

std::size_t MarchingMesh3D::countSamples(const spatial3d::Cell3D& cells) noexcept {
    return countCells({cells.x + 1, cells.y + 1, cells.z + 1});
}

// A closed surface puts two triangles into about every cell that it crosses.
std::size_t MarchingMesh3D::chooseTriangles(const Options& options) {
    if (options.maxTriangles && (*options.maxTriangles < 1 || *options.maxTriangles > kMaxTriangles)) {
        throw std::invalid_argument(std::format("The mesh of the {} holds from 1 to {} triangles.", options.name, kMaxTriangles));
    }

    const auto [x, y, z] = options.cells;
    const std::size_t sides = 2 * (static_cast<std::size_t>(x) * static_cast<std::size_t>(y) + static_cast<std::size_t>(y) * static_cast<std::size_t>(z) + static_cast<std::size_t>(z) * static_cast<std::size_t>(x));
    return options.maxTriangles.value_or(std::min(sides * 2, kMaxTriangles));
}

bool MarchingMesh3D::runs(const gpu::Device::Capabilities& capabilities, const Options& options) {
    const std::size_t triangles = chooseTriangles(options);
    const auto longest = static_cast<std::size_t>(std::max({options.cells.x, options.cells.y, options.cells.z}));
    const std::size_t work = std::max(std::max(countCells(options.cells), triangles) / static_cast<std::size_t>(kSurfaceGroup), longest / static_cast<std::size_t>(kCountGroup)) + 1;
    const std::size_t floats = std::max(triangles * 3 * kVertexFloats, countSamples(options.cells) + 1);
    return !graphics::GpuAlgorithms::getRefusal(capabilities) && static_cast<std::size_t>(capabilities.maxWorkgroupCount) >= work && capabilities.maxStorageBufferSize >= floats * sizeof(float);
}

Mesh3D MarchingMesh3D::makeMesh() const {
    MeshData3D still;
    still.positions.resize(maxTriangles * 3, options.bounds.min);
    still.normals.resize(still.positions.size(), math::Vec3::up());
    still.colors.resize(still.positions.size(), math::Color::white());
    Mesh3D made = Mesh3D::create(device, still, {.dynamic = true, .written = options.compute, .bounds = options.bounds, .label = "haylen-" + options.name});
    made.setDrawRange(Mesh3D::DrawRange{});
    return made;
}

void MarchingMesh3D::makeBuffers() {
    // clang-format off
    const auto make = [this](std::size_t size, graphics::Buffer::Usage usage, std::string_view what) {
        const std::string label = std::format("haylen-{}-{}", options.name, what);
        return device.createBuffer(size, {.usage = usage, .update = graphics::Buffer::Update::Dynamic, .label = label, .announcesLoss = false});
    };
    // clang-format on
    grid = make(sizeof(Grid), {.uniform = true}, "grid");
    samples = make(countSamples(options.cells) * sizeof(float), {.storage = true}, "samples");
    places = make((countCells(options.cells) + 2) * sizeof(std::uint32_t), {.storage = true, .copySource = true}, "places");
    const std::vector<std::uint32_t> words = packCases();
    cases = device.createBuffer(std::as_bytes(std::span(words)), {.usage = {.storage = true}, .label = "haylen-marching3d-cases"});
}

std::vector<std::uint32_t> MarchingMesh3D::packCases() {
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

math::Box3D MarchingMesh3D::getBounds(const Cells& cells) const noexcept {
    // clang-format off
    const auto place = [this](const spatial3d::Cell3D& cell) {
        return options.origin + math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)} * options.spacing;
    };
    // clang-format on
    return {.min = place(cells.first), .max = place(cells.end)};
}

void MarchingMesh3D::clear() {
    mesh.setDrawRange(Mesh3D::DrawRange{});
}

bool MarchingMesh3D::isReady() const {
    return composer.getAlgorithms().isReady();
}

void MarchingMesh3D::prepare(const Field& field) {
    const auto& [first, end] = field.cells;
    block = {
        .counts = {field.sources, static_cast<std::int32_t>(maxTriangles)},
        .first = {first.x, first.y, first.z},
        .cells = {end.x - first.x, end.y - first.y, end.z - first.z},
        .box = {options.cells.x, options.cells.y, options.cells.z},
        .origin = {options.origin.x, options.origin.y, options.origin.z, options.spacing},
        .levels = field.levels,
    };
    device.writeBuffer(grid, 0, std::as_bytes(std::span(&block, 1)));
    mesh.setBounds(getBounds(field.cells));
}

void MarchingMesh3D::march(graphics::ComputePrograms& programs, std::size_t countProgram, std::size_t surfaceProgram, std::span<const graphics::ComputePrograms::Named> others) {
    if (others.size() > kMaxOthers) {
        throw std::invalid_argument(std::format("The program of the vertices of a surface reads at most {} resources of its own.", kMaxOthers));
    }

    std::array<graphics::ComputePrograms::Named, kResources + kMaxOthers> held{{
        getGrid(),
        getSamples(),
        {.name = "marching3d_cases", .resource = {.buffer = cases}},
        {.name = "marching3d_places", .resource = {.buffer = places}},
        {.name = "marching3d_vertices", .resource = {.buffer = mesh.getVertexBuffers().front()}},
        {.name = "marching3d_arguments", .resource = {.buffer = mesh.getDrawArguments()}},
    }};
    std::ranges::copy(others, held.begin() + kResources);
    const std::span<const graphics::ComputePrograms::Named> named = std::span(held).first(kResources + others.size());

    const spatial3d::Cell3D size{block.cells[0], block.cells[1], block.cells[2]};
    const std::size_t count = countCells(size);
    const auto divide = [](int value) { return (value + kCountGroup - 1) / kCountGroup; };
    programs.dispatch(programs.get(countProgram), named, std::array{divide(size.x), divide(size.y), divide(size.z)});
    composer.getAlgorithms().scan(places, {.count = count + 1});

    const std::size_t work = std::max(count, maxTriangles);
    programs.dispatch(programs.get(surfaceProgram), named, std::array{static_cast<int>((work + kSurfaceGroup - 1) / kSurfaceGroup), 1, 1});
    mesh.markWritten();
    mesh.setDrawRange(std::nullopt);
    watchCount();
}

void MarchingMesh3D::watchCount() {
    const std::size_t most = countCells({block.cells[0], block.cells[1], block.cells[2]}) * kCellTriangles;
    if (warned || watching || most <= maxTriangles) {
        return;
    }

    watching = true;
    const std::size_t offset = (countCells(options.cells) + 1) * sizeof(std::uint32_t);
    // clang-format off
    device.readBuffer(places, offset, sizeof(std::uint32_t), [this](const core::Result<std::vector<std::uint8_t>>& bytes) {
        watching = false;
        std::uint32_t made = 0;
        if (bytes.isOk()) {
            std::memcpy(&made, bytes.getValue().data(), sizeof(made));
        }

        warnOf(made);
    }, lifetime.getLifetime());
    // clang-format on
}

void MarchingMesh3D::warnOf(std::size_t made) {
    if (made <= maxTriangles || warned) {
        return;
    }

    warned = true;
    core::Log::warning("The surface of the {} takes {} triangles and their mesh holds {}, so the last ones stay out. Give the mesh a larger \"maxTriangles\".", options.name, made, maxTriangles);
}

// The triangles of the walk name their vertices as they make them, so the first ones that the mesh holds name vertices that it holds too.
void MarchingMesh3D::show(procedural3d::Geometry3D& geometry, const Cells& cells) {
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
    mesh.setBounds(getBounds(cells));
    mesh.setDrawRange(Mesh3D::DrawRange{.indexCount = static_cast<std::uint32_t>(kept)});
    if (kept == 0) {
        return;
    }

    if (mesh.isWritten()) {
        writeCorners(geometry, kept);
        return;
    }

    std::swap(data.positions, geometry.positions);
    std::swap(data.normals, geometry.normals);
    std::swap(data.colors, geometry.colors);
    mesh.updateVertices(device, data, 0);
    mesh.updateIndices(device, std::span(geometry.indices).first(kept), 0);
}

// The compute programs write three vertices for each triangle, so the indices of their mesh stay in order.
void MarchingMesh3D::writeCorners(const procedural3d::Geometry3D& geometry, std::size_t count) {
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
