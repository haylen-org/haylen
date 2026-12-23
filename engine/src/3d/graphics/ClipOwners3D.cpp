#include "3d/graphics/ClipOwners3D.hpp"

#include <cstddef>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

bool ClipOwners3D::cuts(const Camera3D* sight, const Material3D& material) noexcept {
    return (sight != nullptr && !sight->clipPlanes.empty()) || !material.getOptions().clipPlanes.empty();
}

ClipPlanes3D ClipOwners3D::gather(const Camera3D* sight, const Material3D& material) {
    const Material3D::Options& options = material.getOptions();
    const std::size_t seen = sight != nullptr ? sight->clipPlanes.size() : 0;
    if (seen + options.clipPlanes.size() > ClipPlanes3D::kMaxPlanes) {
        throw std::invalid_argument(std::format("At most {} clip planes cut a surface, and its camera gives {} and its material {}. Take planes away from one of them.", ClipPlanes3D::kMaxPlanes, seen, options.clipPlanes.size()));
    }

    ClipPlanes3D clip;
    if (seen != 0) {
        clip.add(sight->clipPlanes, sight->clipMode);
    }

    clip.add(options.clipPlanes, options.clipMode);
    return clip;
}

} // namespace haylen::graphics3d
