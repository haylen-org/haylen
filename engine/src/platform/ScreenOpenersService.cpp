#include "platform/ScreenOpenersService.hpp"

#include <format>
#include <map>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

ScreenOpenersService::ScreenOpenersService(core::LifetimesClient lifetimes) : registry(ScreenOpenersClient::kName, lifetimes) {
    // clang-format off
    registry.setLeaving([this](HaylenHandle handle) {
        std::erase_if(screens, [handle](const auto& entry) { return entry.second == handle; });
    });
    // clang-format on
}

std::string ScreenOpenersService::makeKey(std::string_view plugin, std::string_view screen) {
    return std::format("{}.{}", plugin, screen);
}

HaylenHandle ScreenOpenersService::add(std::string_view plugin, std::string_view screen, ScreenOpenerClient opener, HaylenOwner owner) {
    if (plugin.empty() || screen.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An opener of a screen needs the id of its plugin and the name of the screen.");
    }

    std::string key = makeKey(plugin, screen);
    if (screens.contains(key)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The screen \"{}\" of \"{}\" has an opener already. Each screen holds one opener.", screen, plugin));
    }

    const HaylenHandle handle = registry.add(opener, owner);
    screens.emplace(std::move(key), handle);
    return handle;
}

void ScreenOpenersService::remove(HaylenHandle opener) {
    registry.remove(opener);
}

bool ScreenOpenersService::open(const ScreensClient::Request& request) {
    const auto found = screens.find(makeKey(request.plugin, request.screen));
    if (found == screens.end()) {
        return false;
    }

    registry.get(found->second).open(request);
    return true;
}

bool ScreenOpenersService::cancel(std::string_view plugin, std::string_view screen, std::uint64_t id) {
    const auto found = screens.find(makeKey(plugin, screen));
    if (found == screens.end()) {
        return false;
    }

    registry.get(found->second).cancel(id);
    return true;
}

} // namespace haylen::platform
