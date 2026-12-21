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
        stages[index].steps = planStage(index);
    }

    pending.resize(stages.size());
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

void StageRunner::addHook(AddedHook added) {
    const std::size_t stage = added.stage;
    addedHooks.push_back(std::make_unique<AddedHook>(std::move(added)));
    try {
        pending[stage] = planStage(stage);
    } catch (...) {
        addedHooks.pop_back();
        throw;
    }
}

void StageRunner::removeHook(HaylenHandle handle) {
    const auto found = std::ranges::find(addedHooks, handle, [](const std::unique_ptr<AddedHook>& added) { return added->handle; });
    if (found == addedHooks.end()) {
        return;
    }

    const std::size_t stage = (*found)->stage;
    addedHooks.erase(found);
    pending[stage] = planStage(stage);
}

const StageRunner::AddedHook* StageRunner::findHook(HaylenHandle handle) const noexcept {
    const auto found = std::ranges::find(addedHooks, handle, [](const std::unique_ptr<AddedHook>& added) { return added->handle; });
    return found == addedHooks.end() ? nullptr : found->get();
}

void StageRunner::refresh(std::size_t stage) {
    std::optional<std::vector<Step>>& waiting = pending[stage];
    if (!waiting) {
        return;
    }

    stages[stage].steps = std::move(*waiting);
    waiting.reset();
}

// The steps of a stage are the hooks that plugins give it, the hooks that they add while the app runs and the stages that plugins add inside it, each placed by the order that its plugin declares. An added hook follows the other hooks of its plugin, and the hooks of plugins outside the scope follow every other hook in the order they were added.
std::vector<StageRunner::Step> StageRunner::planStage(std::size_t index) const {
    const std::string_view name = stages[index].name;
    std::vector<Node> nodes;
    for (std::size_t participant = 0; participant < participants.size(); ++participant) {
        const std::string_view id = participants[participant].id;
        const HaylenPluginDefinition& definition = *participants[participant].definition;
        for (const HaylenStageHook& hook : std::span(definition.stages, definition.stageCount)) {
            if (getText(hook.stage) == name) {
                nodes.push_back({.participant = participant, .id = id, .before = hook.before, .after = hook.after, .hook = &hook});
            }
        }

        for (std::size_t declared = 0; declared < declarations.size(); ++declared) {
            if (declarers[declared] == participant && getText(declarations[declared]->parent) == name) {
                nodes.push_back({.participant = participant, .id = id, .before = declarations[declared]->before, .after = declarations[declared]->after, .stage = kStageCount + declared});
            }
        }

        for (const std::unique_ptr<AddedHook>& added : addedHooks) {
            if (added->stage == index && added->plugin == id) {
                nodes.push_back({.participant = participant, .id = id, .added = added.get()});
            }
        }
    }

    for (const std::unique_ptr<AddedHook>& added : addedHooks) {
        const bool outside = std::ranges::none_of(participants, [&added](const Participant& participant) { return participant.id == added->plugin; });
        if (added->stage == index && outside) {
            nodes.push_back({.participant = participants.size(), .id = added->plugin, .added = added.get()});
        }
    }

    std::vector<Step> steps;
    for (const Node& node : sort(std::move(nodes), std::format("the stage \"{}\"", name))) {
        steps.push_back({.participant = node.participant, .hook = node.hook, .added = node.added == nullptr ? 0 : node.added->handle, .stage = node.stage});
    }

    return steps;
}

void StageRunner::planPhases() {
    for (const auto& [name, phase] : LaunchPhaseNames::kNames) {
        std::vector<Node> nodes;
        for (std::size_t participant = 0; participant < participants.size(); ++participant) {
            const HaylenPluginDefinition& definition = *participants[participant].definition;
            for (const HaylenLaunchHook& hook : std::span(definition.launchHooks, definition.launchHookCount)) {
                if (getText(hook.phase) == name) {
                    nodes.push_back({.participant = participant, .id = participants[participant].id, .before = hook.before, .after = hook.after, .launch = &hook});
                }
            }
        }

        for (const Node& node : sort(std::move(nodes), std::format("the launch phase \"{}\"", name))) {
            phases[static_cast<std::size_t>(phase)].push_back({.participant = node.participant, .hook = node.launch});
        }
    }
}

// The first node that no pending node must precede runs next, so the order follows `before` and `after` and otherwise keeps the order of the plugins.
// Every node keeps its place in the list unless a `before` or an `after` needs another node first, which is placed just ahead of it, so an order moves only the nodes it needs.
std::vector<StageRunner::Node> StageRunner::sort(std::vector<Node> nodes, std::string_view place) {
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        nodes[index].sequence = index;
    }

    Sorting sorting{.nodes = nodes, .place = place, .marks = std::vector<Sorting::Mark>(nodes.size(), Sorting::Mark::Waiting), .path = {}, .sorted = {}};
    sorting.sorted.reserve(nodes.size());
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        visit(sorting, index);
    }

    return std::move(sorting.sorted);
}

// A node that its own visit reaches again precedes itself through the nodes of the path since its visit, whose plugins the sentence names.
void StageRunner::visit(Sorting& sorting, std::size_t index) {
    if (sorting.marks[index] == Sorting::Mark::Placed) {
        return;
    }

    if (sorting.marks[index] == Sorting::Mark::Visiting) {
        std::vector<std::string_view> ids;
        for (auto visited = std::ranges::find(sorting.path, index); visited != sorting.path.end(); ++visited) {
            const std::string_view id = sorting.nodes[*visited].id;
            if (std::ranges::find(ids, id) == ids.end()) {
                ids.push_back(id);
            }
        }

        std::string listed;
        for (std::size_t position = 0; position < ids.size(); ++position) {
            listed += std::format("{}\"{}\"", position == 0 ? "" : position + 1 == ids.size() ? " and " : ", ", ids[position]);
        }

        throw PluginSet::Error(PluginSet::Error::Problem::Cycle, std::format("The plugins {} order their hooks of {} before and after one another, so none of them can run first. Remove one of the plugins from the \"before\" or \"after\" of another.", listed, sorting.place));
    }

    sorting.marks[index] = Sorting::Mark::Visiting;
    sorting.path.push_back(index);
    for (std::size_t other = 0; other < sorting.nodes.size(); ++other) {
        if (other != index && precedes(sorting.nodes[other], sorting.nodes[index])) {
            visit(sorting, other);
        }
    }

    sorting.path.pop_back();
    sorting.marks[index] = Sorting::Mark::Placed;
    sorting.sorted.push_back(sorting.nodes[index]);
}

// The steps that the definition of a plugin gives keep their order, while a hook added while the app runs is placed by its own `before` and `after` alone, so the hooks of one plugin never contradict each other.
bool StageRunner::precedes(const Node& first, const Node& second) noexcept {
    if (first.id == second.id && first.added == nullptr && second.added == nullptr) {
        return first.sequence < second.sequence;
    }

    return names(first, true, second.id) || names(second, false, first.id);
}

bool StageRunner::names(const Node& node, bool before, std::string_view id) noexcept {
    if (node.added == nullptr) {
        return names(before ? node.before : node.after, id);
    }

    const std::vector<std::string>& listed = before ? node.added->before : node.added->after;
    return std::ranges::find(listed, id) != listed.end();
}

bool StageRunner::names(HaylenNames list, std::string_view id) noexcept {
    return std::ranges::any_of(std::span(list.items, list.count), [id](HaylenString name) { return getText(name) == id; });
}

std::string_view StageRunner::getText(HaylenString text) noexcept {
    return text.size == 0 ? std::string_view() : std::string_view(text.data, text.size);
}

} // namespace haylen::core
