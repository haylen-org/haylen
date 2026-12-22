#include "core/kernel/AppConfigService.hpp"

#include "haylen/core/AppConfig.hpp"

namespace haylen::core {

AppConfigService::AppConfigService(const AppConfig& config) {
    for (const auto& [name, section] : config.sections) {
        texts.emplace(name, section.dump());
    }
}

std::string_view AppConfigService::getSection(std::string_view name) noexcept {
    const auto found = texts.find(name);
    return found == texts.end() ? std::string_view{} : std::string_view(found->second);
}

} // namespace haylen::core
