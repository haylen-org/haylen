#include "3d/graphics/WornMaterials3D.hpp"

#include <utility>

namespace haylen::graphics3d {

void WornMaterials3D::add(const Material3D& material, GetKey getKey) {
    if (worn.contains(material.getId())) {
        return;
    }

    Worn kept{.material = Material3D::Weak(material), .copy = Material3D::create(), .key = getKey(material)};
    copy(kept, material);
    worn.emplace(material.getId(), std::move(kept));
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

        ++entry;
        const bool capMoved = getCapVersion(material) != kept.capVersion;
        if (material.getVersion() == kept.version && !capMoved) {
            continue;
        }

        if (material.getOptionsVersion() != kept.optionsVersion || capMoved) {
            const std::uint64_t key = getKey(material);
            if (key != std::exchange(kept.key, key)) {
                changes.push_back({.material = material, .before = std::exchange(kept.copy, Material3D::create())});
            }
        }

        copy(kept, material);
    }

    return changes;
}

std::uint32_t WornMaterials3D::getCapVersion(const Material3D& material) noexcept {
    const Material3D* const cap = material.findClipCap();
    return cap != nullptr && cap != &material ? cap->getVersion() : 0;
}

void WornMaterials3D::copy(Worn& kept, const Material3D& material) {
    kept.copy.assignApart(material);
    kept.version = material.getVersion();
    kept.optionsVersion = material.getOptionsVersion();
    kept.capVersion = getCapVersion(material);
}

} // namespace haylen::graphics3d
