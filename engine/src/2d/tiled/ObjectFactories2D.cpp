#include "haylen/2d/tiled/ObjectFactories2D.hpp"

#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/2d/tiled/Map2D.hpp"

namespace haylen::tiled {

void ObjectFactories2D::add(std::string type, Factory factory) {
    if (type.empty() || !factory) {
        throw std::invalid_argument("A Tiled object factory needs a class name and a function.");
    }

    if (factories.contains(type)) {
        throw std::invalid_argument("The Tiled object class \"" + type + "\" already has a factory.");
    }

    factories.emplace(std::move(type), std::move(factory));
}

void ObjectFactories2D::remove(std::string_view type) {
    if (const auto found = factories.find(type); found != factories.end()) {
        factories.erase(found);
    }
}

bool ObjectFactories2D::has(std::string_view type) const noexcept {
    return factories.find(type) != factories.end();
}

std::size_t ObjectFactories2D::spawn(const Map2D& map, std::string_view layer) const {
    // The factories run after the walk over the map on copies of its objects, since a factory may change the map, and a factory may add or remove factories, its own too, so each one runs from a copy.
    std::vector<std::pair<Object2D, math::Vec2>> objects;
    map.forEachObject(layer, [&objects](const Object2D& object, math::Vec2 position) { objects.emplace_back(object, position); });

    std::size_t spawned = 0;
    for (const auto& [object, position] : objects) {
        if (const auto found = factories.find(object.type); found != factories.end()) {
            const Factory factory = found->second;
            factory(object, position);
            ++spawned;
        }
    }

    return spawned;
}

} // namespace haylen::tiled
