#include "haylen/core/PluginDefinition.hpp"

#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

void PluginDefinition::setId(std::string_view value) {
    id = value;
}

void PluginDefinition::setName(std::string_view value) {
    name = value;
}

void PluginDefinition::setVersion(std::string_view value) {
    version = value;
}

void PluginDefinition::setScope(Scope value) noexcept {
    scope = value;
}

void PluginDefinition::setEntries(const Entries& value) noexcept {
    entries = value;
}

void PluginDefinition::provide(std::string_view service, HaylenObject object) {
    provide(service, object, 0);
}

void PluginDefinition::provide(std::string_view service, HaylenObject object, std::uint32_t flags) {
    provisions.push_back({.service = std::string(service), .object = object, .flags = flags});
}

void PluginDefinition::wrap(std::string_view service, HaylenObject object, HaylenObject& wrapped, Order order) {
    provisions.push_back({.service = std::string(service), .object = object, .flags = HAYLEN_PROVISION_WRAPS, .wrapped = &wrapped, .before = keep(order.before), .after = keep(order.after)});
}

void PluginDefinition::require(std::string_view service, HaylenObject& resolved, Need need) {
    const std::uint32_t flags = need == Need::Optional ? HAYLEN_REQUIREMENT_OPTIONAL : 0;
    requirements.push_back({.service = std::string(service), .flags = flags, .resolved = &resolved});
}

void PluginDefinition::requireOfEngine(std::string_view service, HaylenObject& resolved, Need need) {
    require(service, resolved, need);
    requirements.back().flags |= HAYLEN_REQUIREMENT_ENGINE;
}

void PluginDefinition::readSection(std::string_view section) {
    sections.push_back(keep(section));
}

void PluginDefinition::hook(std::string_view stage, StageRun run, Order order) {
    stageHooks.push_back({.stage = std::string(stage), .run = run, .before = keep(order.before), .after = keep(order.after)});
}

void PluginDefinition::addStage(std::string_view stage, std::string_view parent, Order order) {
    declaredStages.push_back({.stage = std::string(stage), .parent = std::string(parent), .before = keep(order.before), .after = keep(order.after)});
}

void PluginDefinition::hookLaunch(std::string_view phase, LaunchRun run, Order order) {
    launchHooks.push_back({.phase = std::string(phase), .run = run, .before = keep(order.before), .after = keep(order.after)});
}

const HaylenPluginDefinition& PluginDefinition::build() {
    builtProvisions.clear();
    for (const Provision& provision : provisions) {
        builtProvisions.push_back({.service = ContractValues::toC(provision.service), .object = provision.object, .flags = provision.flags, .wrapped = provision.wrapped, .before = toNames(provision.before), .after = toNames(provision.after)});
    }

    builtRequirements.clear();
    for (const Requirement& requirement : requirements) {
        builtRequirements.push_back({.service = ContractValues::toC(requirement.service), .flags = requirement.flags, .resolved = requirement.resolved});
    }

    builtStageHooks.clear();
    for (const StageHook& stageHook : stageHooks) {
        builtStageHooks.push_back({.stage = ContractValues::toC(stageHook.stage), .before = toNames(stageHook.before), .after = toNames(stageHook.after), .run = stageHook.run});
    }

    builtDeclaredStages.clear();
    for (const DeclaredStage& declared : declaredStages) {
        builtDeclaredStages.push_back({.stage = ContractValues::toC(declared.stage), .parent = ContractValues::toC(declared.parent), .before = toNames(declared.before), .after = toNames(declared.after)});
    }

    builtLaunchHooks.clear();
    for (const LaunchHook& launchHook : launchHooks) {
        builtLaunchHooks.push_back({.phase = ContractValues::toC(launchHook.phase), .before = toNames(launchHook.before), .after = toNames(launchHook.after), .run = launchHook.run});
    }

    definition = {
        .contractVersion = HAYLEN_CONTRACT_VERSION,
        .scope = scope == Scope::Process ? static_cast<std::uint32_t>(HAYLEN_PLUGIN_SCOPE_PROCESS) : static_cast<std::uint32_t>(HAYLEN_PLUGIN_SCOPE_ENGINE),
        .id = ContractValues::toC(id),
        .name = ContractValues::toC(name),
        .version = ContractValues::toC(version),
        .provisions = builtProvisions.data(),
        .provisionCount = builtProvisions.size(),
        .requirements = builtRequirements.data(),
        .requirementCount = builtRequirements.size(),
        .configSections = toNames(sections),
        .declaredStages = builtDeclaredStages.data(),
        .declaredStageCount = builtDeclaredStages.size(),
        .stages = builtStageHooks.data(),
        .stageCount = builtStageHooks.size(),
        .launchHooks = builtLaunchHooks.data(),
        .launchHookCount = builtLaunchHooks.size(),
        .self = entries.self,
        .start = entries.start,
        .stop = entries.stop,
        .startProcess = entries.startProcess,
        .stopProcess = entries.stopProcess,
        .release = nullptr,
    };
    return definition;
}

HaylenString PluginDefinition::keep(std::string_view text) {
    return ContractValues::toC(texts.emplace_back(text));
}

std::vector<HaylenString> PluginDefinition::keep(const std::vector<std::string>& values) {
    std::vector<HaylenString> kept;
    kept.reserve(values.size());
    for (const std::string& value : values) {
        kept.push_back(keep(value));
    }

    return kept;
}

HaylenNames PluginDefinition::toNames(const std::vector<HaylenString>& names) noexcept {
    return {.items = names.data(), .count = names.size()};
}

} // namespace haylen::core
