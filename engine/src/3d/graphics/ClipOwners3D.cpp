#include "3d/graphics/ClipOwners3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

namespace haylen::graphics3d {

ClipOwners3D ClipOwners3D::ofSurface(const Camera3D* camera, const RenderWorld3D::Instances& instances, std::size_t place, const Material3D& surface) noexcept {
    return {camera, *instances.clips, instances.clipGroups[place], surface};
}

ClipOwners3D ClipOwners3D::ofShadow(const RenderWorld3D::Instances& instances, std::size_t place, const Material3D& surface) noexcept {
    ClipOwners3D owners{nullptr, *instances.clips, instances.clipGroups[place], surface};
    owners.shadow = true;
    return owners;
}

bool ClipOwners3D::cuts() const noexcept {
    return countSight() != 0 || countMaterial() != 0 || groups.countPlanes(group, shadow) != 0;
}

ClipPlanes3D ClipOwners3D::gather() const {
    const std::size_t seen = countSight();
    const std::size_t grouped = groups.countPlanes(group, shadow);
    const std::size_t worn = countMaterial();
    if (seen + grouped + worn > ClipPlanes3D::kMaxPlanes) {
        throw std::invalid_argument(std::format("At most {} clip planes cut a surface, and its camera gives {}, its clip groups {} and its material {}. Take planes away from one of them.", ClipPlanes3D::kMaxPlanes, seen, grouped, worn));
    }

    ClipPlanes3D planes;
    if (seen != 0) {
        planes.add(sight->clipPlanes, sight->clipMode);
    }

    groups.gather(group, shadow, planes);
    if (worn != 0) {
        planes.add(material.getOptions().clipPlanes, material.getOptions().clipMode);
    }

    return planes;
}

ClipGroups3D::Frame ClipOwners3D::findFrame(std::size_t plane, const math::DVec3& origin) const noexcept {
    const ClipGroups3D::Placement world{.position = -origin};
    const std::size_t seen = countSight();
    const std::optional<ClipGroups3D::Frame> grouped = plane >= seen ? groups.findFrame(group, shadow, plane - seen) : std::nullopt;
    return grouped.value_or(ClipGroups3D::Frame{.now = world, .before = world});
}

const Material3D* ClipOwners3D::findCap() const noexcept {
    const Material3D::Options& options = material.getOptions();
    if (options.clipCap) {
        return material.findClipCap();
    }

    // A surface that never writes its depth, such as a glow or the box of a volume, is no solid body that a group could close.
    return options.depthWrite != Material3D::DepthWrite::Never ? groups.findCap(group) : nullptr;
}

std::uint32_t ClipOwners3D::getNumber() const noexcept {
    return groups.countPlanes(group, shadow) != 0 ? group.slot + 2 : 1;
}

std::size_t ClipOwners3D::countSight() const noexcept {
    return sight != nullptr ? sight->clipPlanes.size() : 0;
}

std::size_t ClipOwners3D::countMaterial() const noexcept {
    const Material3D::Options& options = material.getOptions();
    return !shadow || options.clipShadows ? options.clipPlanes.size() : 0;
}

} // namespace haylen::graphics3d
