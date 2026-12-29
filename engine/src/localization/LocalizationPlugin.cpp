#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/core/Owners.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <filesystem>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/localization/CatalogSourcesClient.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/localization/PluralRulesClient.hpp"
#include "haylen/platform/System.hpp"
#include "localization/CatalogSourcesService.hpp"
#include "localization/CatalogsService.hpp"
#include "localization/PluralRulesService.hpp"

namespace haylen::localization {

LocalizationPlugin::LocalizationPlugin() : catalogs(std::make_unique<CatalogsService>(*this, catalog)), sources(std::make_unique<CatalogSourcesService>(catalog)), pluralRules(std::make_unique<PluralRulesService>(catalog)) {}

LocalizationPlugin::~LocalizationPlugin() = default;

void LocalizationPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.localization");
    definition.setName("Localization");
    definition.provide(*this);
    definition.provide(catalog);
    definition.provide(CatalogsClient::kName, catalogs->getObject());
    definition.provide(CatalogSourcesClient::kName, sources->getObject());
    definition.provide(PluralRulesClient::kName, pluralRules->getObject());
    definition.require(core::TypesClient::kName, typesObject);
    definition.require(core::EventsClient::kName, eventsObject);
    definition.hook<&LocalizationPlugin::beginFrame>(core::Stages::kPreUpdate);
}

// The languages of the configuration load before the scripts. Those on the device load at once, so what the engine shows before the app starts reads in the language of the app, and the others as the content manager brings their files, which a release may download first, as a web page does.
void LocalizationPlugin::start(core::Engine& engine) {
    owner = &engine;
    languageChangedType = CatalogsClient::LanguageChanged::addType(core::TypesClient(typesObject));
    addCatalogType(engine);
    sources->start(core::Owners(engine.getKernel()), [&engine] { engine.requestRedraw(); });
    pluralRules->start(core::Owners(engine.getKernel()));
    catalogs->start(core::Owners(engine.getKernel()));
    engine.getEvents().on<core::Engine::PackageChanged>([this](const core::Engine::PackageChanged& changed, core::EventBus::Event&) { loadNewFiles(changed.paths); }, {.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}});
    addConfiguredLanguages();
    loadArrivedLanguages();
    if (!awaited.empty()) {
        engine.getContent().bringBeforeStart(awaited, [this] { loadArrivedLanguages(); }, getLifetime());
    }
}

// A language file reloads in place, and a file of a loaded folder joins the catalog again at once, so its new texts show in the next frame and the ones that it no longer has go.
void LocalizationPlugin::addCatalogType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<localization::LanguageFile>, localization::LanguageFile, localization::LanguageFile>({
        .name = "catalog",
        .normalize = [](const core::Json&) { return core::Json::object(); },
        .decode = [](assets::Manager::Request& request) {
            return LanguageFile::read(request.path, std::string_view(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size()));
        },
        .finalize = [](LanguageFile decoded, const assets::Manager::Request&) { return std::make_shared<LanguageFile>(std::move(decoded)); },
        .reload = [this](const File& file, assets::Manager::Request& request) {
            LanguageFile fresh = LanguageFile::read(request.path, std::string_view(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size()));
            if (loadedFiles.contains(request.path)) {
                showFile(request.path, fresh);
            }

            *file = std::move(fresh);
        },
    }, getLifetime());
    // clang-format on
}

// Every language of the folder joins the catalog before its texts, so the choice of the language and the order of the languages never depend on which file arrives first. The system decides the language unless the app names one.
void LocalizationPlugin::addConfiguredLanguages() {
    const core::AppConfig::Localization& configured = owner->getConfig().localization;
    if (!configured.folder.empty()) {
        awaited = getLanguageFiles(configured.folder);
        if (awaited.empty()) {
            throw std::runtime_error("The folder \"" + configured.folder + "\" of \"localization.folder\" in \"haylen.json\" holds no language file. Add a file such as \"" + configured.folder + "/en.json\".");
        }

        const core::Json noTexts = core::Json::object();
        for (const std::string& path : awaited) {
            catalog.addTexts(LanguageFile::getLanguage(path), core::JsonReader(noTexts, path));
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

    catalog.setSystemLanguages(owner->getSystem().getLanguages());
    announced = catalog.getLanguage();
    fallback = catalog.getFallback();
    sources->ask();
}

void LocalizationPlugin::loadArrivedLanguages() {
    const std::string& folder = owner->getConfig().localization.folder;
    const std::vector<std::string> waiting = awaited;
    for (const std::string& path : waiting) {
        if (!owner->getContent().isLocal(path)) {
            continue;
        }

        const File loaded = owner->getAssets().load<File>("catalog", path);
        addFiles(folder, std::span<const std::string>(&path, 1), std::span<const File>(&loaded, 1));
        std::erase(awaited, path);
        owner->requestRedraw();
    }
}

// The files of the catalog go before the assets do, and a folder that still loads answers no one.
void LocalizationPlugin::stop(core::Engine&) {
    sources->clear();
    folderLoads.clear();
    loadedFiles.clear();
    fileTexts.clear();
    awaited.clear();
}

// The list of the system is compared, not copied, on frames where nothing changed.
void LocalizationPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext&) {
    if (!awaited.empty()) {
        const core::Engine::PhaseScope scope(engine, core::Engine::Phase::Lifecycle);
        loadArrivedLanguages();
    }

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
    static_cast<void>(CatalogsClient::LanguageChanged::emit(core::EventsClient(eventsObject), languageChangedType, {.language = announced, .previous = previous, .next = nullptr}, ""));
}

std::vector<std::string> LocalizationPlugin::getLanguageFiles(std::string_view folder) const {
    std::vector<std::string> found = owner->getPackage().listAssets(folder);
    std::erase_if(found, [](const std::string& file) { return std::filesystem::path(file).extension() != ".json"; });
    return found;
}

std::vector<std::string> LocalizationPlugin::loadFolder(std::string_view folder) {
    const std::vector<std::string> paths = getLanguageFiles(folder);
    for (const std::string& path : paths) {
        if (!owner->getContent().isLocal(path)) {
            throw std::runtime_error("The localization file \"" + path + "\" is not on the device yet, since it downloads when the app asks for it. Load its folder with \"localization.loadFolderAsync\", which brings it first.");
        }
    }

    std::vector<File> loaded;
    for (const std::string& path : paths) {
        loaded.push_back(owner->getAssets().load<File>("catalog", path));
    }

    return addFiles(folder, paths, loaded);
}

void LocalizationPlugin::loadFolderAsync(std::string_view folder, FolderCallback callback, core::Lifetime lifetime) {
    const std::vector<std::string> paths = getLanguageFiles(folder);
    auto load = std::make_shared<FolderLoad>(FolderLoad{.folder = std::string(folder), .paths = paths, .handles = {}, .remaining = paths.size(), .callback = lifetime.guard(std::move(callback))});
    if (paths.empty()) {
        load->callback(std::vector<std::string>{});
        return;
    }

    for (const std::string& path : paths) {
        load->handles.push_back(owner->getAssets().loadAsync<File>("catalog", path));
    }

    // The plugin keeps the load, so a load that the end of the plugin cut short holds nothing alive.
    folderLoads.push_back(load);
    const std::weak_ptr<FolderLoad> weak = load;
    for (const assets::Handle<File>& handle : load->handles) {
        // clang-format off
        handle.onDone([this, weak](const assets::Handle<File>&) {
            const std::shared_ptr<FolderLoad> settled = weak.lock();
            if (settled && --settled->remaining == 0) {
                finishFolder(settled);
            }
        }, getLifetime());
        // clang-format on
    }
}

// A folder joins the catalog whole or not at all, so a file that failed leaves the texts of the catalog as they were.
void LocalizationPlugin::finishFolder(const std::shared_ptr<FolderLoad>& load) {
    std::erase(folderLoads, load);

    std::vector<File> loaded;
    for (const assets::Handle<File>& handle : load->handles) {
        if (const assets::LoadError* error = handle.getError()) {
            load->callback(*error);
            return;
        }

        loaded.push_back(handle.get());
    }

    std::vector<std::string> languages;
    try {
        languages = addFiles(load->folder, load->paths, loaded);
    } catch (const std::exception& failure) {
        load->callback(assets::LoadError(assets::LoadError::Problem::Unreadable, core::ExceptionText::describe(failure)));
        return;
    }

    load->callback(std::move(languages));
}

// The new texts join before the old ones leave, so the language of the file never leaves the catalog between them.
void LocalizationPlugin::showFile(const std::string& path, const LanguageFile& file) {
    core::Connection fresh = catalog.addTexts(file.language, core::JsonReader(file.texts, path));
    std::exchange(fileTexts[path], fresh).disconnect();
}

std::vector<std::string> LocalizationPlugin::addFiles(std::string_view folder, std::span<const std::string> paths, std::span<const File> loaded) {
    // A catalog of its own takes every file first, so a wrong entry in one of them keeps the whole folder out.
    Catalog trial;
    for (std::size_t index = 0; index < loaded.size(); ++index) {
        trial.addTexts(loaded[index]->language, core::JsonReader(loaded[index]->texts, paths[index]));
    }

    std::vector<std::string> languages;
    for (std::size_t index = 0; index < loaded.size(); ++index) {
        showFile(paths[index], *loaded[index]);
        loadedFiles.insert_or_assign(paths[index], loaded[index]);
        languages.push_back(loaded[index]->language);
    }

    folders.insert(io::Path::normalize(folder));
    return languages;
}

std::string LocalizationPlugin::getAssetPath(std::string_view path) const {
    for (std::string_view tag = catalog.getLanguage(); !tag.empty(); tag = LanguageTag::getParent(tag)) {
        std::string localized = "i18n/" + std::string(tag) + "/" + std::string(path);
        if (owner->getAssets().exists(localized)) {
            return localized;
        }
    }

    return std::string(path);
}

// An editor may still be writing a file when it is seen, so a file that fails waits for the next save. A changed file that the catalog holds reloads as its asset.
void LocalizationPlugin::loadNewFiles(std::span<const std::string> paths) {
    for (const std::string& path : paths) {
        const std::string file = io::Path::findAsset(path);
        if (file.empty() || io::Path::extension(path) != ".json") {
            continue;
        }

        const auto folder = std::ranges::find_if(folders, [&file](const std::string& loaded) { return io::Path::isInside(file, loaded); });
        if (folder == folders.end() || loadedFiles.contains(file) || !owner->getPackage().assetExists(file)) {
            continue;
        }

        try {
            const File loaded = owner->getAssets().load<File>("catalog", file);
            addFiles(*folder, std::span<const std::string>(&file, 1), std::span<const File>(&loaded, 1));
            core::Log::info("Added the texts of \"{}\".", file);
        } catch (const std::exception& error) {
            core::Log::warning("The texts of \"{}\" could not be added yet: {}", file, core::ExceptionText::describe(error));
        }
    }
}

} // namespace haylen::localization
