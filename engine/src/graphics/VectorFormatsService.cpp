#include "graphics/VectorFormatsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>

#include "core/kernel/LifetimesService.hpp"
#include "graphics/ContractVectorFormat.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/VectorFormats.hpp"

namespace haylen::graphics {

HaylenHandle VectorFormatsService::add(VectorFormatClient format, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    try {
        const auto contracted = std::make_shared<const ContractVectorFormat>(format);
        return entries.add(formats.add(contracted, lifetime), contracted->getCalls(), lifetime);
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void VectorFormatsService::remove(HaylenHandle format) {
    entries.remove(format, std::format("The format of vector images {}", format));
}

} // namespace haylen::graphics
