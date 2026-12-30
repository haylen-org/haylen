#include "core/kernel/PluginScope.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <utility>

#include "core/kernel/LaunchPhaseNames.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Frames.hpp"

namespace haylen::core {

PluginScope::PluginScope(PluginSet& plugins, ServiceRegistry& services, PluginScope* process) : set(plugins), registry(services), kernel(services.getInterface()) {
    for (PluginSet::Entry* entry : set.sortByRequirements(process)) {
        Member member;
        member.entry = entry;
        member.inherited = process != nullptr && PluginSet::isProcess(*entry);
        members.push_back(member);
    }

    for (const Member& member : members) {
        participants.push_back({.id = member.getId(), .definition = &member.entry->definition});
    }

    runner = std::make_unique<StageRunner>(participants);
    addServices();
}

// Every plugin lets go of the objects of the others first, and then the plugins of C++ go in the reverse order of their start, so a plugin goes before the plugins it builds on.
PluginScope::~PluginScope() {
    for (auto member = members.rbegin(); member != members.rend(); ++member) {
        if (Plugin* face = member->getFace(); face != nullptr && !member->inherited) {
            face->releaseObjects();
        }
    }

    for (auto member = members.rbegin(); member != members.rend(); ++member) {
        if (!member->inherited) {
            member->entry->face.reset();
        }
    }
}

// The provider that the set resolves for each service goes in first, and its wrappers stack over it from the innermost, each one receiving the object it stands in front of, also a service of the kernel.
void PluginScope::addServices() {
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

std::vector<PluginSet::Entry*> PluginScope::getStartedEntries() const {
    std::vector<PluginSet::Entry*> entries;
    for (const Member& member : members) {
        if (member.started) {
            entries.push_back(member.entry);
        }
    }

    return entries;
}

PluginsClient::Info PluginScope::describe(const Member& member) const noexcept {
    const HaylenPluginDefinition& definition = member.entry->definition;
    const auto scope = definition.scope == HAYLEN_PLUGIN_SCOPE_PROCESS ? PluginsClient::Scope::Process : PluginsClient::Scope::Engine;
    return {.id = member.getId(), .name = PluginSet::getText(definition.name), .version = PluginSet::getText(definition.version), .scope = scope, .started = member.started};
}

// A plugin of the process receives the services of the process once, as the process starts it, and those that it marks as services of the engine from each engine, so the latter stay empty until an engine starts its part.
void PluginScope::resolve(const Member& member) const {
    const HaylenPluginDefinition& definition = member.entry->definition;
    for (const HaylenServiceRequirement& requirement : std::span(definition.requirements, definition.requirementCount)) {
        const bool waits = PluginSet::isProcess(*member.entry) && PluginSet::isOfEngine(requirement);
        if (member.inherited == waits) {
            *requirement.resolved = registry.find(PluginSet::getText(requirement.service)).value_or(HaylenObject{});
        } else if (waits) {
            *requirement.resolved = {};
        }
    }
}

void PluginScope::clearEngineServices(const Member& member) {
    const HaylenPluginDefinition& definition = member.entry->definition;
    for (const HaylenServiceRequirement& requirement : std::span(definition.requirements, definition.requirementCount)) {
        if (PluginSet::isOfEngine(requirement)) {
            *requirement.resolved = {};
        }
    }
}

void PluginScope::start(Member& member) {
    resolve(member);
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.start != nullptr) {
        ContractGuard::Collector collector;
        check(member, definition.start(definition.self, &kernel, collector.getError()), collector, "start");
    }

    member.started = true;
}

void PluginScope::stop(Member& member) {
    member.started = false;
    const HaylenPluginDefinition& definition = member.entry->definition;
    if (definition.stop != nullptr) {
        definition.stop(definition.self);
    }

    if (member.inherited) {
        clearEngineServices(member);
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

void PluginScope::runLaunch(Kernel::Phase phase, const std::optional<Kernel::Exit>& exit) {
    for (const StageRunner::LaunchStep& step : runner->getLaunch(phase)) {
        Member& member = members[step.participant];
        if (!member.started || exit) {
            continue;
        }

        ContractGuard::Collector collector;
        check(member, step.hook->run(member.entry->definition.self, &kernel, collector.getError()), collector, LaunchPhaseNames::name(phase));
    }
}

void PluginScope::runStage(Stage stage, HaylenStageContext context) {
    context.header.type = HAYLEN_STAGE_CONTEXT_TYPE;
    runSteps(static_cast<std::size_t>(stage), context);
}

// A stage that a plugin adds runs while that plugin runs, and its hooks receive its own name. A stage takes the order of the hooks added or removed since its last run before it runs, so its order never changes while it runs, a plugin that stops while a stage runs skips its later hooks, and a hook that leaves while its stage runs runs no more.
void PluginScope::runSteps(std::size_t stage, HaylenStageContext context) {
    runner->refresh(stage);
    const StageRunner::StagePlan& plan = runner->getStage(stage);
    context.stage = plan.interned;
    if (markers != nullptr) {
        markers->enterStage(plan.interned);
    }

    for (const StageRunner::Step& step : plan.steps) {
        if (step.added != 0) {
            runAdded(step.added, context);
            continue;
        }

        Member& member = members[step.participant];
        if (!member.started) {
            continue;
        }

        if (step.hook == nullptr) {
            runSteps(step.stage, context);
            continue;
        }

        ContractGuard::Collector collector;
        check(member, step.hook->run(member.entry->definition.self, &context, collector.getError()), collector, plan.name);
    }
}

// The hook is copied before it runs, since a hook may remove itself while it runs.
void PluginScope::runAdded(HaylenHandle handle, const HaylenStageContext& context) const {
    const StageRunner::AddedHook* added = runner->findHook(handle);
    if (added == nullptr) {
        return;
    }

    const StageHookClient hook = added->hook;
    hook.run({.stage = context.stage, .frame = context.frame, .delta = context.delta, .step = context.step, .drawing = context.drawing, .next = nullptr});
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
