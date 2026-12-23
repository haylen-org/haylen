#include "text/ShapersService.hpp"

#include <format>
#include <memory>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "text/ContractShaper.hpp"

namespace haylen::text {

HaylenHandle ShapersService::add(ShaperClient shaper, HaylenOwner owner) {
    return handles.add(library.getTypesetter()->getShapers().add(std::make_shared<ContractShaper>(shaper), lifetimes->toLifetime(owner)));
}

void ShapersService::remove(HaylenHandle shaper) {
    handles.remove(shaper, std::format("The shaper {}", shaper));
}

} // namespace haylen::text
