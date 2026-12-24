#include "3d/particles/GpuCloth3D.hpp"

#include <algorithm>
#include <bit>
#include <utility>

#include "3d/particles/GpuSimulation3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

namespace haylen::particles3d {

GpuCloth3D::GpuCloth3D(GpuSimulation3D& simulation, const ClothShape3D& shape, const graphics3d::Mesh3D& mesh, bool selfCollision) : gpu(simulation), programs(simulation.getClothPrograms()), pointCount(shape.getPoints().size()), vertexCount(shape.getVertices().size()), layout(describeLayout(mesh)) {
    std::vector<math::Vec4> laid;
    laid.reserve(pointCount);
    for (const ClothShape3D::Point& point : shape.getPoints()) {
        laid.push_back(join(point.place, point.pinned ? 1.0F : 0.0F));
    }

    rests = keep(laid, "haylen-cloth3d-rests");
    links = keep(packLinks(shape.getLinks()), "haylen-cloth3d-links");
    corners = keep(packCorners(shape.getCorners()), "haylen-cloth3d-corners");
    vertices = keep(packVertices(shape.getVertices()), "haylen-cloth3d-vertices");
    places = make(pointCount * kPlaceFloats, "haylen-cloth3d-places");
    moved = make(pointCount * kPlaceFloats, "haylen-cloth3d-places");
    states = make(pointCount * kStateFloats, "haylen-cloth3d-states");
    if (!selfCollision) {
        return;
    }

    bucketCount = std::bit_ceil(pointCount);
    keys = make(pointCount, "haylen-cloth3d-keys");
    order = make(pointCount, "haylen-cloth3d-order");
    starts = make(bucketCount + 1, "haylen-cloth3d-starts");
    neighbors = make(pointCount * kNearWords, "haylen-cloth3d-near");
}

math::Vec4 GpuCloth3D::join(math::Vec3 value, float last) noexcept {
    return {value.x, value.y, value.z, last};
}

// Where the attributes that the programs write lie, in floats, since the mesh keeps each of them as floats of 32 bits.
std::array<std::int32_t, 4> GpuCloth3D::describeLayout(const graphics3d::Mesh3D& mesh) {
    constexpr auto kFloat = static_cast<int>(sizeof(float));
    std::array<std::int32_t, 4> found{mesh.getStrides().front() / kFloat, 0, 0, -1};
    for (const graphics3d::Mesh3D::Attribute& attribute : mesh.getAttributes()) {
        if (attribute.semantic == graphics3d::MeshData3D::Semantic::Position) {
            found[1] = attribute.offset / kFloat;
        } else if (attribute.semantic == graphics3d::MeshData3D::Semantic::Normal) {
            found[2] = attribute.offset / kFloat;
        } else if (attribute.semantic == graphics3d::MeshData3D::Semantic::Tangent) {
            found[3] = attribute.offset / kFloat;
        }
    }

    return found;
}

std::vector<std::uint32_t> GpuCloth3D::packLinks(const ClothShape3D::Lists<ClothShape3D::Link>& links) {
    std::vector<std::uint32_t> words = links.starts;
    words.reserve(words.size() + links.items.size() * 2);
    for (const ClothShape3D::Link& link : links.items) {
        words.push_back(link.point | (static_cast<std::uint32_t>(link.hold) << kHoldShift));
        words.push_back(std::bit_cast<std::uint32_t>(link.length));
    }

    return words;
}

std::vector<std::uint32_t> GpuCloth3D::packCorners(const ClothShape3D::Lists<ClothShape3D::Corner>& corners) {
    std::vector<std::uint32_t> words = corners.starts;
    words.reserve(words.size() + corners.items.size() * 2);
    for (const ClothShape3D::Corner& corner : corners.items) {
        words.insert(words.end(), corner.begin(), corner.end());
    }

    return words;
}

std::vector<std::uint32_t> GpuCloth3D::packVertices(std::span<const ClothShape3D::Vertex> vertices) {
    std::vector<std::uint32_t> words;
    words.reserve(vertices.size() * 5);
    for (const ClothShape3D::Vertex& vertex : vertices) {
        words.insert(words.end(), {vertex.point, vertex.toward[0], vertex.toward[1], std::bit_cast<std::uint32_t>(vertex.shares[0]), std::bit_cast<std::uint32_t>(vertex.shares[1])});
    }

    return words;
}

template <typename Item> graphics::Buffer GpuCloth3D::keep(const std::vector<Item>& items, std::string_view label) {
    return programs.getDevice().createBuffer(std::as_bytes(std::span(items)), {.usage = {.storage = true}, .label = label});
}

graphics::Buffer GpuCloth3D::make(std::size_t words, std::string_view label) {
    return programs.getDevice().createBuffer(words * sizeof(std::uint32_t), {.usage = {.storage = true}, .update = graphics::Buffer::Update::Dynamic, .label = label, .announcesLoss = false});
}

bool GpuCloth3D::isReady() {
    return gpu.isClothReady(bucketCount > 0);
}

graphics::ComputePrograms::Named GpuCloth3D::writeStep(const ClothSettings3D& settings, float lead) {
    Step step{
        .counts = {static_cast<std::int32_t>(pointCount), static_cast<std::int32_t>(vertexCount), static_cast<std::int32_t>(settings.obstacles.size()), settings.held ? 1 : 0},
        .layout = layout,
        .position = join(settings.position, settings.seconds),
        .rotation = {settings.rotation.x, settings.rotation.y, settings.rotation.z, settings.rotation.w},
        .gravity = join(settings.gravity, settings.maxSpeed),
        .wind = join(settings.wind, settings.gusts),
        .gustSide = join(settings.gustSide, settings.gustPhase),
        .gustUp = join(settings.gustUp, settings.drag),
        .gustAlong = join(settings.gustAlong, settings.damping),
        .shares = {settings.stiffness, settings.foldStiffness, settings.friction, settings.thickness},
        .self = {settings.selfDistance, static_cast<float>(bucketCount), 0.0F, 0.0F},
        .low = join(settings.box.min, lead),
        .high = join(settings.box.max, 0.0F),
        .solidPlace = join(settings.solid.position, 0.0F),
    };
    for (std::size_t index = 0; index < settings.obstacles.size(); ++index) {
        const Cloth3D::Obstacle& obstacle = settings.obstacles[index];
        step.obstacles[index] = join(obstacle.position, obstacle.radius);
        step.obstacleWays[index] = join(obstacle.tip.value_or(obstacle.position) - obstacle.position, 0.0F);
        step.obstacleSpeeds[index] = join(obstacle.velocity, 0.0F);
    }

    return {.name = "cloth3d_step", .resource = programs.writeUniforms(std::as_bytes(std::span(&step, 1)))};
}

graphics::ComputePrograms::Named GpuCloth3D::getRests() const {
    return {.name = "cloth3d_rests", .resource = {.buffer = rests}};
}

graphics::ComputePrograms::Named GpuCloth3D::getPlaces() const {
    return {.name = "cloth3d_places", .resource = {.buffer = places}};
}

graphics::ComputePrograms::Named GpuCloth3D::getStates() const {
    return {.name = "cloth3d_states", .resource = {.buffer = states}};
}

graphics::ComputePrograms::Named GpuCloth3D::getMoved() const {
    return {.name = "cloth3d_moved", .resource = {.buffer = moved}};
}

graphics::ComputePrograms::Named GpuCloth3D::getNear() const {
    return {.name = "cloth3d_near", .resource = {.buffer = neighbors}};
}

void GpuCloth3D::dispatch(Program program, std::initializer_list<graphics::ComputePrograms::Named> named, std::size_t invocations) {
    programs.dispatch(programs.get(static_cast<std::size_t>(program)), named, static_cast<int>((invocations + kGroup - 1) / kGroup));
}

void GpuCloth3D::restart(const ClothSettings3D& settings) {
    dispatch(Program::Start, {writeStep(settings, 0.0F), getRests(), getPlaces(), getStates()}, pointCount);
}

void GpuCloth3D::findNear(const ClothSettings3D& settings) {
    if (bucketCount == 0) {
        return;
    }

    const graphics::ComputePrograms::Named step = writeStep(settings, 0.0F);
    const graphics::ComputePrograms::Named ordered{.name = "cloth3d_order", .resource = {.buffer = order}};
    dispatch(Program::Key, {step, getPlaces(), {.name = "cloth3d_keys", .resource = {.buffer = keys}}, ordered}, pointCount);
    programs.getComposer().getAlgorithms().sort(keys, {.values = order, .count = pointCount, .method = graphics::GpuAlgorithms::SortMethod::Counting, .keyCount = bucketCount, .starts = starts});
    dispatch(Program::Near, {step, getRests(), getPlaces(), ordered, {.name = "cloth3d_starts", .resource = {.buffer = starts}}, getNear()}, pointCount);
}

void GpuCloth3D::step(const ClothSettings3D& settings) {
    const graphics::ComputePrograms::Named step = writeStep(settings, 0.0F);
    dispatch(Program::Predict, {step, getRests(), getPlaces(), getStates()}, pointCount);
    for (int pass = 0; pass < settings.passes; ++pass) {
        dispatch(Program::Solve, {step, getPlaces(), getMoved(), {.name = "cloth3d_links", .resource = {.buffer = links}}}, pointCount);
        std::swap(places, moved);
    }

    if (bucketCount > 0) {
        dispatch(Program::Separate, {step, getPlaces(), getMoved(), getNear()}, pointCount);
        std::swap(places, moved);
    }

    dispatch(Program::Settle, {step, getPlaces(), getStates(), {.name = "cloth3d_solid", .resource = gpu.getSolid(settings.solid.field)}}, pointCount);
}

void GpuCloth3D::updateNormals(const ClothSettings3D& settings) {
    dispatch(Program::Face, {writeStep(settings, 0.0F), getPlaces(), getStates(), {.name = "cloth3d_corners", .resource = {.buffer = corners}}}, pointCount);
}

void GpuCloth3D::show(const ClothSettings3D& settings, float lead, graphics3d::Mesh3D& mesh) {
    const graphics::ComputePrograms::Named step = writeStep(settings, lead);
    const graphics::ComputePrograms::Named source{.name = "cloth3d_vertices", .resource = {.buffer = vertices}};
    const graphics::ComputePrograms::Named target{.name = "cloth3d_mesh", .resource = {.buffer = mesh.getVertexBuffers().front()}};
    if (const graphics::Texture motion = mesh.getDeformation().keepsMotion ? mesh.beginMotion(programs.getDevice()) : graphics::Texture(); motion.isValid()) {
        dispatch(Program::ShowMotion, {step, getRests(), getPlaces(), getStates(), source, target, {.name = "haylen_motion", .resource = {.texture = motion}}}, vertexCount);
    } else {
        dispatch(Program::Show, {step, getRests(), getPlaces(), getStates(), source, target}, vertexCount);
    }

    mesh.markWritten();
}

} // namespace haylen::particles3d
