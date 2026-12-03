#include "haylen/3d/graphics/RenderWorld3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::graphics3d {

MeshInstance3D RenderWorld3D::add(const InstanceOptions& options) {
    if (!options.mesh.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    checkMaterials(options.materials);
    checkTransform(options.transform);

    const auto place = static_cast<std::uint32_t>(meshes.size());
    meshes.push_back(options.mesh);
    materials.push_back(options.materials);
    transforms.push_back(options.transform);
    bounds.push_back(placeBounds(options.mesh, options.transform));
    tints.push_back(options.tint);
    layers.push_back(options.layers);
    castsShadows.push_back(options.castsShadows ? 1 : 0);
    visible.push_back(options.visible ? 1 : 0);
    teleported.push_back(0);
    changedEntryOfPlace.push_back(kUnchanged);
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
    bounds.pop_back();
    tints.pop_back();
    layers.pop_back();
    castsShadows.pop_back();
    visible.pop_back();
    teleported.pop_back();
    changedEntryOfPlace.pop_back();
    instanceSlots.release(instance.slot);
}

bool RenderWorld3D::contains(MeshInstance3D instance) const noexcept {
    return instance.isValid() && instanceSlots.contains(instance.slot, instance.generation);
}

void RenderWorld3D::setTransform(MeshInstance3D instance, const math::Mat4& value) {
    const std::uint32_t place = placeOf(instance);
    checkTransform(value);
    placeTransform(place, value);
}

void RenderWorld3D::teleport(MeshInstance3D instance, const math::Mat4& value) {
    const std::uint32_t place = placeOf(instance);
    checkTransform(value);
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
        placeTransform(instanceSlots.getPlace(instances[index].slot), values[index]);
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
        placeTransform(instanceSlots.getPlace(instances[index].slot), matrix);
    }
}

void RenderWorld3D::setMesh(MeshInstance3D instance, const Mesh3D& value) {
    const std::uint32_t place = placeOf(instance);
    if (!value.isValid()) {
        throw std::invalid_argument("A mesh instance needs a mesh.");
    }

    meshes[place] = value;
    bounds[place] = placeBounds(value, transforms[place]);
}

void RenderWorld3D::setMaterials(MeshInstance3D instance, std::vector<Material3D> value) {
    const std::uint32_t place = placeOf(instance);
    checkMaterials(value);
    materials[place] = std::move(value);
}

void RenderWorld3D::setTint(MeshInstance3D instance, math::Color value) {
    const std::uint32_t place = placeOf(instance);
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

const math::Sphere& RenderWorld3D::getBounds(MeshInstance3D instance) const {
    return bounds[placeOf(instance)];
}

RenderWorld3D::Instances RenderWorld3D::getInstances() const noexcept {
    return {.meshes = meshes, .materials = materials, .transforms = transforms, .bounds = bounds, .tints = tints, .layers = layers, .castsShadows = castsShadows, .visible = visible, .slots = instanceSlots.slotOfPlace, .generations = instanceSlots.generationOfSlot, .teleported = teleported};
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

void RenderWorld3D::clearChanged() noexcept {
    for (const std::uint32_t place : changed) {
        changedEntryOfPlace[place] = kUnchanged;
        teleported[place] = 0;
    }

    changed.clear();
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

void RenderWorld3D::placeTransform(std::uint32_t place, const math::Mat4& value) {
    transforms[place] = value;
    bounds[place] = placeBounds(meshes[place], value);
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
    bounds[to] = bounds[from];
    tints[to] = tints[from];
    layers[to] = layers[from];
    castsShadows[to] = castsShadows[from];
    visible[to] = visible[from];
    teleported[to] = teleported[from];
    instanceSlots.move(from, to);
}

// The sphere of the mesh follows the matrix, and its radius grows by the longest axis that the matrix scales.
math::Sphere RenderWorld3D::placeBounds(const Mesh3D& mesh, const math::Mat4& transform) noexcept {
    const math::Sphere& local = mesh.getSphere();
    const math::Vec4 center = transform * math::Vec4::fromVec3(local.center, 1.0F);
    const float scaleX = transform.getColumn(0).getXyz().getLength();
    const float scaleY = transform.getColumn(1).getXyz().getLength();
    const float scaleZ = transform.getColumn(2).getXyz().getLength();
    const float scale = std::max({scaleX, scaleY, scaleZ});
    return {.center = center.getXyz(), .radius = local.radius * scale};
}

void RenderWorld3D::checkTransform(const math::Mat4& value) {
    for (std::size_t column = 0; column < 4; ++column) {
        const math::Vec4 values = value.getColumn(column);
        if (!(std::isfinite(values.x) && std::isfinite(values.y) && std::isfinite(values.z) && std::isfinite(values.w))) {
            throw std::invalid_argument("The transform of a mesh instance must hold finite numbers.");
        }
    }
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
