#include "core/kernel/StageRunner.hpp"

#include <algorithm>
#include <format>
#include <ranges>
#include <utility>

#include "core/kernel/LaunchPhaseNames.hpp"
#include "core/kernel/StageNames.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/PluginSet.hpp"

namespace haylen::core {

StageRunner::StageRunner(std::span<const Participant> scope) : participants(scope) {
    for (const std::string_view name : StageNames::kNames | std::views::keys) {
        stages.push_back({.name = std::string(name), .interned = Names::intern(name), .steps = {}});
    }

    addStages();
    checkHooks();
    for (std::size_t index = 0; index < stages.size(); ++index) {
        planStage(index);
    }

    planPhases();
}

std::optional<std::size_t> StageRunner::find(std::string_view name) const noexcept {
    const auto found = std::ranges::find(stages, name, &StagePlan::name);
    if (found == stages.end()) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(found - stages.begin());
}

// Every stage that a plugin adds needs a name of its own and a parent that the frame has, which may be a stage that another plugin adds.
void StageRunner::addStages() {
    for (std::size_t participant = 0; participant < participants.size(); ++participant) {
        const HaylenPluginDefinition& definition = *participants[participant].definition;
        for (const HaylenStageDeclaration& declaration : std::span(definition.declaredStages, definition.declaredStageCount)) {
            const std::string_view name = getText(declaration.stage);
            if (const std::optional<std::size_t> existing = find(name)) {
                const std::string_view owner = *existing < kStageCount ? std::string_view("the frame") : participants[declarers[*existing - kStageCount]].id;
                throw PluginSet::Error(PluginSet::Error::Problem::Stage, std::format("The plugin \"{}\" adds the stage \"{}\", which {} has already. Give the stage a name of its own, such as one that starts with the id of the plugin.", participants[participant].id, name, owner == "the frame" ? owner : std::format("the plugin \"{}\"", owner)));
            }

            stages.push_back({.name = std::string(name), .interned = Names::intern(name), .steps = {}});
            declarations.push_back(&declaration);
            declarers.push_back(participant);
        }
    }

    for (std::size_t index = 0; index < declarations.size(); ++index) {
        const std::string_view parent = getText(declarations[index]->parent);
        if (!find(parent)) {
            throw PluginSet::Error(PluginSet::Error::Problem::Stage, std::format("The plugin \"{}\" adds the stage \"{}\" inside the stage \"{}\", which the frame does not have. Name a stage of the frame or a stage that another plugin adds.", participants[declarers[index]].id, stages[kStageCount + index].name, parent));
        }
    }

    // A stage that runs inside itself, through the stages it runs in, could never run.
    for (std::size_t index = 0; index < declarations.size(); ++index) {
        std::size_t current = kStageCount + index;
        for (std::size_t depth = 0; current >= kStageCount; ++depth) {
            if (depth > declarations.size()) {
                throw PluginSet::Error(PluginSet::Error::Problem::Cycle, std::format("The stage \"{}\" that the plugin \"{}\" adds runs inside itself through the stages it runs in, so it can never run. Give it a parent outside the stages that run inside it.", stages[kStageCount + index].name, participants[declarers[index]].id));
            }

            current = *find(getText(declarations[current - kStageCount]->parent));
        }
    }
}

void StageRunner::checkHooks() const {
    for (const Participant& participant : participants) {
        for (const HaylenStageHook& hook : std::span(participant.definition->stages, participant.definition->stageCount)) {
            if (!find(getText(hook.stage))) {
                throw PluginSet::Error(PluginSet::Error::Problem::Stage, std::format("The plugin \"{}\" hooks the stage \"{}\", which the frame does not have. Hook a stage of the frame or a stage that another plugin of the set adds.", participant.id, getText(hook.stage)));
            }
        }
    }
}

// The steps of a stage are the hooks that plugins give it and the stages that plugins add inside it, each placed by the order that its plugin declares.
void StageRunner::planStage(std::size_t index) {
    const std::string_view name = stages[index].name;
    std::vector<Node> nodes;
    for (std::size_t participant = 0; participant < participants.size(); ++participant) {
        const HaylenPluginDefinition& definition = *participants[participant].definition;
        for (const HaylenStageHook& hook : std::span(definition.stages, definition.stageCount)) {
            if (getText(hook.stage) == name) {
                nodes.push_back({.participant = participant, .before = hook.before, .after = hook.after, .hook = &hook});
            }
        }

        for (std::size_t declared = 0; declared < declarations.size(); ++declared) {
            if (declarers[declared] == participant && getText(declarations[declared]->parent) == name) {
                nodes.push_back({.participant = participant, .before = declarations[declared]->before, .after = declarations[declared]->after, .stage = kStageCount + declared});
            }
        }
    }

    for (const Node& node : sort(std::move(nodes), std::format("the stage \"{}\"", name))) {
        stages[index].steps.push_back({.participant = node.participant, .hook = node.hook, .stage = node.stage});
    }
}

void StageRunner::planPhases() {
    for (const auto& [name, phase] : LaunchPhaseNames::kNames) {
        std::vector<Node> nodes;
        for (std::size_t participant = 0; participant < participants.size(); ++participant) {
            const HaylenPluginDefinition& definition = *participants[participant].definition;
            for (const HaylenLaunchHook& hook : std::span(definition.launchHooks, definition.launchHookCount)) {
                if (getText(hook.phase) == name) {
                    nodes.push_back({.participant = participant, .before = hook.before, .after = hook.after, .launch = &hook});
                }
            }
        }

        for (const Node& node : sort(std::move(nodes), std::format("the launch phase \"{}\"", name))) {
            phases[static_cast<std::size_t>(phase)].push_back({.participant = node.participant, .hook = node.launch});
        }
    }
}

// The first node that no pending node must precede runs next, so the order follows `before` and `after` and otherwise keeps the order of the plugins.
std::vector<StageRunner::Node> StageRunner::sort(std::vector<Node> nodes, std::string_view place) const {
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        nodes[index].sequence = index;
    }

    std::vector<Node> sorted;
    sorted.reserve(nodes.size());
    while (!nodes.empty()) {
        // clang-format off
        const auto ready = std::ranges::find_if(nodes, [this, &nodes](const Node& candidate) {
            return std::ranges::none_of(nodes, [this, &candidate](const Node& other) { return precedes(other, candidate); });
        });
        // clang-format on

        if (ready == nodes.end()) {
            std::vector<std::string_view> ids;
            for (const Node& node : nodes) {
                if (std::ranges::find(ids, participants[node.participant].id) == ids.end()) {
                    ids.push_back(participants[node.participant].id);
                }
            }

            std::string listed;
            for (std::size_t index = 0; index < ids.size(); ++index) {
                listed += std::format("{}\"{}\"", index == 0 ? "" : index + 1 == ids.size() ? " and " : ", ", ids[index]);
            }

            throw PluginSet::Error(PluginSet::Error::Problem::Cycle, std::format("The plugins {} order their hooks of {} before and after one another, so none of them can run first. Remove one of the plugins from the \"before\" or \"after\" of another.", listed, place));
        }

        sorted.push_back(*ready);
        nodes.erase(ready);
    }

    return sorted;
}

// The steps of one plugin keep the order that its definition gives them.
bool StageRunner::precedes(const Node& first, const Node& second) const noexcept {
    if (first.participant == second.participant) {
        return first.sequence < second.sequence;
    }

    const std::string_view firstId = participants[first.participant].id;
    const std::string_view secondId = participants[second.participant].id;
    return names(first.before, secondId) || names(second.after, firstId);
}

bool StageRunner::names(HaylenNames list, std::string_view id) noexcept {
    return std::ranges::any_of(std::span(list.items, list.count), [id](HaylenString name) { return getText(name) == id; });
}

std::string_view StageRunner::getText(HaylenString text) noexcept {
    return text.size == 0 ? std::string_view() : std::string_view(text.data, text.size);
}

} // namespace haylen::core
