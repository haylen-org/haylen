#include "text/FontFormatsService.hpp"

#include <format>
#include <memory>
#include <stdexcept>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "text/ContractFontFormat.hpp"

namespace haylen::text {

HaylenHandle FontFormatsService::add(FontFormatClient format, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    try {
        const auto contracted = std::make_shared<const ContractFontFormat>(format);
        return entries.add(library.getFormats().add(contracted, lifetime), contracted->getCalls(), lifetime);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FontFormatsService::remove(HaylenHandle format) {
    entries.remove(format, std::format("The font format {}", format));
}

} // namespace haylen::text
