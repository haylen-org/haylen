#include "core/kernel/AppConfigService.hpp"

#include "haylen/core/AppConfig.hpp"

namespace haylen::core {

AppConfigService::AppConfigService(const AppConfig& config) {
    for (const auto& [id, plugin] : config.plugins) {
        if (!plugin.settings.is_null()) {
            settings.emplace(id, plugin.settings.dump());
        }
    }

    for (const auto& [name, section] : config.sections) {
        sections.emplace(name, section.dump());
    }
}

std::string_view AppConfigService::getSettings(std::string_view plugin) noexcept {
    return find(settings, plugin);
}

std::string_view AppConfigService::getSection(std::string_view name) noexcept {
    return find(sections, name);
}

std::string_view AppConfigService::find(const Texts& texts, std::string_view name) noexcept {
    const auto found = texts.find(name);
    return found == texts.end() ? std::string_view{} : std::string_view(found->second);
}

} // namespace haylen::core
