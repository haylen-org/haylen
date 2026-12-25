#include "3d/graphics/WornMaterials3D.hpp"

#include <utility>

namespace haylen::graphics3d {

void WornMaterials3D::add(const Material3D& material, GetKey getKey) {
    if (worn.contains(material.getId())) {
        return;
    }

    Material3D copy = Material3D::create();
    copy.assign(material);
    worn.emplace(material.getId(), Worn{.material = Material3D::Weak(material), .copy = std::move(copy), .key = getKey(material), .version = material.getVersion()});
}

std::vector<WornMaterials3D::Change> WornMaterials3D::follow(GetKey getKey) {
    std::vector<Change> changes;
    const std::uint32_t changed = Material3D::getChanges();
    if (changed == followed) {
        return changes;
    }

    followed = changed;
    for (auto entry = worn.begin(); entry != worn.end();) {
        Worn& kept = entry->second;
        const Material3D material = kept.material.lock();
        if (!material.isValid()) {
            entry = worn.erase(entry);
            continue;
        }

        if (material.getVersion() != kept.version) {
            const std::uint64_t key = getKey(material);
            if (key != kept.key) {
                changes.push_back({.material = material, .before = std::exchange(kept.copy, Material3D::create())});
            }

            kept.copy.assign(material);
            kept.key = key;
            kept.version = material.getVersion();
        }

        ++entry;
    }

    return changes;
}

} // namespace haylen::graphics3d
