#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/LanguageFile.hpp"

namespace haylen::localization {

class CatalogsService;
class CatalogSourcesService;
class PluralRulesService;

// The built-in plugin `haylen.localization`, which owns the translated text of the app. It adds the asset type `catalog`, whose typed loads hand out a `std::shared_ptr<localization::LanguageFile>`, and loads the language files of a folder as those assets, so they follow the delivery of the content and reload in place. It loads the languages that the `localization` section of `haylen.json` names before any script runs, those on the device as it starts and the others as they arrive while the start of the app holds for them, hands the catalog the languages of the system whenever they change, asks the sources of texts of plugins for every language that becomes the current or the fallback language, and publishes `LanguageChanged` at the start of the frame after the current language changed, whatever changed it. C++ reaches the catalog as the service `localization::Catalog`, and plugins of every language reach it through `haylen.localization.Catalogs`, add their sources through `haylen.localization.CatalogSources` and their plural rules through `haylen.localization.PluralRules`.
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

    // The answer of a folder that loads in the background: the languages of its files in their canonical form, or the error of the first file that failed, in which case no file of the folder joined the catalog.
    using FolderCallback = std::function<void(core::Result<std::vector<std::string>, assets::LoadError> languages)>;

    // Adds every JSON file of a content folder as the language its file is named after, such as `locale/pt-BR.json` or `locale/pt_BR.json`, and returns those languages in their canonical form. Throws before it adds any file when a file of the folder has a wrong entry or is not on the device, since a synchronous load never waits for a download.
    std::vector<std::string> loadFolder(std::string_view folder);

    // Loads the files of a folder as `loadFolder` does, after the files that are not on the device came down, and answers on the frame thread. The languages join the catalog however long the caller waits, and the end of the lifetime drops only the answer.
    void loadFolderAsync(std::string_view folder, FolderCallback callback, core::Lifetime lifetime = {});

    // Returns `i18n/<language>/<path>` for the first of the current language and the tags without its last subtags whose asset exists, such as `i18n/pt-BR/voice/intro.ogg` and then `i18n/pt/voice/intro.ogg`, and the path itself otherwise.
    [[nodiscard]] std::string getAssetPath(std::string_view path) const;

  private:
    using File = std::shared_ptr<LanguageFile>;

    // A folder that loads in the background, which the plugin keeps until its last file settled.
    struct FolderLoad {
        std::string folder;
        std::vector<std::string> paths;
        std::vector<assets::Handle<File>> handles;
        std::size_t remaining = 0;
        FolderCallback callback;
    };

    // The JSON files under a content folder, by their paths relative to `content`, in sorted order.
    [[nodiscard]] std::vector<std::string> getLanguageFiles(std::string_view folder) const;

    void addCatalogType(core::Engine& engine);
    void finishFolder(const std::shared_ptr<FolderLoad>& load);

    // Adds the loaded files of a folder to the catalog, in their order, and keeps them, so their changes reload the texts.
    std::vector<std::string> addFiles(std::string_view folder, std::span<const std::string> paths, std::span<const File> files);

    // Loads a language file that a loaded folder gained, so a new language shows without a restart.
    void loadNewFiles(std::span<const std::string> paths);
    void addConfiguredLanguages();

    // Puts the texts of a language file in the place of the ones that the file gave before.
    void showFile(const std::string& path, const LanguageFile& file);

    // Loads the texts of the configured languages whose files came to the device since the last call.
    void loadArrivedLanguages();

    core::Engine* owner = nullptr;
    Catalog catalog;
    std::unique_ptr<CatalogsService> catalogs;
    std::unique_ptr<CatalogSourcesService> sources;
    std::unique_ptr<PluralRulesService> pluralRules;
    std::set<std::string, std::less<>> folders;
    std::map<std::string, File, std::less<>> loadedFiles;

    // The texts of the loaded files in the catalog, by the paths of the files.
    std::map<std::string, core::Connection, std::less<>> fileTexts;

    // The files of the configured languages that are still on their way to the device.
    std::vector<std::string> awaited;
    std::vector<std::shared_ptr<FolderLoad>> folderLoads;

    // The current language that `LanguageChanged` last told the app about, and the fallback language that the sources were last asked for.
    std::string announced;
    std::string fallback;

    std::uint32_t languageChangedType = 0;
    HaylenObject typesObject{};
    HaylenObject eventsObject{};
};

} // namespace haylen::localization
