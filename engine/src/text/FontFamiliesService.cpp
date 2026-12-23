#include "text/FontFamiliesService.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "text/FontFamilyFile.hpp"

namespace haylen::text {

HaylenHandle FontFamiliesService::add(std::string_view name, const FontFamiliesClient::Family& family, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::string label = "The font family \"" + std::string(name) + "\"";
    FontFamilyFile file{
        .regular = std::string(family.regular),
        .bold = std::string(family.bold),
        .italic = std::string(family.italic),
        .boldItalic = std::string(family.boldItalic),
        .mono = std::string(family.mono),
        .systemFonts = !family.withoutSystemFonts,
    };
    for (const HaylenString& fallback : family.fallbacks) {
        file.fallbacks.emplace_back(core::ContractValues::fromC(fallback));
    }

    if (file.regular.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, label + " needs the path of its regular face.");
    }

    try {
        static_cast<void>(file.listFonts(label));
        return handles.add(library.addFamily(std::string(name), file.load(*assets, label, library.getSystemFonts()), lifetime));
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void FontFamiliesService::remove(HaylenHandle family) {
    handles.remove(family, std::format("The font family {}", family));
}

} // namespace haylen::text
