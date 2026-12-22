#include "scenes/SceneTypesService.hpp"

#include <format>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::scenes {

HaylenHandle SceneTypesService::add(std::string_view name, SceneTypeClient type, HaylenOwner owner) {
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    const std::size_t dot = name.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The type of scene \"{}\" needs a name that starts with the id of its plugin and a dot, such as \"maps.Overview\".", name));
    }

    forgetEnded();
    if (find(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A type of scene named \"{}\" already exists. Give the type a name of its own.", name));
    }

    return added.add(Entry{.name = std::string(name), .type = type, .owner = lifetime});
}

void SceneTypesService::remove(HaylenHandle type) {
    const Entry* found = added.find(type);
    if (found == nullptr || found->owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The type of scene {} was removed or its owner ended.", type));
    }

    static_cast<void>(added.remove(type));
}

std::optional<SceneTypeClient> SceneTypesService::find(std::string_view name) const {
    std::optional<SceneTypeClient> found;
    // clang-format off
    added.forEach([name, &found](HaylenHandle, const Entry& entry) {
        if (entry.name == name && !entry.owner.isEnded()) {
            found = entry.type;
        }
    });
    // clang-format on
    return found;
}

void SceneTypesService::forgetEnded() {
    added.removeIf([](const Entry& entry) { return entry.owner.isEnded(); });
}

} // namespace haylen::scenes
