#include "platform/ScreenOpenersService.hpp"

#include <format>
#include <map>
#include <string>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

ScreenOpenersService::ScreenOpenersService(core::LifetimesClient lifetimes) : registry(ScreenOpenersClient::kName, lifetimes) {
    // clang-format off
    registry.setLeaving([this](HaylenHandle handle) {
        for (auto& [plugin, screens] : plugins) {
            std::erase_if(screens, [handle](const auto& entry) { return entry.second == handle; });
        }

        std::erase_if(plugins, [](const auto& entry) { return entry.second.empty(); });
    });
    // clang-format on
}

HaylenHandle ScreenOpenersService::add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) {
    if (plugin.empty() || screen.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An opener of a screen needs the id of its plugin and the name of the screen.");
    }

    const auto known = plugins.find(plugin);
    if (known != plugins.end() && known->second.contains(screen)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The screen \"{}\" of \"{}\" has an opener already. Each screen holds one opener.", screen, plugin));
    }

    const HaylenHandle handle = registry.add(opener, owner);
    plugins[std::string(plugin)].emplace(std::string(screen), handle);
    return handle;
}

void ScreenOpenersService::remove(HaylenHandle opener) {
    registry.remove(opener);
}

ScreenOpenerClient ScreenOpenersService::find(std::string_view plugin, std::string_view screen) noexcept {
    const auto known = plugins.find(plugin);
    if (known == plugins.end()) {
        return {};
    }

    const auto found = known->second.find(screen);
    if (found == known->second.end()) {
        return {};
    }

    return registry.find(found->second).value_or(ScreenOpenerClient());
}

} // namespace haylen::platform
