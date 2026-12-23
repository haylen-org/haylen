#include "core/kernel/StageHooksService.hpp"

#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/kernel/PluginScope.hpp"
#include "core/kernel/StageRunner.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::core {

StageHooksService::StageHooksService(LifetimesClient lifetimes) : entries(StageHooksClient::kName, lifetimes) {
    entries.setLeaving([this](HaylenHandle handle) { scope->getRunner().removeHook(handle); });
}

void StageHooksService::setScope(PluginScope* value) noexcept {
    scope = value;
}

// A hook that the order of its stage refuses leaves the registry again, which the order never held, so a refused call keeps nothing.
HaylenHandle StageHooksService::add(std::string_view stage, const StageHooksClient::Placement& placement, StageHookClient hook, HaylenOwner owner) {
    if (placement.plugin.empty()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("A hook of the stage \"{}\" needs the id of the plugin it belongs to, which the \"before\" and \"after\" of other hooks name.", stage));
    }

    StageRunner& runner = scope->getRunner();
    const std::optional<std::size_t> found = runner.find(stage);
    if (!found) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The plugin \"{}\" hooks the stage \"{}\", which the frame does not have. Hook a stage of the frame or a stage that a plugin of the app adds.", placement.plugin, stage));
    }

    StageRunner::AddedHook added{.handle = 0, .hook = hook, .stage = *found, .plugin = std::string(placement.plugin), .before = {}, .after = {}};
    for (const HaylenString id : placement.before) {
        added.before.emplace_back(ContractValues::fromC(id));
    }

    for (const HaylenString id : placement.after) {
        added.after.emplace_back(ContractValues::fromC(id));
    }

    const HaylenHandle handle = entries.add(hook, owner);
    added.handle = handle;
    try {
        runner.addHook(std::move(added));
    } catch (const PluginSet::Error& error) {
        entries.remove(handle);
        throw ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    return handle;
}

void StageHooksService::remove(HaylenHandle hook) {
    entries.remove(hook);
}

} // namespace haylen::core
