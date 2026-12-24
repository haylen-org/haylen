#include "3d/graphics/WorldChanges3D.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace haylen::graphics3d {

void WorldChanges3D::follow(const RenderWorld3D& world, std::uint64_t surroundingsDigest, core::FunctionRef<std::uint64_t(const Material3D&)> digest, std::span<Reach> reaches) {
    if (surroundings != surroundingsDigest || world.hasChangedClips()) {
        surroundings = surroundingsDigest;
        markAll(reaches);
    }

    followLights(world, reaches);
    followDecals(world, reaches);
    followInstances(world, reaches);
    followContents(world, digest, reaches);
}

void WorldChanges3D::followLights(const RenderWorld3D& world, std::span<Reach> reaches) {
    if (lightsVersion == world.getLightsVersion()) {
        return;
    }

    lightsVersion = world.getLightsVersion();
    const std::span<const lighting3d::Light3D> found = world.getLights();
    for (std::size_t index = 0; index < std::max(lights.size(), found.size()); ++index) {
        if (index < lights.size() && index < found.size() && lights[index] == found[index]) {
            continue;
        }

        if (index < lights.size()) {
            markLight(lights[index], reaches);
        }

        if (index < found.size()) {
            markLight(found[index], reaches);
        }
    }

    lights.assign(found.begin(), found.end());
}

void WorldChanges3D::followDecals(const RenderWorld3D& world, std::span<Reach> reaches) {
    const std::span<const RenderWorld3D::Decal> found = world.getDecals();
    for (std::size_t index = found.size(); index < decals.size(); ++index) {
        markDecal(decals[index], reaches);
    }

    decals.resize(std::min(decals.size(), found.size()));
    for (std::size_t index = 0; index < found.size(); ++index) {
        if (index == decals.size()) {
            decals.push_back(found[index].options);
            markDecal(decals[index], reaches);
        } else if (decals[index] != found[index].options) {
            markDecal(decals[index], reaches);
            decals[index] = found[index].options;
            markDecal(decals[index], reaches);
        }
    }
}

// A removal moves the last instance into the place that it leaves, which the world lists among those that changed, and the places past the end tell of the instances that left them. The world lists only the changes of the last frame, so the first call takes every instance that already stood in it.
void WorldChanges3D::followInstances(const RenderWorld3D& world, std::span<Reach> reaches) {
    for (std::size_t index = world.size(); index < shapes.size(); ++index) {
        mark(shapes[index].bounds, shapes[index].layers, reaches);
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    const auto known = static_cast<std::uint32_t>(shapes.size());
    shapes.resize(world.size());
    for (std::uint32_t place = known; place < shapes.size(); ++place) {
        takeShape(instances, place, reaches);
    }

    for (const std::span<const std::uint32_t> places : {world.getChanged(), world.getReshown()}) {
        for (const std::uint32_t changed : places) {
            takeShape(instances, changed, reaches);
        }
    }

    for (const std::uint32_t posed : world.getDeformed()) {
        if (shapes[posed].deformVersion != instances.deformVersions[posed]) {
            takeShape(instances, posed, reaches);
        }
    }
}

void WorldChanges3D::takeShape(const RenderWorld3D::Instances& instances, std::uint32_t place, std::span<Reach> reaches) {
    Shape& shape = shapes[place];
    const Shape found = getShape(instances, place);
    mark(shape.bounds, shape.layers, reaches);
    mark(found.bounds, found.layers, reaches);
    relists = relists || shape.mesh != found.mesh;
    shape = found;
}

// A mesh or a material changes without its world, so every one of them compares its digest, and the instances that show it tell where it changed. A mesh may take other bounds with its new vertices, so its instances take their shapes again.
void WorldChanges3D::followContents(const RenderWorld3D& world, core::FunctionRef<std::uint64_t(const Material3D&)> digest, std::span<Reach> reaches) {
    const RenderWorld3D::Instances instances = world.getInstances();
    if (relists || materialsVersion != world.getMaterialsVersion()) {
        materialsVersion = world.getMaterialsVersion();
        relists = false;
        listContents(instances, digest);
    }

    for (auto& [id, content] : meshes) {
        const std::uint64_t version = instances.meshes[content.uses.front().place].getVersion();
        if (content.digest != version) {
            content.digest = version;
            for (const Use& use : content.uses) {
                takeShape(instances, use.place, reaches);
            }
        }
    }

    for (auto& [id, content] : materials) {
        const Use& use = content.uses.front();
        const std::uint64_t found = digest(instances.materials[use.place][use.slot]);
        if (content.digest != found) {
            content.digest = found;
            markUses(content, reaches);
        }
    }
}

void WorldChanges3D::listContents(const RenderWorld3D::Instances& instances, core::FunctionRef<std::uint64_t(const Material3D&)> digest) {
    for (Contents* contents : {&meshes, &materials}) {
        for (auto& [id, content] : *contents) {
            content.uses.clear();
        }
    }

    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const Mesh3D& mesh = instances.meshes[place];
        meshes.try_emplace(mesh.getId(), Content{.digest = mesh.getVersion()}).first->second.uses.push_back({.place = place});
        for (std::uint32_t slot = 0; slot < instances.materials[place].size(); ++slot) {
            const Material3D& material = instances.materials[place][slot];
            const auto [entry, added] = materials.try_emplace(material.getId());
            if (added) {
                entry->second.digest = digest(material);
            }

            entry->second.uses.push_back({.place = place, .slot = slot});
        }
    }

    for (Contents* contents : {&meshes, &materials}) {
        std::erase_if(*contents, [](const Contents::value_type& entry) { return entry.second.uses.empty(); });
    }
}

void WorldChanges3D::markUses(const Content& content, std::span<Reach> reaches) const noexcept {
    for (const Use& use : content.uses) {
        mark(shapes[use.place].bounds, shapes[use.place].layers, reaches);
    }
}

WorldChanges3D::Shape WorldChanges3D::getShape(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    return {.bounds = instances.bounds[place], .layers = instances.visible[place] != 0 ? instances.layers[place] : 0U, .deformVersion = instances.deformVersions[place], .mesh = instances.meshes[place].getId()};
}

math::Sphere3D WorldChanges3D::getLitSphere(const lighting3d::Light3D& light) noexcept {
    return {light.position, light.isPositional() ? light.range : std::numeric_limits<float>::infinity()};
}

void WorldChanges3D::mark(const math::Sphere3D& bounds, std::uint32_t layers, std::span<Reach> reaches) noexcept {
    for (Reach& reach : reaches) {
        reach.changed = reach.changed || ((reach.layers & layers) != 0 && reach.sphere.intersects(bounds));
    }
}

void WorldChanges3D::markLight(const lighting3d::Light3D& light, std::span<Reach> reaches) noexcept {
    mark(getLitSphere(light), light.visible ? light.layers : 0U, reaches);
}

void WorldChanges3D::markDecal(const RenderWorld3D::DecalOptions& decal, std::span<Reach> reaches) noexcept {
    mark({decal.position, decal.size.getLength() * 0.5F}, decal.visible ? decal.layers : 0U, reaches);
}

void WorldChanges3D::markAll(std::span<Reach> reaches) noexcept {
    for (Reach& reach : reaches) {
        reach.changed = true;
    }
}

} // namespace haylen::graphics3d
