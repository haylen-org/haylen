#include "haylen/localization/LocalizationPlugin.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/localization/CatalogSourcesClient.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/platform/System.hpp"
#include "localization/CatalogSourcesService.hpp"
#include "localization/CatalogsService.hpp"

namespace haylen::localization {

LocalizationPlugin::LocalizationPlugin() : catalogs(std::make_unique<CatalogsService>(catalog)), sources(std::make_unique<CatalogSourcesService>(catalog)) {}

LocalizationPlugin::~LocalizationPlugin() = default;

void LocalizationPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.localization");
    definition.setName("Localization");
    definition.provide(*this);
    definition.provide(catalog);
    definition.provide(CatalogsClient::kName, catalogs->getObject());
    definition.provide(CatalogSourcesClient::kName, sources->getObject());
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.hook<&LocalizationPlugin::beginFrame>(core::Stages::kPreUpdate);
}

// The languages of the configuration load before the scripts, once the content manager has their files on the device, which a release may download first, as a web page does. The system decides the language unless the app names one.
void LocalizationPlugin::start(core::Engine& engine) {
    languageChangedType = CatalogsClient::LanguageChanged::addType(core::TypesClient(typesObject));
    sources->start(engine.getKernel().getLifetimes(), [&engine] { engine.requestRedraw(); });
    engine.getEvents().on<core::Engine::PackageChanged>([this, &engine](const core::Engine::PackageChanged& changed, core::EventBus::Event&) { reloadChangedFiles(engine, changed.paths); }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}});
    const std::string& folder = engine.getConfig().localization.folder;
    std::vector<std::string> files = folder.empty() ? std::vector<std::string>() : getLanguageFiles(engine.getPackage(), folder);
    engine.getContent().bringBeforeStart(std::move(files), [this, &engine] { loadConfiguredLanguages(engine); });
}

void LocalizationPlugin::loadConfiguredLanguages(core::Engine& engine) {
    const core::AppConfig::Localization& configured = engine.getConfig().localization;
    if (!configured.folder.empty()) {
        const std::vector<std::string> loaded = loadFolder(engine.getPackage(), configured.folder);
        if (loaded.empty()) {
            throw std::runtime_error("The folder \"" + configured.folder + "\" of \"localization.folder\" in \"haylen.json\" holds no language file. Add a file such as \"" + configured.folder + "/en.json\".");
        }
    }

    if (!configured.fallback.empty()) {
        const std::vector<std::string>& languages = catalog.getLanguages();
        if (std::ranges::find(languages, configured.fallback) == languages.end()) {
            throw std::runtime_error("The \"localization.fallback\" of \"haylen.json\" names \"" + configured.fallback + "\", whose file the folder \"" + configured.folder + "\" lacks.");
        }

        catalog.setFallback(configured.fallback);
    }

    if (!configured.language.empty()) {
        catalog.setLanguage(configured.language);
    }

    catalog.setSystemLanguages(engine.getSystem().getLanguages());
    announced = catalog.getLanguage();
    fallback = catalog.getFallback();
    sources->ask();
}

void LocalizationPlugin::stop(core::Engine&) {
    sources->clear();
}

// The list of the system is compared, not copied, on frames where nothing changed.
void LocalizationPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    const std::vector<std::string>& reported = engine.getSystem().getLanguages();
    if (reported != catalog.getSystemLanguages()) {
        catalog.setSystemLanguages(reported);
    }

    const bool languageChanged = catalog.getLanguage() != announced;
    if (!languageChanged && catalog.getFallback() == fallback) {
        return;
    }

    fallback = catalog.getFallback();
    sources->ask();
    if (!languageChanged) {
        return;
    }

    // Text in the new language shows in the next frame, also in an app that redraws on change.
    const std::string previous = std::exchange(announced, catalog.getLanguage());
    engine.requestRedraw();
    (void)CatalogsClient::LanguageChanged::emit(core::EventsClient(eventsObject), languageChangedType, {.language = announced, .previous = previous, .next = nullptr}, "");
}

std::vector<std::string> LocalizationPlugin::getLanguageFiles(const io::Package& package, std::string_view folder) {
    std::vector<std::string> files = package.listAssets(folder);
    std::erase_if(files, [](const std::string& file) { return std::filesystem::path(file).extension() != ".json"; });
    return files;
}

std::vector<std::string> LocalizationPlugin::loadFolder(const io::Package& package, std::string_view folder) {
    std::vector<std::string> languages;
    for (const std::string& file : getLanguageFiles(package, folder)) {
        std::string language = addFile(package, file);
        languages.push_back(std::move(language));
    }

    folders.insert(io::Path::normalize(folder));
    return languages;
}

std::string LocalizationPlugin::addFile(const io::Package& package, const std::string& file) {
    const core::Json table = core::JsonValidator::parse(package.readAssetText(file), file);

    const std::string name = std::filesystem::path(file).stem().string();
    const std::optional<std::string> language = LanguageTag::parse(name);
    if (!language) {
        throw std::runtime_error("The localization file \"" + file + "\" is not named after a language tag. Name it after its language, such as \"en.json\", \"pt-BR.json\" or \"pt_BR.json\".");
    }

    catalog.add(*language, table);
    return *language;
}

std::string LocalizationPlugin::getAssetPath(const assets::Manager& assets, std::string_view path) const {
    for (std::string_view tag = catalog.getLanguage(); !tag.empty(); tag = LanguageTag::getParent(tag)) {
        std::string localized = "i18n/" + std::string(tag) + "/" + std::string(path);
        if (assets.exists(localized)) {
            return localized;
        }
    }

    return std::string(path);
}

// An editor may still be writing a file when it is seen, so a file that fails waits for the next save.
void LocalizationPlugin::reloadChangedFiles(core::Engine& engine, std::span<const std::string> paths) {
    for (const std::string& path : paths) {
        if (!io::Path::isInside(path, io::Path::kContentDirectory) || io::Path::extension(path) != ".json") {
            continue;
        }

        const std::string file = path.substr(io::Path::kContentDirectory.size() + 1);
        if (std::ranges::none_of(folders, [&file](const std::string& folder) { return io::Path::isInside(file, folder); }) || !engine.getPackage().assetExists(file)) {
            continue;
        }

        try {
            addFile(engine.getPackage(), file);
            core::Log::info("Reloaded the texts of \"{}\".", file);
        } catch (const std::exception& error) {
            core::Log::warning("The texts of \"{}\" could not be reloaded yet: {}", file, error.what());
        }
    }
}

} // namespace haylen::localization
