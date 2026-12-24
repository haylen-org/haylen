#include "haylen/3d/graphics/EffectImages3D.hpp"

#include "3d/graphics/KeptImages3D.hpp"

namespace haylen::graphics3d {

EffectImages3D::Image EffectImages3D::get(std::string_view name, const Shape& shape) const {
    const KeptImages3D::Entry& entry = kept->take(*device, owner, name, shape, 1);
    return {.image = entry.images[0].get(), .filled = entry.filled};
}

EffectImages3D::Turns EffectImages3D::getTurns(std::string_view name, const Shape& shape) const {
    const KeptImages3D::Entry& entry = kept->take(*device, owner, name, shape, 2);
    return {.current = entry.images[entry.current].get(), .previous = entry.images[entry.current ^ 1U].get(), .filled = entry.filled};
}

EffectImages3D::Image EffectImages3D::getLast(std::string_view name, const Shape& shape) const {
    const KeptImages3D::Entry* entry = kept->hold(owner, name, shape);
    return entry != nullptr ? Image{.image = entry->images[entry->current].get(), .filled = true} : Image{};
}

} // namespace haylen::graphics3d
