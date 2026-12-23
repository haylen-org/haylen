#include "localization/EngineText.hpp"

#include "haylen/localization/Catalog.hpp"

namespace haylen::localization {

void EngineText::write(std::string& text, const CatalogsClient& catalogs, std::string_view key, std::string_view english, const core::Variant& arguments) {
    if (catalogs.isPresent() && catalogs.has(key)) {
        text.assign(catalogs.getText(key, arguments));
    } else {
        text = Catalog::format(english, arguments);
    }
}

} // namespace haylen::localization
