#include "haylen/3d/gltf/ExtensionSet3D.hpp"

#include <algorithm>

namespace haylen::gltf {

const ExtensionSet3D::Entry* ExtensionSet3D::find(std::string_view name) const noexcept {
    const auto found = std::ranges::find(entries, name, &Entry::name);
    return found != entries.end() ? &*found : nullptr;
}

} // namespace haylen::gltf
