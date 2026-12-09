#include "haylen/3d/graphics/RenderWorld3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

MeshInstance3D RenderWorld3D::add(const InstanceOptions& options) {
    if (!options.mesh.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    checkMaterials(options.materials);
    checkTransform(options.transform);
    checkDrawDistance(options.minDistance, options.maxDistance);
    checkLodBias(options.lodBias);

    const auto place = static_cast<std::uint32_t>(meshes.size());
    meshes.push_back(options.mesh);
    materials.push_back(options.materials);
    transforms.push_back(options.transform);
    scales.emplace_back();
    sheared.push_back(0);
    bounds.push_back(placeBounds(options.mesh.getSphere(), options.transform));
    tints.push_back(options.tint);
    layers.push_back(options.layers);
    castsShadows.push_back(options.castsShadows ? 1 : 0);
    visible.push_back(options.visible ? 1 : 0);
    teleported.push_back(0);
    drawDistances.push_back({options.minDistance, options.maxDistance});
    lodBiases.push_back(options.lodBias);
    lodLevels.push_back(0);
    batches.emplace_back();
    changedEntryOfPlace.push_back(kUnchanged);
    holdScale(place, options.transform);
    const auto [slot, generation] = instanceSlots.claim(place);
    markChanged(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::remove(MeshInstance3D instance) {
    if (!contains(instance)) {
        return;
    }

    // The last instance moves into the place that the removed one leaves, so the arrays stay contiguous.
    const std::uint32_t place = instanceSlots.getPlace(instance.slot);
    const auto last = static_cast<std::uint32_t>(meshes.size() - 1);
    unmarkChanged(place);
    if (place != last) {
        unmarkChanged(last);
        moveInstance(last, place);
        markChanged(place);
    }

    meshes.pop_back();
    materials.pop_back();
    transforms.pop_back();
    scales.pop_back();
    sheared.pop_back();
    bounds.pop_back();
    tints.pop_back();
    layers.pop_back();
    castsShadows.pop_back();
    visible.pop_back();
    teleported.pop_back();
    drawDistances.pop_back();
    lodBiases.pop_back();
    lodLevels.pop_back();
    batches.pop_back();
    changedEntryOfPlace.pop_back();
    instanceSlots.release(instance.slot);
}

bool RenderWorld3D::contains(MeshInstance3D instance) const noexcept {
    return instance.isValid() && instanceSlots.contains(instance.slot, instance.generation);
}

void RenderWorld3D::setTransform(MeshInstance3D instance, const math::Mat4& value) {
    const std::uint32_t place = placeOf(instance);
    checkTransform(value);
    holdScale(place, value);
    placeTransform(place, value);
}

void RenderWorld3D::teleport(MeshInstance3D instance, const math::Mat4& value) {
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
        placeTransform(place, composeTransform(values.subspan(index * kTransformFloats, kTransformFloats), scales[place], options.scale));
    }
}

void RenderWorld3D::setMesh(MeshInstance3D instance, const Mesh3D& value) {
    const std::uint32_t place = placeOf(instance);
    if (!value.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    meshes[place] = value;
    if (batches[place].batched) {
        placeBatch(place, std::move(batches[place].transforms), std::move(batches[place].tints));
        return;
    }

    bounds[place] = placeBounds(value.getSphere(), transforms[place]);
}

void RenderWorld3D::setMaterials(MeshInstance3D instance, std::vector<Material3D> value) {
    const std::uint32_t place = placeOf(instance);
    checkMaterials(value);
    materials[place] = std::move(value);
}

void RenderWorld3D::setTint(MeshInstance3D instance, math::Color value) {
    const std::uint32_t place = placeOf(instance);
    if (tints[place] == value) {
        return;
    }

    tints[place] = value;
    markChanged(place);
}

void RenderWorld3D::setLayers(MeshInstance3D instance, std::uint32_t value) {
    layers[placeOf(instance)] = value;
}

void RenderWorld3D::setCastsShadows(MeshInstance3D instance, bool value) {
    castsShadows[placeOf(instance)] = value ? 1 : 0;
}

void RenderWorld3D::setVisible(MeshInstance3D instance, bool value) {
    visible[placeOf(instance)] = value ? 1 : 0;
}

void RenderWorld3D::setDrawDistance(MeshInstance3D instance, float minDistance, float maxDistance) {
    const std::uint32_t place = placeOf(instance);
    checkDrawDistance(minDistance, maxDistance);
    drawDistances[place] = {minDistance, maxDistance};
}

void RenderWorld3D::setLodBias(MeshInstance3D instance, float value) {
    const std::uint32_t place = placeOf(instance);
    checkLodBias(value);
    lodBiases[place] = value;
}

math::Vec2 RenderWorld3D::getDrawDistance(MeshInstance3D instance) const {
    return drawDistances[placeOf(instance)];
}

float RenderWorld3D::getLodBias(MeshInstance3D instance) const {
    return lodBiases[placeOf(instance)];
}

std::uint32_t RenderWorld3D::getLodLevel(MeshInstance3D instance) const {
    return lodLevels[placeOf(instance)];
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::raycast(const math::Ray3D& ray, const RaycastOptions& options) const {
    std::optional<Hit> nearest{};
    float reach = ray.length;
    for (std::uint32_t place = 0; place < meshes.size(); ++place) {
        const Mesh3D& mesh = meshes[place];
        if (!mesh.isPickable() || (layers[place] & options.layers) == 0 || (visible[place] == 0 && !options.hidden)) {
            continue;
        }

        // The sphere around the instance turns most of them away before the ray enters the space of their mesh, and the sphere of each copy does the same inside a batch.
        if (missesSphere(ray, bounds[place], reach)) {
            continue;
        }

        const Batch& batch = batches[place];
        const MeshInstance3D instance{.slot = instanceSlots.slotOfPlace[place], .generation = instanceSlots.generationOfSlot[instanceSlots.slotOfPlace[place]]};
        const std::size_t copies = batch.batched ? batch.transforms.size() : 1;
        for (std::size_t copy = 0; copy < copies; ++copy) {
            const math::Mat4 transform = batch.batched ? transforms[place] * batch.transforms[copy] : transforms[place];
            if (batch.batched && missesSphere(ray, placeBounds(mesh.getSphere(), transform), reach)) {
                continue;
            }

            std::optional<Hit> hit = hitMesh(mesh, transform, ray, reach);
            if (!hit) {
                continue;
            }

            hit->instance = instance;
            hit->copy = static_cast<std::uint32_t>(copy);
            reach = hit->distance;
            nearest = hit;
        }
    }
    return nearest;
}

bool RenderWorld3D::missesSphere(const math::Ray3D& ray, const math::Sphere& sphere, float reach) noexcept {
    const math::Vec3 toCenter = sphere.center - ray.origin;
    const float along = math::Vec3::dot(toCenter, ray.direction);
    const float apart = toCenter.getLengthSquared() - along * along;
    return apart > sphere.radius * sphere.radius || along + sphere.radius < 0.0F || along - sphere.radius > reach;
}

std::optional<RenderWorld3D::Hit> RenderWorld3D::hitMesh(const Mesh3D& mesh, const math::Mat4& transform, const math::Ray3D& ray, float reach) {
    const math::Mat4 inverse = transform.getAffineInverse();
    const math::Vec3 origin = inverse.apply(ray.origin);
    const math::Vec3 end = inverse.apply(std::isfinite(reach) ? ray.at(reach) : ray.origin + ray.direction);
    const math::Vec3 span = end - origin;
    if (span.getLengthSquared() <= 0.0F) {
        return std::nullopt;
    }

    const math::Ray3D local{origin, span.getNormalized(), std::isfinite(reach) ? span.getLength() : std::numeric_limits<float>::infinity()};
    const std::optional<Mesh3D::Hit> found = mesh.raycast(local);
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

std::uint32_t RenderWorld3D::getLayers(MeshInstance3D instance) const {
    return layers[placeOf(instance)];
}

bool RenderWorld3D::isCastingShadows(MeshInstance3D instance) const {
    return castsShadows[placeOf(instance)] != 0;
}

bool RenderWorld3D::isVisible(MeshInstance3D instance) const {
    return visible[placeOf(instance)] != 0;
}

void RenderWorld3D::setBatch(MeshInstance3D instance, std::span<const math::Mat4> copies, std::span<const math::Color> copyTints) {
    const std::uint32_t place = placeOf(instance);
    if (copies.size() > kMaxBatchSize) {
        throw std::invalid_argument(std::format("A batch holds at most {} copies, not {}.", kMaxBatchSize, copies.size()));
    }

    if (!copyTints.empty() && copyTints.size() != copies.size()) {
        throw std::invalid_argument(std::format("A batch takes one tint for each copy or none, {} tints against {} copies.", copyTints.size(), copies.size()));
    }

    for (const math::Mat4& copy : copies) {
        checkTransform(copy);
    }

    for (const math::Color tint : copyTints) {
        if (!(std::isfinite(tint.r) && std::isfinite(tint.g) && std::isfinite(tint.b) && std::isfinite(tint.a))) {
            throw std::invalid_argument("The tints of a batch must hold finite numbers.");
        }
    }

    std::vector<math::Mat4> keptCopies = std::move(batches[place].transforms);
    std::vector<math::Color> keptTints = std::move(batches[place].tints);
    keptCopies.assign(copies.begin(), copies.end());
    keptTints.assign(copyTints.begin(), copyTints.end());
    placeBatch(place, std::move(keptCopies), std::move(keptTints));
}

void RenderWorld3D::setBatch(MeshInstance3D instance, std::span<const float> copies, std::span<const float> copyTints) {
    const std::uint32_t place = placeOf(instance);
    if (copies.size() % 16 != 0) {
        throw std::invalid_argument(std::format("A batch takes 16 floats for each copy, and {} floats are no whole number of copies.", copies.size()));
    }

    const std::size_t count = copies.size() / 16;
    if (count > kMaxBatchSize) {
        throw std::invalid_argument(std::format("A batch holds at most {} copies, not {}.", kMaxBatchSize, count));
    }

    if (!copyTints.empty() && copyTints.size() != count * 4) {
        throw std::invalid_argument(std::format("A batch takes 4 floats of tint for each copy or none, {} floats against {} copies.", copyTints.size(), count));
    }

    if (!std::ranges::all_of(copies, [](float value) { return std::isfinite(value); }) || !std::ranges::all_of(copyTints, [](float value) { return std::isfinite(value); })) {
        throw std::invalid_argument("The matrices and tints of a batch must hold finite numbers.");
    }

    std::vector<math::Mat4> keptCopies = std::move(batches[place].transforms);
    std::vector<math::Color> keptTints = std::move(batches[place].tints);
    keptCopies.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        std::ranges::copy(copies.subspan(index * 16, 16), keptCopies[index].values.begin());
    }

    keptTints.resize(copyTints.size() / 4);
    for (std::size_t index = 0; index < keptTints.size(); ++index) {
        keptTints[index] = {copyTints[index * 4], copyTints[index * 4 + 1], copyTints[index * 4 + 2], copyTints[index * 4 + 3]};
    }

    placeBatch(place, std::move(keptCopies), std::move(keptTints));
}

void RenderWorld3D::clearBatch(MeshInstance3D instance) {
    const std::uint32_t place = placeOf(instance);
    Batch& batch = batches[place];
    batch.transforms.clear();
    batch.tints.clear();
    batch.batched = false;
    ++batch.revision;
    bounds[place] = placeBounds(meshes[place].getSphere(), transforms[place]);
    markChanged(place);
}

bool RenderWorld3D::isBatched(MeshInstance3D instance) const {
    return batches[placeOf(instance)].batched;
}

const RenderWorld3D::Batch& RenderWorld3D::getBatch(MeshInstance3D instance) const {
    return batches[placeOf(instance)];
}

const math::Sphere& RenderWorld3D::getBounds(MeshInstance3D instance) const {
    return bounds[placeOf(instance)];
}

RenderWorld3D::Instances RenderWorld3D::getInstances() const noexcept {
    return {.meshes = meshes, .materials = materials, .transforms = transforms, .bounds = bounds, .tints = tints, .layers = layers, .castsShadows = castsShadows, .visible = visible, .slots = instanceSlots.slotOfPlace, .generations = instanceSlots.generationOfSlot, .teleported = teleported, .drawDistances = drawDistances, .lodBiases = lodBiases, .batches = batches};
}

LightInstance3D RenderWorld3D::addLight(const LightOptions& options) {
    const LightOptions checked = checkLight(options);
    const auto place = static_cast<std::uint32_t>(lights.size());
    lights.push_back(checked);
    const auto [slot, generation] = lightSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeLight(LightInstance3D light) {
    if (!containsLight(light)) {
        return;
    }

    // The last light moves into the place that the removed one leaves, so the array stays contiguous.
    const std::uint32_t place = lightSlots.getPlace(light.slot);
    const auto last = static_cast<std::uint32_t>(lights.size() - 1);
    if (place != last) {
        lights[place] = lights[last];
        lightSlots.move(last, place);
    }

    lights.pop_back();
    lightSlots.release(light.slot);
}

bool RenderWorld3D::containsLight(LightInstance3D light) const noexcept {
    return light.isValid() && lightSlots.contains(light.slot, light.generation);
}

void RenderWorld3D::setLight(LightInstance3D light, const LightOptions& value) {
    const std::uint32_t place = placeOf(light);
    lights[place] = checkLight(value);
}

const RenderWorld3D::LightOptions& RenderWorld3D::getLight(LightInstance3D light) const {
    return lights[placeOf(light)];
}

OccluderInstance3D RenderWorld3D::addOccluder(const OccluderOptions& options) {
    const Occluder placed = placeOccluder(options);
    const auto place = static_cast<std::uint32_t>(occluders.size());
    occluders.push_back(options);
    occluderCorners.push_back(placed);
    const auto [slot, generation] = occluderSlots.claim(place);
    return {.slot = slot, .generation = generation};
}

void RenderWorld3D::removeOccluder(OccluderInstance3D occluder) {
    if (!containsOccluder(occluder)) {
        return;
    }

    // The last occluder moves into the place that the removed one leaves, so the arrays stay contiguous.
    const std::uint32_t place = occluderSlots.getPlace(occluder.slot);
    const auto last = static_cast<std::uint32_t>(occluders.size() - 1);
    if (place != last) {
        occluders[place] = occluders[last];
        occluderCorners[place] = occluderCorners[last];
        occluderSlots.move(last, place);
    }

    occluders.pop_back();
    occluderCorners.pop_back();
    occluderSlots.release(occluder.slot);
}

bool RenderWorld3D::containsOccluder(OccluderInstance3D occluder) const noexcept {
    return occluder.isValid() && occluderSlots.contains(occluder.slot, occluder.generation);
}

void RenderWorld3D::setOccluder(OccluderInstance3D occluder, const OccluderOptions& value) {
    const std::uint32_t place = placeOf(occluder);
    occluderCorners[place] = placeOccluder(value);
    occluders[place] = value;
}

const RenderWorld3D::OccluderOptions& RenderWorld3D::getOccluder(OccluderInstance3D occluder) const {
    return occluders[placeOf(occluder)];
}

void RenderWorld3D::clearChanged() noexcept {
    for (const std::uint32_t place : changed) {
        changedEntryOfPlace[place] = kUnchanged;
        teleported[place] = 0;
    }

    changed.clear();
}

void RenderWorld3D::setTime(double value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The time of a render world must be a finite number of seconds.");
    }

    time = value;
}

void RenderWorld3D::setTimeScale(float value) {
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument("The time scale of a render world must be a finite number of 0 or more.");
    }

    timeScale = value;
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

    const math::Vec2 half = value.size * 0.5F;
    Occluder occluder{.layers = value.layers};
    occluder.corners = {value.transform.apply({-half.x, -half.y, 0.0F}), value.transform.apply({half.x, -half.y, 0.0F}), value.transform.apply({half.x, half.y, 0.0F}), value.transform.apply({-half.x, half.y, 0.0F})};
    return occluder;
}

// A transform that equals the one the instance holds is no change, so a world whose transforms are all handed over in every frame sends the GPU only those of the instances that moved.
void RenderWorld3D::placeTransform(std::uint32_t place, const math::Mat4& value) {
    if (transforms[place] == value) {
        return;
    }

    transforms[place] = value;
    bounds[place] = placeBounds(getLocalBounds(place), value);
    markChanged(place);
}

void RenderWorld3D::markChanged(std::uint32_t place) {
    if (changedEntryOfPlace[place] != kUnchanged) {
        return;
    }

    changedEntryOfPlace[place] = static_cast<std::uint32_t>(changed.size());
    changed.push_back(place);
}

// The last entry of the list takes the entry of the place, so the list keeps each place once.
void RenderWorld3D::unmarkChanged(std::uint32_t place) noexcept {
    const std::uint32_t entry = changedEntryOfPlace[place];
    if (entry == kUnchanged) {
        return;
    }

    const std::uint32_t moved = changed.back();
    changed[entry] = moved;
    changedEntryOfPlace[moved] = entry;
    changed.pop_back();
    changedEntryOfPlace[place] = kUnchanged;
}

void RenderWorld3D::moveInstance(std::uint32_t from, std::uint32_t to) noexcept {
    meshes[to] = std::move(meshes[from]);
    materials[to] = std::move(materials[from]);
    transforms[to] = transforms[from];
    scales[to] = scales[from];
    sheared[to] = sheared[from];
    bounds[to] = bounds[from];
    tints[to] = tints[from];
    layers[to] = layers[from];
    castsShadows[to] = castsShadows[from];
    visible[to] = visible[from];
    teleported[to] = teleported[from];
    drawDistances[to] = drawDistances[from];
    lodBiases[to] = lodBiases[from];
    lodLevels[to] = lodLevels[from];
    batches[to] = std::move(batches[from]);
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

// The same floats and the same kept scale always make the same matrix, so an instance whose position and rotation hold still keeps its transform.
math::Mat4 RenderWorld3D::composeTransform(std::span<const float> values, math::Vec3 scale, float factor) {
    const math::Vec3 position = math::Vec3{values[0], values[1], values[2]} * factor;
    const math::Quat rotation{values[3], values[4], values[5], values[6]};
    return math::Mat4::compose(position, rotation.getNormalized(), scale * factor);
}

// Keeps the scale of a matrix that the app hands over, the length of each column of its linear part, with a negative scale on x for a mirrored matrix as `Mat4::decompose` gives it, and 0 for an axis that the matrix flattens. The world reads it only from the matrices that the app gives, never from those it composed, so the scale it keeps never drifts. A matrix whose axes do not meet at right angles, or that is not affine, holds more than a position, a rotation and a scale, which the world marks, so `writeTransforms` refuses the instance instead of dropping its shear.
void RenderWorld3D::holdScale(std::uint32_t place, const math::Mat4& value) noexcept {
    const math::Mat3 linear = value.getLinear();
    const std::array<math::Vec3, 3> axes{linear.getColumn(0), linear.getColumn(1), linear.getColumn(2)};
    const math::Vec3 scale{axes[0].getLength(), axes[1].getLength(), axes[2].getLength()};
    scales[place] = linear.getDeterminant() < 0.0F ? math::Vec3{-scale.x, scale.y, scale.z} : scale;
    const bool square = isSquare(axes[0], axes[1], scale.x * scale.y) && isSquare(axes[0], axes[2], scale.x * scale.z) && isSquare(axes[1], axes[2], scale.y * scale.z);
    sheared[place] = value.isAffine() && square ? 0 : 1;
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

// The sphere follows the matrix, and its radius grows by the longest axis that the matrix scales.
math::Sphere RenderWorld3D::placeBounds(const math::Sphere& local, const math::Mat4& transform) noexcept {
    const math::Vec4 center = transform * math::Vec4::fromVec3(local.center, 1.0F);
    const float scaleX = transform.getColumn(0).getXyz().getLength();
    const float scaleY = transform.getColumn(1).getXyz().getLength();
    const float scaleZ = transform.getColumn(2).getXyz().getLength();
    const float scale = std::max({scaleX, scaleY, scaleZ});
    return {.center = center.getXyz(), .radius = local.radius * scale};
}

math::Sphere RenderWorld3D::getLocalBounds(std::uint32_t place) const noexcept {
    return batches[place].batched ? batches[place].bounds : meshes[place].getSphere();
}

// The sphere of a batch centers on the box around the spheres of its copies and reaches the farthest of them, which culls the whole batch as one instance.
void RenderWorld3D::placeBatch(std::uint32_t place, std::vector<math::Mat4> copies, std::vector<math::Color> copyTints) {
    Batch& batch = batches[place];
    batch.transforms = std::move(copies);
    batch.tints = std::move(copyTints);
    batch.batched = true;
    ++batch.revision;

    const math::Sphere& mesh = meshes[place].getSphere();
    math::Vec3 lowest{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec3 highest = -lowest;
    for (const math::Mat4& copy : batch.transforms) {
        const math::Sphere placed = placeBounds(mesh, copy);
        lowest = math::Vec3::min(lowest, placed.center - math::Vec3{placed.radius, placed.radius, placed.radius});
        highest = math::Vec3::max(highest, placed.center + math::Vec3{placed.radius, placed.radius, placed.radius});
    }

    batch.bounds = {};
    if (!batch.transforms.empty()) {
        const math::Vec3 center = (lowest + highest) * 0.5F;
        float radius = 0.0F;
        for (const math::Mat4& copy : batch.transforms) {
            const math::Sphere placed = placeBounds(mesh, copy);
            radius = std::max(radius, (placed.center - center).getLength() + placed.radius);
        }

        batch.bounds = {.center = center, .radius = radius};
    }

    bounds[place] = placeBounds(batch.bounds, transforms[place]);
    markChanged(place);
}

void RenderWorld3D::checkTransform(const math::Mat4& value) {
    if (!isFinite(value)) {
        throw std::invalid_argument("The transform of a mesh instance must hold finite numbers.");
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

// The direction keeps its way at a length of 1, and the width axis of a rectangle light turns to cross it at a length of 1. The angles of a cone matter only to a spot light and the size and the width axis only to a rectangle light, though every light keeps them.
RenderWorld3D::LightOptions RenderWorld3D::checkLight(const LightOptions& value) {
    const auto finite = [](math::Color color) { return std::isfinite(color.r) && std::isfinite(color.g) && std::isfinite(color.b) && std::isfinite(color.a); };
    if (!finite(value.color) || !finite(value.groundColor)) {
        throw std::invalid_argument("The colors of a light must hold finite numbers.");
    }

    if (!(std::isfinite(value.intensity) && value.intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of a light must be a finite number of 0 or more.");
    }

    if (!(std::isfinite(value.position.x) && std::isfinite(value.position.y) && std::isfinite(value.position.z))) {
        throw std::invalid_argument("The position of a light must hold finite numbers.");
    }

    if (!(std::isfinite(value.range) && value.range > 0.0F)) {
        throw std::invalid_argument("The range of a light must be a finite number of meters above 0.");
    }

    const float length = value.direction.getLength();
    if (!(std::isfinite(length) && length > 0.0F)) {
        throw std::invalid_argument("The direction of a light must be a finite vector longer than 0.");
    }

    if (!(value.innerConeAngle >= 0.0F && value.innerConeAngle < value.outerConeAngle && value.outerConeAngle <= math::Math::kHalfPi)) {
        throw std::invalid_argument("The cone of a light must run from an inner angle of 0 or more to a larger outer angle of at most a right angle, pi / 2 radians.");
    }

    // One shadow map covers the cone of a spot light, which a perspective covers only below a right angle on each side.
    if (value.type == LightType::Spot && value.castsShadows && !(value.outerConeAngle < math::Math::kHalfPi)) {
        throw std::invalid_argument("The outer angle of a spot light that casts shadows must stay below a right angle, pi / 2 radians, since one shadow map covers its cone.");
    }

    if (value.shadowCascades < 1 || value.shadowCascades > kMaxShadowCascades) {
        throw std::invalid_argument(std::format("The shadows of a light take from 1 to {} cascades.", kMaxShadowCascades));
    }

    if (!(std::isfinite(value.shadowDistance) && value.shadowDistance > 0.0F)) {
        throw std::invalid_argument("The shadow distance of a light must be a finite number of meters above 0.");
    }

    if (!(std::isfinite(value.shadowBias) && value.shadowBias >= 0.0F && std::isfinite(value.shadowNormalBias) && value.shadowNormalBias >= 0.0F)) {
        throw std::invalid_argument("The shadow biases of a light must be finite numbers of texels of 0 or more.");
    }

    if (!(std::isfinite(value.size.x) && std::isfinite(value.size.y) && value.size.x > 0.0F && value.size.y > 0.0F)) {
        throw std::invalid_argument("The size of a light must be a finite width and height in meters above 0.");
    }

    LightOptions checked = value;
    checked.direction = value.direction / length;
    if (value.type != LightType::Rectangle) {
        return checked;
    }

    if (value.castsShadows) {
        throw std::invalid_argument("A rectangle light casts no shadows, so it cannot ask to cast them.");
    }

    const math::Vec3 across = value.widthAxis - checked.direction * math::Vec3::dot(value.widthAxis, checked.direction);
    const float acrossLength = across.getLength();
    if (!(std::isfinite(acrossLength) && acrossLength > 1e-4F * std::max(value.widthAxis.getLength(), 1e-30F))) {
        throw std::invalid_argument("The width axis of a rectangle light must be a finite vector that does not lie along its direction.");
    }

    checked.widthAxis = across / acrossLength;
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
