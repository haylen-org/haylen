#include "haylen/3d/graphics/RenderWorld3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "3d/graphics/ClipCap3D.hpp"
#include "3d/graphics/ClipOwners3D.hpp"
#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

// The parts leave while the arrays of the world still live, so each one can take its instances out as it does from a world that goes on.
RenderWorld3D::~RenderWorld3D() {
    while (!parts.empty()) {
        const std::shared_ptr<Part> last = parts.back();
        removePart(*last);
    }
}

void RenderWorld3D::addPart(std::shared_ptr<Part> part) {
    checkThread();
    if (!part) {
        throw std::invalid_argument("A render world needs a part to add.");
    }

    if (part->holder != nullptr) {
        throw std::invalid_argument("A render world already holds this part. Remove it there before another world takes it.");
    }

    part->holder = this;
    part->regrouped = part->clipGroup.isValid();
    parts.push_back(std::move(part));
}

void RenderWorld3D::removePart(const Part& part) noexcept {
    const auto found = std::ranges::find(parts, &part, &std::shared_ptr<Part>::get);
    if (found == parts.end()) {
        return;
    }

    const std::shared_ptr<Part> removed = std::move(*found);
    parts.erase(found);
    removed->leave(*this);
    removed->holder = nullptr;
    setCaustics(*removed, std::nullopt);
}

// Every holder moves by the offset at once, and an instance composes its matrix again at the next `writeTransforms`, whose floats name another place now.
void RenderWorld3D::setOrigin(const math::DVec3& value) {
    checkThread();
    if (!value.isFinite()) {
        throw std::invalid_argument("The origin of a render world must be a point of three finite numbers.");
    }

    const math::DVec3 offset = value - origin;
    if (offset.isZero()) {
        return;
    }

    origin = value;
    for (std::uint32_t place = 0; place < transforms.size(); ++place) {
        transforms[place] = offset.rebase(transforms[place]);
        placements[place].factor = 0.0F;

        // The box of written copies stands in the world and follows no transform.
        Batch& batch = batches[place];
        if (batch.written) {
            math::Box3D& box = batch.written->bounds;
            box = {offset.rebase(box.min), offset.rebase(box.max)};
            batch.bounds.center = offset.rebase(batch.bounds.center);
        }

        placeInstance(place);
        changed.add(place);
    }

    for (lighting3d::Light3D& light : lights) {
        light.position = offset.rebase(light.position);
        light.shadowPlane = offset.rebase(light.shadowPlane);
    }

    ++lightsVersion;
    for (Decal& decal : decals) {
        decal.options.position = offset.rebase(decal.options.position);
    }

    for (ReflectionProbe& reflection : reflectionProbes) {
        reflection.probe.position = offset.rebase(reflection.probe.position);
    }

    for (LightProbeGrid& held : lightProbeGrids) {
        held.grid.position = offset.rebase(held.grid.position);
    }

    for (FogVolume& held : fogVolumes) {
        held.volume.position = offset.rebase(held.volume.position);
    }

    for (std::size_t place = 0; place < occluders.size(); ++place) {
        occluders[place].transform = offset.rebase(occluders[place].transform);
        placedOccluders[place] = placeOccluder(occluders[place]);
    }

    lodGroups.shiftOrigin(offset);
    clips.shiftOrigin(offset);
    if (sceneDepth) {
        sceneDepth->shiftOrigin(offset);
    }

    for (const std::shared_ptr<Part>& part : parts) {
        part->shiftOrigin(offset);
    }
}

std::shared_ptr<const SceneDepth3D> RenderWorld3D::requestSceneDepth() {
    checkThread();
    if (!sceneDepth) {
        sceneDepth = std::make_shared<SceneDepth3D>();
    }

    sceneDepthAsked = true;
    return sceneDepth;
}

std::shared_ptr<SceneDepth3D> RenderWorld3D::takeSceneDepthRequest() noexcept {
    if (std::exchange(sceneDepthAsked, false)) {
        return sceneDepth;
    }

    if (sceneDepth) {
        sceneDepth->clear();
    }

    return {};
}

// A part may add or remove parts as it prepares, so the loop reaches each one by its place and keeps it alive.
void RenderWorld3D::prepareParts() {
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::shared_ptr<Part> part = parts[index];
        part->prepare(*this);
        spreadClipGroup(*part);
    }

    // A material changes without its world, so the lines of the instances are measured again once any contour changed.
    const std::uint32_t changes = Material3D::getContourChanges();
    if (contourChanges != changes) {
        contourChanges = changes;
        std::ranges::transform(materials, contours.begin(), &RenderWorld3D::measureContours);
    }

    // A mesh that streams its levels reaches farther in its pose once a finer one arrived, so the posed instances take their spheres again.
    const std::uint32_t jointChanges = Mesh3D::getJointBoundsChanges();
    if (jointBoundsChanges != jointChanges) {
        jointBoundsChanges = jointChanges;
        for (const std::uint32_t place : deformed.list) {
            placeInstance(place);
        }
    }

    followBounds();
}

// A part without a group never had one to spread, and one that holds its group walks through the instances only once the world took new ones.
void RenderWorld3D::spreadClipGroup(Part& part) {
    if (!part.regrouped && (!part.clipGroup.isValid() || part.groupedArrivals == nextArrival)) {
        return;
    }

    const std::uint64_t first = part.regrouped ? 0 : part.groupedArrivals;
    const ClipGroup3D group = clips.contains(part.clipGroup) ? part.clipGroup : ClipGroup3D{};
    part.regrouped = false;
    part.groupedArrivals = nextArrival;
    for (std::uint32_t place = 0; place < clipGroups.size(); ++place) {
        const std::uint32_t slot = instanceSlots.slotOfPlace[place];
        if (arrivals[place] >= first && clipGroups[place] != group && part.owns({.slot = slot, .generation = instanceSlots.generationOfSlot[slot]})) {
            clipGroups[place] = group;
            changed.add(place);
        }
    }
}

// A mesh takes new bounds without its world, so its instances take their spheres again. The world walks through every instance only once a mesh that already stands in a world changed its bounds for the first time, and through the instances of such meshes alone from then on.
void RenderWorld3D::followBounds() {
    const std::uint64_t changes = Mesh3D::getBoundsChanges();
    if (boundsChanges == changes) {
        return;
    }

    if (placedBoundsChanges != Mesh3D::getPlacedBoundsChanges()) {
        placedBoundsChanges = Mesh3D::getPlacedBoundsChanges();
        for (std::uint32_t place = 0; place < meshes.size(); ++place) {
            noteBounds(place);
        }
    }

    for (const std::uint32_t place : rebounded.list) {
        if (meshes[place].getBoundsChange() <= boundsChanges) {
            continue;
        }

        if (batches[place].batched) {
            placeBatch(place);
        } else {
            placeInstance(place);
        }
    }

    boundsChanges = changes;
}

void RenderWorld3D::noteBounds(std::uint32_t place) {
    if (meshes[place].getBoundsChange() > 0) {
        rebounded.add(place);
    } else {
        rebounded.remove(place);
    }
}

RenderWorld3D::ContourReach RenderWorld3D::ContourReach::join(const Material3D& material) const noexcept {
    if (!material.isValid() || !material.hasContour()) {
        return *this;
    }

    const Material3D::Options& options = material.getOptions();
    if (options.contourUnit == Material3D::ContourUnit::Points) {
        return {.meters = meters, .points = std::max(points, options.contourWidth)};
    }

    return {.meters = std::max(meters, options.contourWidth), .points = points};
}

RenderWorld3D::ContourReach RenderWorld3D::measureContours(std::span<const Material3D> value) noexcept {
    ContourReach reach;
    for (const Material3D& material : value) {
        reach = reach.join(material);
    }

    return reach;
}

void RenderWorld3D::seeParts(const View& view) {
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::shared_ptr<Part> part = parts[index];
        part->see(view);
    }
}

void RenderWorld3D::gatherEffects(const View& view, std::vector<Part::Effect>& effects) const {
    for (const std::shared_ptr<Part>& part : parts) {
        if (Part::Effect effect = part->getEffect(*this, view); effect.value) {
            effects.push_back(std::move(effect));
        }
    }
}

bool RenderWorld3D::setCaustics(const Part& part, std::optional<Caustics> value) {
    if (causticsHolder != nullptr && causticsHolder != &part) {
        return false;
    }

    causticsHolder = value ? &part : nullptr;
    if (caustics != value) {
        caustics = std::move(value);
        ++lightsVersion;
    }

    return true;
}

void RenderWorld3D::precedeParts(Renderer3D& renderer, const View& view) {
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::shared_ptr<Part> part = parts[index];
        part->precede(renderer, view);
    }
}

bool RenderWorld3D::isLoading() const noexcept {
    return std::ranges::any_of(parts, [](const std::shared_ptr<Part>& part) { return part->isLoading(); });
}

void RenderWorld3D::Part::precede(Renderer3D&, const View&) {}

RenderWorld3D::Part::Effect RenderWorld3D::Part::getEffect(const RenderWorld3D&, const View&) {
    return {};
}

void RenderWorld3D::Part::see(const View&) {}

bool RenderWorld3D::Part::isLoading() const noexcept {
    return false;
}

void RenderWorld3D::Part::shiftOrigin(const math::DVec3&) {}

bool RenderWorld3D::Part::owns(MeshInstance3D) const noexcept {
    return false;
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::Part::raycast(const RenderWorld3D&, const math::Ray3D&, const RaycastOptions&) const {
    return std::nullopt;
}

std::optional<MeshInstance3D> RenderWorld3D::Part::findInside(const RenderWorld3D&, const math::Frustum3D&, const FrustumOptions&) const {
    return std::nullopt;
}

RenderWorld3D::Part::Cover RenderWorld3D::Part::getCover(MeshInstance3D, bool) const {
    return Cover::WhileShown;
}

bool RenderWorld3D::Part::coversHidden() const {
    return false;
}

bool RenderWorld3D::Part::takesPointers(MeshInstance3D) const {
    return false;
}

bool RenderWorld3D::Part::handlePointer(const ui::PointerEvent&, const math::Ray3D&, const Hit*) {
    return false;
}

bool RenderWorld3D::Part::isUsingPointer(const ui::PointerEvent&) const {
    return true;
}

bool RenderWorld3D::isUsingPointer(const ui::PointerEvent& event) const {
    const auto record = std::ranges::find_if(pointers, [&event](const PointerRecord& entry) { return entry.device == event.device && entry.id == event.id; });
    const std::shared_ptr<Part> part = record != pointers.end() ? record->part.lock() : nullptr;
    return part && part->isUsingPointer(event);
}

// The part whose own instance the ray met hears the pointer before one that hears the pointers of instances of others, such as a panel before the node that holds it.
std::shared_ptr<RenderWorld3D::Part> RenderWorld3D::findPointed(const Hit& hit) const {
    std::shared_ptr<Part> listener;
    for (const std::shared_ptr<Part>& part : parts) {
        const bool owner = part->owns(hit.instance);
        if ((owner || !listener) && part->takesPointers(hit.instance)) {
            listener = part;
        }

        if (owner) {
            break;
        }
    }

    return listener;
}

std::shared_ptr<RenderWorld3D::Part> RenderWorld3D::findPart(MeshInstance3D instance) const {
    const auto found = std::ranges::find_if(parts, [instance](const std::shared_ptr<Part>& part) { return part->owns(instance); });
    return found != parts.end() ? *found : nullptr;
}

RenderWorld3D::Part::Cover RenderWorld3D::getCover(MeshInstance3D instance, bool pressing) const {
    for (const std::shared_ptr<Part>& part : parts) {
        const Part::Cover cover = part->getCover(instance, pressing);
        if (cover != Part::Cover::WhileShown) {
            return cover;
        }
    }

    return Part::Cover::WhileShown;
}

bool RenderWorld3D::isShown(const Hit& hit) const {
    const std::uint32_t place = placeOf(hit.instance);
    const Batch& batch = batches[place];
    return isShown(place) && (!batch.batched || batch.copies.isVisible(hit.copy));
}

// The ray meets the hidden instances only where a part may let one of them take the pointer.
std::optional<RenderWorld3D::Hit> RenderWorld3D::castPointer(const math::Ray3D& ray, bool pressing, const RaycastOptions& options) {
    RaycastOptions reach = options;
    reach.hidden = options.hidden || std::ranges::any_of(parts, &Part::coversHidden);
    raycastAll(ray, pointed, reach);
    // clang-format off
    const auto found = std::ranges::find_if(pointed, [this, pressing, &options](const Hit& hit) {
        const Part::Cover cover = getCover(hit.instance, pressing);
        return cover == Part::Cover::Always || (cover == Part::Cover::WhileShown && (options.hidden || isShown(hit)));
    });
    // clang-format on
    return found != pointed.end() ? std::optional(*found) : std::nullopt;
}

// A part may leave the world or change the pointers while it hears one, so the record is found again after each call.
bool RenderWorld3D::point(const ui::PointerEvent& event, const math::Ray3D& ray, const RaycastOptions& options) {
    using Kind = ui::PointerEvent::Kind;
    const auto find = [this, &event] { return std::ranges::find_if(pointers, [&event](const PointerRecord& record) { return record.device == event.device && record.id == event.id; }); };
    const auto known = find();
    const std::shared_ptr<Part> before = known != pointers.end() ? known->part.lock() : nullptr;
    const bool pressed = known != pointers.end() && known->pressed;
    if (known != pointers.end() && (!before || !before->isInWorld(*this))) {
        pointers.erase(known);
        return pressed;
    }

    if (event.kind == Kind::Leave) {
        if (before) {
            pointers.erase(known);
            if (pressed) {
                ui::PointerEvent cancel = event;
                cancel.kind = Kind::Cancel;
                static_cast<void>(before->handlePointer(cancel, ray, nullptr));
            }

            static_cast<void>(before->handlePointer(event, ray, nullptr));
        }

        return false;
    }

    const std::optional<Hit> hit = castPointer(ray, pressed || event.kind == Kind::Down, options);
    const std::shared_ptr<Part> over = hit ? findPointed(*hit) : nullptr;
    if (pressed) {
        const bool ends = event.endsPress(known->button);
        if (ends) {
            known->pressed = false;
        }

        if (ends && (over != before || event.device == ui::PointerEvent::Device::Touch)) {
            pointers.erase(known);
        }

        static_cast<void>(before->handlePointer(event, ray, over == before ? &*hit : nullptr));
        return true;
    }

    if (before && over != before) {
        ui::PointerEvent leave = event;
        leave.kind = Kind::Leave;
        pointers.erase(known);
        static_cast<void>(before->handlePointer(leave, ray, nullptr));
    }

    // A finger does not hover, so a part hears only the fingers that went down on it.
    const bool finger = event.device == ui::PointerEvent::Device::Touch;
    if (!over || (finger && event.kind != Kind::Down)) {
        return false;
    }

    const bool taken = over->handlePointer(event, ray, &*hit);
    const bool press = taken && event.kind == Kind::Down;
    if (finger && !press) {
        return false;
    }

    if (const auto record = find(); record != pointers.end()) {
        record->pressed = press;
        record->button = event.button;
    } else {
        pointers.push_back({.device = event.device, .id = event.id, .part = over, .pressed = press, .button = event.button});
    }

    return taken;
}

void RenderWorld3D::dropPointer(const ui::PointerEvent& event) {
    static_cast<void>(point(event, {}, {}));
}

void RenderWorld3D::describe(core::TypeBuilder<RenderWorld3D>& type) {
    type.name("RenderWorld3D");
    type.property<&RenderWorld3D::size>("instanceCount").property<&RenderWorld3D::getLightCount>("lightCount");
}

void RenderWorld3D::checkOptions(const InstanceOptions& options) {
    if (!options.mesh.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    checkMaterials(options.materials);
    checkTransform(options.transform);
    math::ColorCheck::check(options.tint, "tint", "a mesh instance");
    checkCustomData(options.customData);
    Copies3D::checkAttributes(options.attributes);
    Copies3D::checkLightMapPlace(options.lightMapPlace);
    checkDrawDistance(options.minDistance, options.maxDistance);
    checkLodBias(options.lodBias);
    checkSortPoint(options.sortPoint);
    checkOutline(options.outline);
}

MeshInstance3D RenderWorld3D::add(const InstanceOptions& options) {
    checkThread();
    checkOptions(options);
    lodGroups.checkMembership({.group = options.lodGroup, .level = options.lodGroupLevel});
    clips.checkMember(options.clipGroup);

    const auto place = static_cast<std::uint32_t>(meshes.size());
    meshes.push_back(options.mesh);
    materials.push_back(options.materials);
    transforms.push_back(options.transform);
    bounds.emplace_back();
    contours.push_back(measureContours(options.materials));
    scales.emplace_back();
    sheared.push_back(0);
    placements.emplace_back();
    tints.push_back(options.tint);
    customData.push_back(options.customData);
    attributes.push_back(options.attributes);
    lightMapPlaces.push_back(options.lightMapPlace);
    layers.push_back(options.layers);
    stencils.push_back(options.stencil);
    castsShadows.push_back(options.castsShadows ? 1 : 0);
    receivesShadows.push_back(options.receivesShadows ? 1 : 0);
    shadowOnly.push_back(options.shadowOnly ? 1 : 0);
    culled.push_back(options.culled ? 1 : 0);
    visible.push_back(options.visible ? 1 : 0);
    awaitsPipelines.push_back(0);
    drawn.push_back(options.visible ? 1 : 0);
    teleported.push_back(0);
    drawDistances.push_back({options.minDistance, options.maxDistance});
    arrivals.push_back(nextArrival++);
    lodBiases.push_back(options.lodBias);
    sortPoints.push_back(options.sortPoint);
    lodLevels.push_back(0);
    batches.emplace_back();
    palettes.emplace_back();
    morphWeights.emplace_back();
    deformVersions.push_back(0);
    dualQuaternions.push_back(options.dualQuaternions ? 1 : 0);
    outlines.push_back(options.outline);
    outlinedCount += options.outline ? 1U : 0U;
    splats.emplace_back();
    clipGroups.push_back(options.clipGroup);
    changed.entryOfPlace.push_back(Places::kAbsent);
    reshown.entryOfPlace.push_back(Places::kAbsent);
    joined.entryOfPlace.push_back(Places::kAbsent);
    deformed.entryOfPlace.push_back(Places::kAbsent);
    rebounded.entryOfPlace.push_back(Places::kAbsent);
    attributed.entryOfPlace.push_back(Places::kAbsent);
    blocked.entryOfPlace.push_back(Places::kAbsent);
    holdScale(place, options.transform);
    resetDeformation(place);
    options.mesh.notePlaced();
    noteBounds(place);
    bounds[place] = placeBounds(getLocalBounds(place), options.transform);
    if (holdsAttributes(place)) {
        placeAttributes(place);
    }

    const auto [slot, generation] = instanceSlots.claim(place);
    lodGroups.join(slot, {.group = options.lodGroup, .level = options.lodGroupLevel});
    ++materialsVersion;
    changed.add(place);
    if (options.visible) {
        joined.add(place);
    }

    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::remove(MeshInstance3D instance) {
    checkThread();
    if (!contains(instance)) {
        return;
    }

    // The last instance moves into the place that the removed one leaves, so the arrays stay contiguous.
    const std::uint32_t place = instanceSlots.getPlace(instance.slot);
    const auto last = static_cast<std::uint32_t>(meshes.size() - 1);
    lodGroups.leave(instance.slot);
    keptDresses.erase(instance.slot);
    outlinedCount -= outlines[place] ? 1U : 0U;
    splatsCount -= splats[place] ? 1U : 0U;
    attributesVersion += attributed.list.empty() ? 0U : 1U;
    ++materialsVersion;
    changed.remove(place);
    reshown.remove(place);
    joined.remove(place);
    deformed.remove(place);
    rebounded.remove(place);
    attributed.remove(place);
    blocked.remove(place);
    if (place != last) {
        const bool lastAttributed = attributed.contains(last);
        const bool holdsBlocks = blocked.contains(last);
        const bool lastJoined = joined.contains(last);
        changed.remove(last);
        reshown.remove(last);
        joined.remove(last);
        deformed.remove(last);
        rebounded.remove(last);
        attributed.remove(last);
        blocked.remove(last);
        moveInstance(last, place);
        changed.add(place);
        if (holdsBlocks) {
            blocked.add(place);
        }

        if (lastJoined) {
            joined.add(place);
        }

        if (isDeformed(meshes[place])) {
            deformed.add(place);
        }

        noteBounds(place);
        if (lastAttributed) {
            attributed.add(place);
        }
    }

    meshes.pop_back();
    materials.pop_back();
    transforms.pop_back();
    scales.pop_back();
    sheared.pop_back();
    placements.pop_back();
    bounds.pop_back();
    contours.pop_back();
    tints.pop_back();
    customData.pop_back();
    attributes.pop_back();
    lightMapPlaces.pop_back();
    layers.pop_back();
    stencils.pop_back();
    castsShadows.pop_back();
    receivesShadows.pop_back();
    shadowOnly.pop_back();
    culled.pop_back();
    visible.pop_back();
    awaitsPipelines.pop_back();
    drawn.pop_back();
    teleported.pop_back();
    drawDistances.pop_back();
    arrivals.pop_back();
    lodBiases.pop_back();
    sortPoints.pop_back();
    lodLevels.pop_back();
    batches.pop_back();
    palettes.pop_back();
    morphWeights.pop_back();
    deformVersions.pop_back();
    dualQuaternions.pop_back();
    outlines.pop_back();
    splats.pop_back();
    clipGroups.pop_back();
    changed.entryOfPlace.pop_back();
    reshown.entryOfPlace.pop_back();
    joined.entryOfPlace.pop_back();
    deformed.entryOfPlace.pop_back();
    rebounded.entryOfPlace.pop_back();
    attributed.entryOfPlace.pop_back();
    blocked.entryOfPlace.pop_back();
    instanceSlots.release(instance.slot);
}

bool RenderWorld3D::contains(MeshInstance3D instance) const noexcept {
    return instance.isValid() && instanceSlots.contains(instance.slot, instance.generation);
}

void RenderWorld3D::setTransform(MeshInstance3D instance, const math::Mat4& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkTransform(value);
    holdScale(place, value);
    placeTransform(place, value);
}

void RenderWorld3D::teleport(MeshInstance3D instance, const math::Mat4& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkTransform(value);
    if (transforms[place] == value) {
        return;
    }

    holdScale(place, value);
    placeTransform(place, value);
    teleported[place] = 1;
}

void RenderWorld3D::setTransforms(std::span<const MeshInstance3D> instances, std::span<const math::Mat4> values) {
    checkThread();
    if (instances.size() != values.size()) {
        throw std::invalid_argument(std::format("Placing mesh instances needs one transform for each instance, {} transforms against {} instances.", values.size(), instances.size()));
    }

    // Every handle and matrix is checked before any instance moves, so a refused call changes nothing.
    for (std::size_t index = 0; index < instances.size(); ++index) {
        static_cast<void>(placeOf(instances[index]));
        checkTransform(values[index]);
    }

    for (std::size_t index = 0; index < instances.size(); ++index) {
        const std::uint32_t place = instanceSlots.getPlace(instances[index].slot);
        holdScale(place, values[index]);
        placeTransform(place, values[index]);
    }
}

void RenderWorld3D::setTransforms(std::span<const MeshInstance3D> instances, std::span<const float> values) {
    checkThread();
    if (values.size() != instances.size() * 16) {
        throw std::invalid_argument(std::format("Placing mesh instances needs 16 floats for each instance, {} floats against {} instances.", values.size(), instances.size()));
    }

    math::Mat4 matrix;
    for (std::size_t index = 0; index < instances.size(); ++index) {
        static_cast<void>(placeOf(instances[index]));
        std::ranges::copy(values.subspan(index * 16, 16), matrix.values.begin());
        checkTransform(matrix);
    }

    for (std::size_t index = 0; index < instances.size(); ++index) {
        std::ranges::copy(values.subspan(index * 16, 16), matrix.values.begin());
        const std::uint32_t place = instanceSlots.getPlace(instances[index].slot);
        holdScale(place, matrix);
        placeTransform(place, matrix);
    }
}

void RenderWorld3D::writeTransforms(std::span<const MeshInstance3D> instances, std::span<const float> values, const TransformOptions& options) {
    checkThread();
    if (!std::isfinite(options.scale) || options.scale <= 0.0F) {
        throw std::invalid_argument("The scale of placed mesh instances must be a finite number above 0.");
    }

    if (values.size() != instances.size() * kTransformFloats) {
        throw std::invalid_argument(std::format("Placing mesh instances needs 7 floats for each instance, {} floats against {} instances.", values.size(), instances.size()));
    }

    for (std::size_t index = 0; index < instances.size(); ++index) {
        if (sheared[placeOf(instances[index])] != 0) {
            throw std::invalid_argument("A mesh instance was placed by a matrix with a shear, which a position and a rotation cannot keep, so place it by its matrix instead.");
        }

        checkPlacement(values.subspan(index * kTransformFloats, kTransformFloats));
    }

    for (std::size_t index = 0; index < instances.size(); ++index) {
        const std::uint32_t place = instanceSlots.getPlace(instances[index].slot);
        const std::span<const float> source = values.subspan(index * kTransformFloats, kTransformFloats);
        Placement& last = placements[place];
        if (last.factor == options.scale && std::ranges::equal(source, last.values)) {
            continue;
        }

        std::ranges::copy(source, last.values.begin());
        last.factor = options.scale;
        placeTransform(place, composeTransform(source, scales[place], options.scale));
    }
}

void RenderWorld3D::setMesh(MeshInstance3D instance, const Mesh3D& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    if (!value.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    // Meshes of one layout share their pipelines, so an instance that turns the pages of a book of meshes changes at once.
    const bool picksOthers = !meshes[place].drawsAs(value);
    if (goesOn(place) && picksOthers) {
        keepMesh(place);
    } else if (!goesOn(place) && picksOthers && awaitsPipelines[place] != 0 && !joined.contains(place)) {
        joined.add(place);
    }

    placeMesh(place, value);
    settleDress(place);
}

void RenderWorld3D::placeMesh(std::uint32_t place, const Mesh3D& value) {
    if (meshes[place].getId() != value.getId()) {
        reshown.add(place);
    }

    // The levels of the blocks are those of the mesh before, which an instance may go on with.
    const auto kept = keptDresses.find(instanceSlots.slotOfPlace[place]);
    const bool keepsMesh = kept != keptDresses.end() && kept->second.mesh.isValid();
    if (!keepsMesh) {
        batches[place].blocks.clear();
    }

    meshes[place] = value;
    splatsCount -= splats[place] ? 1U : 0U;
    splats[place].reset();
    resetDeformation(place);
    if (keepsMesh) {
        kept->second.resetVersion = deformVersions[place];
    }

    value.notePlaced();
    noteBounds(place);
    if (batches[place].batched) {
        placeBatch(place);
        return;
    }

    placeInstance(place);
}

void RenderWorld3D::setMaterials(MeshInstance3D instance, std::vector<Material3D> value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    if (splats[place]) {
        throw std::invalid_argument("A mesh instance that draws a cloud of splats takes no materials, since the cloud colors its splats itself. Give the instance a mesh first.");
    }

    checkMaterials(value);
    if (materials[place] == value) {
        return;
    }

    // An instance that waits to come in waits for the pipelines of its new materials.
    if (goesOn(place)) {
        static_cast<void>(keepDress(place));
    } else if (awaitsPipelines[place] != 0 && !joined.contains(place)) {
        joined.add(place);
    }

    materials[place] = std::move(value);
    contours[place] = measureContours(materials[place]);
    ++materialsVersion;
    reshown.add(place);
    settleDress(place);
}

// A cloud of splats draws through programs of its own, and an instance that joined shows nothing yet.
bool RenderWorld3D::goesOn(std::uint32_t place) const noexcept {
    return shown && drawn[place] != 0 && !joined.contains(place) && !splats[place];
}

// An instance that changes again while it waits goes on with what it still shows.
RenderWorld3D::KeptDress& RenderWorld3D::keepDress(std::uint32_t place) {
    const std::uint32_t slot = instanceSlots.slotOfPlace[place];
    const auto [entry, added] = keptDresses.try_emplace(slot);
    KeptDress& dress = entry->second;
    if (added) {
        dress.materials = materials[place];
    }

    if (!dress.fresh) {
        dress.fresh = true;
        redressed.push_back({.slot = slot, .generation = instanceSlots.generationOfSlot[slot]});
    }

    return dress;
}

void RenderWorld3D::keepMesh(std::uint32_t place) {
    KeptDress& dress = keepDress(place);
    if (dress.mesh.isValid()) {
        return;
    }

    dress.mesh = meshes[place];
    dress.meshVersion = meshes[place].getVersion();
    dress.palette = std::move(palettes[place]);
    dress.morphWeights = std::move(morphWeights[place]);
    dress.deformVersion = deformVersions[place];
    dress.batchBounds = batches[place].bounds;
    dress.batchRevision = batches[place].revision;
}

void RenderWorld3D::settleDress(std::uint32_t place) {
    const auto kept = keptDresses.find(instanceSlots.slotOfPlace[place]);
    if (kept == keptDresses.end()) {
        return;
    }

    KeptDress& dress = kept->second;
    if (dress.mesh.isValid() && dress.mesh.getId() == meshes[place].getId()) {
        dress.mesh = {};
    }

    if (!dress.mesh.isValid() && dress.materials == materials[place]) {
        releaseDress(place);
    }
}

void RenderWorld3D::releaseDress(std::uint32_t place) {
    const std::uint32_t slot = instanceSlots.slotOfPlace[place];
    if (!keptDresses.contains(slot)) {
        return;
    }

    if (showsKept) {
        swapDress(place, keptDresses.at(slot), false);
    }

    const auto kept = keptDresses.extract(slot);

    awaitsPipelines[place] = 0;
    ++materialsVersion;
    reshown.add(place);
    changed.add(place);
    if (kept.mapped().mesh.isValid()) {
        batches[place].blocks.clear();
        batches[place].blocksBehind = batches[place].batched;
        deformVersions[place] = ++lastDeformVersion;
    }
}

void RenderWorld3D::releaseRefilled() {
    for (auto entry = keptDresses.begin(); entry != keptDresses.end();) {
        const auto& [slot, dress] = *entry;
        ++entry;
        if (dress.mesh.isValid() && dress.mesh.getVersion() != dress.meshVersion) {
            releaseDress(instanceSlots.getPlace(slot));
        }
    }
}

void RenderWorld3D::setShown(bool value) {
    checkThread();
    shown = value;
    if (shown) {
        return;
    }

    while (!keptDresses.empty()) {
        releaseDress(instanceSlots.getPlace(keptDresses.begin()->first));
    }

    redressed.clear();
}

void RenderWorld3D::clearRedressed() noexcept {
    for (const MeshInstance3D instance : redressed) {
        if (const auto kept = keptDresses.find(instance.slot); kept != keptDresses.end()) {
            kept->second.fresh = false;
        }
    }

    redressed.clear();
}

// An instance that joined or waits to come in has shown no material yet, so it waits for the pipelines of the changed one instead.
void RenderWorld3D::keepMaterial(const Material3D& material, const Material3D& before) {
    checkThread();
    for (std::uint32_t place = 0; place < materials.size(); ++place) {
        const bool wears = std::ranges::find(materials[place], material) != materials[place].end();
        if (wears && goesOn(place)) {
            static_cast<void>(keepDress(place));
        } else if (wears && awaitsPipelines[place] != 0 && !joined.contains(place)) {
            joined.add(place);
        }

        if (keptDresses.empty()) {
            continue;
        }

        const auto kept = keptDresses.find(instanceSlots.slotOfPlace[place]);
        if (kept != keptDresses.end() && std::ranges::find(kept->second.materials, material) != kept->second.materials.end()) {
            std::ranges::replace(kept->second.materials, material, before);
            ++materialsVersion;
        }
    }
}

void RenderWorld3D::showKept(bool value) {
    checkThread();
    if (showsKept == value) {
        return;
    }

    showsKept = value;
    for (auto& [slot, dress] : keptDresses) {
        swapDress(instanceSlots.getPlace(slot), dress, value);
    }
}

void RenderWorld3D::swapDress(std::uint32_t place, KeptDress& dress, bool shows) {
    std::swap(materials[place], dress.materials);
    contours[place] = measureContours(materials[place]);
    if (dress.mesh.isValid()) {
        swapMesh(place, dress, shows);
    }
}

// The transform and the copies of the instance moved on, so the bounds of the mesh that it goes on with follow them.
void RenderWorld3D::swapMesh(std::uint32_t place, KeptDress& dress, bool shows) {
    Batch& batch = batches[place];
    if (shows) {
        const bool posed = deformVersions[place] != dress.resetVersion;
        dress.sharesPose = posed && dress.palette.size() == palettes[place].size() && dress.morphWeights.size() == morphWeights[place].size();
    }

    std::swap(meshes[place], dress.mesh);
    std::swap(batch.bounds, dress.batchBounds);
    std::swap(bounds[place], dress.bounds);
    if (!dress.sharesPose) {
        std::swap(palettes[place], dress.palette);
        std::swap(morphWeights[place], dress.morphWeights);
        std::swap(deformVersions[place], dress.deformVersion);
    }

    if (isDeformed(meshes[place])) {
        deformed.add(place);
    } else {
        deformed.remove(place);
    }

    if (!shows) {
        return;
    }

    if (batch.batched && batch.revision != dress.batchRevision) {
        measureBatch(place);
        dress.batchRevision = batch.revision;
    }

    bounds[place] = batch.written ? batch.bounds : placeBounds(getLocalBounds(place), transforms[place]);
}

void RenderWorld3D::setTint(MeshInstance3D instance, math::Color value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    math::ColorCheck::check(value, "tint", "a mesh instance");
    if (tints[place] == value) {
        return;
    }

    tints[place] = value;
    changed.add(place);
}

void RenderWorld3D::setCustomData(MeshInstance3D instance, math::Vec4 value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkCustomData(value);
    if (customData[place] == value) {
        return;
    }

    customData[place] = value;
    changed.add(place);
}

void RenderWorld3D::setAttributes(MeshInstance3D instance, std::span<const math::Vec4> values) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    Copies3D::checkAttributes(values);
    if (std::ranges::equal(attributes[place], values)) {
        return;
    }

    attributes[place].assign(values.begin(), values.end());
    placeAttributes(place);
    changed.add(place);
}

void RenderWorld3D::setLightMapPlace(MeshInstance3D instance, math::Vec4 value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    Copies3D::checkLightMapPlace(value);
    if (lightMapPlaces[place] == value) {
        return;
    }

    if (batches[place].written) {
        checkWrittenPlace(value);
    }

    lightMapPlaces[place] = value;
    placeAttributes(place);
    changed.add(place);
}

// The records of a compute program name no attributes, among which the place lies, so their copies would read the whole image.
void RenderWorld3D::checkWrittenPlace(math::Vec4 value) {
    if (value != Copies3D::kWholeLightMap) {
        throw std::invalid_argument("The copies that a compute program writes take no part of a light map. Give their instance the light map place of the whole image, or hand the copies as floats with a place for each.");
    }
}

bool RenderWorld3D::holdsAttributes(std::uint32_t place) const noexcept {
    const Copies3D& copies = batches[place].copies;
    return !attributes[place].empty() || !copies.attributes.empty() || lightMapPlaces[place] != Copies3D::kWholeLightMap || !copies.lightMapPlaces.empty();
}

// The list of the places with attributes holds a place while its instance or its batch holds some or a place in a light map, and the renderer takes the attributes of the world again once their version grew.
void RenderWorld3D::placeAttributes(std::uint32_t place) {
    if (holdsAttributes(place)) {
        attributed.add(place);
    } else {
        attributed.remove(place);
    }

    ++attributesVersion;
}

void RenderWorld3D::checkCustomData(math::Vec4 value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z) || !std::isfinite(value.w)) {
        throw std::invalid_argument("The custom data of a mesh instance must hold finite numbers.");
    }
}

template <typename T> void RenderWorld3D::show(std::vector<T>& values, std::uint32_t place, T value) {
    if (values[place] != value) {
        values[place] = value;
        reshown.add(place);
    }
}

void RenderWorld3D::setLayers(MeshInstance3D instance, std::uint32_t value) {
    checkThread();
    show(layers, placeOf(instance), value);
}

void RenderWorld3D::setStencil(MeshInstance3D instance, std::uint8_t value) {
    checkThread();
    stencils[placeOf(instance)] = value;
}

// A cloud of splats casts no shadow, whatever its instance asks.
void RenderWorld3D::setCastsShadows(MeshInstance3D instance, bool value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    show(castsShadows, place, static_cast<std::uint8_t>(value && !splats[place] ? 1 : 0));
}

void RenderWorld3D::setReceivesShadows(MeshInstance3D instance, bool value) {
    checkThread();
    show(receivesShadows, placeOf(instance), static_cast<std::uint8_t>(value ? 1 : 0));
}

void RenderWorld3D::setShadowOnly(MeshInstance3D instance, bool value) {
    checkThread();
    show(shadowOnly, placeOf(instance), static_cast<std::uint8_t>(value ? 1 : 0));
}

void RenderWorld3D::setCulled(MeshInstance3D instance, bool value) {
    checkThread();
    culled[placeOf(instance)] = value ? 1 : 0;
}

void RenderWorld3D::setVisible(MeshInstance3D instance, bool value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    if (value && visible[place] == 0 && !joined.contains(place)) {
        joined.add(place);
    }

    visible[place] = value ? 1 : 0;

    // An instance that shows nothing has nothing to go on with, so it changes and waits to come in once it shows again.
    if (!value) {
        releaseDress(place);
    }

    show(drawn, place, static_cast<std::uint8_t>(isDrawn(place) ? 1 : 0));
}

void RenderWorld3D::setAwaitsPipelines(MeshInstance3D instance, bool value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    awaitsPipelines[place] = value ? 1 : 0;
    if (!value) {
        releaseDress(place);
    }

    show(drawn, place, static_cast<std::uint8_t>(isDrawn(place) ? 1 : 0));
}

// An instance that waits for another mesh or other materials goes on with those that it showed.
bool RenderWorld3D::isDrawn(std::uint32_t place) const noexcept {
    return visible[place] != 0 && (awaitsPipelines[place] == 0 || keptDresses.contains(instanceSlots.slotOfPlace[place]));
}

bool RenderWorld3D::isAwaitingPipelines(MeshInstance3D instance) const {
    return awaitsPipelines[placeOf(instance)] != 0;
}

void RenderWorld3D::clearJoined() noexcept {
    for (const std::uint32_t place : joined.list) {
        joined.entryOfPlace[place] = Places::kAbsent;
    }

    joined.list.clear();
}

void RenderWorld3D::setDrawDistance(MeshInstance3D instance, float minDistance, float maxDistance) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkDrawDistance(minDistance, maxDistance);
    show(drawDistances, place, math::Vec2{minDistance, maxDistance});
}

void RenderWorld3D::setLodBias(MeshInstance3D instance, float value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkLodBias(value);
    lodBiases[place] = value;
}

void RenderWorld3D::setSortPoint(MeshInstance3D instance, std::optional<math::Vec3> value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkSortPoint(value);
    sortPoints[place] = value;
}

// The way the skin bends takes a new version, so the renderer sends the palette again in the form that the skin reads.
void RenderWorld3D::setDualQuaternions(MeshInstance3D instance, bool value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    const std::uint8_t flag = value ? 1 : 0;
    if (value) {
        checkRows(palettes[place]);
    }

    if (dualQuaternions[place] != flag) {
        dualQuaternions[place] = flag;
        deformVersions[place] = ++lastDeformVersion;
    }
}

void RenderWorld3D::setPalette(MeshInstance3D instance, std::span<const math::Mat4> value) {
    checkThread();
    const std::uint32_t place = placeSkinned(instance, value.size());
    for (const math::Mat4& matrix : value) {
        if (!isFinite(matrix)) {
            throw std::invalid_argument("The matrices of the palette of a mesh instance must hold finite numbers.");
        }
    }

    const std::span<const math::Mat4> taken = value.first(meshes[place].getDeformation().jointCount);
    if (dualQuaternions[place] != 0) {
        checkMatrices(taken);
    }

    poseRows.resize(palettes[place].size());
    animation3d::Skin3D::writeRows(taken, poseRows);
    takePalette(place, poseRows);
}

void RenderWorld3D::setPalette(MeshInstance3D instance, std::span<const float> rows) {
    checkThread();
    if (rows.size() % animation3d::Skin3D::kRowFloats != 0) {
        throw std::invalid_argument(std::format("The palette of a mesh instance takes {} floats for each joint, while {} were given.", animation3d::Skin3D::kRowFloats, rows.size()));
    }

    const std::uint32_t place = placeSkinned(instance, rows.size() / animation3d::Skin3D::kRowFloats);
    if (!std::ranges::all_of(rows, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("The palette of a mesh instance must hold finite numbers.");
    }

    if (dualQuaternions[place] != 0) {
        checkRows(rows.first(palettes[place].size()));
    }

    takePalette(place, rows.first(palettes[place].size()));
}

void RenderWorld3D::setPose(MeshInstance3D instance, const animation3d::Skin3D& skin, const animation3d::Pose3D& pose) {
    checkThread();
    const std::uint32_t place = placeSkinned(instance, skin.getJointCount());
    if (poseMatrices.size() != skin.getJointCount()) {
        poseMatrices.resize(skin.getJointCount());
    }

    skin.computePalette(pose, poseMatrices);
    const std::span<const math::Mat4> taken = std::span<const math::Mat4>(poseMatrices).first(meshes[place].getDeformation().jointCount);
    if (dualQuaternions[place] != 0) {
        checkMatrices(taken);
    }

    poseRows.resize(palettes[place].size());
    animation3d::Skin3D::writeRows(taken, poseRows);
    takePalette(place, poseRows);
}

void RenderWorld3D::setMorphWeights(MeshInstance3D instance, std::span<const float> value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    const std::uint32_t targets = meshes[place].getDeformation().morphTargetCount;
    if (targets == 0) {
        throw std::invalid_argument("The mesh of the instance has no morph targets, so it takes no morph weights.");
    }

    if (value.size() != targets) {
        throw std::invalid_argument(std::format("The mesh of the instance takes one morph weight for each of its {} targets, while {} were given.", targets, value.size()));
    }

    if (!std::ranges::all_of(value, [](float weight) { return std::isfinite(weight); })) {
        throw std::invalid_argument("The morph weights of a mesh instance must be finite numbers.");
    }

    if (!std::ranges::equal(value, morphWeights[place])) {
        std::ranges::copy(value, morphWeights[place].begin());
        placeDeformation(place);
    }
}

std::span<const float> RenderWorld3D::getPalette(MeshInstance3D instance) const {
    return palettes[placeOf(instance)];
}

std::span<const float> RenderWorld3D::getMorphWeights(MeshInstance3D instance) const {
    return morphWeights[placeOf(instance)];
}

math::Vec2 RenderWorld3D::getDrawDistance(MeshInstance3D instance) const {
    return drawDistances[placeOf(instance)];
}

float RenderWorld3D::getLodBias(MeshInstance3D instance) const {
    return lodBiases[placeOf(instance)];
}

std::optional<math::Vec3> RenderWorld3D::getSortPoint(MeshInstance3D instance) const {
    return sortPoints[placeOf(instance)];
}

bool RenderWorld3D::hasDualQuaternions(MeshInstance3D instance) const {
    return dualQuaternions[placeOf(instance)] != 0;
}

void RenderWorld3D::setOutline(MeshInstance3D instance, const std::optional<Outline>& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkOutline(value);
    if (value && splats[place]) {
        throw std::invalid_argument("A mesh instance that draws a cloud of splats draws no outline, since its splats cover no surface whose edge the outline follows.");
    }

    outlinedCount -= outlines[place] ? 1U : 0U;
    outlines[place] = value;
    outlinedCount += value ? 1U : 0U;
}

const std::optional<RenderWorld3D::Outline>& RenderWorld3D::getOutline(MeshInstance3D instance) const {
    return outlines[placeOf(instance)];
}

void RenderWorld3D::setSplats(MeshInstance3D instance, const Splats3D& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    if (!value.isValid()) {
        throw std::invalid_argument("A mesh instance needs a cloud that holds splats. Make one from its splats or load a \".spz\" file.");
    }

    if (batches[place].batched) {
        throw std::invalid_argument("A mesh instance with a batch draws no cloud of splats. Draw the cloud with an instance of its own.");
    }

    if (outlines[place]) {
        throw std::invalid_argument("A mesh instance with an outline draws no cloud of splats, since its splats cover no surface whose edge the outline follows. Take the outline away first.");
    }

    releaseDress(place);
    placeMesh(place, value.getMesh());
    materials[place] = {value.getMaterial()};
    ++materialsVersion;
    contours[place] = {};
    castsShadows[place] = 0;
    splats[place] = value;
    ++splatsCount;
}

const std::optional<Splats3D>& RenderWorld3D::getSplats(MeshInstance3D instance) const {
    return splats[placeOf(instance)];
}

std::uint32_t RenderWorld3D::getLodLevel(MeshInstance3D instance) const {
    return lodLevels[placeOf(instance)];
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::raycast(const math::Ray3D& ray, const RaycastOptions& options) const {
    std::optional<Hit> nearest;
    // clang-format off
    visitHits(ray, options, [&nearest](const Hit& hit) {
        if (!nearest || getOrder(hit) < getOrder(*nearest)) {
            nearest = hit;
        }

        return nearest->distance;
    });
    // clang-format on
    return nearest;
}

void RenderWorld3D::raycastAll(const math::Ray3D& ray, std::vector<Hit>& hits, const RaycastOptions& options) const {
    hits.clear();
    // clang-format off
    visitHits(ray, options, [&hits, &ray](const Hit& hit) {
        hits.push_back(hit);
        return ray.length;
    });
    // clang-format on
    std::ranges::sort(hits, {}, &RenderWorld3D::getOrder);
}

std::tuple<float, std::uint32_t, std::uint32_t> RenderWorld3D::getOrder(const Hit& hit) noexcept {
    return {hit.distance, hit.instance.slot, hit.copy};
}

void RenderWorld3D::visitHits(const math::Ray3D& ray, const RaycastOptions& options, core::FunctionRef<float(const Hit&)> visit) const {
    float reach = ray.length;
    for (std::uint32_t place = 0; place < meshes.size(); ++place) {
        if (!isReached(place, options)) {
            continue;
        }

        // The sphere around the instance turns most of them away before the ray enters the space of their mesh, and the sphere of each copy does the same inside a batch. The sphere of a batch leaves its hidden copies out, so a ray that reaches those tests each copy.
        const Batch& batch = batches[place];
        const bool reachesHidden = options.hidden && batch.batched && batch.shown != batch.copies.transforms.size();
        if (!reachesHidden && missesSphere(ray, bounds[place], reach)) {
            continue;
        }

        const MeshInstance3D instance{.slot = instanceSlots.slotOfPlace[place], .generation = instanceSlots.generationOfSlot[instanceSlots.slotOfPlace[place]]};
        const std::size_t copies = batch.batched ? batch.copies.transforms.size() : 1;
        const math::Sphere3D posed = batch.batched ? getMeshSphere(place) : math::Sphere3D{};
        for (std::size_t copy = 0; copy < copies; ++copy) {
            if (batch.batched && !options.hidden && !batch.copies.isVisible(copy)) {
                continue;
            }

            const math::Mat4 transform = batch.batched ? transforms[place] * batch.copies.transforms[copy] : transforms[place];
            if (batch.batched && missesSphere(ray, placeBounds(posed, transform), reach)) {
                continue;
            }

            std::optional<Hit> hit = hitMesh(place, transform, ray, reach, options.camera);
            if (!hit) {
                continue;
            }

            hit->instance = instance;
            hit->copy = static_cast<std::uint32_t>(copy);
            reach = visit(*hit);
        }
    }

    for (const std::shared_ptr<Part>& part : parts) {
        const std::optional<Hit> hit = part->raycast(*this, ray, options);
        if (hit && hit->distance <= reach) {
            reach = visit(*hit);
        }
    }
}

bool RenderWorld3D::isShown(std::uint32_t place) const noexcept {
    return visible[place] != 0 && shadowOnly[place] == 0 && lodGroups.isDetailed(instanceSlots.slotOfPlace[place]);
}

bool RenderWorld3D::isReached(std::uint32_t place, const RaycastOptions& options) const noexcept {
    return meshes[place].isPickable() && (layers[place] & options.layers) != 0 && (options.hidden || isShown(place));
}

// The sphere around an instance or a copy settles most of them, and the triangles settle those that the planes cut. The sphere of a batch leaves its hidden copies out, so a query of hidden ones asks each copy.
void RenderWorld3D::queryFrustum(const math::Frustum3D& frustum, std::vector<Reached>& found, const FrustumOptions& options) const {
    using Containment = math::Frustum3D::Containment;
    found.clear();
    for (std::uint32_t place = 0; place < meshes.size(); ++place) {
        if (!isReached(place, options.reach)) {
            continue;
        }

        const Batch& batch = batches[place];
        if (!options.reach.hidden && !options.inverted && frustum.classify(bounds[place]) == Containment::Outside) {
            continue;
        }

        if (!batch.batched && isCutAway(place, bounds[place], options.reach.camera)) {
            continue;
        }

        const Mesh3D::Pose pose = getPose(place);
        const std::uint32_t slot = instanceSlots.slotOfPlace[place];
        const std::size_t copies = batch.batched ? batch.copies.transforms.size() : 1;
        const math::Sphere3D posed = batch.batched ? getMeshSphere(place) : math::Sphere3D{};
        for (std::size_t copy = 0; copy < copies; ++copy) {
            if (batch.batched && !options.reach.hidden && !batch.copies.isVisible(copy)) {
                continue;
            }

            const math::Mat4 transform = batch.batched ? transforms[place] * batch.copies.transforms[copy] : transforms[place];
            if (!isRayReachable(transform)) {
                continue;
            }

            const math::Sphere3D around = batch.batched ? placeBounds(posed, transform) : bounds[place];
            if (batch.batched && isCutAway(place, around, options.reach.camera)) {
                continue;
            }

            const Containment sphere = frustum.classify(around);
            const bool reached = sphere == Containment::Inside || (sphere == Containment::Intersecting && meshes[place].isReached(frustum, transform, pose, options.whole));
            if (reached == options.inverted) {
                continue;
            }

            found.push_back({.instance = {.slot = slot, .generation = instanceSlots.generationOfSlot[slot]}, .copy = static_cast<std::uint32_t>(copy)});
        }
    }

    for (const std::shared_ptr<Part>& part : parts) {
        const std::optional<MeshInstance3D> instance = part->findInside(*this, frustum, options);
        if (instance && !isCutAway(placeOf(*instance), getBounds(*instance), options.reach.camera)) {
            found.push_back({.instance = *instance});
        }
    }
}

bool RenderWorld3D::missesSphere(const math::Ray3D& ray, const math::Sphere3D& sphere, float reach) noexcept {
    const math::Vec3 toCenter = sphere.center - ray.origin;
    const float along = math::Vec3::dot(toCenter, ray.direction);
    const float apart = toCenter.getLengthSquared() - along * along;
    return apart > sphere.radius * sphere.radius || along + sphere.radius < 0.0F || along - sphere.radius > reach;
}

// A ray enters the space of a mesh by the inverse of its transform, which one that squashes the mesh flat lacks.
bool RenderWorld3D::isRayReachable(const math::Mat4& transform) noexcept {
    return transform.isAffine() && transform.getLinear().isInvertible();
}

// A cap in front of the triangles that the ray meets hides them.
std::optional<RenderWorld3D::Hit> RenderWorld3D::hitMesh(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const {
    if (!isRayReachable(transform)) {
        return std::nullopt;
    }

    const std::optional<Hit> met = hitTriangles(place, transform, ray, reach, camera);
    const std::optional<Hit> cap = hitCap(place, transform, ray, met ? met->distance : reach, camera);
    return cap ? cap : met;
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::hitCap(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const {
    const std::optional<std::uint32_t> capped = findCapped(place, camera);
    if (!capped) {
        return std::nullopt;
    }

    const ClipOwners3D owners = getClipOwners(place, *capped, camera);
    const ClipPlanes3D planes = owners.gather();
    std::optional<Hit> nearest;
    for (std::size_t index = 0; index < planes.getPlanes().size(); ++index) {
        const math::Plane3D& plane = planes.getPlanes()[index];
        const float height = plane.getSignedDistance(ray.origin);
        const float rate = math::Vec3::dot(plane.normal, ray.direction);
        if (height >= 0.0F || rate <= 0.0F) {
            continue;
        }

        const float distance = -height / rate;
        const math::Vec3 point = ray.at(distance);
        if (distance >= (nearest ? nearest->distance : reach) || !planes.getCapPlanes(index).keeps(point) || !startsInside(place, transform, {point, ray.direction})) {
            continue;
        }

        const ClipCap3D cap(*owners.findCap(), planes, index, owners.findFrame(index, origin), {point, 0.0F});
        nearest = Hit{.submesh = *capped, .point = point, .normal = -plane.normal, .smoothNormal = -plane.normal, .uv = cap.getQuad().middle, .cap = true, .distance = distance};
    }

    return nearest;
}

// The first submesh whose material or group closes the cuts of the planes that cross it gives the caps of the whole instance, as the renderer picks it.
std::optional<std::uint32_t> RenderWorld3D::findCapped(std::uint32_t place, const Camera3D* camera) const {
    const auto count = static_cast<std::uint32_t>(meshes[place].getSubmeshes().size());
    for (std::uint32_t submesh = 0; submesh < count; ++submesh) {
        const ClipOwners3D owners = getClipOwners(place, submesh, camera);
        if (owners.findCap() == nullptr || !owners.cuts()) {
            continue;
        }

        if (culled[place] == 0 || owners.gather().classify(bounds[place]) == ClipPlanes3D::Side::Crossed) {
            return submesh;
        }
    }

    return std::nullopt;
}

// A front face adds 1 and a back face takes 1 away, so any other sum than 0 tells that the ray starts inside. A ray through an edge or a corner meets every triangle that shares it at one distance, where the faces of each side count once. The faces of a surface that stays open belong to no body.
bool RenderWorld3D::startsInside(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray) const {
    constexpr float kRounding = 1e-5F;
    const math::Mat4 inverse = transform.getAffineInverse();
    const math::Ray3D local{inverse.apply(ray.origin), inverse.applyVector(ray.direction).getNormalized()};
    std::vector<Mesh3D::Hit> hits;
    meshes[place].raycastAll(local, getPose(place), hits);

    int depth = 0;
    float shared = -1.0F;
    bool entered = false;
    bool left = false;
    for (const Mesh3D::Hit& hit : hits) {
        if (getSurface(place, hit.submesh).staysOpen()) {
            continue;
        }

        if (hit.distance > shared) {
            shared = hit.distance + kRounding * (hit.distance + local.origin.getLength());
            entered = false;
            left = false;
        }

        bool& counted = hit.front ? entered : left;
        if (!counted) {
            depth += hit.front ? 1 : -1;
            counted = true;
        }
    }

    return depth != 0;
}

Mesh3D::Pose RenderWorld3D::getPose(std::uint32_t place) const noexcept {
    return {.palette = palettes[place], .morphWeights = morphWeights[place], .dualQuaternions = dualQuaternions[place] != 0};
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::hitTriangles(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const {
    const math::Mat4 inverse = transform.getAffineInverse();
    const math::Vec3 start = inverse.apply(ray.origin);
    const math::Vec3 end = inverse.apply(std::isfinite(reach) ? ray.at(reach) : ray.origin + ray.direction);
    const math::Vec3 span = end - start;
    if (span.getLengthSquared() <= 0.0F) {
        return std::nullopt;
    }

    const math::Ray3D local{start, span.getNormalized(), std::isfinite(reach) ? span.getLength() : std::numeric_limits<float>::infinity()};
    const Mesh3D::Pose pose = getPose(place);
    std::optional<Mesh3D::Hit> found = meshes[place].raycast(local, pose);

    // Most rays end here, and only one whose nearest hit the clip planes cut away looks at every other triangle that it meets.
    // clang-format off
    const auto isKept = [this, place, camera, &transform](const Mesh3D::Hit& hit) {
        return gatherClip(place, hit.submesh, camera).keeps(transform.apply(hit.point));
    };
    // clang-format on
    if (found && !isKept(*found)) {
        std::vector<Mesh3D::Hit> hits;
        meshes[place].raycastAll(local, pose, hits);
        const auto kept = std::ranges::find_if(hits, isKept);
        found = kept != hits.end() ? std::optional(*kept) : std::nullopt;
    }

    if (!found) {
        return std::nullopt;
    }

    const math::Vec3 point = transform.apply(found->point);
    const float distance = math::Vec3::distance(ray.origin, point);
    if (distance > reach) {
        return std::nullopt;
    }

    const math::Mat3 normalMatrix = transform.getNormalMatrix();
    const math::Vec3 normal = normalMatrix * found->normal;
    const math::Vec3 smooth = normalMatrix * found->smoothNormal;
    return Hit{.submesh = found->submesh, .triangle = found->triangle, .point = point, .normal = normal.getNormalized(), .smoothNormal = smooth.getLengthSquared() > 0.0F ? smooth.getNormalized() : smooth, .uv = found->uv, .front = found->front, .distance = distance};
}

ClipPlanes3D RenderWorld3D::getClipPlanes(MeshInstance3D instance, std::uint32_t submesh, const Camera3D* camera) const {
    return gatherClip(placeOf(instance), submesh, camera);
}

ClipPlanes3D RenderWorld3D::gatherClip(std::uint32_t place, std::uint32_t submesh, const Camera3D* camera) const {
    return getClipOwners(place, submesh, camera).gather();
}

// The slots past the list of materials take its last one, as the renderer draws them.
const Material3D& RenderWorld3D::getSurface(std::uint32_t place, std::uint32_t submesh) const noexcept {
    const std::span<const MeshData3D::Submesh> submeshes = meshes[place].getSubmeshes();
    const std::size_t slot = submesh < submeshes.size() ? submeshes[submesh].material : 0;
    const std::vector<Material3D>& worn = materials[place];
    return worn[std::min(slot, worn.size() - 1)];
}

ClipOwners3D RenderWorld3D::getClipOwners(std::uint32_t place, std::uint32_t submesh, const Camera3D* camera) const {
    return {camera, clips, clipGroups[place], getSurface(place, submesh)};
}

// An instance whose shader draws it away from its sphere is never cut away by it.
bool RenderWorld3D::isCutAway(std::uint32_t place, const math::Sphere3D& sphere, const Camera3D* camera) const {
    // clang-format off
    return culled[place] != 0 && std::ranges::all_of(materials[place], [this, place, camera, &sphere](const Material3D& material) {
        const ClipOwners3D owners(camera, clips, clipGroups[place], material);
        return owners.cuts() && owners.gather().classify(sphere) == ClipPlanes3D::Side::Cut;
    });
    // clang-format on
}

const Mesh3D& RenderWorld3D::getMesh(MeshInstance3D instance) const {
    return meshes[placeOf(instance)];
}

const std::vector<Material3D>& RenderWorld3D::getMaterials(MeshInstance3D instance) const {
    return materials[placeOf(instance)];
}

const math::Mat4& RenderWorld3D::getTransform(MeshInstance3D instance) const {
    return transforms[placeOf(instance)];
}

math::Color RenderWorld3D::getTint(MeshInstance3D instance) const {
    return tints[placeOf(instance)];
}

math::Vec4 RenderWorld3D::getCustomData(MeshInstance3D instance) const {
    return customData[placeOf(instance)];
}

std::span<const math::Vec4> RenderWorld3D::getAttributes(MeshInstance3D instance) const {
    return attributes[placeOf(instance)];
}

math::Vec4 RenderWorld3D::getLightMapPlace(MeshInstance3D instance) const {
    return lightMapPlaces[placeOf(instance)];
}

std::uint32_t RenderWorld3D::getLayers(MeshInstance3D instance) const {
    return layers[placeOf(instance)];
}

std::uint8_t RenderWorld3D::getStencil(MeshInstance3D instance) const {
    return stencils[placeOf(instance)];
}

bool RenderWorld3D::isCastingShadows(MeshInstance3D instance) const {
    return castsShadows[placeOf(instance)] != 0;
}

bool RenderWorld3D::isReceivingShadows(MeshInstance3D instance) const {
    return receivesShadows[placeOf(instance)] != 0;
}

bool RenderWorld3D::isCulled(MeshInstance3D instance) const {
    return culled[placeOf(instance)] != 0;
}

bool RenderWorld3D::isShadowOnly(MeshInstance3D instance) const {
    return shadowOnly[placeOf(instance)] != 0;
}

bool RenderWorld3D::isVisible(MeshInstance3D instance) const {
    return visible[placeOf(instance)] != 0;
}

void RenderWorld3D::setBatch(MeshInstance3D instance, const Copies3D& copies) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkBatchable(place);
    copies.check();
    batches[place].copies = copies;
    batches[place].written.reset();
    placeBatch(place);
}

void RenderWorld3D::setBatch(MeshInstance3D instance, std::span<const math::Mat4> matrices) {
    setBatch(instance, Copies3D{.transforms = {matrices.begin(), matrices.end()}});
}

void RenderWorld3D::setBatch(MeshInstance3D instance, std::span<const float> matrices, const Copies3D::Floats& floats) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkBatchable(place);
    batches[place].copies.read(matrices, floats);
    batches[place].written.reset();
    placeBatch(place);
}

void RenderWorld3D::setBatch(MeshInstance3D instance, const WrittenCopies3D& copies) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    checkBatchable(place);
    checkWrittenPlace(lightMapPlaces[place]);
    copies.check();
    batches[place].copies.clear();
    batches[place].written = copies;
    placeBatch(place);
}

// The splats of a cloud draw in the order of one eye for each instance, so the copies of a batch would draw them out of order.
void RenderWorld3D::checkBatchable(std::uint32_t place) const {
    if (splats[place]) {
        throw std::invalid_argument("A mesh instance that draws a cloud of splats takes no batch. Draw each cloud with an instance of its own.");
    }
}

void RenderWorld3D::clearBatch(MeshInstance3D instance) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    Batch& batch = batches[place];
    batch.copies.clear();
    batch.written.reset();
    batch.batched = false;
    batch.blocksBehind = true;
    ++batch.revision;
    if (attributed.entryOfPlace[place] != Places::kAbsent) {
        placeAttributes(place);
    }

    placeInstance(place);
    changed.add(place);
}

bool RenderWorld3D::isBatched(MeshInstance3D instance) const {
    return batches[placeOf(instance)].batched;
}

const RenderWorld3D::Batch& RenderWorld3D::getBatch(MeshInstance3D instance) const {
    return batches[placeOf(instance)];
}

const math::Sphere3D& RenderWorld3D::getBounds(MeshInstance3D instance) const {
    return bounds[placeOf(instance)];
}

RenderWorld3D::Instances RenderWorld3D::getInstances() const noexcept {
    return {.meshes = meshes, .materials = materials, .transforms = transforms, .scales = scales, .bounds = bounds, .contours = contours, .tints = tints, .customData = customData, .attributes = attributes, .lightMapPlaces = lightMapPlaces, .layers = layers, .stencils = stencils, .castsShadows = castsShadows, .receivesShadows = receivesShadows, .shadowOnly = shadowOnly, .visible = drawn, .slots = instanceSlots.slotOfPlace, .generations = instanceSlots.generationOfSlot, .teleported = teleported, .drawDistances = drawDistances, .arrivals = arrivals, .lodBiases = lodBiases, .sortPoints = sortPoints, .culled = culled, .batches = batches, .palettes = palettes, .morphWeights = morphWeights, .deformVersions = deformVersions, .dualQuaternions = dualQuaternions, .outlines = outlines, .splats = splats, .placesOfSlots = instanceSlots.placeOfSlot, .members = lodGroups.getMembers(), .clipGroups = clipGroups, .clips = &clips};
}

LightInstance3D RenderWorld3D::addLight(const lighting3d::Light3D& options) {
    checkThread();
    const lighting3d::Light3D checked = lighting3d::Light3D::check(options);
    takeProfile(checked.profile);
    const auto place = static_cast<std::uint32_t>(lights.size());
    lights.push_back(checked);
    ++lightsVersion;
    const auto [slot, generation] = lightSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeLight(LightInstance3D light) {
    checkThread();
    if (!containsLight(light)) {
        return;
    }

    // The last light moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = lightSlots.getPlace(light.slot);
    leaveProfile(lights[place].profile);
    const auto last = static_cast<std::uint32_t>(lights.size() - 1);
    if (place != last) {
        lights[place] = lights[last];
        lightSlots.move(last, place);
    }

    lights.pop_back();
    lightSlots.release(light.slot);
    ++lightsVersion;
}

bool RenderWorld3D::containsLight(LightInstance3D light) const noexcept {
    return light.isValid() && lightSlots.contains(light.slot, light.generation);
}

void RenderWorld3D::setLight(LightInstance3D light, const lighting3d::Light3D& value) {
    checkThread();
    const std::uint32_t place = placeOf(light);
    const lighting3d::Light3D checked = lighting3d::Light3D::check(value);
    if (lights[place] == checked) {
        return;
    }

    // The light gives its profile back before it takes the new one, so a world of as many profiles as it holds can swap one for another, and takes the old one again when the new one does not fit.
    if (checked.profile != lights[place].profile) {
        leaveProfile(lights[place].profile);
        try {
            takeProfile(checked.profile);
        } catch (const std::invalid_argument&) {
            takeProfile(lights[place].profile);
            throw;
        }
    }

    lights[place] = checked;
    ++lightsVersion;
}

std::optional<std::size_t> RenderWorld3D::findLightProfile(const lighting3d::LightProfile3D& profile) const noexcept {
    const auto found = std::ranges::find(lightProfiles, profile);
    if (found == lightProfiles.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - lightProfiles.begin());
}

void RenderWorld3D::takeProfile(const std::optional<lighting3d::LightProfile3D>& profile) {
    if (!profile) {
        return;
    }

    if (const std::optional<std::size_t> place = findLightProfile(*profile)) {
        ++lightProfileUses[*place];
        return;
    }

    if (lightProfiles.size() == kMaxLightProfiles) {
        throw std::invalid_argument(std::format("The lights of a world shine by at most {} different profiles.", kMaxLightProfiles));
    }

    lightProfiles.push_back(*profile);
    lightProfileUses.push_back(1);
}

void RenderWorld3D::leaveProfile(const std::optional<lighting3d::LightProfile3D>& profile) noexcept {
    if (!profile) {
        return;
    }

    const std::optional<std::size_t> place = findLightProfile(*profile);
    if (!place || --lightProfileUses[*place] > 0) {
        return;
    }

    lightProfiles.erase(lightProfiles.begin() + static_cast<std::ptrdiff_t>(*place));
    lightProfileUses.erase(lightProfileUses.begin() + static_cast<std::ptrdiff_t>(*place));
}

const lighting3d::Light3D& RenderWorld3D::getLight(LightInstance3D light) const {
    return lights[placeOf(light)];
}

DecalInstance3D RenderWorld3D::addDecal(const DecalOptions& options) {
    checkThread();
    const DecalOptions checked = checkDecal(options);
    const auto place = static_cast<std::uint32_t>(decals.size());
    decals.push_back({.options = checked, .turn = ++lastDecalTurn});
    const auto [slot, generation] = decalSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeDecal(DecalInstance3D decal) {
    checkThread();
    if (!containsDecal(decal)) {
        return;
    }

    // The last decal moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = decalSlots.getPlace(decal.slot);
    const auto last = static_cast<std::uint32_t>(decals.size() - 1);
    if (place != last) {
        decals[place] = std::move(decals[last]);
        decalSlots.move(last, place);
    }

    decals.pop_back();
    decalSlots.release(decal.slot);
}

bool RenderWorld3D::containsDecal(DecalInstance3D decal) const noexcept {
    return decal.isValid() && decalSlots.contains(decal.slot, decal.generation);
}

void RenderWorld3D::setDecal(DecalInstance3D decal, const DecalOptions& value) {
    checkThread();
    const std::uint32_t place = placeOf(decal);
    decals[place].options = checkDecal(value);
}

const RenderWorld3D::DecalOptions& RenderWorld3D::getDecal(DecalInstance3D decal) const {
    return decals[placeOf(decal)].options;
}

ReflectionProbeInstance3D RenderWorld3D::addReflectionProbe(const lighting3d::ReflectionProbe3D& probe) {
    checkThread();
    const lighting3d::ReflectionProbe3D checked = lighting3d::ReflectionProbe3D::check(probe);
    const auto place = static_cast<std::uint32_t>(reflectionProbes.size());
    reflectionProbes.push_back({.probe = checked, .turn = ++lastReflectionProbeTurn});
    const auto [slot, generation] = reflectionProbeSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeReflectionProbe(ReflectionProbeInstance3D probe) {
    checkThread();
    if (!containsReflectionProbe(probe)) {
        return;
    }

    // The last probe moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = reflectionProbeSlots.getPlace(probe.slot);
    const auto last = static_cast<std::uint32_t>(reflectionProbes.size() - 1);
    if (place != last) {
        reflectionProbes[place] = std::move(reflectionProbes[last]);
        reflectionProbeSlots.move(last, place);
    }

    reflectionProbes.pop_back();
    reflectionProbeSlots.release(probe.slot);
}

bool RenderWorld3D::containsReflectionProbe(ReflectionProbeInstance3D probe) const noexcept {
    return probe.isValid() && reflectionProbeSlots.contains(probe.slot, probe.generation);
}

void RenderWorld3D::setReflectionProbe(ReflectionProbeInstance3D probe, const lighting3d::ReflectionProbe3D& value) {
    checkThread();
    const std::uint32_t place = placeOf(probe);
    reflectionProbes[place].probe = lighting3d::ReflectionProbe3D::check(value);
}

const lighting3d::ReflectionProbe3D& RenderWorld3D::getReflectionProbe(ReflectionProbeInstance3D probe) const {
    return reflectionProbes[placeOf(probe)].probe;
}

void RenderWorld3D::refreshReflectionProbe(ReflectionProbeInstance3D probe) {
    checkThread();
    ++reflectionProbes[placeOf(probe)].refreshes;
}

LightProbeGridInstance3D RenderWorld3D::addLightProbeGrid(const lighting3d::LightProbeGrid3D& grid) {
    checkThread();
    const lighting3d::LightProbeGrid3D checked = lighting3d::LightProbeGrid3D::check(grid);
    const auto place = static_cast<std::uint32_t>(lightProbeGrids.size());
    lightProbeGrids.push_back({.grid = checked, .turn = ++lastLightProbeGridTurn});
    const auto [slot, generation] = lightProbeGridSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeLightProbeGrid(LightProbeGridInstance3D grid) {
    checkThread();
    if (!containsLightProbeGrid(grid)) {
        return;
    }

    // The last grid moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = lightProbeGridSlots.getPlace(grid.slot);
    const auto last = static_cast<std::uint32_t>(lightProbeGrids.size() - 1);
    if (place != last) {
        lightProbeGrids[place] = std::move(lightProbeGrids[last]);
        lightProbeGridSlots.move(last, place);
    }

    lightProbeGrids.pop_back();
    lightProbeGridSlots.release(grid.slot);
}

bool RenderWorld3D::containsLightProbeGrid(LightProbeGridInstance3D grid) const noexcept {
    return grid.isValid() && lightProbeGridSlots.contains(grid.slot, grid.generation);
}

void RenderWorld3D::setLightProbeGrid(LightProbeGridInstance3D grid, const lighting3d::LightProbeGrid3D& value) {
    checkThread();
    const std::uint32_t place = placeOf(grid);
    lightProbeGrids[place].grid = lighting3d::LightProbeGrid3D::check(value);
}

const lighting3d::LightProbeGrid3D& RenderWorld3D::getLightProbeGrid(LightProbeGridInstance3D grid) const {
    return lightProbeGrids[placeOf(grid)].grid;
}

// A world holds few grids, so each turn looks for the one that comes next without a list of its own.
RenderWorld3D::LightProbeSample RenderWorld3D::sampleLightProbes(math::Vec3 point, std::uint32_t readerLayers) const {
    if (!point.isFinite()) {
        throw std::invalid_argument("The point at which light probes are read must hold finite numbers.");
    }

    // clang-format off
    const auto comesBefore = [](const LightProbeGrid& first, const LightProbeGrid& second) {
        const float firstVolume = first.grid.size.x * first.grid.size.y * first.grid.size.z;
        const float secondVolume = second.grid.size.x * second.grid.size.y * second.grid.size.z;
        return std::tuple(-static_cast<std::int64_t>(first.grid.priority), firstVolume, first.turn) < std::tuple(-static_cast<std::int64_t>(second.grid.priority), secondVolume, second.turn);
    };
    // clang-format on

    LightProbeSample sample;
    float left = 1.0F;
    const LightProbeGrid* last = nullptr;
    while (left > 0.0F) {
        const LightProbeGrid* next = nullptr;
        for (const LightProbeGrid& held : lightProbeGrids) {
            const bool follows = last == nullptr || comesBefore(*last, held);
            if (held.grid.visible && (held.grid.layers & readerLayers) != 0 && follows && (next == nullptr || comesBefore(held, *next))) {
                next = &held;
            }
        }

        if (next == nullptr) {
            break;
        }

        last = next;
        const float share = next->grid.getShare(point) * left;
        if (share <= 0.0F) {
            continue;
        }

        if (next->grid.probes) {
            const std::optional<lighting3d::LightHarmonics3D> light = next->grid.sample(point);
            if (!light) {
                continue;
            }

            sample.light.add(*light, share);
        } else {
            sample.complete = false;
        }

        left -= share;
    }

    sample.share = 1.0F - left;
    return sample;
}

void RenderWorld3D::refreshLightProbeGrid(LightProbeGridInstance3D grid) {
    checkThread();
    ++lightProbeGrids[placeOf(grid)].refreshes;
}

FogVolumeInstance3D RenderWorld3D::addFogVolume(const lighting3d::FogVolume3D& volume) {
    checkThread();
    const lighting3d::FogVolume3D checked = lighting3d::FogVolume3D::check(volume);
    const auto place = static_cast<std::uint32_t>(fogVolumes.size());
    fogVolumes.push_back({.volume = checked, .turn = ++lastFogVolumeTurn});
    const auto [slot, generation] = fogVolumeSlots.claim(place);
    ++fogVolumesVersion;
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeFogVolume(FogVolumeInstance3D volume) {
    checkThread();
    if (!containsFogVolume(volume)) {
        return;
    }

    // The last volume moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = fogVolumeSlots.getPlace(volume.slot);
    const auto last = static_cast<std::uint32_t>(fogVolumes.size() - 1);
    if (place != last) {
        fogVolumes[place] = fogVolumes[last];
        fogVolumeSlots.move(last, place);
    }

    fogVolumes.pop_back();
    fogVolumeSlots.release(volume.slot);
    ++fogVolumesVersion;
}

bool RenderWorld3D::containsFogVolume(FogVolumeInstance3D volume) const noexcept {
    return volume.isValid() && fogVolumeSlots.contains(volume.slot, volume.generation);
}

// Options that the volume already holds, such as those of a cloud that follows a still node in every frame, keep the version.
void RenderWorld3D::setFogVolume(FogVolumeInstance3D volume, const lighting3d::FogVolume3D& value) {
    checkThread();
    FogVolume& held = fogVolumes[placeOf(volume)];
    const lighting3d::FogVolume3D checked = lighting3d::FogVolume3D::check(value);
    if (held.volume == checked) {
        return;
    }

    held.volume = checked;
    ++fogVolumesVersion;
}

const lighting3d::FogVolume3D& RenderWorld3D::getFogVolume(FogVolumeInstance3D volume) const {
    return fogVolumes[placeOf(volume)].volume;
}

OccluderInstance3D RenderWorld3D::addOccluder(const OccluderOptions& options) {
    checkThread();
    const Occluder placed = placeOccluder(options);
    const auto place = static_cast<std::uint32_t>(occluders.size());
    occluders.push_back(options);
    placedOccluders.push_back(placed);
    const auto [slot, generation] = occluderSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeOccluder(OccluderInstance3D occluder) {
    checkThread();
    if (!containsOccluder(occluder)) {
        return;
    }

    // The last occluder moves into the place that the removed one leaves, so the arrays stay contiguous.
    const std::uint32_t place = occluderSlots.getPlace(occluder.slot);
    const auto last = static_cast<std::uint32_t>(occluders.size() - 1);
    if (place != last) {
        occluders[place] = occluders[last];
        placedOccluders[place] = placedOccluders[last];
        occluderSlots.move(last, place);
    }

    occluders.pop_back();
    placedOccluders.pop_back();
    occluderSlots.release(occluder.slot);
}

bool RenderWorld3D::containsOccluder(OccluderInstance3D occluder) const noexcept {
    return occluder.isValid() && occluderSlots.contains(occluder.slot, occluder.generation);
}

void RenderWorld3D::setOccluder(OccluderInstance3D occluder, const OccluderOptions& value) {
    checkThread();
    const std::uint32_t place = placeOf(occluder);
    placedOccluders[place] = placeOccluder(value);
    occluders[place] = value;
}

const RenderWorld3D::OccluderOptions& RenderWorld3D::getOccluder(OccluderInstance3D occluder) const {
    return occluders[placeOf(occluder)];
}

LodGroup3D RenderWorld3D::addLodGroup(const LodGroups3D::Options& options) {
    checkThread();
    return lodGroups.add(options);
}

void RenderWorld3D::removeLodGroup(LodGroup3D group) {
    checkThread();
    noteLodGroups();
    lodGroups.remove(group);
}

bool RenderWorld3D::containsLodGroup(LodGroup3D group) const noexcept {
    return lodGroups.contains(group);
}

void RenderWorld3D::setLodGroup(LodGroup3D group, const LodGroups3D::Options& value) {
    checkThread();
    const LodGroups3D::Options& options = getLodGroup(group);
    const bool moves = options.lodGroup != value.lodGroup || options.lodGroupLevel != value.lodGroupLevel || options.minLodLevel != value.minLodLevel;
    lodGroups.set(group, value);
    if (moves) {
        noteLodGroups();
    }
}

const LodGroups3D::Options& RenderWorld3D::getLodGroup(LodGroup3D group) const {
    return lodGroups.get(group).options;
}

math::Sphere3D RenderWorld3D::getLodGroupBounds(LodGroup3D group) {
    updateLodGroups();
    return lodGroups.get(group).bounds;
}

std::uint32_t RenderWorld3D::getLodGroupLevel(LodGroup3D group) const {
    return lodGroups.get(group).level;
}

void RenderWorld3D::joinLodGroup(MeshInstance3D instance, const LodGroups3D::Membership& value) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    if (lodGroups.getMembership(instance.slot) != value) {
        lodGroups.join(instance.slot, value);
        reshown.add(place);
    }
}

LodGroups3D::Membership RenderWorld3D::getMembership(MeshInstance3D instance) const {
    static_cast<void>(placeOf(instance));
    return lodGroups.getMembership(instance.slot);
}

void RenderWorld3D::noteLodGroups() {
    for (std::uint32_t place = 0; place < meshes.size(); ++place) {
        if (lodGroups.getMembership(instanceSlots.slotOfPlace[place]).group.isValid()) {
            reshown.add(place);
        }
    }
}

void RenderWorld3D::updateLodGroups() {
    lodGroups.update([this](std::uint32_t slot) -> const math::Sphere3D& { return bounds[instanceSlots.getPlace(slot)]; });
}

// The blocks that wait for a new order take another placement in each frame, so copies that stopped moving end up in blocks of neighbors.
void RenderWorld3D::prepareCopyBlocks(std::size_t minCopies) {
    for (const std::uint32_t place : blocked.list) {
        Batch& batch = batches[place];
        if (batch.blocks.isWaiting() && !batch.blocksBehind) {
            batch.blocks.place(batch.copies, meshes[place].getSphere());
        }
    }

    for (const std::uint32_t place : changed.list) {
        Batch& batch = batches[place];
        if (!batch.blocksBehind) {
            continue;
        }

        batch.blocksBehind = false;
        const Mesh3D& mesh = meshes[place];
        const bool holds = batch.batched && !batch.written && batch.shown > 0 && !mesh.isSkinned() && !mesh.hasMorphTargets();
        if (holds && (!mesh.getLods().empty() || batch.shown >= minCopies)) {
            batch.blocks.place(batch.copies, mesh.getSphere());
            blocked.add(place);
        } else {
            batch.blocks.clear();
            blocked.remove(place);
        }
    }
}

bool RenderWorld3D::Instances::drawsBlocks(std::size_t place) const noexcept {
    // clang-format off
    return !batches[place].blocks.isEmpty() && std::ranges::none_of(materials[place], [](const Material3D& material) {
        const Material3D::Options& options = material.getOptions();
        return options.overlay || options.alphaMode == Material3D::AlphaMode::Blend || Material3D::isTransmissive(options);
    });
    // clang-format on
}

std::uint32_t RenderWorld3D::Instances::getFirstRecord(std::size_t place, const CopyBlocks3D::Block& block) const noexcept {
    const std::uint32_t straight = batches[place].blocks.getStraightCount();
    const bool flips = block.first >= straight;
    const std::uint32_t before = flips != isMirrored(place) ? getCopyCount(place, false) : 0U;
    return before + block.first - (flips ? straight : 0U);
}

ClipGroup3D RenderWorld3D::addClipGroup(const ClipGroups3D::Options& options) {
    checkThread();
    return clips.add(options);
}

void RenderWorld3D::removeClipGroup(ClipGroup3D group) {
    checkThread();
    clips.remove(group);
}

bool RenderWorld3D::containsClipGroup(ClipGroup3D group) const noexcept {
    return clips.contains(group);
}

void RenderWorld3D::setClipGroup(ClipGroup3D group, const ClipGroups3D::Options& value) {
    checkThread();
    clips.set(group, value);
}

const ClipGroups3D::Options& RenderWorld3D::getClipGroup(ClipGroup3D group) const {
    return clips.get(group);
}

void RenderWorld3D::joinClipGroup(MeshInstance3D instance, ClipGroup3D group) {
    checkThread();
    const std::uint32_t place = placeOf(instance);
    clips.checkMember(group);
    if (clipGroups[place] == group) {
        return;
    }

    clipGroups[place] = group;
    changed.add(place);
}

ClipGroup3D RenderWorld3D::getJoinedClipGroup(MeshInstance3D instance) const {
    const ClipGroup3D group = clipGroups[placeOf(instance)];
    return clips.contains(group) ? group : ClipGroup3D{};
}

void RenderWorld3D::clearChanged() noexcept {
    for (const std::uint32_t place : changed.list) {
        changed.entryOfPlace[place] = Places::kAbsent;
        teleported[place] = 0;
    }

    for (const std::uint32_t place : reshown.list) {
        reshown.entryOfPlace[place] = Places::kAbsent;
    }

    changed.list.clear();
    reshown.list.clear();
    clips.keepFrames();
    clearedClips = clips.getVersion();
}

void RenderWorld3D::setTime(double value) {
    checkThread();
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The time of a render world must be a finite number of seconds.");
    }

    time = value;
}

void RenderWorld3D::setTimeScale(float value) {
    checkThread();
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument("The time scale of a render world must be a finite number of 0 or more.");
    }

    timeScale = value;
}

void RenderWorld3D::setEnvironmentRotation(const math::Quat& value) {
    checkThread();
    const float length = value.getLength();
    if (!std::isfinite(length) || std::abs(length - 1.0F) > lighting3d::Environment3D::kRotationTolerance) {
        throw std::invalid_argument("The environment rotation of a render world must be a quaternion of length one.");
    }

    environmentRotation = value;
}

void RenderWorld3D::advanceTime(double seconds) noexcept {
    time += seconds * static_cast<double>(timeScale);
}

std::uint32_t RenderWorld3D::placeOf(MeshInstance3D instance) const {
    if (!contains(instance)) {
        throw std::invalid_argument("The mesh instance is not in this render world, since it was removed or belongs to another world.");
    }

    return instanceSlots.getPlace(instance.slot);
}

std::uint32_t RenderWorld3D::placeOf(LightInstance3D light) const {
    if (!containsLight(light)) {
        throw std::invalid_argument("The light is not in this render world, since it was removed or belongs to another world.");
    }

    return lightSlots.getPlace(light.slot);
}

std::uint32_t RenderWorld3D::placeOf(DecalInstance3D decal) const {
    if (!containsDecal(decal)) {
        throw std::invalid_argument("The decal is not in this render world, since it was removed or belongs to another world.");
    }

    return decalSlots.getPlace(decal.slot);
}

std::uint32_t RenderWorld3D::placeOf(ReflectionProbeInstance3D probe) const {
    if (!containsReflectionProbe(probe)) {
        throw std::invalid_argument("The reflection probe is not in this render world, since it was removed or belongs to another world.");
    }

    return reflectionProbeSlots.getPlace(probe.slot);
}

std::uint32_t RenderWorld3D::placeOf(LightProbeGridInstance3D grid) const {
    if (!containsLightProbeGrid(grid)) {
        throw std::invalid_argument("The grid of light probes is not in this render world, since it was removed or belongs to another world.");
    }

    return lightProbeGridSlots.getPlace(grid.slot);
}

std::uint32_t RenderWorld3D::placeOf(FogVolumeInstance3D volume) const {
    if (!containsFogVolume(volume)) {
        throw std::invalid_argument("The volume of fog is not in this render world, since it was removed or belongs to another world.");
    }

    return fogVolumeSlots.getPlace(volume.slot);
}

std::uint32_t RenderWorld3D::placeOf(OccluderInstance3D occluder) const {
    if (!containsOccluder(occluder)) {
        throw std::invalid_argument("The occluder is not in this render world, since it was removed or belongs to another world.");
    }

    return occluderSlots.getPlace(occluder.slot);
}

RenderWorld3D::Occluder RenderWorld3D::placeOccluder(const OccluderOptions& value) {
    if (!isFinite(value.transform)) {
        throw std::invalid_argument("The transform of an occluder must hold finite numbers.");
    }

    if (!std::isfinite(value.size.x) || !std::isfinite(value.size.y) || value.size.x <= 0.0F || value.size.y <= 0.0F) {
        throw std::invalid_argument("The size of an occluder must have finite sides above 0.");
    }

    Occluder occluder{.transform = value.transform, .mesh = value.mesh, .layers = value.layers};
    if (!occluder.mesh) {
        occluder.transform = value.transform * math::Mat4::compose({}, math::Quat::identity(), {value.size.x, value.size.y, 1.0F});
        occluder.mesh = OccluderMesh3D::getSquare();
    }

    occluder.bounds = placeBounds(occluder.mesh->getBounds(), occluder.transform);
    return occluder;
}

// A transform that equals the one the instance holds is no change, so a world whose transforms are all handed over in every frame sends the GPU only those of the instances that moved.
void RenderWorld3D::placeTransform(std::uint32_t place, const math::Mat4& value) {
    if (transforms[place] == value) {
        return;
    }

    transforms[place] = value;
    placeInstance(place);
    changed.add(place);
}

// The sphere of an instance follows its mesh, its copies and its transform, and the one of its group follows it.
void RenderWorld3D::placeInstance(std::uint32_t place) noexcept {
    bounds[place] = batches[place].written ? batches[place].bounds : placeBounds(getLocalBounds(place), transforms[place]);
    lodGroups.move(instanceSlots.slotOfPlace[place]);
}

// The image of the world gives the vertices of such a mesh a palette or weights, those of the target of its motion for a mesh that keeps it.
bool RenderWorld3D::isDeformed(const Mesh3D& mesh) noexcept {
    return mesh.isSkinned() || mesh.hasMorphTargets() || mesh.getDeformation().keepsMotion;
}

// An instance that takes a mesh starts from the identity of every joint and no weight on any target, with a new version, and joins the deformed places while its mesh has a skin, morph targets or a motion. The arrays keep their room, so a mesh of as many joints and targets allocates nothing.
void RenderWorld3D::resetDeformation(std::uint32_t place) {
    const Mesh3D::Deformation& deformation = meshes[place].getDeformation();
    std::vector<float>& palette = palettes[place];
    palette.resize(static_cast<std::size_t>(deformation.jointCount) * animation3d::Skin3D::kRowFloats);
    for (std::size_t joint = 0; joint < deformation.jointCount; ++joint) {
        float* row = palette.data() + joint * animation3d::Skin3D::kRowFloats;
        std::ranges::fill(std::span(row, animation3d::Skin3D::kRowFloats), 0.0F);
        row[0] = 1.0F;
        row[5] = 1.0F;
        row[10] = 1.0F;
    }

    morphWeights[place].assign(deformation.morphTargetCount, 0.0F);
    deformVersions[place] = ++lastDeformVersion;
    if (isDeformed(meshes[place])) {
        deformed.add(place);
    } else {
        deformed.remove(place);
    }
}

// A palette may hold more joints than the vertices of the mesh name, such as the palette of a whole skin for a mesh that only some of its joints move, and the mesh takes the joints it names.
std::uint32_t RenderWorld3D::placeSkinned(MeshInstance3D instance, std::size_t joints) const {
    const std::uint32_t place = placeOf(instance);
    const std::uint32_t count = meshes[place].getDeformation().jointCount;
    if (count == 0) {
        throw std::invalid_argument("The mesh of the instance has no skin, so it takes no palette.");
    }

    if (joints < count) {
        throw std::invalid_argument(std::format("The mesh of the instance takes a palette of at least {} matrices, one for each joint up to the last that its vertices name, while {} were given.", count, joints));
    }

    return place;
}

// A pose that rests gives its mesh the palette that it holds already, which neither goes to the GPU again nor wakes the shadows and the light probes that follow the mesh.
void RenderWorld3D::takePalette(std::uint32_t place, std::span<const float> rows) {
    if (!std::ranges::equal(rows, palettes[place])) {
        std::ranges::copy(rows, palettes[place].begin());
        placeDeformation(place);
    }
}

// A new palette or new weights take a version of their own, which the renderer reads to send them, and the bounds follow them.
void RenderWorld3D::placeDeformation(std::uint32_t place) {
    deformVersions[place] = ++lastDeformVersion;
    placeInstance(place);
}

void RenderWorld3D::Places::add(std::uint32_t place) {
    if (entryOfPlace[place] != kAbsent) {
        return;
    }

    entryOfPlace[place] = static_cast<std::uint32_t>(list.size());
    list.push_back(place);
}

// The last entry of the list takes the entry of the place, so the list keeps each place once.
void RenderWorld3D::Places::remove(std::uint32_t place) noexcept {
    const std::uint32_t entry = entryOfPlace[place];
    if (entry == kAbsent) {
        return;
    }

    const std::uint32_t moved = list.back();
    list[entry] = moved;
    entryOfPlace[moved] = entry;
    list.pop_back();
    entryOfPlace[place] = kAbsent;
}

void RenderWorld3D::moveInstance(std::uint32_t from, std::uint32_t to) noexcept {
    meshes[to] = std::move(meshes[from]);
    materials[to] = std::move(materials[from]);
    transforms[to] = transforms[from];
    scales[to] = scales[from];
    sheared[to] = sheared[from];
    placements[to] = placements[from];
    bounds[to] = bounds[from];
    contours[to] = contours[from];
    tints[to] = tints[from];
    customData[to] = customData[from];
    attributes[to] = std::move(attributes[from]);
    lightMapPlaces[to] = lightMapPlaces[from];
    layers[to] = layers[from];
    stencils[to] = stencils[from];
    castsShadows[to] = castsShadows[from];
    receivesShadows[to] = receivesShadows[from];
    shadowOnly[to] = shadowOnly[from];
    culled[to] = culled[from];
    visible[to] = visible[from];
    awaitsPipelines[to] = awaitsPipelines[from];
    drawn[to] = drawn[from];
    teleported[to] = teleported[from];
    drawDistances[to] = drawDistances[from];
    arrivals[to] = arrivals[from];
    lodBiases[to] = lodBiases[from];
    sortPoints[to] = sortPoints[from];
    lodLevels[to] = lodLevels[from];
    batches[to] = std::move(batches[from]);
    palettes[to] = std::move(palettes[from]);
    morphWeights[to] = std::move(morphWeights[from]);
    deformVersions[to] = deformVersions[from];
    dualQuaternions[to] = dualQuaternions[from];
    outlines[to] = outlines[from];
    splats[to] = std::move(splats[from]);
    clipGroups[to] = clipGroups[from];
    instanceSlots.move(from, to);
}

void RenderWorld3D::checkDrawDistance(float minDistance, float maxDistance) {
    if (!(std::isfinite(minDistance) && minDistance >= 0.0F && !std::isnan(maxDistance) && maxDistance >= minDistance)) {
        throw std::invalid_argument("The draw distances of a mesh instance must be numbers of 0 or more, the least finite and at most the most.");
    }
}

void RenderWorld3D::checkLodBias(float value) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument("The bias of the levels of detail of a mesh instance must be a finite number above 0.");
    }
}

void RenderWorld3D::checkSortPoint(const std::optional<math::Vec3>& value) {
    if (value && !value->isFinite()) {
        throw std::invalid_argument("The sort point of a mesh instance needs finite numbers.");
    }
}

// The same floats and the same kept scale always make the same matrix, so an instance whose position and rotation hold still keeps its transform.
math::Mat4 RenderWorld3D::composeTransform(std::span<const float> values, math::Vec3 scale, float factor) {
    const math::Vec3 position = math::Vec3{values[0], values[1], values[2]} * factor;
    const math::Quat rotation{values[3], values[4], values[5], values[6]};
    return math::Mat4::compose(position, rotation.getNormalized(), scale * factor);
}

// The scale is the length of each column of the linear part, with a negative scale on x for a mirrored matrix as `Mat4::decompose` gives it, and 0 for an axis that the matrix flattens. A matrix whose axes do not meet at right angles, or that is not affine, holds more than a position, a rotation and a scale, so it counts as sheared.
RenderWorld3D::Scale RenderWorld3D::measureScale(const math::Mat4& value) noexcept {
    const math::Mat3 linear = value.getLinear();
    const std::array<math::Vec3, 3> axes{linear.getColumn(0), linear.getColumn(1), linear.getColumn(2)};
    const math::Vec3 scale{axes[0].getLength(), axes[1].getLength(), axes[2].getLength()};
    const bool square = isSquare(axes[0], axes[1], scale.x * scale.y) && isSquare(axes[0], axes[2], scale.x * scale.z) && isSquare(axes[1], axes[2], scale.y * scale.z);
    return {.axes = linear.getDeterminant() < 0.0F ? math::Vec3{-scale.x, scale.y, scale.z} : scale, .sheared = !value.isAffine() || !square};
}

// Keeps the scale of a matrix that the app hands over. The world reads it only from the matrices that the app gives, never from those it composed, so the scale it keeps never drifts, and it marks a shear, so `writeTransforms` refuses the instance instead of dropping it.
void RenderWorld3D::holdScale(std::uint32_t place, const math::Mat4& value) noexcept {
    const Scale scale = measureScale(value);
    scales[place] = scale.axes;
    sheared[place] = scale.sheared ? 1 : 0;
    placements[place].factor = 0.0F;
}

// Two axes meet at a right angle when their dot product is a negligible share of the product of their lengths.
bool RenderWorld3D::isSquare(math::Vec3 first, math::Vec3 second, float lengths) noexcept {
    return std::abs(math::Vec3::dot(first, second)) <= kShearTolerance * lengths;
}

void RenderWorld3D::checkPlacement(std::span<const float> values) {
    const math::Vec3 position{values[0], values[1], values[2]};
    const float length = math::Quat{values[3], values[4], values[5], values[6]}.getLength();
    if (!position.isFinite() || !std::isfinite(length) || length <= 0.0F) {
        throw std::invalid_argument("Placing mesh instances takes finite positions and rotations that are not zero.");
    }
}

void RenderWorld3D::checkOutline(const std::optional<Outline>& value) {
    if (!value) {
        return;
    }

    const math::Color& color = value->color;
    const math::Color hidden = value->hiddenColor.value_or(color);
    for (const float channel : std::array{color.r, color.g, color.b, color.a, hidden.r, hidden.g, hidden.b, hidden.a}) {
        if (!(channel >= 0.0F && channel <= 1.0F)) {
            throw std::invalid_argument("The colors of the outline of a mesh instance must have channels from 0 to 1.");
        }
    }

    if (!(std::isfinite(value->width) && value->width > 0.0F && value->width <= kMaxOutlineWidth)) {
        throw std::invalid_argument(std::format("The width of the outline of a mesh instance must be a number of points above 0 and at most {}.", kMaxOutlineWidth));
    }

    if (!(value->hiddenOpacity >= 0.0F && value->hiddenOpacity <= 1.0F)) {
        throw std::invalid_argument("The hidden opacity of the outline of a mesh instance must be a number from 0 to 1, the share of the outline that shows where the instance lies behind other surfaces.");
    }

    if (!(value->glow >= 0.0F && value->glow <= kMaxOutlineGlow)) {
        throw std::invalid_argument(std::format("The glow of the outline of a mesh instance must be a number of points from 0 to {}.", kMaxOutlineGlow));
    }

    if (!(value->pulse >= 0.0F && value->pulse <= kMaxOutlinePulse)) {
        throw std::invalid_argument(std::format("The pulse of the outline of a mesh instance must be from 0 to {} times a second.", kMaxOutlinePulse));
    }
}

// The sphere follows the matrix, and its radius grows by the longest axis that the matrix scales.
math::Sphere3D RenderWorld3D::placeBounds(const math::Sphere3D& local, const math::Mat4& transform) noexcept {
    const math::Vec4 center = transform * math::Vec4::fromVec3(local.center, 1.0F);
    const float scaleX = transform.getColumn(0).getXyz().getLength();
    const float scaleY = transform.getColumn(1).getXyz().getLength();
    const float scaleZ = transform.getColumn(2).getXyz().getLength();
    const float scale = std::max({scaleX, scaleY, scaleZ});
    return {.center = center.getXyz(), .radius = local.radius * scale};
}

// The sphere of a batch takes the sphere of every copy of the mesh as it was made, so a palette or morph weights that move the sphere of the mesh grow it by how far they move that sphere, scaled by the longest axis of a copy, which holds the moved sphere of every copy without a pass over the copies.
math::Sphere3D RenderWorld3D::getLocalBounds(std::uint32_t place) const noexcept {
    const math::Sphere3D mesh = getMeshSphere(place);
    const Batch& batch = batches[place];
    if (!batch.batched) {
        return mesh;
    }

    const math::Sphere3D& made = meshes[place].getSphere();
    const float shift = math::Vec3::distance(mesh.center, made.center) + std::max(mesh.radius - made.radius, 0.0F);
    return {.center = batch.bounds.center, .radius = batch.bounds.radius + batch.scale * shift};
}

// The sphere of a batch centers on the box around the spheres of its copies and reaches the farthest of them, which culls the whole batch as one instance.
void RenderWorld3D::placeBatch(std::uint32_t place) {
    Batch& batch = batches[place];
    batch.batched = true;
    batch.blocksBehind = true;
    ++batch.revision;
    measureBatch(place);
    if (holdsAttributes(place) || attributed.entryOfPlace[place] != Places::kAbsent) {
        placeAttributes(place);
    }

    placeInstance(place);
    changed.add(place);
}

void RenderWorld3D::measureBatch(std::uint32_t place) noexcept {
    Batch& batch = batches[place];
    const std::vector<math::Mat4>& matrices = batch.copies.transforms;
    const math::Sphere3D& mesh = meshes[place].getSphere();
    batch.scale = 0.0F;
    batch.shown = 0;
    batch.mirrored = 0;
    math::Vec3 lowest{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec3 highest = -lowest;
    for (std::size_t index = 0; index < matrices.size(); ++index) {
        if (!batch.copies.isVisible(index)) {
            continue;
        }

        const math::Mat4& copy = matrices[index];
        const math::Sphere3D placed = placeBounds(mesh, copy);
        batch.scale = std::max({batch.scale, copy.getColumn(0).getXyz().getLength(), copy.getColumn(1).getXyz().getLength(), copy.getColumn(2).getXyz().getLength()});
        ++batch.shown;
        batch.mirrored += copy.getLinear().getDeterminant() < 0.0F ? 1U : 0U;
        lowest = math::Vec3::min(lowest, placed.center - math::Vec3{placed.radius, placed.radius, placed.radius});
        highest = math::Vec3::max(highest, placed.center + math::Vec3{placed.radius, placed.radius, placed.radius});
    }

    batch.bounds = {};
    if (batch.shown > 0) {
        const math::Vec3 center = (lowest + highest) * 0.5F;
        float radius = 0.0F;
        for (std::size_t index = 0; index < matrices.size(); ++index) {
            if (batch.copies.isVisible(index)) {
                const math::Sphere3D placed = placeBounds(mesh, matrices[index]);
                radius = std::max(radius, (placed.center - center).getLength() + placed.radius);
            }
        }

        batch.bounds = {.center = center, .radius = radius};
    }

    if (batch.written) {
        batch.scale = 1.0F;
        batch.shown = static_cast<std::uint32_t>(batch.written->count);
        batch.bounds = {.center = batch.written->bounds.getCenter(), .radius = batch.written->bounds.getHalfExtents().getLength()};
    }
}

// The sphere of the mesh in the space of the mesh, or for a skinned mesh the smallest sphere around the box of the spheres of its joints carried by its palette, grown by the farthest that the morph weights of the instance move a vertex. A vertex in the pose is a blend of its places under each of its joints, so it stays inside the spheres of its joints.
math::Sphere3D RenderWorld3D::getMeshSphere(std::uint32_t place) const noexcept {
    const Mesh3D& mesh = meshes[place];
    const std::span<const float> reaches = mesh.getMorphReaches();
    const std::span<const float> weights = morphWeights[place];
    float reach = 0.0F;
    for (std::size_t target = 0; target < reaches.size(); ++target) {
        reach += std::abs(weights[target]) * reaches[target];
    }

    if (!mesh.isSkinned()) {
        return {.center = mesh.getSphere().center, .radius = mesh.getSphere().radius + reach};
    }

    const std::span<const float> rows = palettes[place];
    constexpr float kFar = std::numeric_limits<float>::max();
    math::Box3D box{{kFar, kFar, kFar}, {-kFar, -kFar, -kFar}};
    for (const Mesh3D::JointBounds& joint : mesh.getJointBounds()) {
        const math::Sphere3D carried = carrySphere(rows, joint, reach);
        const math::Vec3 extent{carried.radius, carried.radius, carried.radius};
        box.min = math::Vec3::min(box.min, carried.center - extent);
        box.max = math::Vec3::max(box.max, carried.center + extent);
    }

    const math::Vec3 center = (box.min + box.max) * 0.5F;
    float radius = 0.0F;
    for (const Mesh3D::JointBounds& joint : mesh.getJointBounds()) {
        const math::Sphere3D carried = carrySphere(rows, joint, reach);
        radius = std::max(radius, math::Vec3::distance(center, carried.center) + carried.radius);
    }

    return {.center = center, .radius = radius};
}

// The rows of the matrix of the joint carry the center of its sphere, and its radius grows by the reach of the morph targets and the longest axis that the matrix scales.
math::Sphere3D RenderWorld3D::carrySphere(std::span<const float> rows, const Mesh3D::JointBounds& joint, float reach) noexcept {
    const float* row = rows.data() + static_cast<std::size_t>(joint.joint) * animation3d::Skin3D::kRowFloats;
    const math::Vec3 point = joint.sphere.center;
    const math::Vec3 center{row[0] * point.x + row[1] * point.y + row[2] * point.z + row[3], row[4] * point.x + row[5] * point.y + row[6] * point.z + row[7], row[8] * point.x + row[9] * point.y + row[10] * point.z + row[11]};
    const float scaleX = math::Vec3{row[0], row[4], row[8]}.getLength();
    const float scaleY = math::Vec3{row[1], row[5], row[9]}.getLength();
    const float scaleZ = math::Vec3{row[2], row[6], row[10]}.getLength();
    return {.center = center, .radius = (joint.sphere.radius + reach) * std::max({scaleX, scaleY, scaleZ})};
}

void RenderWorld3D::checkTransform(const math::Mat4& value) {
    if (!isFinite(value)) {
        throw std::invalid_argument("The transform of a mesh instance must hold finite numbers.");
    }
}

void RenderWorld3D::checkAxes(math::Vec3 x, math::Vec3 y, math::Vec3 z) {
    if (x.getLengthSquared() == 0.0F || y.getLengthSquared() == 0.0F || z.getLengthSquared() == 0.0F) {
        throw std::invalid_argument("A joint of the palette of a mesh instance that bends by dual quaternions scales an axis to zero, which holds no rotation. Bend the instance by matrices, or keep every joint at a scale above zero.");
    }
}

void RenderWorld3D::checkMatrices(std::span<const math::Mat4> matrices) {
    for (const math::Mat4& matrix : matrices) {
        checkAxes(matrix.getColumn(0).getXyz(), matrix.getColumn(1).getXyz(), matrix.getColumn(2).getXyz());
    }
}

void RenderWorld3D::checkRows(std::span<const float> rows) {
    for (std::size_t first = 0; first + animation3d::Skin3D::kRowFloats <= rows.size(); first += animation3d::Skin3D::kRowFloats) {
        const float* row = rows.data() + first;
        checkAxes({row[0], row[4], row[8]}, {row[1], row[5], row[9]}, {row[2], row[6], row[10]});
    }
}

bool RenderWorld3D::isFinite(const math::Mat4& value) noexcept {
    for (std::size_t column = 0; column < 4; ++column) {
        const math::Vec4 values = value.getColumn(column);
        if (!(std::isfinite(values.x) && std::isfinite(values.y) && std::isfinite(values.z) && std::isfinite(values.w))) {
            return false;
        }
    }
    return true;
}

void RenderWorld3D::checkMaterials(const std::vector<Material3D>& value) {
    if (value.empty()) {
        throw std::invalid_argument("A mesh instance needs at least one material.");
    }

    for (std::size_t index = 0; index < value.size(); ++index) {
        if (!value[index].isValid()) {
            throw std::invalid_argument(std::format("The material {} of a mesh instance is empty, so make each material before the instance takes it.", index + 1));
        }
    }
}

// The rotation keeps its turn at a length of 1.
RenderWorld3D::DecalOptions RenderWorld3D::checkDecal(const DecalOptions& value) {
    if (!value.position.isFinite()) {
        throw std::invalid_argument("The position of a decal must hold finite numbers.");
    }

    const math::Quat& rotation = value.rotation;
    const float length = std::sqrt(rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z + rotation.w * rotation.w);
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The rotation of a decal must be a finite quaternion longer than 0.");
    }

    if (!value.size.isFinite() || !(value.size.x > 0.0F && value.size.y > 0.0F && value.size.z > 0.0F)) {
        throw std::invalid_argument("The size of a decal must be a finite width, height and depth in meters above 0.");
    }

    math::ColorCheck::check(value.color, "color", "a decal");
    math::ColorCheck::check(value.emissiveColor, "emissiveColor", "a decal");
    for (const math::Color& color : {value.color, value.emissiveColor}) {
        if (color.r < 0.0F || color.g < 0.0F || color.b < 0.0F || color.a < 0.0F) {
            throw std::invalid_argument("The colors of a decal must hold numbers of 0 or more.");
        }
    }

    if (value.color.a > 1.0F) {
        throw std::invalid_argument("The alpha of the color of a decal is the share by which it covers a surface, so it must run from 0 to 1.");
    }

    if (!std::isfinite(value.emissiveStrength) || value.emissiveStrength < 0.0F) {
        throw std::invalid_argument("The emissive strength of a decal must be a finite number of 0 or more.");
    }

    if (!std::isfinite(value.normalScale)) {
        throw std::invalid_argument("The normal scale of a decal must be a finite number.");
    }

    for (const std::optional<float>& share : {value.metallic, value.roughness}) {
        if (share && !(*share >= 0.0F && *share <= 1.0F)) {
            throw std::invalid_argument("The metallic share and the roughness of a decal must run from 0 to 1.");
        }
    }

    const math::Rect2D& region = value.region;
    const bool placed = std::isfinite(region.x) && std::isfinite(region.y) && std::isfinite(region.width) && std::isfinite(region.height);
    if (!placed || region.width <= 0.0F || region.height <= 0.0F) {
        throw std::invalid_argument("The region of a decal must have a finite place and a finite width and height above 0, in shares of its textures.");
    }

    if (!(value.maxAngle > 0.0F && math::AngleLimit::halfTurn().holds(value.maxAngle)) || !(value.fadeAngle >= 0.0F && value.fadeAngle <= value.maxAngle)) {
        throw std::invalid_argument("The largest angle of a decal must be above 0 and at most pi radians, and its fade from 0 to that angle.");
    }

    if (!(value.maxDistance > 0.0F) || !std::isfinite(value.fadeDistance) || value.fadeDistance < 0.0F) {
        throw std::invalid_argument("The largest distance of a decal must be a number of meters above 0, and its fade a finite number of meters of 0 or more.");
    }

    for (const graphics::Texture* texture : {&value.baseColorTexture, &value.normalTexture, &value.ormTexture, &value.emissiveTexture}) {
        if (!texture->isValid()) {
            continue;
        }

        if (texture->getType() != gpu::Device::TextureType::Flat) {
            throw std::invalid_argument("The textures of a decal must be flat images. Name the part of a sheet that a decal shows with its region.");
        }

        texture->getResource()->requireFilterable("The texture of a decal");
    }

    DecalOptions checked = value;
    checked.rotation = {rotation.x / length, rotation.y / length, rotation.z / length, rotation.w / length};
    return checked;
}

std::pair<std::uint32_t, std::uint32_t> RenderWorld3D::Slots::claim(std::uint32_t place) {
    std::uint32_t slot = 0;
    if (freeSlots.empty()) {
        slot = static_cast<std::uint32_t>(placeOfSlot.size());
        placeOfSlot.push_back(kFreeSlot);
        generationOfSlot.push_back(1);
    } else {
        slot = freeSlots.back();
        freeSlots.pop_back();
    }

    slotOfPlace.push_back(slot);
    placeOfSlot[slot] = place;
    return {slot, generationOfSlot[slot]};
}

// A new generation keeps the old handle from naming the entry that takes the slot later, and 0 stays the generation of no entry.
void RenderWorld3D::Slots::release(std::uint32_t slot) {
    slotOfPlace.pop_back();
    placeOfSlot[slot] = kFreeSlot;
    std::uint32_t& generation = generationOfSlot[slot];
    generation = generation == 0xFFFFFFFFU ? 1 : generation + 1;
    freeSlots.push_back(slot);
}

void RenderWorld3D::Slots::move(std::uint32_t from, std::uint32_t to) noexcept {
    slotOfPlace[to] = slotOfPlace[from];
    placeOfSlot[slotOfPlace[to]] = to;
}

bool RenderWorld3D::Slots::contains(std::uint32_t slot, std::uint32_t generation) const noexcept {
    return slot < placeOfSlot.size() && placeOfSlot[slot] != kFreeSlot && generationOfSlot[slot] == generation;
}

} // namespace haylen::graphics3d
