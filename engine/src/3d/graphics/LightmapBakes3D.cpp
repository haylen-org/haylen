#include "3d/graphics/LightmapBakes3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/LightmapFilter3D.hpp"
#include "3d/graphics/TraceMeshes3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"

namespace haylen::graphics3d {

LightmapBakes3D::Programs::Programs(graphics::Device& graphics, const Shaders3D& packages) : shader(packages.get("lightmapbake3d")), sky(graphics, shader, "lightmapbake3d_sky"), trace(graphics, shader, "lightmapbake3d") {}

LightmapBakes3D::Work::Work(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& meshes, std::uint32_t seenLayers) : scene(graphics, frames, workers, packages, meshes, seenLayers) {}

LightmapBakes3D::LightmapBakes3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages) noexcept : device(graphics), composer(frames), jobs(workers), shaders(packages) {}

void LightmapBakes3D::add(std::shared_ptr<RenderWorld3D> world, MeshInstance3D instance, LightmapBake3D options, Callback done, Progress progress, core::Lifetime owner) {
    options.check();
    checkInstance(*world, instance, options);
    for (const std::vector<LightInstance3D>* const lights : {&options.baked, &options.realTime}) {
        if (!std::ranges::all_of(*lights, [&world](LightInstance3D light) { return world->containsLight(light); })) {
            throw std::invalid_argument("A light of the bake of a lightmap stands in no list of its world. Name only lights that the world of the mesh holds.");
        }
    }

    bakes.push_back({.world = std::move(world), .instance = instance, .options = std::move(options), .done = std::move(done), .progress = std::move(progress), .owner = std::move(owner)});
}

void LightmapBakes3D::checkInstance(const RenderWorld3D& world, MeshInstance3D instance, const LightmapBake3D& options) {
    if (!world.contains(instance)) {
        throw std::invalid_argument("A lightmap belongs to an instance of a mesh that its world holds, and this one left the world.");
    }

    const RenderWorld3D::Batch& batch = world.getBatch(instance);
    if (world.getSplats(instance) || batch.written) {
        throw std::invalid_argument("A cloud of splats and the copies that a compute program writes take no lightmap.");
    }

    if (!world.getPalette(instance).empty() || !world.getMorphWeights(instance).empty()) {
        throw std::invalid_argument("A mesh that a skeleton or morph targets bend takes no lightmap, since its light changes with its shape. Light it with a grid of light probes.");
    }

    // clang-format off
    const bool unwrapped = std::ranges::any_of(world.getMesh(instance).getAttributes(), [](const Mesh3D::Attribute& attribute) { return attribute.semantic == MeshData3D::Semantic::Uv1; });
    // clang-format on
    if (!unwrapped) {
        throw std::invalid_argument("A lightmap lies on the second texture coordinates of its mesh, which this mesh lacks. Unwrap the mesh before the world takes it.");
    }

    const std::size_t copies = batch.batched ? batch.copies.transforms.size() : 0;
    if (batch.batched != options.copy.has_value() || (options.copy && *options.copy >= copies)) {
        throw std::invalid_argument(batch.batched ? std::format("Every copy of a batch takes light of its own, so a lightmap names one of the {} copies of its instance.", copies) : "An instance without a batch has no copies, so its lightmap names none.");
    }

    if (!world.getTransform(instance).isInvertible() || (options.copy && !batch.copies.transforms[*options.copy].isInvertible())) {
        throw std::invalid_argument("A mesh that its scale squashes flat takes no lightmap.");
    }
}

void LightmapBakes3D::collect() {
    if (!bakes.empty() && bakes.front().owner.isEnded()) {
        dropWork();
    }

    std::erase_if(bakes, [](const Bake& bake) { return bake.owner.isEnded(); });
}

// The callbacks may ask for another bake or end one, so nothing of the list is held while they run.
void LightmapBakes3D::deliver() {
    if (bakes.empty()) {
        return;
    }

    Bake& running = bakes.front();
    if (!running.ended) {
        const float share = getShare();
        if (running.progress && share > running.told) {
            running.told = share;
            const Progress progress = running.progress;
            progress(share);
        }

        return;
    }

    Bake ended = std::move(running);
    bakes.erase(bakes.begin());
    ended.done(std::move(*ended.ended));
}

LightmapBakes3D::Subject LightmapBakes3D::getSubject() const {
    if (bakes.empty() || bakes.front().ended) {
        return {};
    }

    const Bake& bake = bakes.front();
    const bool held = bake.world->contains(bake.instance);
    return {.world = bake.world, .place = held ? bake.world->getTransform(bake.instance).getTranslation() : math::Vec3{}};
}

core::Failure LightmapBakes3D::explain(std::string_view step, core::Failure failure) {
    failure.message = std::format("{} {}", step, failure.message);
    return failure;
}

void LightmapBakes3D::fail(core::Failure failure) {
    if (bakes.empty() || bakes.front().ended) {
        return;
    }

    bakes.front().ended = std::move(failure);
    dropWork();
}

void LightmapBakes3D::dropWork() noexcept {
    runs.clear();
    traced = false;
    work.reset();
}

void LightmapBakes3D::forget() noexcept {
    dropWork();
    if (!bakes.empty()) {
        bakes.front().told = -1.0F;
    }
}

int LightmapBakes3D::countSamples(const LightmapBake3D& options) noexcept {
    constexpr int kParts = LightmapBake3D::kSampleParts;
    return (options.samples + kParts - 1) / kParts * kParts;
}

std::span<const std::uint32_t> LightmapBakes3D::getPart(const Surface& surface, std::size_t part) noexcept {
    const std::size_t first = std::min(part * kPartTexels, surface.covered.size());
    return std::span(surface.covered).subspan(first, std::min(kPartTexels, surface.covered.size() - first));
}

float LightmapBakes3D::getShare() const noexcept {
    if (!work || !work->surface) {
        return 0.0F;
    }

    const std::size_t texels = work->surface->covered.size();
    const std::size_t before = std::min(work->part * kPartTexels, texels);
    const auto samples = static_cast<double>(countSamples(bakes.front().options));
    const double running = static_cast<double>(work->sample) * static_cast<double>(getPart(*work->surface, work->part).size()) + static_cast<double>(work->cursor);
    return static_cast<float>((static_cast<double>(before) * samples + running) / (static_cast<double>(texels) * samples));
}

void LightmapBakes3D::update(const Frame& frame, TraceMeshes3D& meshes) {
    // The runs of a frame that failed before it followed them are still there, and their paths are planned again.
    if (!runs.empty()) {
        work->cursor = static_cast<std::size_t>(runs.front().run[0]);
        work->sample = runs.front().run[2];
        runs.clear();
    }

    const bool gathered = std::exchange(traced, false);
    if (bakes.empty() || bakes.front().ended) {
        return;
    }

    const Bake& bake = bakes.front();
    if (!programs) {
        programs.emplace(device, shaders);
    }

    // Both programs start to compile at the first call.
    const bool skyReady = programs->sky.isReady(device);
    const bool traceReady = programs->trace.isReady(device);
    if (!work) {
        work = std::make_unique<Work>(device, composer, jobs, shaders, meshes, bake.options.layers);
        pace = {};
    }

    if (gathered) {
        pace.addFrame(frame.gpuTime, frame.interval, static_cast<double>(bake.options.frameTime));
    }

    if (work->sky != frame.sky) {
        work->sky = frame.sky;
        work->skyWritten = false;
    }

    const bool standing = followScene(bake, frame);
    if (!work || !followSurface(bake, meshes, frame) || !standing || !skyReady || !traceReady || frame.skyWaits) {
        return;
    }

    if (work->points && !work->reading) {
        startPart();
    }

    if (work->tracing) {
        plan(bake.options);
        writeRuns();
    }
}

bool LightmapBakes3D::followScene(const Bake& bake, const Frame& frame) {
    Work& run = *work;
    if (!run.placed) {
        try {
            checkInstance(*bake.world, bake.instance, bake.options);
        } catch (const std::invalid_argument& error) {
            fail(core::Failure::from(error));
            return false;
        }

        takeLights(bake, frame.lights, run);
    }

    const std::array<std::span<const lighting3d::Light3D>, 1> lights{std::span<const lighting3d::Light3D>(run.lights)};
    run.scene.update(*bake.world, lights, false, false, frame.number);
    const TraceScene3D::State state = run.scene.getState();
    if (state == TraceScene3D::State::Unsupported) {
        fail(core::Failure{.code = "unsupported", .message = run.scene.getReason()});
        return false;
    }

    if (state == TraceScene3D::State::Empty) {
        fail(core::Failure{.message = "The light of a lightmap needs surfaces to meet, but no still surface of this world shares a layer with the bake."});
        return false;
    }

    if (!run.placed && run.scene.isPlaced()) {
        const RenderWorld3D& world = *bake.world;
        const RenderWorld3D::Batch& batch = world.getBatch(bake.instance);
        run.place = bake.options.copy ? world.getTransform(bake.instance) * batch.copies.transforms[*bake.options.copy] : world.getTransform(bake.instance);
        const RenderWorld3D::Instances instances = world.getInstances();
        run.flags = instances.receivesShadows[instances.placesOfSlots[bake.instance.slot]] != 0 ? kReceivesShadows : 0U;
        run.layers = world.getLayers(bake.instance);
        run.placed = true;
    }

    return state == TraceScene3D::State::Ready;
}

// The lights that shine on nothing leave, so the count of those that the texels take holds for the records of the scene, which leave them out too. A light that lights from every side counts whole unless `realTime` names it, and a name in `baked` changes nothing.
void LightmapBakes3D::takeLights(const Bake& bake, std::span<const lighting3d::Light3D> lights, Work& run) {
    using Type = lighting3d::Light3D::Type;
    run.lights.clear();
    std::vector<lighting3d::Light3D> others;
    for (std::size_t place = 0; place < lights.size(); ++place) {
        const lighting3d::Light3D& light = lights[place];
        const LightInstance3D handle = bake.world->getLightAt(place);
        if (!light.visible || !(light.intensity > 0.0F) || std::ranges::find(bake.options.realTime, handle) != bake.options.realTime.end()) {
            continue;
        }

        const bool everySide = light.type == Type::Ambient || light.type == Type::Hemisphere;
        const bool taken = !everySide && std::ranges::find(bake.options.baked, handle) != bake.options.baked.end();
        (taken ? run.lights : others).push_back(light);
    }

    run.bakedLights = run.lights.size();
    run.lights.insert(run.lights.end(), others.begin(), others.end());
}

bool LightmapBakes3D::followSurface(const Bake& bake, TraceMeshes3D& meshes, const Frame& frame) {
    Work& run = *work;
    if (run.meshed || !run.placed) {
        return run.surface != nullptr;
    }

    if (!bake.world->contains(bake.instance)) {
        fail(core::Failure{.message = "The instance of a lightmap left its world before the bake read its mesh."});
        return false;
    }

    const TraceMeshes3D::Found found = meshes.find(bake.world->getMesh(bake.instance), frame.number);
    if (found.waits) {
        return false;
    }

    if (!found.mesh) {
        fail(core::Failure{.message = "The mesh of a lightmap could not be read back from the GPU, so its light cannot be gathered."});
        return false;
    }

    run.meshed = true;
    // clang-format off
    jobs.run([mesh = found.mesh, place = run.place, width = bake.options.width, height = bake.options.height] { return makeSurface(*mesh, place, width, height); }, [this](core::Result<Placed> result) {
        if (result.isOk()) {
            takeSurface(std::move(result).getValue());
        } else {
            fail(explain("The texels of a lightmap could not be placed on its mesh.", std::move(result).getFailure()));
        }
    }, {.owner = run.owner.getLifetime()});
    // clang-format on
    return false;
}

LightmapBakes3D::Placed LightmapBakes3D::makeSurface(const TraceMesh3D& mesh, const math::Mat4& place, int width, int height) {
    auto surface = std::make_shared<Surface>();
    const std::size_t count = mesh.points.size();
    MeshData3D& data = surface->data;
    data.positions.reserve(count);
    data.normals.reserve(count);
    data.uv1.reserve(count);
    for (std::size_t vertex = 0; vertex < count; ++vertex) {
        const Words& point = mesh.points[vertex];
        const Words& coordinates = mesh.details[vertex * TraceMesh3D::kDetailVectors];
        data.positions.push_back({std::bit_cast<float>(point[0]), std::bit_cast<float>(point[1]), std::bit_cast<float>(point[2])});
        data.normals.push_back(unpackDirection(point[3]));
        data.uv1.push_back({std::bit_cast<float>(coordinates[2]), std::bit_cast<float>(coordinates[3])});
    }

    data.indices.reserve(mesh.triangles.size() * 3);
    for (const Words& triangle : mesh.triangles) {
        data.indices.insert(data.indices.end(), triangle.begin(), triangle.begin() + 3);
    }

    surface->texels.emplace(data, place, width, height);
    const std::size_t texels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    LightmapRegion3D region{.width = width, .height = height, .light = std::vector<math::Vec3>(texels), .variance = std::vector<float>(texels), .normals = std::vector<math::Vec3>(texels), .charts = std::vector<std::uint32_t>(texels), .counts = std::vector<std::uint8_t>(texels)};
    for (std::size_t texel = 0; texel < texels; ++texel) {
        region.charts[texel] = surface->texels->getChart(texel);
        if (region.charts[texel] != LightmapTexels3D::kNoChart) {
            surface->covered.push_back(static_cast<std::uint32_t>(texel));
        }
    }

    return {.surface = std::move(surface), .region = std::move(region)};
}

// The other way around from `TraceMesh3D::packDirection`, whose lowest value twice stands for a direction without a length.
math::Vec3 LightmapBakes3D::unpackDirection(std::uint32_t packed) noexcept {
    constexpr float kLargest = 32767.0F;
    constexpr std::uint32_t kNone = 0x80008000U;
    if (packed == kNone) {
        return {};
    }

    const float across = static_cast<float>(static_cast<std::int16_t>(packed & 0xFFFFU)) / kLargest;
    const float down = static_cast<float>(static_cast<std::int16_t>(packed >> 16U)) / kLargest;
    const float height = 1.0F - std::abs(across) - std::abs(down);
    const float under = std::max(-height, 0.0F);
    return math::Vec3{across + (across >= 0.0F ? -under : under), down + (down >= 0.0F ? -under : under), height}.getNormalized();
}

void LightmapBakes3D::takeSurface(Placed placed) {
    if (placed.surface->covered.empty()) {
        fail(core::Failure{.message = "No triangle of the mesh covers a texel of its lightmap. Unwrap the mesh, so its second texture coordinates run from 0 to 1."});
        return;
    }

    work->surface = std::move(placed.surface);
    work->region = std::move(placed.region);
    askPoints(0);
}

void LightmapBakes3D::askPoints(std::size_t part) {
    if (getPart(*work->surface, part).empty()) {
        return;
    }

    // clang-format off
    jobs.run([surface = work->surface, part] { return makePoints(*surface, getPart(*surface, part)); }, [this](core::Result<Points> result) {
        if (result.isOk()) {
            work->points = std::move(result).getValue();
        } else {
            fail(explain("The points of a lightmap could not be found on its mesh.", std::move(result).getFailure()));
        }
    }, {.owner = work->owner.getLifetime()});
    // clang-format on
}

// A texel with fewer points than the shader reads repeats them.
LightmapBakes3D::Points LightmapBakes3D::makePoints(const Surface& surface, std::span<const std::uint32_t> texels) {
    Points points;
    points.vectors.reserve(texels.size() * kTexelVectors);
    points.normals.reserve(texels.size());
    std::array<LightmapTexels3D::Surface, LightmapTexels3D::kPoints> found{};
    for (const std::uint32_t texel : texels) {
        const std::size_t count = surface.texels->collect(texel, found);
        Words flat{};
        for (std::size_t index = 0; index < found.size(); ++index) {
            const LightmapTexels3D::Surface& point = found[index % count];
            points.vectors.push_back({std::bit_cast<std::uint32_t>(point.point.x), std::bit_cast<std::uint32_t>(point.point.y), std::bit_cast<std::uint32_t>(point.point.z), TraceMesh3D::packDirection(point.normal)});
            flat[index] = TraceMesh3D::packDirection(point.flat);
        }

        points.vectors.push_back(flat);
        math::Vec3 normal;
        for (const LightmapTexels3D::Surface& point : std::span(found).first(count)) {
            normal = normal + point.normal;
        }

        points.normals.push_back(normal.getLength() > 0.0F ? normal.getNormalized() : found.front().normal);
    }

    return points;
}

void LightmapBakes3D::startPart() {
    Work& run = *work;
    const std::span<const std::uint32_t> texels = getPart(*run.surface, run.part);
    if (!run.tables.isValid()) {
        const std::size_t held = getPart(*run.surface, 0).size();
        run.params = device.createBuffer(kMostRuns * gpu::Device::kUniformBufferAlignment, {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lightmap-bake3d-params", .announcesLoss = false});
        run.tables = device.createBuffer((kSkyVectors + held * kTexelVectors) * sizeof(Words), {.usage = {.storage = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lightmap-bake3d-tables", .announcesLoss = false});
        run.sums = device.createBuffer(held * kSumVectors * sizeof(Words), {.usage = {.storage = true, .copySource = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lightmap-bake3d-sums", .announcesLoss = false});
        run.skyWritten = false;
    }

    device.writeBuffer(run.tables, kSkyVectors * sizeof(Words), std::as_bytes(std::span(run.points->vectors)));
    for (std::size_t index = 0; index < texels.size(); ++index) {
        run.region.normals[texels[index]] = run.points->normals[index];
    }

    run.points.reset();
    run.tracing = true;
    run.sample = 0;
    run.cursor = 0;
}

void LightmapBakes3D::plan(const LightmapBake3D& options) {
    Work& run = *work;
    const std::size_t texels = getPart(*run.surface, run.part).size();
    const int samples = countSamples(options);
    Settings settings = makeSettings(options);
    auto left = static_cast<std::size_t>(pace.getPaths());
    while (left > 0 && runs.size() < kMostRuns && run.sample < samples) {
        const std::size_t count = std::min({left, kMostRunPaths, texels - run.cursor});
        settings.run = {static_cast<std::int32_t>(run.cursor), static_cast<std::int32_t>(count), run.sample, static_cast<std::int32_t>(run.part)};
        runs.push_back(settings);
        left -= count;
        run.cursor += count;
        if (run.cursor == texels) {
            run.cursor = 0;
            ++run.sample;
        }
    }
}

LightmapBakes3D::Settings LightmapBakes3D::makeSettings(const LightmapBake3D& options) const {
    const Work& run = *work;
    const TraceScene3D::Lights& lights = run.scene.getLights(0);
    Settings settings{
        .lights = {static_cast<std::int32_t>(lights.first), static_cast<std::int32_t>(lights.count), static_cast<std::int32_t>(lights.surrounding + run.bakedLights), static_cast<std::int32_t>(lights.surrounding)},
        .surface = {static_cast<std::int32_t>(run.scene.getRoot()), static_cast<std::int32_t>(run.flags), std::bit_cast<std::int32_t>(run.layers), 0},
        .paths = {options.bounces, countSamples(options) / LightmapBake3D::kSampleParts, 0, 0},
    };
    if (run.sky) {
        settings.skyTurn = run.sky->turn;
        settings.sky = {run.sky->light, 0.0F, 0.0F, 1.0F};
    }

    return settings;
}

void LightmapBakes3D::writeRuns() {
    constexpr std::size_t kSlot = gpu::Device::kUniformBufferAlignment;
    static_assert(sizeof(Settings) <= kSlot, "The block of a run fits its slot.");
    blocks.resize(runs.size() * kSlot);
    for (std::size_t index = 0; index < runs.size(); ++index) {
        std::memcpy(blocks.data() + index * kSlot, &runs[index], sizeof(Settings));
    }

    device.writeBuffer(work->params, 0, blocks);
}

void LightmapBakes3D::trace() {
    work->scene.renderTextures();
    gpu::Device& gpu = device.getGpu();
    const gpu::Device::Image cube = work->sky ? work->sky->cube : device.getWhiteTexture(gpu::Device::TextureType::Cube).getResource()->getImage();
    const gpu::Device::Sampler sampler = device.getSampler({.filter = graphics::Texture::Filter::Linear});
    composer.beginComputePass("haylen-lightmap-bake3d");
    if (work->sky && !work->skyWritten) {
        gpu::Device::ComputeBindings bindings;
        bindings.uniformBuffers[0] = {.buffer = work->params.getGpuBuffer()};
        bindings.storageBuffers[kTablesSlot] = work->tables.getGpuBuffer();
        bindings.textures[0] = cube;
        bindings.samplers[0] = sampler;
        gpu.applyComputePipeline(programs->sky.getPipeline(device));
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(1, 1, 1);
        work->skyWritten = true;
    }

    gpu::Device::ComputeBindings bindings;
    work->scene.bind(bindings);
    bindings.storageBuffers[kTablesSlot] = work->tables.getGpuBuffer();
    bindings.storageBuffers[kSumsSlot] = work->sums.getGpuBuffer();
    bindings.textures[0] = cube;
    bindings.samplers[0] = sampler;
    gpu.applyComputePipeline(programs->trace.getPipeline(device));
    for (std::size_t index = 0; index < runs.size(); ++index) {
        bindings.uniformBuffers[0] = {.buffer = work->params.getGpuBuffer(), .offset = index * gpu::Device::kUniformBufferAlignment};
        gpu.applyComputeBindings(bindings);
        gpu.dispatch(static_cast<int>((static_cast<std::size_t>(runs[index].run[1]) + kGroup - 1) / kGroup), 1, 1);
    }

    composer.endComputePass();
    runs.clear();
    traced = true;

    // A read copies the buffer after the passes of this frame, which add the last samples.
    if (work->sample == countSamples(bakes.front().options)) {
        readPart();
    }
}

// A worker finds the points of the next part while the light of this one comes back.
void LightmapBakes3D::readPart() {
    Work& run = *work;
    run.tracing = false;
    run.reading = true;
    // clang-format off
    device.readBuffer(run.sums, 0, getPart(*run.surface, run.part).size() * kSumVectors * sizeof(Words), [this](const core::Result<std::vector<std::uint8_t>>& bytes) {
        if (bytes.isOk()) {
            takePart(bytes.getValue());
        } else {
            fail(explain("The light of a lightmap could not be read back from the GPU.", bytes.getFailure()));
        }
    }, run.owner.getLifetime());
    // clang-format on
    askPoints(run.part + 1);
}

// The parts of the samples each hold the sum of their luminance, whose spread around the mean of all of them is the variance of that mean.
void LightmapBakes3D::takePart(std::span<const std::uint8_t> bytes) {
    using Vector = std::array<float, 4>;
    constexpr auto kParts = static_cast<float>(LightmapBake3D::kSampleParts);
    Work& run = *work;
    const auto samples = static_cast<float>(countSamples(bakes.front().options));
    const float each = samples / kParts;
    const std::span<const std::uint32_t> texels = getPart(*run.surface, run.part);
    for (std::size_t index = 0; index < texels.size(); ++index) {
        std::array<Vector, kSumVectors> held{};
        std::memcpy(held.data(), bytes.data() + index * sizeof(held), sizeof(held));
        const math::Vec3 light = math::Vec3{held[0][0], held[0][1], held[0][2]} / samples;
        const float mean = math::Vec3::dot(light, {0.2126F, 0.7152F, 0.0722F});
        const float spread = held[1][1] / (each * each) - kParts * mean * mean;
        const std::uint32_t texel = texels[index];
        run.region.light[texel] = light;
        run.region.variance[texel] = std::max(spread, 0.0F) / (kParts * (kParts - 1.0F));
        run.region.counts[texel] = held[0][3] / samples < kInside ? 1 : 0;
    }

    run.reading = false;
    run.sample = 0;
    run.cursor = 0;
    ++run.part;
    if (getPart(*run.surface, run.part).empty()) {
        finish();
    }
}

void LightmapBakes3D::finish() {
    // clang-format off
    jobs.run([surface = work->surface, region = std::move(work->region), &workers = jobs]() mutable {
        LightmapFilter3D::finish(surface->data, region, [&workers](int rows, LightmapFilter3D::RowFunction row) {
            workers.parallelFor(0, static_cast<std::size_t>(rows), 1, [row](std::size_t begin, std::size_t end) {
                for (std::size_t index = begin; index < end; ++index) {
                    row(static_cast<int>(index));
                }
            });
        });
        return makeResult(region);
    }, [this](core::Result<LightmapBake3D::Result> result) {
        if (!result.isOk()) {
            fail(explain("The noise of a lightmap could not be taken out.", std::move(result).getFailure()));
            return;
        }

        bakes.front().ended = std::move(result);
        dropWork();
    }, {.owner = work->owner.getLifetime()});
    // clang-format on
}

LightmapBake3D::Result LightmapBakes3D::makeResult(const LightmapRegion3D& region) {
    LightmapBake3D::Result result{.width = region.width, .height = region.height};
    result.texels.reserve(region.light.size() * 4);
    for (const math::Vec3& light : region.light) {
        result.texels.insert(result.texels.end(), {light.x, light.y, light.z, 1.0F});
    }

    return result;
}

} // namespace haylen::graphics3d
