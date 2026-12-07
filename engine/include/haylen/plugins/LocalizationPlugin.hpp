#pragma once

#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/localization/Catalog.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::io {
class Package;
}

namespace haylen::plugins {

// Owns the translated text of the app. It loads the languages that the `localization` section of `haylen.json` names before any script runs, holding the start of the app while their files come to the device, hands the catalog the languages of the system whenever they change, and publishes `languageChanged` at the start of the frame after the current language changed, whatever changed it.
class LocalizationPlugin final : public core::Plugin {
  public:
    // The language of the catalog changed, with the language before it, which the plugin registers when it starts.
    struct LanguageChanged {
        std::string_view language;
        std::string_view previous;

        static void describe(core::TypeBuilder<LanguageChanged>& type) {
            type.name("LanguageChanged").category(core::TypeDescriptor::Category::Event).field<&LanguageChanged::language>("language").field<&LanguageChanged::previous>("previous");
        }
    };

    static constexpr std::string_view kService = "haylen.localization.LocalizationPlugin";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Adds a changed language file of a loaded folder again, so `localization.text` returns its new texts at once. A text the file no longer has stays until the app restarts.
    void packageChanged(core::Engine& engine, std::span<const std::string> paths) override;

    [[nodiscard]] localization::Catalog& getCatalog() noexcept {
        return catalog;
    }

    // Adds every JSON file of a content folder as the language its file is named after, such as `locale/pt-BR.json` or `locale/pt_BR.json`, and returns those languages in their canonical form.
    std::vector<std::string> loadFolder(const io::Package& package, std::string_view folder);

    // Returns `i18n/<language>/<path>` for the first of the current language and the tags without its last subtags whose asset exists, such as `i18n/pt-BR/voice/intro.ogg` and then `i18n/pt/voice/intro.ogg`, and the path itself otherwise.
    [[nodiscard]] std::string getAssetPath(const assets::Manager& assets, std::string_view path) const;

    // The JSON files under a content folder, by their paths relative to `content`, in sorted order.
    [[nodiscard]] static std::vector<std::string> getLanguageFiles(const io::Package& package, std::string_view folder);

  private:
    // Adds a language file and returns its language.
    std::string addFile(const io::Package& package, const std::string& file);
    void loadConfiguredLanguages(core::Engine& engine);

    localization::Catalog catalog;
    std::set<std::string, std::less<>> folders;

    // The current language that `languageChanged` last told the app about.
    std::string announced;
};

} // namespace haylen::plugins
