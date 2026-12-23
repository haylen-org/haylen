#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"

namespace haylen::localization {

// The lookup of a text that the engine itself writes for the person, such as a button of the update screen, which the app translates with a key of its catalog.
class EngineText final {
  public:
    // Writes the text that the catalog holds for a key into a text that keeps its storage, or the English text while no language of the app holds the key or the engine runs without a catalog.
    static void write(std::string& text, const CatalogsClient& catalogs, std::string_view key, std::string_view english, const core::Variant& arguments);
};

} // namespace haylen::localization
