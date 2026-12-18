#include "plugins/SceneTypesService.hpp"

#include <algorithm>
#include <format>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::plugins {

HaylenHandle SceneTypesService::add(std::string_view name, scenes::SceneTypeClient type, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::size_t dot = name.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The type of scene \"{}\" needs a name that starts with the id of its plugin and a dot, such as \"maps.Overview\".", name));
    }

    forgetEnded();
    if (find(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A type of scene named \"{}\" already exists. Give the type a name of its own.", name));
    }

    const HaylenHandle id = next++;
    added.emplace(id, Entry{.name = std::string(name), .type = type, .owner = lifetime});
    return id;
}

void SceneTypesService::remove(HaylenHandle type) {
    const auto found = added.find(type);
    if (found == added.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The type of scene {} was removed or its owner ended.", type));
    }

    added.erase(found);
}

std::optional<scenes::SceneTypeClient> SceneTypesService::find(std::string_view name) const {
    const auto found = std::ranges::find_if(added, [name](const auto& entry) { return entry.second.name == name && !entry.second.owner.isEnded(); });
    if (found == added.end()) {
        return std::nullopt;
    }

    return found->second.type;
}

void SceneTypesService::forgetEnded() {
    std::erase_if(added, [](const auto& entry) { return entry.second.owner.isEnded(); });
}

} // namespace haylen::plugins
