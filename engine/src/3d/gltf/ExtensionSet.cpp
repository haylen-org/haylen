#include "haylen/3d/gltf/ExtensionSet.hpp"

#include <algorithm>

namespace haylen::gltf {

const ExtensionSet::Entry* ExtensionSet::find(std::string_view name) const noexcept {
    const auto found = std::ranges::find(entries, name, &Entry::name);
    return found != entries.end() ? &*found : nullptr;
}

} // namespace haylen::gltf
