#include "haylen/3d/terrain/TileSources3D.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::terrain3d {

core::Connection TileSources3D::add(std::string name, std::shared_ptr<TileSource3D> source, core::Lifetime owner) {
    if (!source || name.empty()) {
        throw std::invalid_argument("A source of terrain tiles needs an object that fills the tiles and a name, such as \"ocean-kit.sea-floor\".");
    }

    return sources.add(std::make_shared<const Named>(std::move(name), std::move(source)), std::move(owner));
}

std::shared_ptr<TileSource3D> TileSources3D::find(std::string_view name) const {
    const std::shared_ptr<const Named> named = sources.findLast([name](const Named& added) { return added.name == name; });
    return named ? named->source : nullptr;
}

} // namespace haylen::terrain3d
