#include "3d/graphics/SurfacePicks3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/MaskInk3D.hpp"
#include "3d/graphics/ObliqueView3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void SurfacePicks3D::forgetPicks() {
    pickSceneCleared = false;
    for (PickJob& job : picks) {
        if (job.step == PickStep::Reading) {
            job.step = PickStep::Drawing;
            job.number = ++shared.captureNumber;
        }
    }
}

void SurfacePicks3D::dropEndedPicks() {
    std::erase_if(picks, [](const PickJob& job) { return job.owner.isEnded(); });
}

void SurfacePicks3D::pick(std::shared_ptr<RenderWorld3D> world, const Camera3D& camera, const Renderer3D::PickOptions& options, Renderer3D::PickCallback done, core::Lifetime owner) {
    if (!world) {
        throw std::invalid_argument("A pick needs a render world to look into.");
    }

    if (camera.stereo) {
        throw std::invalid_argument("A pick looks through one view, so it takes a camera without stereo.");
    }

    if (!(options.pixels.x >= 1.0F) || !(options.pixels.y >= 1.0F) || !std::isfinite(options.pixels.x) || !std::isfinite(options.pixels.y)) {
        throw std::invalid_argument("The view that a pick looks through must be at least a pixel on each side.");
    }

    if (!(options.minAlpha >= 0.0F && options.minAlpha <= 1.0F)) {
        throw std::invalid_argument("The least alpha of a pick must be a number from 0 to 1.");
    }

    if (!shared.deviceSupport.samplesDepth()) {
        throw std::invalid_argument("This device samples no depth image of 3D views, which the surfaces of a pick draw with. Cast a ray into the render world instead.");
    }

    Camera3D drawn = makePickCamera(camera, options.layers);
    static_cast<void>(cameraChecks.checkCamera(drawn));
    const math::Rect2D area = camera.getViewArea(options.destination);
    const bool seen = area.contains(options.point) && (!camera.scissor || ViewState3D::placePart(*camera.scissor, options.destination).contains(options.point));
    const math::DVec3 origin = world->getOrigin();
    PickJob job{.world = std::move(world), .camera = std::move(drawn), .origin = origin, .minAlpha = options.minAlpha, .number = ++shared.captureNumber, .step = seen ? PickStep::Drawing : PickStep::Ended, .done = owner.guard(std::move(done)), .owner = owner};
    if (seen) {
        job.ray = camera.getRay(options.point, options.destination);
        job.width = static_cast<int>(std::lround(options.pixels.x));
        job.height = static_cast<int>(std::lround(options.pixels.y));
        const math::Vec2 middle{(options.point.x - area.x) / area.width * static_cast<float>(job.width), (options.point.y - area.y) / area.height * static_cast<float>(job.height)};
        job.pixel = {middle.x - 0.5F, middle.y - 0.5F, 1.0F, 1.0F};
    }

    picks.push_back(std::move(job));
    shared.shaders.preload();
}

// A pick sees the surfaces alone, so its camera keeps where it looks and what it sees, without the light, the effects and the images of a view.
Camera3D SurfacePicks3D::makePickCamera(const Camera3D& camera, std::uint32_t layers) {
    Camera3D view = camera;
    view.layers = camera.layers & layers;
    view.exposure = 1.0F;
    view.autoExposure.reset();
    view.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    view.scissor.reset();
    view.clear = Camera3D::Clear::Color;
    view.background = {};
    view.environment.reset();
    view.fog.reset();
    view.occlusionCulling = false;
    view.depthPrepass = false;
    view.transparency = Camera3D::Transparency::Sorted;
    view.jitter = {};
    view.antialiasing.clear();
    view.samples = 1;
    view.resolutionScale = 1.0F;
    view.renderHeight.reset();
    view.colorFormat.reset();
    view.effects.clear();
    view.post = {};
    return view;
}

// The picks that ended answer before the others draw, since an answer may ask for a pick. Every pick that draws takes a view of its own in the same frame, and the entries of the views join a target of one texel that nobody reads.
void SurfacePicks3D::drawPicks(graphics::FrameSource& source) {
    std::vector<PickJob> ended;
    for (PickJob& job : picks) {
        if (job.step == PickStep::Ended) {
            ended.push_back(std::move(job));
        }
    }

    std::erase_if(picks, [](const PickJob& job) { return job.step == PickStep::Ended; });
    for (const PickJob& job : ended) {
        job.done(job.failure ? core::Result<std::optional<Renderer3D::Pick>>(*job.failure) : core::Result<std::optional<Renderer3D::Pick>>(std::nullopt));
    }

    if (std::ranges::none_of(picks, [](const PickJob& job) { return job.step == PickStep::Drawing; })) {
        return;
    }

    preparePickImages();
    // clang-format off
    shared.captureInto(pickTarget, math::Color::transparent(), [&] {
        for (PickJob& job : picks) {
            if (job.step == PickStep::Drawing) {
                drawPick(job, source);
            }
        }
    });
    // clang-format on
}

void SurfacePicks3D::followPick(PickJob& job) {
    const math::DVec3 offset = ViewState3D::followCamera(*job.world, job.origin, job.camera);
    job.ray.origin = offset.rebase(job.ray.origin);
}

// A pick adds a view of the one pixel around its point, whose projection is that of the whole view cut to the pixel, so the surfaces keep the levels of detail and the sizes on the screen that the whole view shows. A camera that cannot draw anymore ends the pick with the sentence that says why.
void SurfacePicks3D::drawPick(PickJob& job, graphics::FrameSource& source) {
    constexpr math::Rect2D kPixel{0.0F, 0.0F, 1.0F, 1.0F};
    followPick(job);
    try {
        const math::Vec2 wholeSize{static_cast<float>(job.width), static_cast<float>(job.height)};
        if (std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(job.camera, wholeSize)) {
            job.camera = std::move(*background);
        }

        const auto [format, samples] = cameraChecks.checkCamera(job.camera);
        const math::Mat4 wholeProjection = job.camera.getProjectionMatrix(wholeSize, shared.depth.depthRange, shared.depth.reversedDepth);
        const ViewSight3D sight{
            .camera = &job.camera,
            .position = job.camera.position,
            .viewMatrix = job.camera.getViewMatrix(),
            .projection = ViewState3D::cropProjection(wholeProjection, job.pixel, job.width, job.height),
            .area = kPixel,
            .tile = {.x = static_cast<int>(job.pixel.x), .y = static_cast<int>(job.pixel.y), .width = job.width, .height = job.height, .capture = job.number},
            .wholeProjection = wholeProjection,
            .capture = job.number,
            .picks = true,
        };
        shared.composer.addEntry(source, viewPlanner.addView(job.world, sight, kPixel, samples, format), 0);
    } catch (const std::invalid_argument& error) {
        job.failure = core::Failure::from(error);
        job.step = PickStep::Ended;
    }
}

// The passes of picks draw through one depth of two texels, one for the number of the nearest surface and one for its distance, and the shaders of the masks declare the depth of their view, which stays empty.
void SurfacePicks3D::preparePickImages() {
    if (pickDepth.isValid()) {
        return;
    }

    pickTarget = shared.device.createRenderTarget(1, 1, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
    pickDepth = shared.device.makeImage({.width = 2, .height = 1, .format = shared.deviceSupport.getStencilDepthFormat().value_or(shared.deviceSupport.getDepthFormat()), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-pick3d-depth"});
    pickScene = shared.device.makeImage({.width = 1, .height = 1, .format = shared.deviceSupport.getDepthFormat(), .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-pick3d-scene"});
}

// Every surface that the pixel may see takes a number of its own, the surfaces of the overlays after the others, as the view orders them.
void SurfacePicks3D::collectPicked(ViewState3D& view) {
    PickJob& job = *std::ranges::find(picks, view.capture, &PickJob::number);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.viewProjection, shared.depth.depthRange);
    view.pickDraws.clear();
    job.surfaces.clear();
    collectPickedCaps(view, job, instances, frustum);
    for (const DrawItem3D& draw : view.draws) {
        if (!DrawItem3D::coversMask(view, instances, draw) || DrawItem3D::isCloud(instances, draw)) {
            continue;
        }

        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? view.stream.runPlaces[draw.first + member] : draw.place;
            const DrawItem3D taken = DrawItem3D::takeCopy(draw, instances, member, place);
            addPicked(view, job, std::span(&taken, 1), instances, frustum);
        }
    }
}

// The draws of a cap mark the body once for each range of its copies, then draw its face.
void SurfacePicks3D::collectPickedCaps(ViewState3D& view, PickJob& job, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum) {
    std::vector<DrawItem3D> group;
    std::size_t begin = 0;
    while (begin < view.capDraws.size()) {
        const std::span<const DrawItem3D> rest = std::span<const DrawItem3D>(view.capDraws).subspan(begin);
        const auto end = std::ranges::find_if(rest, [cap = rest.front().cap](const DrawItem3D& draw) { return draw.cap != cap; });
        const std::span<const DrawItem3D> draws = rest.first(static_cast<std::size_t>(end - rest.begin()));
        const auto face = std::ranges::find(draws, DrawItem3D::Part::CapFace, &DrawItem3D::part);
        const std::span<const DrawItem3D> marks = draws.first(static_cast<std::size_t>(face - draws.begin()));
        const std::span<const DrawItem3D> faces = draws.subspan(marks.size());
        for (auto mark = marks.begin(); mark != marks.end();) {
            const auto next = std::ranges::find_if(mark, marks.end(), [range = mark->range](const DrawItem3D& draw) { return draw.range != range; });
            group.assign(mark, next);
            group.insert(group.end(), faces.begin(), faces.end());
            addPicked(view, job, group, instances, frustum);
            mark = next;
        }

        begin += draws.size();
    }
}

// Each copy of a batch whose sphere in the pose of its instance reaches the pixel draws alone, from its own record. The records leave out the hidden copies and follow the order that `assignRecords` gives them, while the pick answers with the number that the app gave the copy. A blended surface whose color is fainter than the least alpha draws nothing.
void SurfacePicks3D::addPicked(ViewState3D& view, PickJob& job, std::span<const DrawItem3D> draws, const RenderWorld3D::Instances& instances, const math::Frustum3D& frustum) {
    const DrawItem3D& draw = draws.front();
    const std::uint32_t place = draw.place;
    const RenderWorld3D::Batch& batch = instances.batches[place];
    const std::uint32_t submesh = DrawItem3D::isCap(draw) ? view.caps[draw.cap].submesh : draw.submesh;
    const Material3D& material = DrawItem3D::getMaterial(instances.materials[place], instances.meshes[place].getSubmeshes(draw.level)[submesh].material);
    const bool fades = !DrawItem3D::isCap(draw) && material.getOptions().alphaMode == Material3D::AlphaMode::Blend && !material.hasShader();
    const float alpha = fades ? material.getOptions().baseColor.a * instances.tints[place].a : 1.0F;
    const PickedSurface surface{.instance = {.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]}, .submesh = submesh};
    if (!batch.batched) {
        if (alpha >= job.minAlpha) {
            view.pickDraws.insert(view.pickDraws.end(), draws.begin(), draws.end());
            job.surfaces.insert(job.surfaces.end(), draws.size(), surface);
        }

        return;
    }

    const bool culled = instances.culled[place] != 0;
    const math::Sphere3D sphere = view.world->getMeshSphere(place);
    const std::uint32_t first = DrawItem3D::getFirstCopy(draw, instances);
    const std::span<const std::uint32_t> recordsOfCopies = worldRecords.assignRecords(instances, place);
    copiesOfRecords.resize(batch.shown);
    for (std::uint32_t copy = 0; copy < recordsOfCopies.size(); ++copy) {
        if (batch.copies.isVisible(copy)) {
            copiesOfRecords[recordsOfCopies[copy]] = copy;
        }
    }

    for (std::uint32_t taken = 0; taken < DrawItem3D::getDrawnCopies(draw, instances); ++taken) {
        const std::uint32_t record = draw.range.listed ? view.stream.runPlaces[first + taken] : first + taken;
        const std::uint32_t copy = copiesOfRecords[record];
        const math::Mat4& transform = batch.copies.transforms[copy];
        const float shown = batch.copies.tints.empty() || !fades ? alpha : alpha * batch.copies.tints[copy].a;
        const math::Sphere3D bounds = RenderWorld3D::placeBounds(sphere, instances.transforms[place] * transform);
        if (shown < job.minAlpha || (culled && frustum.classify(bounds) == math::Frustum3D::Containment::Outside)) {
            continue;
        }

        for (DrawItem3D single : draws) {
            single.range = {.first = record, .count = 1};
            single.firstShell += taken * single.shells;
            view.pickDraws.push_back(single);
            job.surfaces.push_back({.instance = surface.instance, .copy = copy, .submesh = surface.submesh});
        }
    }
}

// A pick whose pipelines still compile draws again in the next frame and keeps its waits from the views of the app. The surfaces of the overlays draw in a pass of their own over the others, with a depth of their own, and the read of the texels answers in a later frame.
void SurfacePicks3D::renderPick(ViewState3D& view) {
    PickJob& job = *std::ranges::find(picks, view.capture, &PickJob::number);
    const std::size_t waited = shared.pipelineWaits.getCount();
    try {
        for (const DrawItem3D& draw : view.pickDraws) {
            static_cast<void>(shared.leavesOut(maskDrawer.getMaskPipeline(view, draw, {.texel = MaskInk3D::Texel::Number}, 1)));
        }
    } catch (const std::invalid_argument& error) {
        job.failure = core::Failure::from(error);
        job.step = PickStep::Ended;
    }

    const bool waits = shared.pipelineWaits.getCount() > waited;
    shared.pipelineWaits.restore(waited);
    if (waits || job.step == PickStep::Ended) {
        return;
    }

    if (!job.texels.isValid()) {
        job.texels = shared.device.createRenderTarget(2, 1, {.filter = graphics::Texture::Filter::Nearest}, {.announcesLoss = false});
    }

    if (!pickSceneCleared) {
        const gpu::Device::DepthStencilAttachment scene{.image = pickScene.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Store, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
        shared.composer.beginPass({.depthStencil = scene, .label = "haylen-pick3d-scene"});
        shared.composer.endPass();
        ++shared.stats.passes;
        pickSceneCleared = true;
    }

    MaskDrawer3D::MaskView mask = maskDrawer.makeMaskView(view, false);
    mask.depth = pickScene.get();
    const std::span<const DrawItem3D> draws = view.pickDraws;
    const auto overlay = std::ranges::find(draws, DrawItem3D::Queue::Overlay, [](const DrawItem3D& draw) { return DrawItem3D::getDrawQueue(draw); });
    const auto split = static_cast<std::size_t>(overlay - draws.begin());
    drawPickPass(view, job, mask, draws.first(split), 0, true);
    if (split < draws.size()) {
        drawPickPass(view, job, mask, draws.subspan(split), split, false);
    }

    job.step = PickStep::Reading;
    // clang-format off
    shared.device.readTargetLight(job.texels, [this, number = job.number](const core::Result<graphics::Device::TargetLight>& texels) {
        answerPick(number, texels);
    }, pickReads.getLifetime());
    // clang-format on
}

// The surfaces draw twice, their numbers into the first texel and their distances into the second, each through the projection of the one pixel.
void SurfacePicks3D::drawPickPass(const ViewState3D& view, const PickJob& job, const MaskDrawer3D::MaskView& mask, std::span<const DrawItem3D> draws, std::size_t first, bool clears) {
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color{.image = job.texels.getTexture().getResource()->getImage(), .load = clears ? gpu::Device::Load::Clear : gpu::Device::Load::Keep, .clear = math::Color::transparent()};
    const gpu::Device::DepthStencilAttachment depthAttachment{.image = pickDepth.get(), .depthLoad = gpu::Device::Load::Clear, .depthStore = gpu::Device::Store::Discard, .clearDepth = shared.depth.reversedDepth ? 0.0F : 1.0F};
    shared.composer.beginPass({.colors = std::span(&color, 1), .depthStencil = depthAttachment, .label = "haylen-pick3d-pass"});
    ++shared.stats.passes;
    for (const MaskInk3D::Texel texel : {MaskInk3D::Texel::Number, MaskInk3D::Texel::Distance}) {
        const math::Rect2D place{texel == MaskInk3D::Texel::Number ? 0.0F : 1.0F, 0.0F, 1.0F, 1.0F};
        gpu.applyViewport(place);
        gpu.applyScissor(place);
        AppliedState3D applied;
        for (std::size_t index = 0; index < draws.size(); ++index) {
            maskDrawer.drawMaskSurface(view, mask, draws[index], {.value = static_cast<float>(first + index + 1), .minAlpha = job.minAlpha, .texel = texel}, 1, applied);
        }
    }

    shared.composer.endPass();
}

// The four bytes of a texel, from its lowest channel.
std::uint32_t SurfacePicks3D::readPickTexel(const graphics::Device::TargetLight& texels, std::size_t texel) noexcept {
    std::uint32_t value = 0;
    for (std::size_t channel = 0; channel < 4; ++channel) {
        value |= static_cast<std::uint32_t>(std::lround(texels.values[texel * 4 + channel] * 255.0F)) << (channel * 8);
    }

    return value;
}

// The distance along the camera gives the distance along the ray, whose origin lies on the near plane. An instance that left the world since the frame of the pick answers as nothing does.
void SurfacePicks3D::answerPick(std::uint64_t number, const core::Result<graphics::Device::TargetLight>& texels) {
    const auto found = std::ranges::find(picks, number, &PickJob::number);
    if (found == picks.end()) {
        return;
    }

    PickJob job = std::move(*found);
    picks.erase(found);
    followPick(job);
    if (!texels.isOk()) {
        job.done(texels.getFailure());
        return;
    }

    const std::uint32_t surface = readPickTexel(texels.getValue(), 0);
    if (surface == 0 || surface > job.surfaces.size() || !job.world->contains(job.surfaces[surface - 1].instance)) {
        job.done(std::optional<Renderer3D::Pick>());
        return;
    }

    const math::Vec3 forward = job.camera.getForward();
    const auto depthAlong = std::bit_cast<float>(readPickTexel(texels.getValue(), 1));
    const float distance = (depthAlong - math::Vec3::dot(job.ray.origin - job.camera.position, forward)) / math::Vec3::dot(job.ray.direction, forward);
    const PickedSurface& picked = job.surfaces[surface - 1];
    job.done(std::optional(Renderer3D::Pick{.instance = picked.instance, .copy = picked.copy, .submesh = picked.submesh, .point = job.ray.at(distance), .distance = distance}));
}

void SurfacePicks3D::setPicking(debug::Picking* value) noexcept {
    picking = value;
}

bool SurfacePicks3D::isPicking() const noexcept {
    return picking != nullptr && picking->isActive();
}

bool SurfacePicks3D::isPickSearching() const noexcept {
    return picking != nullptr && picking->isSearching();
}

core::Connection SurfacePicks3D::addPickSource(std::string name, std::shared_ptr<const Renderer3D::PickSource> source, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A source of picks of 3D views needs a name.");
    }

    if (!source) {
        throw std::invalid_argument(std::format("The source of picks of 3D views \"{}\" needs the object that places the instances.", name));
    }

    return PickSourceEntry::connect(pickSources, std::move(name), std::move(source), std::move(owner), "source of picks");
}

// A view looks for the hit of a pick along the ray through its point, and the selected instance offers its placement in every view of its world.
void SurfacePicks3D::offerPicks(const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, int order) {
    if (picking == nullptr || !picking->isActive()) {
        return;
    }

    const graphics::GizmoView view = Gizmo3D::getView(camera, shared.composer.getViewport().getVisibleRect());
    const debug::Picking::Depth rank{.canvasOrder = order};
    const std::optional<math::Vec2>& point = picking->getSearchPoint();
    if (point && view.getArea().contains(*point)) {
        const std::optional<RenderWorld3D::Hit> hit = world->raycast(view.getRay(*point), {});
        if (hit) {
            offerPick(world, hit->instance, view, rank, hit->distance);
        }
    }

    const std::optional<debug::Picking::Tag>& selected = picking->getSelected();
    if (!selected || selected->owner != debug::Picking::ownerOf(world.get())) {
        return;
    }

    const MeshInstance3D instance = Renderer3D::getPickInstance(*selected);
    if (world->contains(instance)) {
        offerPick(world, instance, view, rank, std::nullopt);
    }
}

// A source of picks that moves the instance places it, and any other instance takes its matrix in the world, which only an affine matrix that keeps every axis splits into the parts that the gizmo moves.
void SurfacePicks3D::offerPick(const std::shared_ptr<RenderWorld3D>& world, MeshInstance3D instance, const graphics::GizmoView& view, const debug::Picking::Depth& rank, std::optional<float> distance) {
    debug::Picking::Placement3D placement{.bounds = world->getMesh(instance).getBox(), .viewProjection = view.getViewProjection(), .area = view.getArea()};
    const std::shared_ptr<PickSourceEntry> source = findPickSource(*world, instance, placement);
    if (!source) {
        const math::Mat4& matrix = world->getTransform(instance);
        if (!matrix.isAffine() || !matrix.isInvertible()) {
            return;
        }

        placement.transform = matrix;
    }

    const debug::Picking::Tag tag = Renderer3D::getPickTag(*world, instance);
    if (picking->getSelected() == tag) {
        pickMover.world = world;
        pickMover.source = source;
        pickMover.placed = source != nullptr;
    }

    picking->offer(tag, placement, rank, distance, pickMover);
}

// A source runs code of a plugin or of the app, which may add or remove sources or draw a view of its own, so the search holds a snapshot of the sources in storage that the next search reuses.
std::shared_ptr<SurfacePicks3D::PickSourceEntry> SurfacePicks3D::findPickSource(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) {
    std::vector<std::shared_ptr<PickSourceEntry>> snapshot = std::move(pickSnapshot);
    for (const auto& [name, entry] : pickSources) {
        snapshot.push_back(entry);
    }

    const auto found = std::ranges::find_if(snapshot, [&](const std::shared_ptr<PickSourceEntry>& entry) { return entry->isConnected() && !entry->blocked && entry->value->place(world, instance, placement); });
    std::shared_ptr<PickSourceEntry> source = found != snapshot.end() ? *found : nullptr;
    snapshot.clear();
    pickSnapshot = std::move(snapshot);
    if (source && !(placement.transform.isAffine() && placement.parent.isAffine())) {
        throw std::invalid_argument(std::format("The source of picks \"{}\" must place an instance by affine matrices, whose last row is 0, 0, 0 and 1. Give the identity matrix as the parent of an instance in the space of the world.", source->name));
    }

    return source;
}

} // namespace haylen::graphics3d
