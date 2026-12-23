#include "2d/particles/GpuEmitter2D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <numeric>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/DistanceField2D.hpp"
#include "haylen/2d/graphics/LightBuffer2D.hpp"
#include "haylen/2d/graphics/MeshBuffer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBuffer2D.hpp"
#include "haylen/2d/particles/ImageShape.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "math/NoiseHelper.hpp"

namespace haylen::particles2d {

GpuEmitter2D::GpuEmitter2D(GpuSimulation2D& simulation, const EmitterConfig& config, const Derived& derived) : gpu(simulation) {
    configure(config, derived);
    gpu.getDevice().follow({.refill = [this] { refill(); }}, reads.getLifetime());
}

GpuEmitter2D::~GpuEmitter2D() = default;

// The state holds its header, the sums of the workgroups of the scan for the particles and for each sub-emitter, the records of every sub-emitter one after the other and the two regions of the trails.
GpuEmitter2D::Layout GpuEmitter2D::plan(const EmitterConfig& config) {
    Layout planned;
    planned.capacity = config.maxParticles;
    planned.trailLength = config.trail.length;
    planned.lights = config.particleLights ? config.particleLights->max : 0;
    std::size_t recordCount = 0;
    for (const EmitterConfig::SubEmitter& sub : config.subEmitters) {
        planned.subCapacities.push_back(sub.config->maxParticles);
        recordCount += sub.config->maxParticles;
    }

    const std::size_t subs = planned.subCapacities.size();
    planned.groups = (planned.capacity + GpuSimulation2D::kWorkgroupSize - 1) / GpuSimulation2D::kWorkgroupSize;
    planned.blocks = kTriggerCounts + subs * 2;
    planned.records = planned.blocks + (subs + 1) * planned.groups;
    planned.trails = planned.records + recordCount * kRecordWords;
    planned.words = planned.trails + 2 * planned.capacity * planned.trailLength * 2;
    return planned;
}

void GpuEmitter2D::configure(const EmitterConfig& config, const Derived& derived) {
    const Layout planned = plan(config);
    prepareModules(config);
    if (planned != layout) {
        build(planned);
    }

    // clang-format off
    hasBirthSubs = std::ranges::any_of(config.subEmitters, [](const EmitterConfig::SubEmitter& sub) {
        return sub.trigger == EmitterConfig::SubEmitter::Trigger::Birth || sub.trigger == EmitterConfig::SubEmitter::Trigger::Collision;
    });
    // clang-format on
    usesWorld = config.collision.type == EmitterConfig::Collision::Type::World;
    usesField = config.collision.type == EmitterConfig::Collision::Type::Field;
    if (config.particleLights) {
        lightTemplate = lighting2d::Light{.radius = config.particleLights->radius, .intensity = config.particleLights->intensity};
    }

    writeInputs(config, derived);
}

// A buffer larger than the device binds stops the configuration before any buffer exists, with the room that the emitter asked for.
void GpuEmitter2D::build(const Layout& planned) {
    graphics::Device& device = gpu.getDevice();
    const std::size_t largest = device.getGpu().getCapabilities().maxStorageBufferSize;
    const std::size_t vertices = planned.capacity * (planned.trailLength + 1) * kTrailVertices * graphics2d::MeshBuffer2D::kVertexSize;
    const std::size_t needed = std::max({planned.capacity * kParticleBytes, planned.words * sizeof(std::uint32_t), vertices});
    if (needed > largest) {
        throw std::invalid_argument(std::format("A particle emitter that simulates on the GPU needs a buffer of {} bytes for {} particles, and this device binds at most {} bytes. Give the emitter fewer particles or a shorter trail.", needed, planned.capacity, largest));
    }

    std::vector<std::uint32_t> header(planned.words, 0U);
    header[kTrails] = static_cast<std::uint32_t>(planned.trails);
    header[kBlocks] = static_cast<std::uint32_t>(planned.blocks);
    header[kGroups] = static_cast<std::uint32_t>(planned.groups);
    header[kRecords] = static_cast<std::uint32_t>(planned.records);
    header[kSubCount] = static_cast<std::uint32_t>(planned.subCapacities.size());

    using Update = gpu::Device::BufferUpdate;
    for (graphics::Buffer& buffer : particles) {
        buffer = device.createBuffer(planned.capacity * kParticleBytes, {.usage = {.storage = true}, .update = Update::Dynamic, .label = "haylen-particles2d-particles", .announcesLoss = false});
    }

    state = device.createBuffer(std::as_bytes(std::span(header)), {.usage = {.storage = true, .copySource = true}, .update = Update::Dynamic, .label = "haylen-particles2d-state", .announcesLoss = false});
    arguments = device.createBuffer(kArgumentWords * sizeof(std::uint32_t), {.usage = {.storage = true, .indirect = true}, .update = Update::Dynamic, .label = "haylen-particles2d-arguments", .announcesLoss = false});
    instances = device.createBuffer(planned.capacity * graphics2d::SpriteBuffer2D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = Update::Dynamic, .label = "haylen-particles2d-sprites", .announcesLoss = false});
    lights = planned.lights > 0 ? device.createBuffer(planned.lights * graphics2d::LightBuffer2D::kRecordSize, {.usage = {.vertex = true, .storage = true}, .update = Update::Dynamic, .label = "haylen-particles2d-lights", .announcesLoss = false}) : graphics::Buffer{};
    trailVertices = planned.trailLength > 0 ? device.createBuffer(vertices, {.usage = {.vertex = true, .storage = true}, .update = Update::Dynamic, .label = "haylen-particles2d-trails", .announcesLoss = false}) : graphics::Buffer{};
    trailIndices = {};
    if (planned.trailLength > 0) {
        const std::vector<std::uint32_t> indices = makeTrailIndices(planned.capacity, planned.trailLength);
        trailIndices = device.createBuffer(std::as_bytes(std::span(indices)), {.usage = {.index = true}, .label = "haylen-particles2d-trail-indices"});
    }

    collisionWords.assign(kWorldHeader, 0U);
    collision = device.createBuffer(std::as_bytes(std::span(collisionWords)), {.usage = {.storage = true}, .update = Update::Dynamic, .label = "haylen-particles2d-world", .announcesLoss = false});

    layout = planned;
    current = 0;
    trailRegion = 0;
    trailSlot = 0;
    pendingClear.reset();
    simulated = false;
    count = 0;
    lastSpawn = 0;
    readChange = changes;
    ++generation;
    reading = false;
}

// The particles lived on the lost device alone, so the emitter goes on without any, as after a clear, with the settings it has.
void GpuEmitter2D::refill() {
    const Layout kept = layout;
    build(kept);
    gpu.getDevice().writeBuffer(inputs, 0, std::as_bytes(std::span(inputWords)));
}

// Every segment between two points of a ribbon joins the four vertices across each point with three quads, the fade, the core and the other fade.
std::vector<std::uint32_t> GpuEmitter2D::makeTrailIndices(std::size_t capacity, std::size_t length) {
    std::vector<std::uint32_t> indices;
    indices.reserve(capacity * length * kTrailSegmentIndices);
    for (std::size_t particle = 0; particle < capacity; ++particle) {
        for (std::size_t segment = 0; segment < length; ++segment) {
            const auto first = static_cast<std::uint32_t>((particle * (length + 1) + segment) * kTrailVertices);
            const std::uint32_t next = first + static_cast<std::uint32_t>(kTrailVertices);
            for (std::uint32_t lane = 0; lane < 3; ++lane) {
                indices.insert(indices.end(), {first + lane, first + lane + 1, next + lane, first + lane + 1, next + lane + 1, next + lane});
            }
        }
    }

    return indices;
}

// A module of a plugin moves the particles of a GPU emitter through the compute program that it gives, which the simulation keeps for every emitter that names the module.
void GpuEmitter2D::prepareModules(const EmitterConfig& config) {
    std::vector<graphics::ComputeProgram> made;
    for (const EmitterConfig::Module& module : config.modules) {
        const std::span<const std::byte> kernel = module.client.getKernel();
        if (kernel.empty()) {
            throw std::invalid_argument(std::format("The particle module \"{}\" of the plugin \"{}\" gives no compute program, so an emitter that simulates on the GPU cannot run it. Give the module a compute program, or simulate the emitter on the CPU.", module.name, pluginOf(module.name)));
        }

        made.push_back(gpu.getModuleProgram(module.name, kernel, module.client.getKernelProgram()));
    }

    modules = std::move(made);
}

std::string_view GpuEmitter2D::pluginOf(std::string_view module) noexcept {
    const std::size_t dot = module.rfind('.');
    return dot == std::string_view::npos ? module : module.substr(0, dot);
}

void GpuEmitter2D::setFloat(std::vector<std::uint32_t>& words, std::size_t index, float value) noexcept {
    words[index] = std::bit_cast<std::uint32_t>(value);
}

void GpuEmitter2D::setRange(std::vector<std::uint32_t>& words, std::size_t index, math::FloatRange range) noexcept {
    setFloat(words, index, range.min);
    setFloat(words, index + 1, range.max);
}

void GpuEmitter2D::setPair(std::vector<std::uint32_t>& words, std::size_t index, math::Vec2 value) noexcept {
    setFloat(words, index, value.x);
    setFloat(words, index + 1, value.y);
}

std::uint32_t GpuEmitter2D::append(std::vector<std::uint32_t>& words, std::span<const float> values) {
    const auto first = static_cast<std::uint32_t>(words.size());
    for (const float value : values) {
        words.push_back(std::bit_cast<std::uint32_t>(value));
    }

    return first;
}

// The kernels read a curve between 64 samples from the start to the end of the life.
std::uint32_t GpuEmitter2D::appendCurve(std::vector<std::uint32_t>& words, const math::EasingCurve& curve) {
    std::array<float, kCurveSamples> samples{};
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = curve.apply(static_cast<float>(index) / static_cast<float>(kCurveSamples - 1));
    }

    return append(words, samples);
}

std::uint32_t GpuEmitter2D::appendColors(std::vector<std::uint32_t>& words, std::span<const math::Color> colors) {
    const auto first = static_cast<std::uint32_t>(words.size());
    for (const math::Color& color : colors) {
        const std::array<float, 4> channels{color.r, color.g, color.b, color.a};
        static_cast<void>(append(words, channels));
    }

    return first;
}

void GpuEmitter2D::writeInputs(const EmitterConfig& config, const Derived& derived) {
    inputWords = makeInputs(config, derived, layout);
    const std::span<const std::byte> bytes = std::as_bytes(std::span(inputWords));
    if (inputs.isValid() && inputs.getSize() >= bytes.size()) {
        gpu.getDevice().writeBuffer(inputs, 0, bytes);
        return;
    }

    inputs = gpu.getDevice().createBuffer(bytes, {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles2d-settings", .announcesLoss = false});
}

// The settings lie where `particles2d_settings` names them, and the lists that a configuration sizes follow them, each named by its count and its first word.
std::vector<std::uint32_t> GpuEmitter2D::makeInputs(const EmitterConfig& config, const Derived& derived, const Layout& planned) {
    using Collision = EmitterConfig::Collision;
    std::vector<std::uint32_t> words(kFixedInputs, 0U);
    const bool fromImage = config.colorFromImage && config.shape == EmitterConfig::Shape::Image;
    std::uint32_t flags = 0;
    flags |= config.localSpace ? 1U : 0U;
    flags |= config.alignToVelocity ? 2U : 0U;
    flags |= config.speedCurve ? 4U : 0U;
    flags |= config.spinCurve ? 8U : 0U;
    flags |= config.sizeCurve.isLinear() ? 16U : 0U;
    flags |= config.colorBlend == EmitterConfig::ColorBlend::Steps ? 32U : 0U;
    flags |= config.bounds ? 64U : 0U;
    flags |= config.boundsMode == EmitterConfig::BoundsMode::Wrap ? 128U : 0U;
    flags |= fromImage ? 256U : 0U;
    flags |= config.endSizeScale ? 512U : 0U;
    flags |= config.particleOrder == EmitterConfig::ParticleOrder::NewestFirst ? 1024U : 0U;
    words[0] = flags;
    words[1] = static_cast<std::uint32_t>(config.shape);
    words[2] = static_cast<std::uint32_t>(config.directionMode);
    words[3] = static_cast<std::uint32_t>(config.collision.type);
    words[4] = static_cast<std::uint32_t>(config.collision.result);
    words[5] = static_cast<std::uint32_t>(config.frameMode);
    words[6] = static_cast<std::uint32_t>(config.tintMode);

    setFloat(words, 8, config.direction);
    setFloat(words, 9, config.spread);
    setRange(words, 10, config.lifetime);
    setRange(words, 12, config.speed);
    setRange(words, 14, config.startSize);
    setRange(words, 16, config.endSize);
    setRange(words, 18, config.endSizeScale.value_or(math::FloatRange{}));
    setRange(words, 20, config.aspect);
    setRange(words, 22, config.rotation);
    setRange(words, 24, config.spin);
    setRange(words, 26, config.radialAcceleration);
    setRange(words, 28, config.tangentialAcceleration);
    setPair(words, 30, config.gravity);
    setFloat(words, 32, config.damping);
    setFloat(words, 33, config.turbulence.strength);
    setFloat(words, 34, config.turbulence.frequency);
    setFloat(words, 35, config.turbulence.speed);

    const Collision& collision = config.collision;
    setFloat(words, 36, collision.y);
    setPair(words, 37, {collision.area.x, collision.area.y});
    setPair(words, 39, {collision.area.width, collision.area.height});
    setFloat(words, 41, collision.bounce);
    setFloat(words, 42, collision.friction);
    setFloat(words, 43, collision.lifeLoss);
    setFloat(words, 44, collision.sizeScale);
    const math::Rect2D bounds = config.bounds.value_or(math::Rect2D{});
    setPair(words, 45, {bounds.x, bounds.y});
    setPair(words, 47, {bounds.width, bounds.height});
    setFloat(words, 49, config.stretch);
    setFloat(words, 50, config.rotationStep);
    setFloat(words, 52, config.pixelSnap);
    setFloat(words, 53, config.frameRate);
    setPair(words, 54, config.shapeSize);
    setFloat(words, 56, config.shapeAngle);
    setRange(words, 57, config.shapeArc);
    setFloat(words, 59, config.shapeThickness);

    words[62] = static_cast<std::uint32_t>(config.colors.size());
    words[63] = appendColors(words, config.colors);
    words[64] = config.colorTimes.empty() ? 0U : append(words, config.colorTimes);

    // Each frame keeps the words of its source and of its flips and tilt as the sprite program reads them, and an emitter without frames keeps one for the whole texture.
    words[65] = static_cast<std::uint32_t>(derived.frames.size());
    words[66] = static_cast<std::uint32_t>(words.size());
    const std::size_t entries = std::max<std::size_t>(derived.frames.size(), 1);
    for (std::size_t frame = 0; frame < entries; ++frame) {
        const math::Rect2D source = derived.frames.empty() ? math::Rect2D{} : derived.frames[frame];
        const std::array<std::byte, graphics2d::SpriteBuffer2D::kRecordSize> record = graphics2d::SpriteBuffer2D::pack(config.texture, {.source = source, .tilt = config.tilt});
        std::array<std::uint32_t, graphics2d::SpriteBuffer2D::kRecordSize / sizeof(std::uint32_t)> recordWords{};
        std::memcpy(recordWords.data(), record.data(), record.size());
        words.insert(words.end(), {recordWords[4], recordWords[5], recordWords[9]});
    }

    words[67] = static_cast<std::uint32_t>(config.tints.size());
    words[68] = static_cast<std::uint32_t>(words.size());
    for (const math::Color& tint : config.tints) {
        words.push_back(tint.toRgba8());
    }

    words[69] = static_cast<std::uint32_t>(config.attractors.size());
    words[70] = static_cast<std::uint32_t>(words.size());
    for (const EmitterConfig::Attractor& attractor : config.attractors) {
        const std::array<float, 5> values{attractor.position.x, attractor.position.y, attractor.strength, attractor.radius, attractor.killRadius};
        static_cast<void>(append(words, values));
        words.push_back(attractor.space == EmitterConfig::Attractor::Space::World ? 1U : 0U);
    }

    words[71] = static_cast<std::uint32_t>(derived.shapeWeights.size());
    words[72] = append(words, derived.shapeWeights);
    words[73] = static_cast<std::uint32_t>(config.shapePoints.size());
    words[74] = static_cast<std::uint32_t>(words.size());
    for (const math::Vec2 point : config.shapePoints) {
        words.insert(words.end(), {std::bit_cast<std::uint32_t>(point.x), std::bit_cast<std::uint32_t>(point.y)});
    }

    if (config.shape == EmitterConfig::Shape::Image) {
        const ImageShape& image = *config.shapeImage;
        words[75] = static_cast<std::uint32_t>(image.getPoints().size());
        words[76] = static_cast<std::uint32_t>(words.size());
        for (const math::Vec2 point : image.getPoints()) {
            words.insert(words.end(), {std::bit_cast<std::uint32_t>(point.x), std::bit_cast<std::uint32_t>(point.y)});
        }

        for (const math::Color& color : image.getColors()) {
            words.push_back(color.toRgba8());
        }

        setPair(words, 77, image.getSize());
    }

    // The permutation of the noise of the seed packs four bytes to a word.
    const std::array<std::uint8_t, 512> permutation = math::NoiseHelper::makePermutation(derived.seed);
    words[79] = static_cast<std::uint32_t>(words.size());
    for (std::size_t index = 0; index < permutation.size(); index += 4) {
        const std::uint32_t first = permutation[index];
        const std::uint32_t second = permutation[index + 1];
        const std::uint32_t third = permutation[index + 2];
        const std::uint32_t fourth = permutation[index + 3];
        words.push_back(first | (second << 8U) | (third << 16U) | (fourth << 24U));
    }

    words[80] = config.sizeCurve.isLinear() ? 0U : appendCurve(words, config.sizeCurve);
    words[81] = config.speedCurve ? appendCurve(words, *config.speedCurve) : 0U;
    words[82] = config.spinCurve ? appendCurve(words, *config.spinCurve) : 0U;

    // Each sub-emitter keeps its trigger, its count, its rate, its probability, what it inherits, its room and where its records start among the records of every sub-emitter.
    words[83] = static_cast<std::uint32_t>(config.subEmitters.size());
    words[84] = static_cast<std::uint32_t>(words.size());
    std::size_t firstRecord = 0;
    for (std::size_t index = 0; index < config.subEmitters.size(); ++index) {
        const EmitterConfig::SubEmitter& sub = config.subEmitters[index];
        const std::size_t room = planned.subCapacities[index];
        words.insert(words.end(), {static_cast<std::uint32_t>(sub.trigger), static_cast<std::uint32_t>(std::min<std::size_t>(sub.count.min, room)), static_cast<std::uint32_t>(std::min<std::size_t>(sub.count.max, room))});
        const std::array<float, 3> values{sub.rate, sub.probability, sub.inheritVelocity};
        static_cast<void>(append(words, values));
        words.insert(words.end(), {sub.inheritColor ? 1U : 0U, static_cast<std::uint32_t>(room), static_cast<std::uint32_t>(firstRecord), 0U, 0U, 0U});
        firstRecord += room;
    }

    const EmitterConfig::ParticleTrail& trail = config.trail;
    words[85] = static_cast<std::uint32_t>(trail.length);
    setFloat(words, 87, trail.widthStart);
    setFloat(words, 88, trail.widthEnd);
    words[89] = static_cast<std::uint32_t>(trail.colors.size());
    words[90] = appendColors(words, trail.colors);

    if (config.particleLights) {
        words[91] = static_cast<std::uint32_t>(config.particleLights->max);
        setFloat(words, 92, config.particleLights->radius);
        setFloat(words, 93, config.particleLights->intensity);
        const std::array<std::byte, graphics2d::LightBuffer2D::kRecordSize> record = graphics2d::LightBuffer2D::pack({.radius = config.particleLights->radius, .intensity = config.particleLights->intensity});
        std::memcpy(words.data() + kLightRecord, record.data(), record.size());
    }

    words[94] = static_cast<std::uint32_t>(config.maxParticles);
    setFloat(words, 96, derived.flatten);
    return words;
}

void GpuEmitter2D::setCollisionWorld(const physics2d::World2D* world, std::uint32_t mask) noexcept {
    collisionWorld = world;
    collisionMask = mask;
}

void GpuEmitter2D::setCollisionField(const graphics2d::DistanceField2D* field) noexcept {
    collisionField = field;
}

// The shapes of the world whose categories the mask holds, without sensors, which rays pass, lie in a grid over their bounds, each listed in every cell its bounds touch, so a ray tests only the shapes of the cells it crosses.
void GpuEmitter2D::writeCollision() {
    if (!usesWorld) {
        return;
    }

    parts.clear();
    if (collisionWorld != nullptr) {
        const math::Rect2D everywhere{-1.0e8F, -1.0e8F, 2.0e8F, 2.0e8F};
        collisionWorld->getSimulation().overlapParts(everywhere, physics2d::Simulation2D::Space::World, parts);
        std::erase_if(parts, [mask = collisionMask](const physics2d::Simulation2D::Part& part) { return part.sensor || (part.filter.category & mask) == 0; });
    }

    collisionWords.assign(kWorldHeader, 0U);
    if (!parts.empty()) {
        math::Rect2D area = parts.front().bounds;
        for (const physics2d::Simulation2D::Part& part : parts) {
            area = area.merged(part.bounds);
        }

        area = {area.x - 1.0F, area.y - 1.0F, area.width + 2.0F, area.height + 2.0F};
        const float side = std::max(area.width, area.height) / kMaxCells;
        const auto columns = static_cast<std::size_t>(std::clamp(std::ceil(area.width / side), 1.0F, kMaxCells));
        const auto rows = static_cast<std::size_t>(std::clamp(std::ceil(area.height / side), 1.0F, kMaxCells));
        const math::Vec2 cell{area.width / static_cast<float>(columns), area.height / static_cast<float>(rows)};

        cellCounts.assign(columns * rows + 1, 0U);
        for (const physics2d::Simulation2D::Part& part : parts) {
            for (std::size_t row = cellOf(part.bounds.y, area.y, cell.y, rows); row <= cellOf(part.bounds.getBottom(), area.y, cell.y, rows); ++row) {
                for (std::size_t column = cellOf(part.bounds.x, area.x, cell.x, columns); column <= cellOf(part.bounds.getRight(), area.x, cell.x, columns); ++column) {
                    ++cellCounts[row * columns + column + 1];
                }
            }
        }

        std::partial_sum(cellCounts.begin(), cellCounts.end(), cellCounts.begin());
        const std::size_t starts = kWorldHeader;
        const std::size_t listed = starts + cellCounts.size();
        const std::size_t first = listed + cellCounts.back();
        collisionWords.resize(first + parts.size() * kPartWords, 0U);
        collisionWords[0] = static_cast<std::uint32_t>(columns);
        collisionWords[1] = static_cast<std::uint32_t>(rows);
        collisionWords[2] = std::bit_cast<std::uint32_t>(area.x);
        collisionWords[3] = std::bit_cast<std::uint32_t>(area.y);
        collisionWords[4] = std::bit_cast<std::uint32_t>(cell.x);
        collisionWords[5] = std::bit_cast<std::uint32_t>(cell.y);
        collisionWords[6] = static_cast<std::uint32_t>(parts.size());
        collisionWords[7] = static_cast<std::uint32_t>(starts);
        collisionWords[8] = static_cast<std::uint32_t>(listed);
        collisionWords[9] = static_cast<std::uint32_t>(first);
        std::copy(cellCounts.begin(), cellCounts.end(), collisionWords.begin() + static_cast<std::ptrdiff_t>(starts));

        // The counts became where each cell starts, and each part takes the next place of every cell it touches.
        for (std::size_t index = 0; index < parts.size(); ++index) {
            const physics2d::Simulation2D::Part& part = parts[index];
            for (std::size_t row = cellOf(part.bounds.y, area.y, cell.y, rows); row <= cellOf(part.bounds.getBottom(), area.y, cell.y, rows); ++row) {
                for (std::size_t column = cellOf(part.bounds.x, area.x, cell.x, columns); column <= cellOf(part.bounds.getRight(), area.x, cell.x, columns); ++column) {
                    collisionWords[listed + cellCounts[row * columns + column]++] = static_cast<std::uint32_t>(index);
                }
            }

            const std::size_t word = first + index * kPartWords;
            collisionWords[word] = static_cast<std::uint32_t>(part.kind);
            collisionWords[word + 1] = static_cast<std::uint32_t>(part.pointCount);
            collisionWords[word + 2] = std::bit_cast<std::uint32_t>(part.radius);
            for (std::size_t point = 0; point < part.points.size(); ++point) {
                collisionWords[word + 4 + point * 2] = std::bit_cast<std::uint32_t>(part.points[point].x);
                collisionWords[word + 5 + point * 2] = std::bit_cast<std::uint32_t>(part.points[point].y);
            }
        }
    }

    const std::span<const std::byte> bytes = std::as_bytes(std::span(collisionWords));
    if (collision.getSize() < bytes.size()) {
        collision = gpu.getDevice().createBuffer(std::max(collision.getSize() * 2, bytes.size()), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-particles2d-world", .announcesLoss = false});
    }

    gpu.getDevice().writeBuffer(collision, 0, bytes);
}

// A field that collides needs its texture on the device, which the field writes when it uploads after a build, and every other emitter binds the white texture in its place.
graphics::ComputeProgram::Resource GpuEmitter2D::getField() const {
    if (!usesField || collisionField == nullptr) {
        return {.texture = gpu.getDevice().getWhiteTexture()};
    }

    if (!collisionField->getTexture().isValid()) {
        throw std::invalid_argument("An emitter that simulates on the GPU collides with the texture of its distance field, which the field writes when it uploads after a build. Upload the field before the emitter updates.");
    }

    return {.texture = collisionField->getTexture()};
}

GpuEmitter2D::Block GpuEmitter2D::makeBlock() const {
    Block block;
    block.update = {0.0F, place.center.x, place.center.y, place.clock};
    block.place = {place.position.x, place.position.y, place.scale, place.rotation};
    block.origin = {place.origin.x, place.origin.y, 0.0F, 0.0F};
    block.counts = {static_cast<std::int32_t>(trailRegion), 0, static_cast<std::int32_t>(trailSlot), static_cast<std::int32_t>(layout.trailLength)};
    if (usesField && collisionField != nullptr) {
        const math::Rect2D& area = collisionField->getArea();
        block.fieldArea = {area.x, area.y, area.width, area.height};
        block.fieldCells = {collisionField->getColumns(), collisionField->getRows(), 0, 0};
    }

    return block;
}

graphics::ComputeProgram::Resource GpuEmitter2D::writeBlock(const Block& block) {
    static_assert(sizeof(Block) == 240);
    return gpu.writeUniforms(std::as_bytes(std::span(&block, 1)));
}

graphics::ComputeProgram::Resource GpuEmitter2D::bound(const graphics::Buffer& buffer) noexcept {
    return {.buffer = buffer};
}

std::size_t GpuEmitter2D::cellOf(float value, float start, float size, std::size_t cells) noexcept {
    return static_cast<std::size_t>(std::clamp((value - start) / size, 0.0F, static_cast<float>(cells - 1)));
}

std::size_t GpuEmitter2D::getRecordsWord(std::size_t subEmitter) const noexcept {
    std::size_t first = 0;
    for (std::size_t index = 0; index < subEmitter; ++index) {
        first += layout.subCapacities[index];
    }

    return layout.records + first * kRecordWords;
}

// Each binding takes its resource by its name, since the compiler leaves out of a program the bindings that it never reads.
void GpuEmitter2D::dispatch(const graphics::ComputeProgram& program, std::initializer_list<Named> named, std::optional<std::size_t> groupsWord) {
    graphics::ComputeProgram::Dispatch made;
    const std::vector<graphics::ComputeProgram::Binding>& bindings = program.getBindings(gpu.getDevice());
    for (std::size_t slot = 0; slot < bindings.size(); ++slot) {
        const auto found = std::find_if(named.begin(), named.end(), [&](const Named& entry) { return entry.name == bindings[slot].name; });
        if (found != named.end()) {
            made.resources[slot] = found->resource;
        }
    }

    if (groupsWord) {
        made.indirect = arguments;
        made.indirectOffset = *groupsWord * sizeof(std::uint32_t);
    }

    gpu.getComposer().dispatch(program, made);
    simulated = true;
}

void GpuEmitter2D::dispatch(GpuSimulation2D::Program program, std::initializer_list<Named> named, std::optional<std::size_t> groupsWord) {
    dispatch(gpu.getProgram(program), named, groupsWord);
}

// A clear runs in the order of the dispatches, so the steps and draws before it still see the particles it ends, and buffers that no dispatch used yet are empty as they are.
void GpuEmitter2D::clear(bool restart) noexcept {
    if (simulated) {
        pendingClear = pendingClear.value_or(false) || restart;
    }

    count = 0;
    lastSpawn = 0;
    readChange = changes;
    ++generation;
    reading = false;
}

void GpuEmitter2D::runClear() {
    if (!pendingClear) {
        return;
    }

    Block block;
    block.births[3] = *pendingClear ? 1 : 0;
    pendingClear.reset();
    dispatch(GpuSimulation2D::Program::Clear, {{"particles2d_params", writeBlock(block)}, {"particles2d_state", bound(state)}}, std::nullopt);
}

// A step runs as the step on the CPU does: the plan, the motion, the modules, the marks of the particles that live with the records they fire, the scan of the marks, the compaction into the other buffer of particles with their trails, the births of the requests and the samples of the trails.
void GpuEmitter2D::step(float deltaSeconds, const std::array<Request, 2>& requests, float cycle, std::uint32_t seed, bool sample) {
    using Program = GpuSimulation2D::Program;
    runClear();
    writeCollision();

    Block block = makeBlock();
    block.update[0] = deltaSeconds;
    block.counts[1] = static_cast<std::int32_t>(seed);
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const Request& request = requests[index];
        block.spawnFrom[index] = {request.from.x, request.from.y, request.to.x, request.to.y};
        block.spawnMotion[index] = {request.inherited.x, request.inherited.y, request.span, request.rest};
        block.spawnTint[index] = {1.0F, 1.0F, 1.0F, 1.0F};
        block.spawnCounts[index] = static_cast<std::int32_t>(std::min(request.count, layout.capacity));
        block.spawnCycle[index] = cycle;
    }

    const graphics::ComputeProgram::Resource before = writeBlock(block);
    const graphics::ComputeProgram::Resource field = getField();
    const graphics::ComputeProgram::Resource stateBound = bound(state);
    const graphics::ComputeProgram::Resource inputsBound = bound(inputs);
    dispatch(Program::Plan, {{"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}}, std::nullopt);
    dispatch(Program::Simulate, {{"particles2d_params", before}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_collision", bound(collision)}, {"particles2d_field", field}}, kParticleGroups);

    const std::array<float, 4> moduleStep{deltaSeconds, place.center.x, place.center.y, 0.0F};
    for (const graphics::ComputeProgram& module : modules) {
        const graphics::ComputeProgram::Resource uniforms = gpu.writeUniforms(std::as_bytes(std::span(moduleStep)));
        dispatch(module, {{"particles2d_step", uniforms}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}}, kParticleGroups);
    }

    dispatch(Program::Mark, {{"particles2d_params", before}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}}, kParticleGroups);
    dispatch(Program::Scan, {{"particles2d_params", before}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_inputs", inputsBound}}, std::nullopt);
    dispatch(Program::Compact, {{"particles2d_params", before}, {"particles2d_from", bound(particles[current])}, {"particles2d_to", bound(particles[1 - current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}}, kParticleGroups);
    if (layout.trailLength > 0) {
        dispatch(Program::CompactTrails, {{"particles2d_params", before}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}}, kParticleGroups);
        trailRegion = 1 - trailRegion;
        if (sample) {
            trailSlot = static_cast<std::uint32_t>((trailSlot + 1) % layout.trailLength);
        }
    }

    current = 1 - current;

    // The births and the samples follow the compaction, in the other region of the trails, and the births that fire records count them first and write them in a second pass.
    block.counts[0] = static_cast<std::int32_t>(trailRegion);
    block.counts[2] = static_cast<std::int32_t>(trailSlot);
    const graphics::ComputeProgram::Resource after = writeBlock(block);
    dispatch(Program::Spawn, {{"particles2d_params", after}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_collision", bound(collision)}, {"particles2d_field", field}}, kBirthGroups);
    if (hasBirthSubs) {
        block.births[3] = 1;
        const graphics::ComputeProgram::Resource records = writeBlock(block);
        dispatch(Program::Scan, {{"particles2d_params", records}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_inputs", inputsBound}}, std::nullopt);
        dispatch(Program::Spawn, {{"particles2d_params", records}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_collision", bound(collision)}, {"particles2d_field", field}}, kBirthGroups);
    }

    if (sample && layout.trailLength > 0) {
        dispatch(Program::Sample, {{"particles2d_params", after}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}}, kLiveGroups);
    }

    ++changes;
    if (requests[0].count > 0 || requests[1].count > 0) {
        lastSpawn = changes;
    }

    readCount();
}

// A burst spawns after the particles that live as the emission of a step does, without moving them.
void GpuEmitter2D::burst(const Request& request, float cycle, std::uint32_t seed) {
    using Program = GpuSimulation2D::Program;
    runClear();
    writeCollision();

    Block block = makeBlock();
    block.counts[1] = static_cast<std::int32_t>(seed);
    block.births[2] = static_cast<std::int32_t>(layout.capacity);
    block.spawnFrom[0] = {request.from.x, request.from.y, request.to.x, request.to.y};
    block.spawnMotion[0] = {request.inherited.x, request.inherited.y, request.span, request.rest};
    block.spawnTint[0] = {1.0F, 1.0F, 1.0F, 1.0F};
    block.spawnCounts[0] = static_cast<std::int32_t>(std::min(request.count, layout.capacity));
    block.spawnCycle[0] = cycle;
    const graphics::ComputeProgram::Resource uniforms = writeBlock(block);
    const graphics::ComputeProgram::Resource field = getField();
    const graphics::ComputeProgram::Resource stateBound = bound(state);
    const graphics::ComputeProgram::Resource inputsBound = bound(inputs);
    dispatch(Program::BurstPlan, {{"particles2d_params", uniforms}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}}, std::nullopt);
    dispatch(Program::Spawn, {{"particles2d_params", uniforms}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_collision", bound(collision)}, {"particles2d_field", field}}, kBirthGroups);
    if (hasBirthSubs) {
        block.births[3] = 1;
        const graphics::ComputeProgram::Resource records = writeBlock(block);
        dispatch(Program::Scan, {{"particles2d_params", records}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_inputs", inputsBound}}, std::nullopt);
        dispatch(Program::Spawn, {{"particles2d_params", records}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_collision", bound(collision)}, {"particles2d_field", field}}, kBirthGroups);
    }

    ++changes;
    if (request.count > 0) {
        lastSpawn = changes;
    }

    readCount();
}

// The births of a sub-emitter read the records of its parent, as many as its room takes, and fire the records of its own sub-emitters of births.
void GpuEmitter2D::spawnFrom(const GpuEmitter2D& parent, std::size_t subEmitter, float cycle, std::uint32_t seed) {
    using Program = GpuSimulation2D::Program;
    runClear();

    Block block = makeBlock();
    block.counts[1] = static_cast<std::int32_t>(seed);
    block.births = {static_cast<std::int32_t>(kTriggerCounts + subEmitter * 2), static_cast<std::int32_t>(parent.getRecordsWord(subEmitter)), static_cast<std::int32_t>(layout.capacity), 0};
    block.spawnCycle[0] = cycle;
    const graphics::ComputeProgram::Resource uniforms = writeBlock(block);
    const graphics::ComputeProgram::Resource field = getField();
    const graphics::ComputeProgram::Resource stateBound = bound(state);
    const graphics::ComputeProgram::Resource inputsBound = bound(inputs);
    dispatch(Program::BirthsPlan, {{"particles2d_params", uniforms}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_parent", bound(parent.state)}}, std::nullopt);
    dispatch(Program::Births, {{"particles2d_params", uniforms}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_parent", bound(parent.state)}, {"particles2d_field", field}}, kBirthGroups);
    if (hasBirthSubs) {
        block.births[3] = 1;
        const graphics::ComputeProgram::Resource records = writeBlock(block);
        dispatch(Program::Scan, {{"particles2d_params", records}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_inputs", inputsBound}}, std::nullopt);
        dispatch(Program::Births, {{"particles2d_params", records}, {"particles2d_particles", bound(particles[current])}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_parent", bound(parent.state)}, {"particles2d_field", field}}, kBirthGroups);
    }

    ++changes;
    if (parent.mayHaveParticles()) {
        lastSpawn = changes;
    }

    readCount();
}

// The count arrives in a later frame, and a read that a clear passed over arrives into nothing.
void GpuEmitter2D::readCount() {
    if (reading) {
        return;
    }

    reading = true;
    const std::uint64_t asked = changes;
    const std::uint64_t askedGeneration = generation;
    // clang-format off
    gpu.getDevice().readBuffer(state, 0, sizeof(std::uint32_t), [this, asked, askedGeneration](std::optional<std::vector<std::uint8_t>> bytes, const std::string& error) {
        if (askedGeneration != generation) {
            return;
        }

        reading = false;
        if (gpu.getDevice().getGpu().isLost()) {
            return;
        }

        if (!bytes || bytes->size() < sizeof(std::uint32_t)) {
            throw std::runtime_error(std::format("The GPU could not count the particles of an emitter: {}", error));
        }

        std::uint32_t live = 0;
        std::memcpy(&live, bytes->data(), sizeof(live));
        count = live;
        readChange = asked;
    }, reads.getLifetime());
    // clang-format on
}

// The draws of a frame read the particles as the dispatches before the first draw of the frame left them, at the size of a pixel of that draw.
void GpuEmitter2D::writeDraws(graphics2d::Renderer2D& renderer) {
    using Program = GpuSimulation2D::Program;
    Block block = makeBlock();
    block.origin[2] = renderer.getPixelSize();
    const graphics::ComputeProgram::Resource uniforms = writeBlock(block);
    const graphics::ComputeProgram::Resource stateBound = bound(state);
    const graphics::ComputeProgram::Resource inputsBound = bound(inputs);
    const graphics::ComputeProgram::Resource particlesBound = bound(particles[current]);
    dispatch(Program::Finish, {{"particles2d_params", uniforms}, {"particles2d_state", stateBound}, {"particles2d_arguments", bound(arguments)}, {"particles2d_inputs", inputsBound}}, std::nullopt);
    dispatch(Program::Instances, {{"particles2d_params", uniforms}, {"particles2d_particles", particlesBound}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_instances", bound(instances)}}, kLiveGroups);
    if (layout.lights > 0) {
        dispatch(Program::Lights, {{"particles2d_params", uniforms}, {"particles2d_particles", particlesBound}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_lights", bound(lights)}}, kLightGroups);
    }

    if (layout.trailLength > 0) {
        dispatch(Program::Trails, {{"particles2d_params", uniforms}, {"particles2d_particles", particlesBound}, {"particles2d_state", stateBound}, {"particles2d_inputs", inputsBound}, {"particles2d_vertices", bound(trailVertices)}}, kLiveGroups);
    }
}

void GpuEmitter2D::draw(graphics2d::Renderer2D& renderer, const EmitterConfig& config) {
    runClear();
    if (drawnFrame != gpu.getFrame()) {
        drawnFrame = gpu.getFrame();
        writeDraws(renderer);
    }

    renderer.drawSpriteBuffer(config.texture, {.instances = instances, .arguments = arguments, .offset = kSpriteDraw * sizeof(std::uint32_t), .standingY = place.position.y}, config.order);
    if (layout.trailLength > 0) {
        renderer.drawMeshBuffer(config.trail.texture, {.vertices = trailVertices, .indices = trailIndices, .arguments = arguments, .offset = kTrailDraw * sizeof(std::uint32_t), .standingY = place.position.y}, config.order);
    }

    if (layout.lights > 0 && renderer.isCanvasLit()) {
        renderer.drawLightBuffer({.light = lightTemplate, .lights = lights, .arguments = arguments, .offset = kLightDraw * sizeof(std::uint32_t)});
    }
}

} // namespace haylen::particles2d
