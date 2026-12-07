#include "core/kernel/PluginScope.hpp"

#include <format>
#include <span>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"

namespace haylen::core {

PluginScope::PluginScope(PluginSet plugins, ServiceRegistry& services, PluginScope* process) : set(std::move(plugins)), registry(services), kernel(services.getInterface()) {
    if (process != nullptr) {
        for (const Member& inherited : process->members) {
            if (inherited.started) {
                Member member;
                member.entry = inherited.entry;
                member.inherited = true;
                members.push_back(member);
            }
        }
    }

    for (PluginSet::Entry* entry : set.sortByRequirements()) {
        Member member;
        member.entry = entry;
        members.push_back(member);
    }

    for (std::size_t index = 0; index < kStageCount; ++index) {
        stageNames[index] = Names::intern(kStageNames[index]);
    }

    registerServices();
}

// The plugins of the scope go in the reverse order of their start, so a plugin goes before the plugins it builds on.
PluginScope::~PluginScope() {
    for (auto member = members.rbegin(); member != members.rend(); ++member) {
        if (!member->inherited) {
            member->entry->face.reset();
        }
    }
}

// The provider that the set resolves for each service goes in first, and its wrappers stack over it from the innermost, each one receiving the object it stands in front of, also a service of the kernel.
void PluginScope::registerServices() {
    for (const std::unique_ptr<PluginSet::Entry>& entry : set.entries) {
        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            const std::string_view service = PluginSet::getText(provision.service);
            if ((provision.flags & HAYLEN_PROVISION_WRAPS) == 0 && set.resolve(service) == entry.get()) {
                registry.set(service, provision.object);
            }
        }
    }

    for (const std::unique_ptr<PluginSet::Entry>& entry : set.entries) {
        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            if ((provision.flags & HAYLEN_PROVISION_WRAPS) == 0) {
                continue;
            }

            // The innermost wrapper of a service stacks all of them, once.
            const std::string_view service = PluginSet::getText(provision.service);
            const std::vector<PluginSet::Entry*> wrappers = set.sortWrappers(service);
            if (wrappers.front() != entry.get()) {
                continue;
            }

            std::optional<HaylenObject> current = registry.find(service);
            for (PluginSet::Entry* wrapper : wrappers) {
                for (const HaylenServiceProvision& wrapping : std::span(wrapper->definition.provisions, wrapper->definition.provisionCount)) {
                    if ((wrapping.flags & HAYLEN_PROVISION_WRAPS) != 0 && PluginSet::getText(wrapping.service) == service) {
                        *wrapping.wrapped = current.value_or(HaylenObject{});
                        current = wrapping.object;
                    }
                }
            }

            registry.set(service, current.value_or(HaylenObject{}));
        }
    }
}

PluginsClient::Info PluginScope::describe(const Member& member) const noexcept {
    const HaylenPluginDefinition& definition = member.entry->definition;
    const auto scope = definition.scope == HAYLEN_PLUGIN_SCOPE_PROCESS ? PluginsClient::Scope::Process : PluginsClient::Scope::Engine;
    return {.id = member.getId(), .name = PluginSet::getText(definition.name), .version = PluginSet::getText(definition.version), .scope = scope, .started = member.started};
}

void PluginScope::resolve(const Member& member) const {
    const HaylenPluginDefinition& definition = member.entry->definition;
    for (const HaylenServiceRequirement& requirement : std::span(definition.requirements, definition.requirementCount)) {
        *requirement.resolved = registry.find(PluginSet::getText(requirement.service)).value_or(HaylenObject{});
    }
}

void PluginScope::start(Member& member) {
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.scope == HAYLEN_PLUGIN_SCOPE_ENGINE) {
        resolve(member);
    }

    if (definition.start != nullptr) {
        ContractGuard::Collector collector;
        check(member, definition.start(definition.self, &kernel, collector.getError()), collector, "start");
    }

    member.started = true;
    for (const HaylenStageHook& hook : std::span(definition.stages, definition.stageCount)) {
        for (std::size_t index = 0; index < kStageCount; ++index) {
            if (PluginSet::getText(hook.stage) == kStageNames[index]) {
                hooks[index].push_back({.run = hook.run, .member = &member});
            }
        }
    }
}

void PluginScope::stop(Member& member) {
    for (std::vector<Hook>& stage : hooks) {
        std::erase_if(stage, [&member](const Hook& hook) { return hook.member == &member; });
    }

    member.started = false;
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.stop != nullptr) {
        definition.stop(definition.self);
    }

    if (Plugin* face = member.getFace()) {
        face->rethrowFailure();
    }
}

void PluginScope::startProcess(Member& member) {
    resolve(member);
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.startProcess != nullptr) {
        ContractGuard::Collector collector;
        check(member, definition.startProcess(definition.self, &kernel, collector.getError()), collector, "startProcess");
    }

    member.started = true;
}

void PluginScope::stopProcess(Member& member) {
    member.started = false;
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.stopProcess != nullptr) {
        definition.stopProcess(definition.self);
    }

    if (Plugin* face = member.getFace()) {
        face->rethrowFailure();
    }
}

void PluginScope::runLaunch(std::string_view phase, const std::optional<Kernel::Exit>& exit) {
    for (Member& member : members) {
        const HaylenPluginDefinition& definition = member.entry->definition;
        for (const HaylenLaunchHook& hook : std::span(definition.launchHooks, definition.launchHookCount)) {
            if (!member.started || exit || PluginSet::getText(hook.phase) != phase) {
                continue;
            }

            ContractGuard::Collector collector;
            check(member, hook.run(definition.self, &kernel, collector.getError()), collector, phase);
        }
    }
}

// The hooks that a plugin adds while the stage runs, which none does since plugins start only with their scope, wait for the next frame, so the loop reaches the hooks by index up to the count it began with.
void PluginScope::runStage(Stage stage, HaylenStageContext context) {
    const auto index = static_cast<std::size_t>(stage);
    const std::vector<Hook>& stageHooks = hooks[index];
    context.header.type = HAYLEN_STAGE_CONTEXT_TYPE;
    context.stage = stageNames[index];
    for (std::size_t hook = 0, count = stageHooks.size(); hook < count; ++hook) {
        const Hook& running = stageHooks[hook];
        const HaylenPluginDefinition& definition = running.member->entry->definition;
        ContractGuard::Collector collector;
        check(*running.member, running.run(definition.self, &context, collector.getError()), collector, kStageNames[index]);
    }
}

// A plugin of C++ keeps its failure with its own type, which goes on as it was thrown, so an error of a script keeps its stack, and every other plugin fails with the sentence it wrote.
void PluginScope::check(const Member& member, HaylenResult result, ContractGuard::Collector& collector, std::string_view step) {
    if (result == HAYLEN_RESULT_OK) {
        return;
    }

    if (Plugin* face = member.getFace()) {
        face->rethrowFailure();
    }

    const std::string_view reason = collector.getMessage().empty() ? std::string_view("It gave no reason.") : std::string_view(collector.getMessage());
    throw ContractError(result, std::format("The plugin \"{}\" failed in \"{}\". {}", member.getId(), step, reason), collector.getCode());
}

std::vector<std::string_view> PluginScope::getConfigSections() const {
    std::vector<std::string_view> sections;
    for (const Member& member : members) {
        const HaylenNames read = member.entry->definition.configSections;
        for (std::size_t index = 0; index < read.count; ++index) {
            sections.push_back(PluginSet::getText(read.items[index]));
        }
    }

    return sections;
}

} // namespace haylen::core
