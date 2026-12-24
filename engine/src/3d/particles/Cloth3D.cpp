#include "haylen/3d/particles/Cloth3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/particles/ClothSettings3D.hpp"
#include "3d/particles/ClothShape3D.hpp"
#include "3d/particles/ClothSolver3D.hpp"
#include "3d/particles/GpuCloth3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "3d/particles/ParticleKit3D.hpp"
#include "3d/particles/PlaceWriter3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/UnsupportedError.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::particles3d {

Cloth3D::Cloth3D(const graphics3d::MeshData3D& source, const Options& settings, core::JobSystem& workers, std::shared_ptr<ParticleKit3D> sharedKit) : options(settings), jobs(workers), kit(std::move(sharedKit)) {
    check(options);
    if (source.getVertexCount() > kMaxVertices) {
        throw std::invalid_argument(std::format("The mesh of a cloth holds at most {} vertices.", kMaxVertices));
    }

    setPose(options.position, options.rotation);
    pose = target;
    solver = std::make_unique<ClothSolver3D>(ClothShape3D(source, options.pinned, options.pinnedBox));
    for (const ClothShape3D::Point& point : solver->getShape().getPoints()) {
        if (point.pinned) {
            pins = pins ? pins->merged(point.place) : math::Box3D{.min = point.place, .max = point.place};
        }
    }

    held = pins.has_value();
    pointCount = solver->getShape().getPoints().size();
    reach = solver->getShape().getReach();
    selfDistance = options.selfCollision ? solver->getShape().getSpacing() * kSelfShare : 0.0F;
    if (!options.box && !std::isfinite(reach)) {
        throw std::invalid_argument("A cloth with vertices that hang from no pinned one needs a \"box\" to fall in.");
    }

    GpuSimulation3D& simulation = *kit->getGpuSimulation();
    if (options.simulation == EmitterConfig3D::Simulation::Gpu) {
        simulation.noteCpuSimulation();
    }

    const bool compute = options.simulation == EmitterConfig3D::Simulation::Gpu && !simulation.getRefusal();
    makeMesh(source, compute);
    if (!compute) {
        return;
    }

    gpu = std::make_unique<GpuCloth3D>(simulation, solver->getShape(), mesh, options.selfCollision);
    solver.reset();
    data = {};

    // The points lived on the lost device alone, so the cloth starts again.
    kit->getDevice().follow({.refill = [this] { started = false; }}, lifetime.getLifetime());
}

Cloth3D::~Cloth3D() = default;

void Cloth3D::describe(core::TypeBuilder<Cloth3D>& type) {
    type.name("Cloth3D");
    type.property<&Cloth3D::getGravity, &Cloth3D::setGravity>("gravity").property<&Cloth3D::getWind, &Cloth3D::setWind>("wind").property<&Cloth3D::getGusts, &Cloth3D::setGusts>("gusts");
    type.property<&Cloth3D::getPosition>("position").property<&Cloth3D::getRotation>("rotation").property<&Cloth3D::isHeld>("held").property<&Cloth3D::getPointCount>("pointCount");
}

// The mesh shows the cloth at rest at its pose until the first update.
void Cloth3D::makeMesh(const graphics3d::MeshData3D& source, bool compute) {
    data.positions = source.positions;
    data.normals.resize(source.positions.size());
    data.tangents = source.tangents;
    data.uv0 = source.uv0;
    data.uv1 = source.uv1;
    data.colors = source.colors;
    data.indices = source.indices;
    data.submeshes = source.submeshes;

    const ClothSettings3D settings = describePart();
    solver->restart(settings);
    solver->updateNormals(jobs);
    solver->show(settings, 0.0F, jobs, data);
    mesh = graphics3d::Mesh3D::create(kit->getDevice(), data, {.dynamic = true, .written = compute, .motion = options.motion, .bounds = findBounds(), .label = "haylen-cloth"});
}

void Cloth3D::check(const Options& settings) {
    checkFinite(settings.gravity, "gravity");
    checkFinite(settings.wind, "wind");
    checkCount(settings.substeps, kMaxSubsteps, "substeps");
    checkCount(settings.iterations, kMaxIterations, "iterations");
    checkShare(settings.stiffness, "stiffness");
    checkShare(settings.foldStiffness, "foldStiffness");
    checkShare(settings.damping, "damping");
    checkShare(settings.gusts, "gusts");
    checkAmount(settings.drag, "drag");
    checkAmount(settings.thickness, "thickness");
    checkAmount(settings.friction, "friction");
    if (!(settings.gustLength > 0.0F) || !std::isfinite(settings.gustLength)) {
        throw std::invalid_argument("The \"gustLength\" of a cloth is above 0.");
    }

    if (settings.pinnedBox) {
        checkBox(*settings.pinnedBox, "pinnedBox");
    }

    if (settings.box) {
        checkBox(*settings.box, "box");
    }
}

void Cloth3D::checkBox(const math::Box3D& box, std::string_view name) {
    checkFinite(box.min, name);
    checkFinite(box.max, name);
    if (box.isEmpty()) {
        throw std::invalid_argument(std::format("The \"{}\" of a cloth holds no space, because its first corner lies past its second one.", name));
    }
}

void Cloth3D::checkShare(float value, std::string_view name) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument(std::format("The \"{}\" of a cloth goes from 0 to 1.", name));
    }
}

void Cloth3D::checkAmount(float value, std::string_view name) {
    if (!(value >= 0.0F) || !std::isfinite(value)) {
        throw std::invalid_argument(std::format("The \"{}\" of a cloth is at least 0.", name));
    }
}

void Cloth3D::checkCount(int value, int most, std::string_view name) {
    if (value < 1 || value > most) {
        throw std::invalid_argument(std::format("The \"{}\" of a cloth go from 1 to {}.", name, most));
    }
}

void Cloth3D::checkFinite(math::Vec3 value, std::string_view name) {
    if (!value.isFinite()) {
        throw std::invalid_argument(std::format("The {} of a cloth needs finite numbers.", name));
    }
}

EmitterConfig3D::Simulation Cloth3D::getSimulation() const noexcept {
    return gpu ? EmitterConfig3D::Simulation::Gpu : EmitterConfig3D::Simulation::Cpu;
}

std::size_t Cloth3D::readPositions(std::span<float> values) const {
    if (gpu) {
        throw graphics::UnsupportedError("A cloth that moves on the GPU keeps its vertices there, so the CPU reads none of them. Make the cloth with the simulation \"cpu\" to read its vertices.");
    }

    return PlaceWriter3D::write(values, data.positions.size(), [this](std::size_t vertex) { return data.positions[vertex]; });
}

void Cloth3D::setPose(math::Vec3 position, const math::Quat& rotation) {
    checkFinite(position, "position");
    target = {.position = position, .rotation = rotation.getNormalized()};
}

void Cloth3D::release() {
    if (!options.box) {
        throw std::logic_error("A cloth falls forever without a \"box\" to land in, so its pinned vertices stay. Make the cloth with a \"box\" to release it.");
    }

    held = false;
}

void Cloth3D::restart() {
    held = pins.has_value();
    started = false;
}

void Cloth3D::setObstacles(std::span<const Obstacle> value) {
    if (value.size() > kMaxObstacles) {
        throw std::invalid_argument(std::format("A cloth lies on at most {} obstacles.", kMaxObstacles));
    }

    for (const Obstacle& obstacle : value) {
        checkFinite(obstacle.position, "position of an obstacle");
        checkFinite(obstacle.tip.value_or(obstacle.position), "tip of an obstacle");
        checkFinite(obstacle.velocity, "velocity of an obstacle");
        if (!(obstacle.radius > 0.0F) || !std::isfinite(obstacle.radius)) {
            throw std::invalid_argument("The radius of an obstacle of a cloth is above 0.");
        }
    }

    obstacles.assign(value.begin(), value.end());
}

void Cloth3D::setCollisionField(const PlacedDistanceField3D& field) {
    checkFinite(field.position, "position of the solid");
    solid = field;
}

void Cloth3D::setGravity(math::Vec3 value) {
    checkFinite(value, "gravity");
    options.gravity = value;
}

void Cloth3D::setWind(math::Vec3 value) {
    checkFinite(value, "wind");
    options.wind = value;
}

void Cloth3D::setGusts(float value) {
    checkShare(value, "gusts");
    options.gusts = value;
}

math::Box3D Cloth3D::findBounds() const {
    if (!held) {
        return *options.box;
    }

    const math::Box3D placed = pins->transformed(math::Mat4::compose(target.position, target.rotation, {1.0F, 1.0F, 1.0F}));
    return options.box ? options.box->merged(placed) : placed.expanded(reach + options.thickness);
}

// What the options say of a whole step, each part and each pass of a part takes the share of that adds up to it.
ClothSettings3D Cloth3D::describePart() const {
    const auto parts = static_cast<float>(options.substeps);
    const float passes = parts * static_cast<float>(options.iterations);
    const auto divide = [](float share, float times) { return 1.0F - math::Math::pow(1.0F - share, 1.0F / times); };
    ClothSettings3D settings{
        .seconds = kStep / parts,
        .position = pose.position,
        .rotation = pose.rotation,
        .held = held,
        .gravity = options.gravity,
        .wind = options.wind,
        .gusts = options.gusts * kGustRest,
        .gustPhase = gustPhase,
        .drag = options.drag,
        .damping = divide(options.damping, parts),
        .stiffness = divide(options.stiffness, passes),
        .foldStiffness = divide(options.foldStiffness, passes),
        .friction = options.friction,
        .maxSpeed = kMaxSpeed,
        .passes = options.iterations,
        .selfDistance = selfDistance,
        .thickness = options.thickness,
        .obstacles = obstacles,
        .solid = solid,
    };
    if (options.box) {
        settings.box = *options.box;
    }

    // The gusts sway across the wind, to the sides of a wind along the ground.
    const float strength = options.wind.getLength();
    if (strength > 0.0F) {
        const math::Vec3 along = options.wind / strength;
        const math::Vec3 side = math::Vec3::cross(along, std::abs(along.y) < kUpright ? math::Vec3::up() : math::Vec3::right()).getNormalized();
        settings.gustSide = side * (strength * options.gusts);
        settings.gustUp = math::Vec3::cross(side, along) * (strength * options.gusts * kGustRest);
        settings.gustAlong = along * (math::Math::kTau / options.gustLength);
    }

    return settings;
}

void Cloth3D::update(float deltaSeconds) {
    if (!(deltaSeconds >= 0.0F) || !std::isfinite(deltaSeconds)) {
        throw std::invalid_argument("The time of the update of a cloth is at least 0.");
    }

    if (!kit->isRunning() || (gpu && !gpu->isReady())) {
        return;
    }

    const bool starts = !started;
    if (starts) {
        start();
    }

    ClothSettings3D settings = describePart();
    pending = std::min(pending + deltaSeconds, kStep * static_cast<float>(kMaxSteps));
    for (auto left = static_cast<int>(pending / kStep); left > 0; --left) {
        step(settings, left);
        pending -= kStep;
    }

    pending = std::max(pending, 0.0F);
    show(settings);

    // A cloth that starts jumps to its pose, which is no motion.
    if (starts) {
        mesh.clearMotion();
    }
}

void Cloth3D::start() {
    pose = target;
    pending = 0.0F;
    const ClothSettings3D settings = describePart();
    if (gpu) {
        gpu->restart(settings);
        gpu->updateNormals(settings);
    } else {
        solver->restart(settings);
        solver->updateNormals(jobs);
    }

    started = true;
}

// The pinned vertices go on in equal ways in every part of the steps that are left.
void Cloth3D::step(ClothSettings3D& settings, int left) {
    if (gpu) {
        gpu->findNear(settings);
    } else {
        solver->findNear(settings, jobs);
    }

    for (int part = left * options.substeps; part > (left - 1) * options.substeps; --part) {
        const float share = 1.0F / static_cast<float>(part);
        pose = {.position = math::Vec3::lerp(pose.position, target.position, share), .rotation = math::Quat::nlerp(pose.rotation, target.rotation, share)};
        settings.position = pose.position;
        settings.rotation = pose.rotation;
        if (gpu) {
            gpu->step(settings);
        } else {
            solver->step(settings, jobs);
        }
    }

    if (gpu) {
        gpu->updateNormals(settings);
    } else {
        solver->updateNormals(jobs);
    }

    gustPhase = std::fmod(gustPhase + options.wind.getLength() * kStep * math::Math::kTau / options.gustLength, math::Math::kTau * kGustTurns);
    settings.gustPhase = gustPhase;
}

void Cloth3D::show(ClothSettings3D& settings) {
    settings.position = target.position;
    settings.rotation = target.rotation;
    if (gpu) {
        gpu->show(settings, pending, mesh);
    } else {
        solver->show(settings, pending, jobs, data);
        mesh.updateVertices(kit->getDevice(), data, 0);
    }

    if (const math::Box3D bounds = findBounds(); bounds != mesh.getBox()) {
        mesh.setBounds(bounds);
    }
}

} // namespace haylen::particles3d
