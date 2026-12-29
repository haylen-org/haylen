#include "3d/graphics/ViewPreparations3D.hpp"

#include <algorithm>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#include "3d/graphics/ObliqueView3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

void ViewPreparations3D::forgetPreparations() {
    for (ViewReadiness3D::PreparationJob& job : preparations) {
        job.ready = 0;
    }

    // The programs that a change of the quality prepared went with the device, so its views prepare again.
    restartQualityJobs();
}

void ViewPreparations3D::restartQualityJobs() {
    if (shared.qualityChange) {
        dropQualityJobs();
        shared.qualityChange->collected = false;
        shared.qualityChange->programs.clear();
    }
}

void ViewPreparations3D::dropEndedPreparations() {
    std::erase_if(preparations, [](const ViewReadiness3D::PreparationJob& job) { return job.owner.isEnded(); });
}

void ViewPreparations3D::dropQualityJobs() {
    std::erase_if(preparations, [](const ViewReadiness3D::PreparationJob& job) { return job.forQuality; });
}

void ViewPreparations3D::addQualityJob(const ViewState3D& view) {
    ViewReadiness3D::PreparationJob job = makePreparation(view);
    job.forQuality = true;
    preparations.push_back(std::move(job));
}

// After a frame, a preparation whose view waited for a pipeline counts its frames again, and the second eye of a pair, which comes after the first, only starts the count over. The view belongs to the preparation in front, or to one that a callback of the frame ended.
void ViewPreparations3D::finishPreparedFrame(const ViewState3D& view) {
    if (preparations.empty() || preparations.front().number != view.capture) {
        return;
    }

    ViewReadiness3D::PreparationJob& job = preparations.front();
    const bool second = view.partner && view.leader == *view.partner;
    job.traits = second ? job.traits : view.traitsDigest;
    if (view.waiting) {
        job.ready = 0;
    } else if (!second && ++job.ready == kPreparedFrames && !ViewReadiness3D::preparesWhole(job)) {
        readiness.keepReady(job, view);
    }
}

void ViewPreparations3D::failPreparedFrame(const ViewState3D& view, core::Failure failure) {
    if (!preparations.empty() && preparations.front().number == view.capture) {
        preparations.front().failure = std::move(failure);
    }
}

// Each camera and each set of lights that waits prepares once, for the first view that asks, before the worlds that the app prepares ahead, since a view on the screen waits for it.
void ViewPreparations3D::prepareComing() {
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ViewState3D& view = shared.views[index];
        const std::uint64_t key = view.comingCamera != 0 ? view.comingCamera : view.comingLights;
        const bool prepares = std::ranges::any_of(preparations, [key, &view](const ViewReadiness3D::PreparationJob& job) { return job.coming == key && job.source.lock() == view.world; });
        if (key == 0 || prepares) {
            continue;
        }

        ViewReadiness3D::PreparationJob job = makePreparation(view);
        job.coming = key;
        preparations.insert(preparations.begin(), std::move(job));
    }
}

// The end of a frame, which cannot fail, asks for a preparation without its programs, which the next frame gathers before it draws any. The refusal of what the app gave the world, such as the cap of a clip group that no longer closes a cut, is an error of the app there. It takes the preparations that wait for their programs along, which the views ask for again as they draw.
void ViewPreparations3D::gatherAsked() {
    std::erase_if(preparations, [](const ViewReadiness3D::PreparationJob& job) { return !job.world && job.source.expired(); });
    try {
        for (ViewReadiness3D::PreparationJob& job : preparations) {
            if (!job.world) {
                takePrograms(job, gatherPrograms(*job.source.lock(), std::nullopt));
            }
        }
    } catch (...) {
        std::erase_if(preparations, [](const ViewReadiness3D::PreparationJob& job) { return !job.world; });
        restartQualityJobs();
        throw;
    }
}

void ViewPreparations3D::takePrograms(ViewReadiness3D::PreparationJob& job, std::shared_ptr<RenderWorld3D> programs) {
    job.world = std::move(programs);
    job.origin = job.world->getOrigin();
}

ViewReadiness3D::PreparationJob ViewPreparations3D::makePreparation(const ViewState3D& view) {
    ViewReadiness3D::PreparationJob job{.camera = view.givenCamera, .number = ++shared.captureNumber, .source = view.world};
    job.camera.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    job.camera.scissor.reset();
    job.camera.stereo.reset();
    job.paired = view.partner.has_value();
    job.like.effects = view.leavesEffectsOut || (view.lightTraits.effects && !view.keptTraits.effects);
    if (view.grouped) {
        job.group = view.group;
        job.groupProjection = view.groupProjection;
    }

    return job;
}

// The instances that joined a world since the last frame show at once where no view shows the world yet, whose first picture waits for them, and where their programs are known. The others wait out of every pass until a preparation readied them, and the programs that no view saw yet prepare once a view shows the world. The programs gather before anything waits for them, so a refusal leaves the lists of the world and of its buffer to the next frame that draws it.
void ViewPreparations3D::takeArrivals(WorldBuffer3D& buffer, std::size_t index) {
    const std::shared_ptr<RenderWorld3D> world = buffer.world.lock();
    const bool shows = isShown(index);
    const RenderWorld3D::Instances instances = world->getInstances();
    const std::uint64_t number = arrivalNumber + 1;
    std::vector<std::uint32_t> coming;
    std::vector<WorldBuffer3D::Arrival> waiting;
    if (shows) {
        for (const MeshInstance3D instance : buffer.unseen) {
            if (!world->contains(instance)) {
                continue;
            }

            const std::uint32_t place = instances.placesOfSlots[instance.slot];
            if (!readiness.isReady(buffer, index, readiness.getSignature(instances, place))) {
                coming.push_back(place);
            }
        }
    }

    // An instance waits for the programs of its signature, which gather for the first one that asks for them.
    // clang-format off
    const auto await = [&](MeshInstance3D instance, std::uint64_t signature) {
        const auto known = std::ranges::find_if(buffer.arrivals, [this, signature](const WorldBuffer3D::Arrival& arrival) { return arrival.signature == signature && isPreparing(arrival.number); });
        if (known == buffer.arrivals.end() && std::ranges::find(waiting, signature, &WorldBuffer3D::Arrival::signature) == waiting.end()) {
            coming.push_back(instances.placesOfSlots[instance.slot]);
        }

        waiting.push_back({.instance = instance, .signature = signature, .number = known == buffer.arrivals.end() ? number : known->number});
    };
    // clang-format on

    // A refusal took the preparation of these along, so they come again.
    for (const WorldBuffer3D::Arrival& arrival : buffer.arrivals) {
        if (isPreparing(arrival.number) || !world->contains(arrival.instance) || !world->isAwaitingPipelines(arrival.instance)) {
            continue;
        }

        const std::uint64_t signature = readiness.getSignature(instances, instances.placesOfSlots[arrival.instance.slot]);
        if (shows) {
            await(arrival.instance, signature);
            continue;
        }

        world->setAwaitsPipelines(arrival.instance, false);
        if (buffer.programs.insert(signature).second) {
            buffer.unseen.push_back(arrival.instance);
        }
    }

    std::optional<std::uint32_t> before;
    std::uint64_t signature = 0;
    for (const std::uint32_t place : world->getJoined()) {
        if (!before || instances.materials[*before] != instances.materials[place]) {
            followMaterials(instances.materials[place]);
        }

        signature = readiness.followSignature(instances, place, before, signature);
        before = place;
        const MeshInstance3D instance{.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]};
        if (!shows) {
            if (buffer.programs.insert(signature).second) {
                buffer.unseen.push_back(instance);
            }

            continue;
        }

        if (buffer.programs.contains(signature) || readiness.isReady(buffer, index, signature)) {
            buffer.programs.insert(signature);

            // An instance that waited to come in took materials whose programs are ready.
            if (world->isAwaitingPipelines(instance) && !world->isRedressing(instance)) {
                world->setAwaitsPipelines(instance, false);
            }

            continue;
        }

        await(instance, signature);
    }

    for (const MeshInstance3D instance : world->getRedressed()) {
        // An instance that left the world, or that changed already, waits for nothing.
        if (!world->contains(instance) || !world->isRedressing(instance)) {
            continue;
        }

        const std::uint32_t place = instances.placesOfSlots[instance.slot];
        followMaterials(instances.materials[place]);
        const std::uint64_t changed = readiness.getSignature(instances, place);
        if (buffer.programs.contains(changed) || readiness.isReady(buffer, index, changed)) {
            buffer.programs.insert(changed);
            world->setAwaitsPipelines(instance, false);
            continue;
        }

        await(instance, changed);
    }

    const std::shared_ptr<RenderWorld3D> programs = coming.empty() ? nullptr : gatherPrograms(*world, coming);
    if (shows) {
        buffer.unseen.clear();
    }

    world->clearJoined();
    world->clearRedressed();
    std::erase_if(buffer.arrivals, [this](const WorldBuffer3D::Arrival& arrival) { return !isPreparing(arrival.number); });
    for (const WorldBuffer3D::Arrival& arrival : waiting) {
        awaitArrival(buffer, *world, arrival);
    }

    if (programs) {
        arrivalNumber = number;
        prepareArrivals(index, programs, number);
    }
}

bool ViewPreparations3D::isPreparing(std::uint64_t arrival) const noexcept {
    return std::ranges::find(preparations, arrival, &ViewReadiness3D::PreparationJob::arrival) != preparations.end();
}

// Whether a view on the screen shows the world of the buffer on a device that compiles its pipelines in the background.
bool ViewPreparations3D::isShown(std::size_t buffer) const {
    return shared.pipelineWaits.hasWaited() && std::ranges::any_of(std::span(shared.views).first(shared.viewCount), [buffer](const ViewState3D& view) { return view.buffer == buffer && view.shows; });
}

// An instance that waited for other programs waits for these instead.
void ViewPreparations3D::awaitArrival(WorldBuffer3D& buffer, RenderWorld3D& world, const WorldBuffer3D::Arrival& arrival) {
    if (world.isAwaitingPipelines(arrival.instance)) {
        const auto waits = std::ranges::find(buffer.arrivals, arrival.instance, &WorldBuffer3D::Arrival::instance);
        if (waits != buffer.arrivals.end() && waits->signature == arrival.signature) {
            return;
        }

        if (waits != buffer.arrivals.end()) {
            buffer.arrivals.erase(waits);
        }
    }

    buffer.arrivals.push_back(arrival);
    world.setAwaitsPipelines(arrival.instance, true);
}

void ViewPreparations3D::followMaterials(std::span<const Material3D> materials) {
    for (const Material3D& material : materials) {
        wornMaterials.add(material, [this](const Material3D& added) { return readiness.getMaterialKey(added); });
    }
}

// The worlds that left the screen draw with the materials of the app at once, and those on it go on with a material that picks other programs as it was.
void ViewPreparations3D::keepMaterials() {
    const std::vector<WornMaterials3D::Change> changes = wornMaterials.follow([this](const Material3D& material) { return readiness.getMaterialKey(material); });
    for (std::size_t index = 0; index < shared.buffers.size(); ++index) {
        const std::shared_ptr<RenderWorld3D> world = shared.buffers[index].world.lock();
        if (!world || !world->isShown()) {
            continue;
        }

        if (!shared.buffers[index].drawn || !isShown(index)) {
            world->setShown(false);
            continue;
        }

        for (const WornMaterials3D::Change& change : changes) {
            world->keepMaterial(change.material, change.before);
        }

        world->releaseRefilled();
    }
}

void ViewPreparations3D::showKept() {
    for (const WorldBuffer3D& buffer : shared.buffers) {
        const std::shared_ptr<RenderWorld3D> world = buffer.drawn ? buffer.world.lock() : nullptr;
        if (world && world->hasRedressing()) {
            world->showKept(true);
            showing.push_back(world);
        }
    }
}

void ViewPreparations3D::endKept() {
    for (const std::shared_ptr<RenderWorld3D>& world : showing) {
        world->showKept(false);
    }

    showing.clear();
}

// The arrivals prepare for each way that the views on the screen draw their world.
void ViewPreparations3D::prepareArrivals(std::size_t buffer, const std::shared_ptr<RenderWorld3D>& programs, std::uint64_t number) {
    std::vector<std::uint64_t> prepared;
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        const ViewState3D& view = shared.views[index];
        const std::uint64_t key = ViewState3D::fold(view.cameraKey, view.traitsDigest);
        if (view.buffer != buffer || !view.shows || std::ranges::find(prepared, key) != prepared.end()) {
            continue;
        }

        prepared.push_back(key);
        ViewReadiness3D::PreparationJob job = makePreparation(view);
        takePrograms(job, programs);
        job.arrival = number;
        job.expected = view.traitsDigest;
        job.like = ViewReadiness3D::getSurfaceTraits(view);
        preparations.insert(preparations.begin(), std::move(job));
    }
}

// Instances that bring something new to the passes of their view, such as the first surface that reads the depth, change the programs of every other surface too, so they wait for a preparation of the whole world as well.
void ViewPreparations3D::finishPreparation(ViewReadiness3D::PreparationJob job, const core::Result<void>& prepared) {
    if (!prepared.isOk() && !job.done) {
        core::Log::error("A 3D view could not prepare what comes to its world, so it draws it without. {}", prepared.getFailure().message);
    }

    const std::shared_ptr<RenderWorld3D> source = job.source.lock();
    WorldBuffer3D* const buffer = worldRecords.findBuffer(job.source);
    if (job.arrival != 0 && source) {
        if (prepared.isOk() && ViewReadiness3D::preparesWhole(job)) {
            takePrograms(job, gatherPrograms(*source, std::nullopt));
            job.ready = 0;
            job.whole = true;
            preparations.insert(preparations.begin(), std::move(job));
            return;
        }

        if (!isPreparing(job.arrival) && buffer != nullptr) {
            const auto arrived = std::ranges::stable_partition(buffer->arrivals, [&job](const WorldBuffer3D::Arrival& arrival) { return arrival.number != job.arrival; });
            for (const WorldBuffer3D::Arrival& arrival : arrived) {
                buffer->programs.insert(arrival.signature);
            }

            ViewReadiness3D::showArrivals(*source, arrived, std::span(buffer->arrivals.begin(), arrived.begin()));
            buffer->arrivals.erase(arrived.begin(), arrived.end());
        }
    }

    if (job.coming != 0 && buffer != nullptr) {
        buffer->sights.insert(job.coming);
    }

    if (job.done) {
        job.done(prepared);
    }
}

std::shared_ptr<RenderWorld3D> ViewPreparations3D::gatherPrograms(RenderWorld3D& world, std::optional<std::span<const std::uint32_t>> places) {
    const RenderWorld3D::Instances instances = world.getInstances();
    auto gathered = std::make_shared<RenderWorld3D>();
    std::unordered_set<std::uint64_t> taken;
    std::optional<std::uint32_t> before;
    std::uint64_t signature = 0;
    const std::size_t count = places ? places->size() : instances.meshes.size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::uint32_t place = places ? (*places)[index] : static_cast<std::uint32_t>(index);
        signature = readiness.followSignature(instances, place, before, signature);
        before = place;
        if (taken.insert(signature).second) {
            copyInstance(*gathered, instances, place);
        }
    }

    // The programs of the whole world are also those of what its instances go on with.
    if (!places && world.hasRedressing()) {
        world.showKept(true);
        for (std::uint32_t place = 0; place < count; ++place) {
            const MeshInstance3D instance{.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]};
            if (world.isRedressing(instance) && taken.insert(readiness.getSignature(instances, place)).second) {
                copyInstance(*gathered, instances, place);
            }
        }

        world.showKept(false);
    }

    copyLights(*gathered, world);
    gathered->setEnvironment(world.getEnvironment());
    gathered->setFog(world.getFog());
    return gathered;
}

// The copies of a batch draw through the programs of one instance, and the mirrored ones through those of a mirrored instance.
void ViewPreparations3D::copyInstance(RenderWorld3D& into, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    RenderWorld3D::InstanceOptions options{
        .mesh = instances.meshes[place],
        .materials = instances.materials[place],
        .attributes = instances.attributes[place],
        .layers = instances.layers[place],
        .stencil = instances.stencils[place],
        .castsShadows = instances.castsShadows[place] != 0,
        .receivesShadows = instances.receivesShadows[place] != 0,
        .shadowOnly = instances.shadowOnly[place] != 0,
        .clipGroup = copyClips(into, instances, place),
        .outline = instances.outlines[place],
        .dualQuaternions = instances.dualQuaternions[place] != 0,
    };
    for (const bool mirrored : {false, true}) {
        if (instances.getCopyCount(place, mirrored) == 0) {
            continue;
        }

        options.transform = math::Mat4::compose({}, math::Quat::identity(), {mirrored ? -1.0F : 1.0F, 1.0F, 1.0F});
        const MeshInstance3D copy = into.add(options);
        if (instances.splats[place]) {
            into.setSplats(copy, *instances.splats[place]);
        }
    }
}

ClipGroup3D ViewPreparations3D::copyClips(RenderWorld3D& into, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    const ClipGroup3D group = instances.clipGroups[place];
    if (instances.clips->countPlanes(group, false) == 0) {
        return {};
    }

    ClipPlanes3D planes;
    instances.clips->gather(group, false, planes);
    ClipGroups3D::Options options{.planes = {planes.getPlanes().front()}, .shadows = instances.clips->countPlanes(group, true) != 0};
    if (const Material3D* const cap = instances.clips->findCap(group)) {
        options.cap = *cap;
    }

    return into.addClipGroup(options);
}

// One light of each kind of shadow picks the same programs as all of them, so the preparation takes no more room of the shadow maps than those.
void ViewPreparations3D::copyLights(RenderWorld3D& into, const RenderWorld3D& world) {
    std::vector<std::uint64_t> taken;
    for (const lighting3d::Light3D& light : world.getLights()) {
        const std::uint64_t filter = light.shadowFilter ? static_cast<std::uint64_t>(*light.shadowFilter) + 1 : 0;
        const std::uint64_t kind = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(0, static_cast<std::uint64_t>(light.type)), light.castsShadows ? 1U : 0U), static_cast<std::uint64_t>(light.shadowMethod)), filter);
        if (light.visible && std::ranges::find(taken, kind) == taken.end()) {
            taken.push_back(kind);
            static_cast<void>(into.addLight(light));
        }
    }
}

// A preparation draws the world as a view of a capture does, away from the views of the app, into a small target that nobody reads, and the two eyes of a pair both draw there, since only what they compile counts. Its tile names no capture, so its effects leave what they measured for the capture that runs as it is.
void ViewPreparations3D::drawPreparation(ViewReadiness3D::PreparationJob& job, graphics::FrameSource& source) {
    if (!job.target.isValid()) {
        job.target = shared.device.createRenderTarget(kPreparedSide, kPreparedSide, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
    }

    const math::DVec3 moved = ViewState3D::followCamera(*job.world, job.origin, job.camera);
    if (job.group && moved != math::DVec3{}) {
        job.group->shiftOrigin(moved);
    }

    constexpr auto kSide = static_cast<float>(kPreparedSide);
    // A view that ends before its oblique plane shows nothing of the world, while its camera may turn to it later, so the preparation draws the world without the plane.
    if (!ObliqueView3D::reachesPlane(job.camera, {kSide, kSide})) {
        job.camera.obliquePlane.reset();
    }

    const auto [format, samples] = cameraChecks.checkCamera(job.camera);
    ViewSight3D sight{
        .camera = &job.camera,
        .position = job.camera.position,
        .width = kPreparedSide,
        .height = kPreparedSide,
        .viewMatrix = job.camera.getViewMatrix(),
        .projection = job.camera.getProjectionMatrix({kSide, kSide}, shared.depth.depthRange, shared.depth.reversedDepth),
        .area = {0.0F, 0.0F, kSide, kSide},
        .tile = {.width = kPreparedSide, .height = kPreparedSide},
        .capture = job.number,
        .prepares = true,
        .like = job.like,
        .group = job.group ? &*job.group : nullptr,
        .groupProjection = job.groupProjection,
    };
    // clang-format off
    shared.captureInto(job.target, math::Color::transparent(), [&] {
        const std::size_t first = viewPlanner.addView(job.world, sight, sight.area, samples, format);
        shared.composer.addEntry(source, first, 0);
        if (job.paired) {
            sight.leader = first;
            const std::size_t second = viewPlanner.addView(job.world, sight, sight.area, samples, format);
            shared.composer.addEntry(source, second, 0);
            viewImages.pairEyes(first, second);
        }
    });
    // clang-format on
}

void ViewPreparations3D::prepareWorld(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, Renderer3D::PrepareCallback done, core::Lifetime owner) {
    if (!world) {
        throw std::invalid_argument("The preparation of a 3D world needs a render world.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("The preparation of a 3D world draws one view, so it takes a camera without stereo.");
    }

    Camera3D drawn = camera;
    drawn.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    drawn.scissor.reset();
    static_cast<void>(cameraChecks.checkCamera(drawn));
    const math::DVec3 origin = world->getOrigin();
    const std::weak_ptr<RenderWorld3D> source = world;
    preparations.push_back({.world = std::move(world), .camera = std::move(drawn), .origin = origin, .number = ++shared.captureNumber, .done = owner.guard(std::move(done)), .owner = owner, .source = source});
    shared.shaders.preload();
}

// A preparation ends in the frame after its last view drew, and the next one starts in the same frame.
void ViewPreparations3D::drawPreparations(graphics::FrameSource& source) {
    gatherAsked();
    if (!preparations.empty() && (preparations.front().failure || preparations.front().ready >= kPreparedFrames)) {
        ViewReadiness3D::PreparationJob job = std::move(preparations.front());
        preparations.erase(preparations.begin());
        const core::Result<void> prepared = job.failure ? core::Result<void>(std::move(*job.failure)) : core::Result<void>();
        finishPreparation(std::move(job), prepared);
    }

    if (preparations.empty()) {
        return;
    }

    try {
        drawPreparation(preparations.front(), source);
    } catch (const std::invalid_argument& error) {
        ViewReadiness3D::PreparationJob job = std::move(preparations.front());
        preparations.erase(preparations.begin());
        finishPreparation(std::move(job), core::Failure::from(error));
    }
}

} // namespace haylen::graphics3d
