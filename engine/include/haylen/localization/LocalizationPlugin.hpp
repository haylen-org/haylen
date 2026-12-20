#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/localization/Catalog.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::io {
class Package;
}

namespace haylen::localization {

class CatalogsService;
class CatalogSourcesService;

// The built-in plugin `haylen.localization`, which owns the translated text of the app. It loads the languages that the `localization` section of `haylen.json` names before any script runs, holding the start of the app while their files come to the device, hands the catalog the languages of the system whenever they change, asks the sources of texts of plugins for every language that becomes the current or the fallback language, and publishes `LanguageChanged` at the start of the frame after the current language changed, whatever changed it. C++ reaches the catalog as the service `localization::Catalog`, and plugins of every language reach it through `haylen.localization.Catalogs` and add their sources through `haylen.localization.CatalogSources`.
class LocalizationPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.localization.Localization";

    LocalizationPlugin();
    ~LocalizationPlugin() override;

    LocalizationPlugin(const LocalizationPlugin&) = delete;
    LocalizationPlugin& operator=(const LocalizationPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Adds every JSON file of a content folder as the language its file is named after, such as `locale/pt-BR.json` or `locale/pt_BR.json`, and returns those languages in their canonical form.
    std::vector<std::string> loadFolder(const io::Package& package, std::string_view folder);

    // Returns `i18n/<language>/<path>` for the first of the current language and the tags without its last subtags whose asset exists, such as `i18n/pt-BR/voice/intro.ogg` and then `i18n/pt/voice/intro.ogg`, and the path itself otherwise.
    [[nodiscard]] std::string getAssetPath(const assets::Manager& assets, std::string_view path) const;

    // The JSON files under a content folder, by their paths relative to `content`, in sorted order.
    [[nodiscard]] static std::vector<std::string> getLanguageFiles(const io::Package& package, std::string_view folder);

  private:
    // Adds a changed language file of a loaded folder again, so `localization.text` returns its new texts at once. A text the file no longer has stays until the app restarts.
    void reloadChangedFiles(core::Engine& engine, std::span<const std::string> paths);

    // Adds a language file and returns its language.
    std::string addFile(const io::Package& package, const std::string& file);
    void loadConfiguredLanguages(core::Engine& engine);

    Catalog catalog;
    std::unique_ptr<CatalogsService> catalogs;
    std::unique_ptr<CatalogSourcesService> sources;
    std::set<std::string, std::less<>> folders;

    // The current language that `LanguageChanged` last told the app about, and the fallback language that the sources were last asked for.
    std::string announced;
    std::string fallback;

    std::uint32_t languageChangedType = 0;
    HaylenObject typesObject{};
    HaylenObject eventsObject{};
};

} // namespace haylen::localization
