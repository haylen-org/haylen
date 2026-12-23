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
        return handles.add(library.getFormats().add(std::make_shared<ContractFontFormat>(format), lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FontFormatsService::remove(HaylenHandle format) {
    handles.remove(format, std::format("The font format {}", format));
}

} // namespace haylen::text
