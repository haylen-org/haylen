#pragma once

#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogsProvider.hpp"

namespace haylen::localization {

// The provider of `haylen.localization.Catalogs`, which answers from the catalog of the localization plugin.
class CatalogsService final : public CatalogsProvider {
  public:
    explicit CatalogsService(Catalog& texts) noexcept : catalog(texts) {}

    [[nodiscard]] std::string_view getLanguage() noexcept override;
    [[nodiscard]] std::string_view getFallback() noexcept override;
    void setLanguage(std::string_view language) override;
    void followSystem() noexcept override;
    [[nodiscard]] bool has(std::string_view key) noexcept override;
    [[nodiscard]] std::string_view getText(std::string_view key, const core::Variant& arguments) override;

  private:
    // Turns the arguments of a text into the object that the catalog fills its placeholders from.
    [[nodiscard]] static core::Json toArguments(std::string_view key, const core::Variant& arguments);

    Catalog& catalog;

    // The text of the last call of `getText`, which the caller reads until its next call.
    std::string text;
};

} // namespace haylen::localization
