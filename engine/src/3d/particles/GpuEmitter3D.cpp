#include "3d/particles/GpuEmitter3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>

#include "3d/particles/ParticleLook3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"
#include "haylen/math/Math.hpp"
#include "math/NoiseHelper.hpp"
#include "particles/ModuleOptions.hpp"

namespace haylen::particles3d {

GpuEmitter3D::GpuEmitter3D(GpuSimulation3D& simulation, const EmitterConfig3D& settings, const std::vector<math::Vec4>& frameRegions, std::uint64_t noiseSeed) : gpu(simulation), programs(simulation.getPrograms()), config(settings), frames(frameRegions), seed(noiseSeed) {
    configure();
    programs.getDevice().follow({.refill = [this] { refill(); }}, reads.getLifetime());
}

GpuEmitter3D::~GpuEmitter3D() = default;

// The state holds its header, the lights that the CPU reads with it, the sums of the workgroups of the scan for the particles and for each sub-emitter, and the records of every sub-emitter one after the other, which share what the largest buffer of the device leaves them.
GpuEmitter3D::Layout GpuEmitter3D::plan() const {
    const std::size_t subs = config.subEmitters.size();
    Layout planned;
    planned.capacity = config.maxParticles;
    planned.trailLength = config.trail.length;
    planned.lights = config.particleLights ? config.particleLights->max : 0;
    planned.groups = (planned.capacity + GpuSimulation3D::kWorkgroupSize - 1) / GpuSimulation3D::kWorkgroupSize;
    planned.reports = kTriggerCounts + subs * 2;
    planned.blocks = planned.reports + planned.lights * kReportWords;
    planned.records = planned.blocks + (subs + 1) * planned.groups;
    planned.words = planned.records;

    const std::size_t room = programs.getDevice().getGpu().getCapabilities().maxStorageBufferSize / sizeof(std::uint32_t) - planned.records;
    for (const EmitterConfig3D::SubEmitter& sub : config.subEmitters) {
        planned.subCapacities.push_back(std::min({sub.config->maxParticles, gpu.getMaxParticles(), room / (subs * kRecordWords)}));
        planned.words += planned.subCapacities.back() * kRecordWords;
    }

    return planned;
}

void GpuEmitter3D::configure() {
    using Trigger = EmitterConfig3D::SubEmitter::Trigger;
    prepareModules();
    if (const Layout planned = plan(); planned != layout) {
        build(planned);
    }

    hasBirthSubs = std::ranges::any_of(config.subEmitters, [](const EmitterConfig3D::SubEmitter& sub) { return sub.trigger == Trigger::Birth || sub.trigger == Trigger::Collision; });
    writeInputs();
}

// A module of a plugin moves the particles through the compute program that it gives, which the simulation keeps for every emitter that names the module.
void GpuEmitter3D::prepareModules() {
    std::vector<graphics::ComputeProgram> made;
    std::vector<std::vector<HaylenVec4>> options;
    for (const EmitterConfig3D::Module& module : config.modules) {
        made.push_back(gpu.getModuleKernels().get({.module = module.name, .package = module.client.getKernel(), .program = module.client.getKernelProgram()}));
        options.push_back(haylen::particles::ModuleOptions::resolveForKernel(module, made.back().findBinding(programs.getDevice(), "particles3d_options").has_value()));
    }

    modules = std::move(made);
    moduleOptions = std::move(options);
    births.setLasting(!modules.empty());
}

void GpuEmitter3D::build(const Layout& planned) {
    using Update = gpu::Device::BufferUpdate;
    std::vector<std::uint32_t> header(planned.words, 0U);
    header[kBlocks] = static_cast<std::uint32_t>(planned.blocks);
    header[kGroups] = static_cast<std::uint32_t>(planned.groups);
    header[kRecords] = static_cast<std::uint32_t>(planned.records);
    header[kSubCount] = static_cast<std::uint32_t>(planned.subCapacities.size());

    graphics::Device& device = programs.getDevice();
    for (graphics::Buffer& buffer : particles) {
        buffer = device.createBuffer(planned.capacity * kParticleBytes, {.usage = {.storage = true}, .update = Update::Dynamic, .label = "haylen-particles3d-particles", .announcesLoss = false});
    }

    state = device.createBuffer(std::as_bytes(std::span(header)), {.usage = {.storage = true, .copySource = true}, .update = Update::Dynamic, .label = "haylen-particles3d-state", .announcesLoss = false});
    arguments = device.createBuffer(kArgumentWords * sizeof(std::uint32_t), {.usage = {.storage = true, .indirect = true}, .update = Update::Dynamic, .label = "haylen-particles3d-arguments", .announcesLoss = false});
    copies = device.createBuffer(planned.capacity * graphics3d::WrittenCopies3D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = Update::Dynamic, .label = "haylen-particles3d-copies", .announcesLoss = false});
    for (graphics::Buffer& buffer : trails) {
        buffer = planned.trailLength > 0 ? device.createBuffer(planned.capacity * planned.trailLength * kTrailPointBytes, {.usage = {.storage = true}, .update = Update::Dynamic, .label = "haylen-particles3d-trails", .announcesLoss = false}) : graphics::Buffer{};
    }

    keys = {};
    order = {};

    layout = planned;
    trailSlot = 0;
    current = 0;
    simulated = false;
    clear(true);
}

bool GpuEmitter3D::isReady() {
    return gpu.isReady(ParticleLook3D::sorts(config), modules);
}

// The particles lived on the lost device alone, so the emitter goes on without any, as after a clear, with the settings it has.
void GpuEmitter3D::refill() {
    const Layout kept = layout;
    build(kept);
    programs.writeWords(inputs, inputWords, "haylen-particles3d-settings");
}

void GpuEmitter3D::setFloat(std::size_t index, float value) noexcept {
    inputWords[index] = std::bit_cast<std::uint32_t>(value);
}

void GpuEmitter3D::setRange(std::size_t index, math::FloatRange range) noexcept {
    setFloat(index, range.min);
    setFloat(index + 1, range.max);
}

void GpuEmitter3D::setTriple(std::size_t index, math::Vec3 value) noexcept {
    setFloat(index, value.x);
    setFloat(index + 1, value.y);
    setFloat(index + 2, value.z);
}

void GpuEmitter3D::startList(std::size_t index, std::size_t size) {
    inputWords[index] = static_cast<std::uint32_t>(size);
    inputWords[index + 1] = static_cast<std::uint32_t>(inputWords.size());
}

void GpuEmitter3D::append(std::span<const float> values) {
    for (const float value : values) {
        inputWords.push_back(std::bit_cast<std::uint32_t>(value));
    }
}

void GpuEmitter3D::appendColors(std::span<const math::Color> colors) {
    for (const math::Color& color : colors) {
        append(std::array{color.r, color.g, color.b, color.a});
    }
}

// The kernels read a curve between 64 samples from the start to the end of the life.
void GpuEmitter3D::appendCurve(std::size_t index, const math::EasingCurve& curve) {
    inputWords[index] = static_cast<std::uint32_t>(inputWords.size());
    for (std::size_t sample = 0; sample < kCurveSamples; ++sample) {
        inputWords.push_back(std::bit_cast<std::uint32_t>(curve.apply(static_cast<float>(sample) / static_cast<float>(kCurveSamples - 1))));
    }
}

void GpuEmitter3D::appendShape() {
    using Shape = EmitterConfig3D::Shape;
    using Part = MeshShape3D::Part;
    shapeValues.clear();
    if (config.shape != Shape::Mesh && config.shape != Shape::MeshVolume && config.shape != Shape::MeshEdge) {
        return;
    }

    const Part part = config.shape == Shape::Mesh ? Part::Surface : (config.shape == Shape::MeshVolume ? Part::Volume : Part::Edges);
    startList(72, config.shapeMesh->write(part, shapeValues));
    append(shapeValues);
    poseRevision = config.shapeMesh->getPoseRevision();
}

void GpuEmitter3D::appendSubEmitters() {
    startList(78, config.subEmitters.size());
    std::size_t firstRecord = 0;
    for (std::size_t index = 0; index < config.subEmitters.size(); ++index) {
        const EmitterConfig3D::SubEmitter& sub = config.subEmitters[index];
        const std::size_t room = layout.subCapacities[index];
        // clang-format off
        inputWords.insert(inputWords.end(), {
            static_cast<std::uint32_t>(sub.trigger),
            static_cast<std::uint32_t>(std::min(sub.count.min, room)),
            static_cast<std::uint32_t>(std::min(sub.count.max, room)),
            std::bit_cast<std::uint32_t>(sub.rate),
            std::bit_cast<std::uint32_t>(sub.probability),
            std::bit_cast<std::uint32_t>(sub.inheritVelocity),
            sub.inheritColor ? 1U : 0U,
            static_cast<std::uint32_t>(room),
            static_cast<std::uint32_t>(firstRecord),
            0U, 0U, 0U,
        });
        // clang-format on
        firstRecord += room;
    }
}

// The settings lie where `particles3d_settings` names them, and the lists that a configuration sizes follow them.
void GpuEmitter3D::writeInputs() {
    const EmitterConfig3D::Collision& collision = config.collision;
    std::uint32_t flags = 0;
    flags |= config.localSpace ? 1U : 0U;
    flags |= config.speedCurve ? 2U : 0U;
    flags |= config.spinCurve ? 4U : 0U;
    flags |= config.sizeCurve.isLinear() ? 8U : 0U;
    flags |= config.colorBlend == EmitterConfig3D::ColorBlend::Steps ? 16U : 0U;
    flags |= config.bounds ? 32U : 0U;
    flags |= config.boundsMode == EmitterConfig3D::BoundsMode::Wrap ? 64U : 0U;
    flags |= config.endSizeScale ? 128U : 0U;
    flags |= config.particleOrder == EmitterConfig3D::ParticleOrder::NewestFirst ? 256U : 0U;
    flags |= config.shapeSurface ? 512U : 0U;
    flags |= config.rotationAxis ? 1024U : 0U;
    flags |= config.mesh.isValid() ? 2048U : 0U;
    inputWords.assign(kFixedInputs, 0U);
    inputWords[0] = flags;
    inputWords[1] = static_cast<std::uint32_t>(config.shape);
    inputWords[2] = static_cast<std::uint32_t>(config.directionMode);
    inputWords[3] = static_cast<std::uint32_t>(collision.type);
    inputWords[4] = static_cast<std::uint32_t>(collision.result);
    inputWords[5] = static_cast<std::uint32_t>(config.frameMode);
    inputWords[6] = static_cast<std::uint32_t>(config.tintMode);
    inputWords[7] = static_cast<std::uint32_t>(config.facing);

    setTriple(8, config.direction.getNormalized());
    setFloat(11, config.spread);
    setRange(12, config.lifetime);
    setRange(14, config.speed);
    setRange(16, config.startSize);
    setRange(18, config.endSize);
    setRange(20, config.endSizeScale.value_or(math::FloatRange{}));
    setRange(22, config.aspect);
    setRange(24, config.rotation);
    setRange(26, config.spin);
    setRange(28, config.radialAcceleration);
    setRange(30, config.tangentialAcceleration);

    setFloat(32, collision.y);
    setTriple(33, collision.area.min);
    setTriple(36, collision.area.max);
    setFloat(39, collision.bounce);
    setFloat(40, collision.friction);
    setFloat(41, collision.lifeLoss);
    setFloat(42, collision.sizeScale);
    const math::Box3D bounds = config.bounds.value_or(math::Box3D{});
    setTriple(43, bounds.min);
    setTriple(46, bounds.max);

    setFloat(49, config.stretch);
    setFloat(50, config.rotationStep);
    setFloat(51, config.frameRate);
    setTriple(52, config.shapeSize);
    setFloat(55, config.shapeThickness);
    const math::Quat turn = config.shapeRotation.getNormalized();
    setTriple(56, {turn.x, turn.y, turn.z});
    setFloat(59, turn.w);
    setTriple(60, config.rotationAxis.value_or(math::Vec3::up()).getNormalized());

    startList(63, config.attractors.size());
    for (const EmitterConfig3D::Attractor& attractor : config.attractors) {
        append(std::array{attractor.position.x, attractor.position.y, attractor.position.z, attractor.strength, attractor.radius, attractor.killRadius});
        inputWords.push_back(attractor.space == EmitterConfig3D::Attractor::Space::World ? 1U : 0U);
    }

    startList(65, config.colors.size());
    appendColors(config.colors);
    inputWords[67] = config.colorTimes.empty() ? 0U : static_cast<std::uint32_t>(inputWords.size());
    append(config.colorTimes);
    startList(68, frames.size());
    for (const math::Vec4& frame : frames) {
        append(std::array{frame.x, frame.y, frame.z, frame.w});
    }

    startList(70, config.tints.size());
    appendColors(config.tints);
    appendShape();

    inputWords[74] = static_cast<std::uint32_t>(inputWords.size());
    const std::array<std::uint8_t, 512> cells = math::NoiseHelper::makePermutation(seed);
    for (std::size_t cell = 0; cell < cells.size(); cell += 4) {
        inputWords.push_back(cells[cell] | (std::uint32_t{cells[cell + 1]} << 8U) | (std::uint32_t{cells[cell + 2]} << 16U) | (std::uint32_t{cells[cell + 3]} << 24U));
    }

    appendCurve(75, config.sizeCurve);
    if (config.speedCurve) {
        appendCurve(76, *config.speedCurve);
    }

    if (config.spinCurve) {
        appendCurve(77, *config.spinCurve);
    }

    appendSubEmitters();
    inputWords[80] = static_cast<std::uint32_t>(layout.lights);
    inputWords[81] = static_cast<std::uint32_t>(layout.reports);
    inputWords[82] = static_cast<std::uint32_t>(layout.capacity);
    setFloat(83, config.trail.widthStart);
    setFloat(84, config.trail.widthEnd);
    startList(85, config.trail.colors.size());
    appendColors(config.trail.colors);
    measure();
    attractorsMoved = false;

    programs.writeWords(inputs, inputWords, "haylen-particles3d-settings");
}

float GpuEmitter3D::getLargest(math::FloatRange range) noexcept {
    return std::max(std::fabs(range.min), std::fabs(range.max));
}

// A curve that passes its ends, such as one that swings back, makes a size go past its start or its end, so the largest size stands at the lowest or the highest value of the curve with sizes at the ends of their ranges.
float GpuEmitter3D::measureSize() const noexcept {
    math::FloatRange share{0.0F, 1.0F};
    for (std::size_t sample = 0; sample < kCurveSamples; ++sample) {
        const float value = config.sizeCurve.apply(static_cast<float>(sample) / static_cast<float>(kCurveSamples - 1));
        share = {std::min(share.min, value), std::max(share.max, value)};
    }

    float largest = 0.0F;
    for (const float start : {config.startSize.min, config.startSize.max}) {
        const math::FloatRange ends = config.endSizeScale ? math::FloatRange{start * config.endSizeScale->min, start * config.endSizeScale->max} : config.endSize;
        for (const float end : {ends.min, ends.max}) {
            largest = std::max({largest, std::fabs(math::Math::lerp(start, end, share.min)), std::fabs(math::Math::lerp(start, end, share.max))});
        }
    }

    return largest;
}

void GpuEmitter3D::measure() {
    using Shape = EmitterConfig3D::Shape;
    reach = {.speed = getLargest(config.speed), .acceleration = getLargest(config.radialAcceleration) + getLargest(config.tangentialAcceleration)};
    for (const EmitterConfig3D::Attractor& attractor : config.attractors) {
        reach.acceleration += std::fabs(attractor.strength);
    }

    if (config.speedCurve) {
        for (std::size_t sample = 0; sample < kCurveSamples; ++sample) {
            reach.gain = std::max(reach.gain, std::fabs(1.0F - config.speedCurve->apply(static_cast<float>(sample) / static_cast<float>(kCurveSamples - 1))));
        }
    }

    const float largest = measureSize();
    if (config.mesh.isValid()) {
        const math::Box3D& box = config.mesh.getBox();
        reach.extent = math::Vec3::max(box.max, box.min * -1.0F).getLength() * largest * std::max(config.aspect.max, 1.0F);
    } else {
        reach.extent = largest * 0.5F * std::hypot(config.aspect.max, 1.0F);
    }

    const math::Vec3 shape = config.shapeSize;
    switch (config.shape) {
    case Shape::Point:
        break;
    case Shape::Sphere:
    case Shape::Hemisphere:
        reach.birth = shape.x;
        break;
    case Shape::Box:
        reach.birth = shape.getLength();
        break;
    case Shape::Cone:
        reach.birth = shape.x + shape.y;
        break;
    case Shape::Ring:
        reach.birth = shape.x + config.shapeThickness * 0.5F;
        break;
    case Shape::Mesh:
    case Shape::MeshVolume:
    case Shape::MeshEdge:
        reach.birth = config.shapeMesh->getReach();
        break;
    }
}

// A mesh that bent and attractors that moved since the last step reach the kernels again.
void GpuEmitter3D::followSettings() {
    if (attractorsMoved || (!shapeValues.empty() && config.shapeMesh->getPoseRevision() != poseRevision)) {
        writeInputs();
    }
}

void GpuEmitter3D::setCollisionHeights(const std::shared_ptr<const HeightField3D>& value) {
    heights = value;
    highestSample = 0.0F;
    if (heights) {
        const physics3d::CollisionShape3D::HeightField& field = heights->getField();
        const auto [lowest, highest] = std::ranges::minmax_element(field.heights);
        highestSample = std::max(*lowest * field.scale.y, *highest * field.scale.y);
    }
}

void GpuEmitter3D::setCollisionField(const PlacedDistanceField3D& value) {
    collisionField = value;
}

void GpuEmitter3D::setVectorField(const PlacedVectorField3D& value) {
    vectorField = value;
}

GpuEmitter3D::Resource GpuEmitter3D::getGround() {
    return config.collision.type == EmitterConfig3D::Collision::Type::Field ? gpu.getSolid(collisionField.field) : gpu.getGround(heights);
}

GpuEmitter3D::Resource GpuEmitter3D::getVectors() {
    return {.texture = gpu.getVectors(vectorField.field)};
}

bool GpuEmitter3D::seesDepth() const noexcept {
    return config.collision.type == EmitterConfig3D::Collision::Type::Depth && sceneDepth && sceneDepth->isDrawn();
}

GpuEmitter3D::Resource GpuEmitter3D::getDepth() {
    return {.texture = seesDepth() ? sceneDepth->getTexture() : gpu.getNoDepth()};
}

GpuEmitter3D::Resource GpuEmitter3D::bound(const graphics::Buffer& buffer) noexcept {
    return {.buffer = buffer};
}

std::array<float, 4> GpuEmitter3D::pack(math::Vec3 value, float last) noexcept {
    return {value.x, value.y, value.z, last};
}

std::array<float, 4> GpuEmitter3D::pack(const math::Quat& value) noexcept {
    return {value.x, value.y, value.z, value.w};
}

GpuEmitter3D::Block GpuEmitter3D::makeBlock(const Moment& moment) const {
    Block block;

    // The clock starts over where the noise of the turbulence repeats, since the shader counts it in the digits of a float.
    const float speed = moment.forces.turbulence.speed;
    const double clock = speed != 0.0F ? math::NoiseHelper::wrapSimplex3D(moment.clock * speed) / speed : 0.0;
    block.update = {0.0F, static_cast<float>(clock), 0.0F, 0.0F};
    block.place = pack(moment.place.position, moment.place.scale);
    block.turn = pack(moment.place.getRotation());
    block.beforePlace = block.place;
    block.beforeTurn = block.turn;
    block.gravity = pack(moment.forces.gravity, moment.forces.damping);
    block.turbulence = {moment.forces.turbulence.strength, moment.forces.turbulence.frequency, moment.forces.turbulence.speed, 0.0F};
    block.words = {0, static_cast<std::int32_t>(moment.seed), static_cast<std::int32_t>(trailSlot), static_cast<std::int32_t>(layout.trailLength)};
    block.births[2] = static_cast<std::int32_t>(layout.capacity);
    block.spawnMotion[0][3] = moment.cycle;
    block.fieldPlace = pack(config.collision.type == EmitterConfig3D::Collision::Type::Heights && heights ? heights->getOffset() : collisionField.position, 0.0F);
    if (vectorField.field) {
        const math::Box3D& area = vectorField.field->getOptions().area;
        block.vectorLow = pack(area.min, vectorField.getStrength(moment.place.scale));
        block.vectorSize = pack(area.getSize(), vectorField.grip);
        block.vectorPlace = pack(vectorField.position, vectorField.space == PlacedVectorField3D::Space::World ? 1.0F : 2.0F);
    }

    if (seesDepth()) {
        const graphics3d::SceneDepth3D::Sight& sight = sceneDepth->getSight();
        block.depthEye = pack(sight.eye, config.collision.thickness);
        for (std::size_t axis = 0; axis < sight.axes.size(); ++axis) {
            block.depthAxes[axis] = pack(sight.axes[axis], 0.0F);
        }

        block.depthProjection = sight.projection;
        block.depthOffsets = sight.offsets;
    }

    return block;
}

void GpuEmitter3D::setRequest(Block& block, std::size_t index, const Request& request, const Moment& moment, std::size_t room) noexcept {
    block.spawnFrom[index] = pack(request.from, request.span);
    block.spawnTo[index] = pack(request.to, request.rest);
    block.spawnMotion[index] = pack(request.inherited, moment.cycle);
    block.spawnTint[index] = {request.tint.r, request.tint.g, request.tint.b, request.tint.a};
    block.spawnWords[index] = static_cast<std::int32_t>(std::min(request.count, room));
}

GpuEmitter3D::Resource GpuEmitter3D::writeBlock(const Block& block) {
    static_assert(sizeof(Block) == 464);
    return programs.writeUniforms(std::as_bytes(std::span(&block, 1)));
}

std::size_t GpuEmitter3D::getRecordsWord(std::size_t subEmitter) const noexcept {
    std::size_t first = 0;
    for (std::size_t index = 0; index < subEmitter; ++index) {
        first += layout.subCapacities[index];
    }

    return layout.records + first * kRecordWords;
}

int GpuEmitter3D::getGroups(std::size_t invocations, int size) noexcept {
    return (static_cast<int>(invocations) + size - 1) / size;
}

void GpuEmitter3D::dispatch(GpuSimulation3D::Program program, std::initializer_list<Named> named, std::size_t groupsWord) {
    programs.dispatch(gpu.getProgram(program), named, arguments, groupsWord * sizeof(std::uint32_t));
    simulated = true;
}

void GpuEmitter3D::dispatch(GpuSimulation3D::Program program, std::initializer_list<Named> named, int groups) {
    programs.dispatch(gpu.getProgram(program), named, groups);
    simulated = true;
}

// A clear runs in the order of the dispatches, so the steps and draws before it still see the particles it ends, and buffers that no dispatch used yet are empty as they are.
void GpuEmitter3D::clear(bool restart) noexcept {
    if (simulated) {
        pendingClear = pendingClear.value_or(false) || restart;
    } else {
        pendingClear.reset();
    }

    pendingShift = {};
    births.clear();
    sampled = false;
    count = 0;
    shining.clear();
    drawnPlace.reset();
    sinceDrawn = 0.0F;
    movingCopies = false;
    ++generation;
    ++revision;
    reading = false;
}

void GpuEmitter3D::shiftOrigin(const math::DVec3& offset) noexcept {
    shifted += offset;
    if (drawnPlace) {
        drawnPlace->position = offset.rebase(drawnPlace->position);
    }

    for (Shining& light : shining) {
        light.position = offset.rebase(light.position);
    }

    if (!config.localSpace && !births.isEmpty()) {
        births.shiftOrigin(offset);
        pendingShift += offset;
    }
}

// The offset of a move goes to the kernel as the nearest floats and what they leave out, so a particle that stood far from the origin lands where 64 bits put it.
void GpuEmitter3D::runPending() {
    using Program = GpuSimulation3D::Program;
    if (pendingClear) {
        Block block;
        block.births[3] = *pendingClear ? 1 : 0;
        pendingClear.reset();
        dispatch(Program::Clear, {{"particles3d_params", writeBlock(block)}, {"particles3d_state", bound(state)}}, 1);
    }

    if (pendingShift.isZero()) {
        return;
    }

    const math::Vec3 nearest = pendingShift.toVec3();
    Block block;
    block.place = pack(nearest, 1.0F);
    block.beforePlace = pack((pendingShift - math::DVec3::fromVec3(nearest)).toVec3(), 1.0F);
    block.words[3] = static_cast<std::int32_t>(layout.trailLength);
    pendingShift = {};
    const Resource uniforms = writeBlock(block);
    const int groups = getGroups(births.getCount(layout.capacity));
    dispatch(Program::Shift, {{"particles3d_params", uniforms}, {"particles3d_particles", bound(particles[current])}, {"particles3d_state", bound(state)}}, groups);
    if (layout.trailLength > 0) {
        dispatch(Program::ShiftTrails, {{"particles3d_params", uniforms}, {"particles3d_trails", bound(trails[current])}, {"particles3d_state", bound(state)}}, groups);
    }
}

BirthLog3D::Motion GpuEmitter3D::getMotion(const Moment& moment) const noexcept {
    // Each axis of the turbulence pushes up to its strength.
    static constexpr float kDiagonal = 1.7320508F;
    const float scale = moment.place.scale;
    const math::Vec3 gravity = moment.forces.gravity * scale;
    const bool turns = config.localSpace || config.collision.type != EmitterConfig3D::Collision::Type::None;
    const float vectors = vectorField.field ? vectorField.field->getLongest() * std::fabs(vectorField.getStrength(scale)) : 0.0F;
    const bool carries = vectorField.grip > 0.0F;
    const float push = (reach.acceleration + std::fabs(moment.forces.turbulence.strength) * kDiagonal) * scale + (carries ? 0.0F : vectors);
    return {.gravity = turns ? math::Vec3{} : gravity, .acceleration = push + (turns ? gravity.getLength() : 0.0F), .carried = carries ? vectors : 0.0F, .damping = moment.forces.damping, .gain = reach.gain};
}

math::Mat4 GpuEmitter3D::getToWorld(const EmitterPlace3D& place) noexcept {
    return math::Mat4::compose(place.position, place.getRotation(), {1.0F, 1.0F, 1.0F});
}

math::Mat4 GpuEmitter3D::getFromWorld(const EmitterPlace3D& place) {
    const math::Quat inverse = place.getRotation().getInverse();
    return math::Mat4::compose(inverse.rotate(place.position * -1.0F), inverse, {1.0F, 1.0F, 1.0F});
}

math::Box3D GpuEmitter3D::addWrap(const math::Box3D& box, const EmitterPlace3D& place) const {
    if (!config.bounds || config.boundsMode != EmitterConfig3D::BoundsMode::Wrap) {
        return box;
    }

    const math::Box3D whole{config.bounds->min * place.scale, config.bounds->max * place.scale};
    return box.merged(place.local ? whole : whole.transformed(getToWorld(place)));
}

math::Box3D GpuEmitter3D::addSurfaces(const math::Box3D& moved, const EmitterPlace3D& place) const {
    using Type = EmitterConfig3D::Collision::Type;
    const math::Box3D box = addWrap(moved, place);
    const EmitterConfig3D::Collision& collision = config.collision;
    const float touch = reach.extent * place.scale * collision.sizeScale;
    if (collision.type == Type::Heights && heights) {
        // A particle that is born under the ground comes up to it, which is as high as its highest sample.
        const float highest = heights->getOffset().y + highestSample + touch;
        math::Box3D lifted = place.local ? box.transformed(getToWorld(place)) : box;
        lifted.max.y = std::max(lifted.max.y, highest);
        return box.merged(place.local ? lifted.transformed(getFromWorld(place)) : lifted);
    }

    if (collision.type == Type::Field && collisionField.field) {
        // A particle that is born in the solid comes out of it, from as deep as the samples know the way.
        return box.expanded(collisionField.field->getOptions().band + touch);
    }

    if (collision.type == Type::Depth) {
        // A particle behind a surface that the view shows comes out of it, from as deep as the thickness.
        return box.expanded(collision.thickness + touch);
    }

    if (collision.type != Type::Floor && collision.type != Type::Bounds) {
        return box;
    }

    const math::Box3D inside = place.local ? box : box.transformed(getFromWorld(place));
    math::Box3D placed = inside;
    if (collision.type == Type::Floor) {
        placed.max.y = std::max(placed.max.y, collision.y * place.scale + touch);
    } else {
        const math::Vec3 low = collision.area.min * place.scale;
        const math::Vec3 high = collision.area.max * place.scale;
        placed = placed.merged({math::Vec3::min(math::Vec3::max(inside.min, low), high), math::Vec3::min(math::Vec3::max(inside.max, low), high)});
    }

    return placed == inside ? box : box.merged(place.local ? placed : placed.transformed(getToWorld(place)));
}

// Particles that gain speed with every hit, or that the program of a module moves, go anywhere.
bool GpuEmitter3D::isBoundless() const noexcept {
    return births.hasLoose() || (config.collision.type != EmitterConfig3D::Collision::Type::None && config.collision.bounce > 1.0F);
}

// The bounds hold the particles of an emitter that has them, besides the ones that a module moves out of them, which the next step ends or brings back.
math::Box3D GpuEmitter3D::getLimits(const EmitterPlace3D& place, float extent) const {
    if (!config.bounds) {
        return math::Box3D{place.position, place.position}.expanded(kFar);
    }

    const math::Box3D held{config.bounds->min * place.scale, config.bounds->max * place.scale};
    return held.expanded(extent).transformed(getToWorld(place));
}

float GpuEmitter3D::getFastest() const noexcept {
    return isBoundless() ? kFar : births.getSpeed();
}

bool GpuEmitter3D::stretches() const noexcept {
    return config.facing == EmitterConfig3D::Facing::Velocity && !config.mesh.isValid();
}

math::Box3D GpuEmitter3D::getPlaces(const EmitterPlace3D& place) const {
    if (isBoundless()) {
        return getLimits(place, 0.0F);
    }

    const math::Box3D box = addSurfaces(births.getPlaces(), place);
    return place.local ? box.transformed(getToWorld(place)) : box;
}

math::Box3D GpuEmitter3D::getBounds(const EmitterPlace3D& place) const {
    if (isBoundless()) {
        return getLimits(place, stretches() ? kFar : reach.extent * place.scale);
    }

    const math::Box3D box = addSurfaces(births.getBounds(), place);
    return place.local ? box.transformed(getToWorld(place)) : box;
}

void GpuEmitter3D::noteBirths(std::size_t made, const math::Box3D& from, float inherited, const Moment& moment) {
    const float scale = moment.place.scale;
    const math::Box3D spawned = (config.localSpace ? math::Box3D{} : from).expanded(reach.birth * scale);
    births.add({.box = addSurfaces(spawned, moment.place), .speed = reach.speed * scale + inherited, .lifetime = config.lifetime.max, .extent = reach.extent * scale, .stretch = stretches() ? config.stretch : 0.0F}, std::min(made, layout.capacity), getMotion(moment));
}

// The births that fire records count them first and write them in a second pass.
void GpuEmitter3D::spawnPlanned(Block block, const GpuEmitter3D* parent) {
    using Program = GpuSimulation3D::Program;
    const Resource live = bound(particles[current]);
    const Resource stateBound = bound(state);
    const Resource inputsBound = programs.readWords(inputs);
    const Resource ground = getGround();
    const Resource vectors = getVectors();
    const Resource depth = getDepth();
    // clang-format off
    const auto spawn = [&](const Resource& uniforms) {
        if (parent != nullptr) {
            dispatch(Program::Births, {{"particles3d_params", uniforms}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_inputs", inputsBound}, {"particles3d_parent", bound(parent->state)}, {"particles3d_ground", ground}, {"particles3d_vectors", vectors}, {"particles3d_depth", depth}}, kBirthGroups);
        } else {
            dispatch(Program::Spawn, {{"particles3d_params", uniforms}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_inputs", inputsBound}, {"particles3d_ground", ground}, {"particles3d_vectors", vectors}, {"particles3d_depth", depth}}, kBirthGroups);
        }
    };
    // clang-format on
    spawn(writeBlock(block));
    if (hasBirthSubs) {
        block.births[3] = 1;
        const Resource records = writeBlock(block);
        dispatch(Program::Scan, {{"particles3d_params", records}, {"particles3d_state", stateBound}, {"particles3d_arguments", bound(arguments)}, {"particles3d_inputs", inputsBound}}, 1);
        spawn(records);
    }
}

// A step runs as the step on the CPU does: the plan, the motion, the modules, the marks of the particles that live with the records they fire, the scan of the marks, the compaction into the other buffer of particles and the births of the requests.
void GpuEmitter3D::step(float deltaSeconds, const std::array<Request, 2>& requests, const Moment& moment) {
    using Program = GpuSimulation3D::Program;
    if (births.isEmpty() && requests[0].count == 0 && requests[1].count == 0) {
        return;
    }

    runPending();
    followSettings();
    Block block = makeBlock(moment);
    block.update[0] = deltaSeconds;
    for (std::size_t index = 0; index < requests.size(); ++index) {
        setRequest(block, index, requests[index], moment, layout.capacity);
    }

    const Resource uniforms = writeBlock(block);
    const Resource live = bound(particles[current]);
    const Resource stateBound = bound(state);
    const Resource inputsBound = programs.readWords(inputs);
    const Resource argumentsBound = bound(arguments);
    dispatch(Program::Plan, {{"particles3d_state", stateBound}, {"particles3d_arguments", argumentsBound}}, 1);
    dispatch(Program::Simulate, {{"particles3d_params", uniforms}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_inputs", inputsBound}, {"particles3d_ground", getGround()}, {"particles3d_vectors", getVectors()}, {"particles3d_depth", getDepth()}}, kParticleGroups);

    const math::Vec3 center = moment.place.getCenter();
    const std::array<float, 4> moduleStep{deltaSeconds, center.x, center.y, center.z};
    for (std::size_t index = 0; index < modules.size(); ++index) {
        const graphics::ComputeProgram& module = modules[index];
        const Resource stepped = programs.writeUniforms(std::as_bytes(std::span(moduleStep)));
        if (moduleOptions[index].empty()) {
            programs.dispatch(module, {{"particles3d_step", stepped}, {"particles3d_particles", live}, {"particles3d_state", stateBound}}, arguments, kParticleGroups * sizeof(std::uint32_t));
            continue;
        }

        const Resource options = programs.writeUniforms(std::as_bytes(std::span(moduleOptions[index])));
        programs.dispatch(module, {{"particles3d_step", stepped}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_options", options}}, arguments, kParticleGroups * sizeof(std::uint32_t));
    }

    dispatch(Program::Mark, {{"particles3d_params", uniforms}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_inputs", inputsBound}}, kParticleGroups);
    dispatch(Program::Scan, {{"particles3d_params", uniforms}, {"particles3d_state", stateBound}, {"particles3d_arguments", argumentsBound}, {"particles3d_inputs", inputsBound}}, 1);
    dispatch(Program::Compact, {{"particles3d_params", uniforms}, {"particles3d_from", live}, {"particles3d_to", bound(particles[1 - current])}, {"particles3d_state", stateBound}, {"particles3d_inputs", inputsBound}}, kParticleGroups);
    if (layout.trailLength > 0) {
        dispatch(Program::CompactTrails, {{"particles3d_params", uniforms}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_trails_from", bound(trails[current])}, {"particles3d_trails_to", bound(trails[1 - current])}}, kParticleGroups);
    }

    current = 1 - current;
    spawnPlanned(block, nullptr);

    births.advance(deltaSeconds, getMotion(moment));
    for (const Request& request : requests) {
        noteBirths(request.count, math::Box3D{request.from, request.from}.merged(request.to), request.inherited.getLength(), moment);
    }

    sinceDrawn += deltaSeconds;
    readBack(block);
}

// The points that came due lie evenly along the way from the last one, so each one goes its share of what is left of it.
void GpuEmitter3D::sampleTrails(std::size_t points) {
    if (layout.trailLength == 0 || births.isEmpty()) {
        return;
    }

    sampled = true;
    for (std::size_t point = 0; point < points; ++point) {
        trailSlot = (trailSlot + 1) % layout.trailLength;
        Block block = makeBlock({});
        block.update[0] = 1.0F / static_cast<float>(points - point);
        dispatch(GpuSimulation3D::Program::Sample, {{"particles3d_params", writeBlock(block)}, {"particles3d_particles", bound(particles[current])}, {"particles3d_state", bound(state)}, {"particles3d_trails", bound(trails[current])}}, kLiveGroups);
    }
}

// A burst spawns after the particles that live as the emission of a step does, without moving them.
void GpuEmitter3D::burst(const Request& request, const Moment& moment) {
    if (request.count == 0) {
        return;
    }

    runPending();
    followSettings();
    Block block = makeBlock(moment);
    setRequest(block, 0, request, moment, layout.capacity);
    dispatch(GpuSimulation3D::Program::BurstPlan, {{"particles3d_params", writeBlock(block)}, {"particles3d_state", bound(state)}, {"particles3d_arguments", bound(arguments)}}, 1);
    spawnPlanned(block, nullptr);
    noteBirths(request.count, math::Box3D{request.from, request.from}.merged(request.to), request.inherited.getLength(), moment);
    readBack(block);
}

// The births of a sub-emitter read the records of its parent, as many as its room takes, and fire the records of its own sub-emitters of births.
void GpuEmitter3D::spawnFrom(const GpuEmitter3D& parent, std::size_t subEmitter, const Moment& moment) {
    runPending();
    followSettings();
    Block block = makeBlock(moment);
    block.births = {static_cast<std::int32_t>(kTriggerCounts + subEmitter * 2), static_cast<std::int32_t>(parent.getRecordsWord(subEmitter)), static_cast<std::int32_t>(layout.capacity), 0};
    dispatch(GpuSimulation3D::Program::BirthsPlan, {{"particles3d_params", writeBlock(block)}, {"particles3d_state", bound(state)}, {"particles3d_arguments", bound(arguments)}, {"particles3d_parent", bound(parent.state)}}, 1);
    spawnPlanned(block, &parent);

    EmitterPlace3D parentPlace = moment.place;
    parentPlace.local = parent.config.localSpace;
    noteBirths(layout.capacity, parent.getPlaces(parentPlace), parent.getFastest() * std::fabs(parent.config.subEmitters[subEmitter].inheritVelocity), moment);
    readBack(block);
}

// The count and the lights arrive in a later frame, and a read that a clear passed over arrives into nothing. The lights stand where they were from the origin of the moment that asked for them.
void GpuEmitter3D::readBack(const Block& block) {
    if (reading) {
        return;
    }

    std::size_t words = 1;
    if (layout.lights > 0) {
        words = layout.reports + layout.lights * kReportWords;
        dispatch(GpuSimulation3D::Program::Lights, {{"particles3d_params", writeBlock(block)}, {"particles3d_particles", bound(particles[current])}, {"particles3d_state", bound(state)}, {"particles3d_inputs", programs.readWords(inputs)}}, getGroups(layout.lights, GpuSimulation3D::kLightWorkgroupSize));
    }

    reading = true;
    const std::uint64_t asked = generation;
    const std::uint64_t born = births.getBirths();
    const math::DVec3 origin = shifted;
    const std::size_t size = words * sizeof(std::uint32_t);
    // clang-format off
    programs.getDevice().readBuffer(state, 0, size, [this, asked, born, origin](core::Result<std::vector<std::uint8_t>> bytes) {
        if (asked != generation) {
            return;
        }

        reading = false;
        if (programs.getDevice().getGpu().isLost()) {
            return;
        }

        if (!bytes.isOk()) {
            throw std::runtime_error(std::format("The GPU could not count the particles of an emitter: {}", bytes.getFailure().message));
        }

        takeReport(bytes.getValue(), born, origin);
    }, reads.getLifetime());
    // clang-format on
}

void GpuEmitter3D::takeReport(std::span<const std::uint8_t> bytes, std::uint64_t born, const math::DVec3& origin) {
    std::uint32_t live = 0;
    std::memcpy(&live, bytes.data(), sizeof(live));
    count = live;
    births.settle(born, live);
    if (layout.lights == 0) {
        return;
    }

    shining.clear();
    const math::DVec3 moved = shifted - origin;
    for (std::size_t light = 0; light < std::min<std::size_t>(layout.lights, live); ++light) {
        std::array<float, kReportWords> report{};
        std::memcpy(report.data(), bytes.data() + (layout.reports + light * kReportWords) * sizeof(std::uint32_t), sizeof(report));
        shining.push_back({.position = moved.rebase(math::Vec3{report[0], report[1], report[2]}), .color = {report[3], report[4], report[5], report[6]}});
    }

    ++revision;
}

void GpuEmitter3D::sort(const Resource& block, std::size_t drawn, int groups) {
    using Program = GpuSimulation3D::Program;
    if (!keys.isValid()) {
        const graphics::Buffer::Options options{.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles3d-order", .announcesLoss = false};
        keys = programs.getDevice().createBuffer(layout.capacity * sizeof(float), options);
        order = programs.getDevice().createBuffer(layout.capacity * sizeof(std::uint32_t), options);
    }

    const Resource live = bound(particles[current]);
    const Resource stateBound = bound(state);
    dispatch(Program::Keys, {{"particles3d_params", block}, {"particles3d_particles", live}, {"particles3d_state", stateBound}, {"particles3d_keys", bound(keys)}, {"particles3d_order", bound(order)}}, groups);

    // A small emitter sorts in one dispatch, since a scene may hold many of them.
    const auto method = drawn <= graphics::GpuAlgorithms::kSortBlock ? graphics::GpuAlgorithms::SortMethod::Bitonic : graphics::GpuAlgorithms::SortMethod::Radix;
    programs.getComposer().getAlgorithms().sort(keys, {.values = order, .count = drawn, .method = method, .type = graphics::GpuAlgorithms::Type::Float, .descending = true});
    dispatch(Program::Gather, {{"particles3d_params", block}, {"particles3d_from", live}, {"particles3d_state", stateBound}, {"particles3d_order", bound(order)}, {"particles3d_to", bound(particles[1 - current])}}, groups);
}

std::optional<graphics3d::WrittenCopies3D> GpuEmitter3D::writeCopies(const EmitterPlace3D& place, const std::optional<math::Vec3>& viewer) {
    if (births.isEmpty()) {
        movingCopies = false;
        sinceDrawn = 0.0F;
        drawnPlace.reset();
        return std::nullopt;
    }

    runPending();
    const EmitterPlace3D before = drawnPlace.value_or(place);
    const std::size_t drawn = births.getCount(layout.capacity);
    const int groups = getGroups(drawn);
    Block block = makeBlock({.place = place});
    block.beforePlace = pack(before.position, before.scale);
    block.beforeTurn = pack(before.getRotation());
    block.viewer = pack(place.fromWorld(viewer.value_or(math::Vec3{})), sinceDrawn);
    block.spawnWords[2] = static_cast<std::int32_t>(drawn);
    const Resource uniforms = writeBlock(block);
    if (viewer) {
        sort(uniforms, drawn, groups);
    }

    dispatch(GpuSimulation3D::Program::Copies, {{"particles3d_params", uniforms}, {"particles3d_particles", bound(particles[viewer ? 1 - current : current])}, {"particles3d_state", bound(state)}, {"particles3d_inputs", programs.readWords(inputs)}, {"haylen_copies", bound(copies)}}, groups);
    movingCopies = sinceDrawn > 0.0F || before.position != place.position || before.getRotation() != place.getRotation();
    sinceDrawn = 0.0F;
    drawnPlace = place;
    return graphics3d::WrittenCopies3D{.records = copies, .count = drawn, .bounds = getBounds(place)};
}

std::optional<GpuEmitter3D::WrittenTrails> GpuEmitter3D::writeTrails(const EmitterPlace3D& place, const graphics::Buffer& vertices) {
    if (births.isEmpty() || !sampled) {
        return std::nullopt;
    }

    runPending();
    const std::size_t drawn = births.getCount(layout.capacity);
    Block block = makeBlock({.place = place});
    block.spawnWords[2] = static_cast<std::int32_t>(drawn);
    dispatch(GpuSimulation3D::Program::Ribbons, {{"particles3d_params", writeBlock(block)}, {"particles3d_particles", bound(particles[current])}, {"particles3d_state", bound(state)}, {"particles3d_inputs", programs.readWords(inputs)}, {"particles3d_trails", bound(trails[current])}, {"particles3d_vertices", bound(vertices)}}, getGroups(drawn * (layout.trailLength + 1)));
    const float extent = std::max(config.trail.widthStart, config.trail.widthEnd) * 0.5F * place.scale;
    return WrittenTrails{.count = drawn, .bounds = getPlaces(place).expanded(extent)};
}

} // namespace haylen::particles3d
