#include "runtime/NativeViewMakersService.hpp"

#include <format>
#include <map>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

NativeViewMakersService::NativeViewMakersService(core::LifetimesClient lifetimes) : registry(NativeViewMakersClient::kName, lifetimes) {
    // clang-format off
    registry.setLeaving([this](HaylenHandle handle) {
        std::erase_if(views, [handle](const auto& entry) { return entry.second == handle; });
    });
    // clang-format on
}

std::string NativeViewMakersService::makeKey(std::string_view plugin, std::string_view view) {
    return std::format("{}.{}", plugin, view);
}

HaylenHandle NativeViewMakersService::add(std::string_view plugin, std::string_view view, NativeViewMakerClient maker, HaylenOwner owner) {
    if (plugin.empty() || view.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A maker of a native view needs the id of its plugin and the name of the view.");
    }

    std::string key = makeKey(plugin, view);
    if (views.contains(key)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The native view \"{}\" of \"{}\" has a maker already. Each view holds one maker.", view, plugin));
    }

    const HaylenHandle handle = registry.add(maker, owner);
    views.emplace(std::move(key), handle);
    return handle;
}

void NativeViewMakersService::remove(HaylenHandle maker) {
    registry.remove(maker);
}

std::optional<NativeViewMakerClient> NativeViewMakersService::find(std::string_view plugin, std::string_view view) const {
    const auto found = views.find(makeKey(plugin, view));
    if (found == views.end()) {
        return std::nullopt;
    }

    return registry.get(found->second);
}

} // namespace haylen::platform
