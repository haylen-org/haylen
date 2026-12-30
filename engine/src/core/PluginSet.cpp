#include "haylen/core/PluginSet.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <span>
#include <string>
#include <utility>

#include "core/kernel/PluginScope.hpp"
#include "core/kernel/StageRunner.hpp"
#include "haylen/contract/c/HaylenContractVersion.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/ProcessServices.hpp"

namespace haylen::core {

PluginSet::PluginSet(Kernel& owner) : kernel(&owner) {}

PluginSet::~PluginSet() {
    releasePlugins();
}

PluginSet::PluginSet(PluginSet&& other) noexcept = default;

PluginSet& PluginSet::operator=(PluginSet&& other) noexcept {
    if (this != &other) {
        releasePlugins();
        kernel = other.kernel;
        package = std::move(other.package);
        entries = std::move(other.entries);
        choices = std::move(other.choices);
        withheld = std::move(other.withheld);
        removedProvisions = std::move(other.removedProvisions);
    }

    return *this;
}

// The plugins go in the reverse order of the set, so a plugin goes before the plugins it builds on.
void PluginSet::releasePlugins() noexcept {
    while (!entries.empty()) {
        entries.pop_back();
    }
}

PluginSet::Entry::~Entry() {
    if (definition.release != nullptr) {
        definition.release(definition.self);
    }
}

void PluginSet::add(std::unique_ptr<Plugin> plugin) {
    adopt(describe(std::move(plugin)), false);
}

void PluginSet::addBuiltIn(std::unique_ptr<Plugin> plugin) {
    adopt(describe(std::move(plugin)), true);
}

std::unique_ptr<PluginSet::Entry> PluginSet::describe(std::unique_ptr<Plugin> plugin) {
    auto entry = std::make_unique<Entry>();
    entry->built = std::make_unique<PluginDefinition>();
    plugin->describe(*entry->built);
    entry->definition = entry->built->build();
    entry->id = entry->built->getId();
    entry->face = std::move(plugin);
    if (entry->id.empty()) {
        throw Error(Error::Problem::Entry, "A plugin of C++ defines no id, so the plugin set cannot hold it.");
    }

    return entry;
}

// The version comes first in the definition, so a plugin of another version is refused before anything else of its definition is read, its `release` included.
void PluginSet::add(std::string_view id, HaylenPluginEntry function) {
    auto entry = std::make_unique<Entry>();
    entry->id = id;
    HaylenPluginDefinition definition{};
    const HaylenResult result = function(&kernel->getInterface(), &definition);
    if (result != HAYLEN_RESULT_OK) {
        throw Error(Error::Problem::Entry, std::format("The plugin \"{}\" could not fill its definition and answered \"{}\".", id, ContractError::getResultName(result)));
    }

    if (definition.contractVersion != HAYLEN_CONTRACT_VERSION) {
        throw Error(Error::Problem::Version, std::format("The plugin \"{}\" was built for version {} of the plugin contract, while this engine runs version {}. Build the plugin again with this version of Haylen.", id, definition.contractVersion, static_cast<std::uint32_t>(HAYLEN_CONTRACT_VERSION)));
    }

    entry->definition = definition;
    if (getText(definition.id) != id) {
        throw Error(Error::Problem::Entry, std::format("The entry of the plugin \"{}\" defines the plugin \"{}\" instead.", id, getText(definition.id)));
    }

    adopt(std::move(entry), false);
}

void PluginSet::adopt(std::unique_ptr<Entry> entry, bool builtIn) {
    const std::string_view id = entry->id;
    if (!isValidId(id)) {
        throw Error(Error::Problem::Id, std::format("The plugin id \"{}\" is not valid. A plugin id is words of lowercase letters, digits and dashes that start with a letter, joined by dots, such as \"camera-scanner\" or \"maps.tiles\".", id));
    }

    const bool reserved = id.starts_with(kReservedPrefix);
    if (reserved && !builtIn) {
        throw Error(Error::Problem::Reserved, std::format("The plugin \"{}\" takes the prefix \"{}\", which only the plugins of the engine take. Give the plugin an id of its own, such as \"{}\", and provide or wrap the services of the engine under it.", id, kReservedPrefix, id.substr(kReservedPrefix.size())));
    }

    if (!reserved && builtIn) {
        throw Error(Error::Problem::Reserved, std::format("The plugin \"{}\" of the engine needs the prefix \"{}\" and its context.", id, kReservedPrefix));
    }

    if (find(entry->id) != nullptr) {
        throw Error(Error::Problem::Duplicate, std::format("The plugin set holds the plugin \"{}\" already, so a second plugin with that id cannot join it.", entry->id));
    }

    entries.push_back(std::move(entry));
}

void PluginSet::remove(std::string_view id) {
    const auto found = std::ranges::find(entries, id, &Entry::id);
    if (found == entries.end()) {
        throw Error(Error::Problem::Unknown, std::format("The plugin set holds no plugin \"{}\" to remove.", id));
    }

    const Entry& entry = **found;
    for (const HaylenServiceProvision& provision : std::span(entry.definition.provisions, entry.definition.provisionCount)) {
        if ((provision.flags & HAYLEN_PROVISION_WRAPS) == 0) {
            removedProvisions.emplace_back(getText(provision.service), entry.id);
        }
    }

    entries.erase(found);
}

void PluginSet::choose(std::string_view service, std::string_view id) {
    std::erase_if(choices, [service](const auto& choice) { return choice.first == service; });
    choices.emplace_back(service, id);
}

bool PluginSet::isValidId(std::string_view id) noexcept {
    std::size_t start = 0;
    while (start <= id.size()) {
        const std::size_t dot = std::min(id.find('.', start), id.size());
        const std::string_view word = id.substr(start, dot - start);
        if (word.empty() || word.front() < 'a' || word.front() > 'z') {
            return false;
        }

        const bool plain = std::ranges::all_of(word, [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= '0' && letter <= '9') || letter == '-'; });
        if (!plain) {
            return false;
        }

        start = dot + 1;
    }

    return true;
}

bool PluginSet::contains(std::string_view id) const noexcept {
    return find(id) != nullptr;
}

void PluginSet::withhold(std::string_view service) {
    withheld.emplace_back(service);
}

bool PluginSet::reaches(std::string_view service) const {
    return std::ranges::find(withheld, service) == withheld.end() && kernel->provides(service);
}

std::vector<std::string_view> PluginSet::getConfigSections() const {
    std::vector<std::string_view> sections = kernel->getConfigSections();
    for (const std::unique_ptr<Entry>& entry : entries) {
        const HaylenNames read = entry->definition.configSections;
        for (std::size_t index = 0; index < read.count; ++index) {
            sections.push_back(getText(read.items[index]));
        }
    }

    return sections;
}

void PluginSet::check(PluginDefinition::Scope scope) const {
    checkChoices();
    checkProviders();
    checkRequirements(scope);
    checkScope(scope);
    checkHooks(scope);
    checkWrappers();
    checkProcessServices();
}

PluginSet::Entry* PluginSet::find(std::string_view id) const noexcept {
    const auto found = std::ranges::find(entries, id, &Entry::id);
    return found == entries.end() ? nullptr : found->get();
}

std::vector<PluginSet::Entry*> PluginSet::findProviders(std::string_view service) const {
    std::vector<Entry*> providers;
    for (const std::unique_ptr<Entry>& entry : entries) {
        const std::span provisions(entry->definition.provisions, entry->definition.provisionCount);
        const bool provides = std::ranges::any_of(provisions, [service](const HaylenServiceProvision& provision) { return (provision.flags & HAYLEN_PROVISION_WRAPS) == 0 && getText(provision.service) == service; });
        if (provides) {
            providers.push_back(entry.get());
        }
    }

    return providers;
}

PluginSet::Entry* PluginSet::resolve(std::string_view service) const {
    const std::vector<Entry*> providers = findProviders(service);
    if (providers.size() == 1) {
        return providers.front();
    }

    const auto chosen = std::ranges::find(choices, service, &std::pair<std::string, std::string>::first);
    if (chosen == choices.end()) {
        return nullptr;
    }

    return find(chosen->second);
}

// Only the set of an embedded app keeps services of the process from its plugins.
const PluginScope* PluginSet::findProcess(PluginDefinition::Scope scope) const {
    const PluginScope* process = kernel->getScope();
    return scope == PluginDefinition::Scope::Engine && withheld.empty() ? process : nullptr;
}

std::vector<PluginSet::Entry*> PluginSet::sortByRequirements(const PluginScope* process) const {
    std::vector<Entry*> sorted;
    std::vector<Entry*> waiting;
    if (process != nullptr) {
        for (Entry* entry : process->getStartedEntries()) {
            placeAfterProviders(entry, process, waiting, sorted);
        }
    }

    for (const std::unique_ptr<Entry>& entry : entries) {
        placeAfterProviders(entry.get(), process, waiting, sorted);
    }

    return sorted;
}

// A provider that stands later in the set comes right before the first plugin that requires it, so no other plugin leaves its place. The plugins that wait for their providers lead from one to the next, so one that comes again closes a circle.
void PluginSet::placeAfterProviders(Entry* entry, const PluginScope* process, std::vector<Entry*>& waiting, std::vector<Entry*>& sorted) const {
    if (std::ranges::find(sorted, entry) != sorted.end()) {
        return;
    }

    if (const auto start = std::ranges::find(waiting, entry); start != waiting.end()) {
        throw Error(Error::Problem::Cycle, std::format("The plugins {} require services of one another, so none of them can start first.", quote(std::vector<Entry*>(start, waiting.end()))));
    }

    waiting.push_back(entry);
    for (const HaylenServiceRequirement& requirement : std::span(entry->definition.requirements, entry->definition.requirementCount)) {
        Entry* provider = findProvider(*entry, requirement, process);
        if (provider != nullptr && provider != entry) {
            placeAfterProviders(provider, process, waiting, sorted);
        }
    }

    waiting.pop_back();
    sorted.push_back(entry);
}

// A plugin of the process received the services of the process before any engine, so only the services that it marks as those of the engine come from the plugins of an engine.
PluginSet::Entry* PluginSet::findProvider(const Entry& entry, const HaylenServiceRequirement& requirement, const PluginScope* process) const {
    const std::string_view service = getText(requirement.service);
    if (isProcess(entry) && process == nullptr) {
        return isOfEngine(requirement) ? nullptr : resolve(service);
    }

    if (isProcess(entry) && !isOfEngine(requirement)) {
        return process->getSet().resolve(service);
    }

    Entry* provider = resolve(service);
    return provider == nullptr && process != nullptr ? process->getSet().resolve(service) : provider;
}

std::vector<PluginSet::Entry*> PluginSet::sortWrappers(std::string_view service) const {
    std::vector<Wrapper> pending;
    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            if ((provision.flags & HAYLEN_PROVISION_WRAPS) != 0 && getText(provision.service) == service) {
                pending.push_back({entry.get(), provision.before, provision.after});
            }
        }
    }

    // A wrapper is ready to stack next once every pending wrapper it stands outside of stacked, which those it names in `after` and those that name it in `before` are.
    // clang-format off
    const auto isReady = [&pending](const Wrapper& wrapper) {
        return std::ranges::none_of(pending, [&wrapper](const Wrapper& other) {
            return other.entry != wrapper.entry && (names(wrapper.after, other.entry->id) || names(other.before, wrapper.entry->id));
        });
    };
    // clang-format on

    std::vector<Entry*> sorted;
    while (!pending.empty()) {
        const auto ready = std::ranges::find_if(pending, isReady);
        if (ready == pending.end()) {
            std::vector<Entry*> left;
            for (const Wrapper& wrapper : pending) {
                left.push_back(wrapper.entry);
            }

            throw Error(Error::Problem::Cycle, std::format("The plugins {} wrap the service \"{}\" each before and after the other, so their wrappers cannot stack.", quote(left), service));
        }

        sorted.push_back(ready->entry);
        pending.erase(ready);
    }

    return sorted;
}

void PluginSet::checkChoices() const {
    for (const auto& [service, id] : choices) {
        const Entry* chosen = find(id);
        if (chosen == nullptr) {
            throw Error(Error::Problem::Choice, std::format("The app chooses the plugin \"{}\" for the service \"{}\", and the plugin set holds no plugin \"{}\".", id, service, id));
        }

        const std::vector<Entry*> providers = findProviders(service);
        if (std::ranges::find(providers, chosen) == providers.end()) {
            throw Error(Error::Problem::Choice, std::format("The app chooses the plugin \"{}\" for the service \"{}\", which the plugin does not provide.", id, service));
        }
    }
}

void PluginSet::checkProviders() const {
    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            const std::string_view service = getText(provision.service);
            const std::vector<Entry*> providers = findProviders(service);
            if (providers.size() < 2 || resolve(service) != nullptr) {
                continue;
            }

            throw Error(Error::Problem::TwoProviders, std::format("The plugins \"{}\" and \"{}\" both provide the service \"{}\". Remove one of them or choose the provider of the service.", providers[0]->id, providers[1]->id, service));
        }
    }
}

// A plugin of the process starts before any engine exists, so it requires a service of an engine only for its part of the engine, which each engine checks with its own plugins.
void PluginSet::checkRequirements(PluginDefinition::Scope scope) const {
    if (const PluginScope* process = findProcess(scope)) {
        for (const Entry* entry : process->getStartedEntries()) {
            for (const HaylenServiceRequirement& requirement : std::span(entry->definition.requirements, entry->definition.requirementCount)) {
                if (isOfEngine(requirement)) {
                    checkProvided(*entry, requirement);
                }
            }
        }
    }

    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const HaylenServiceRequirement& requirement : std::span(entry->definition.requirements, entry->definition.requirementCount)) {
            if (isProcess(*entry) && isOfEngine(requirement)) {
                continue;
            }

            const std::string_view service = getText(requirement.service);
            const Entry* provider = resolve(service);
            if (provider != nullptr && isProcess(*entry) && !isProcess(*provider)) {
                throw Error(Error::Problem::EngineService, std::format("The plugin \"{}\" of the process requires the service \"{}\", which only the plugin \"{}\" of the engine provides. A plugin of the process starts before any engine, so it marks the requirement as one of the engine and uses the service from its \"start\" on.", entry->id, service, provider->id));
            }

            if (provider == nullptr && isProcess(*entry) && Engine::provides(service)) {
                throw Error(Error::Problem::EngineService, std::format("The plugin \"{}\" of the process requires the service \"{}\", which each engine provides. A plugin of the process starts before any engine, so it marks the requirement as one of the engine and uses the service from its \"start\" on.", entry->id, service));
            }

            checkProvided(*entry, requirement);
        }
    }
}

void PluginSet::checkProvided(const Entry& entry, const HaylenServiceRequirement& requirement) const {
    const std::string_view service = getText(requirement.service);
    const bool optional = (requirement.flags & HAYLEN_REQUIREMENT_OPTIONAL) != 0;
    if (resolve(service) != nullptr || optional || reaches(service) || Engine::provides(service)) {
        return;
    }

    const auto removed = std::ranges::find(removedProvisions, service, &std::pair<std::string, std::string>::first);
    if (removed != removedProvisions.end()) {
        throw Error(Error::Problem::Missing, std::format("The plugin \"{0}\" requires the service \"{1}\", which the plugin \"{2}\" provides, and the app removes \"{2}\". Keep \"{2}\", or add a plugin that provides the service.", entry.id, service, removed->second));
    }

    if (std::ranges::find(withheld, service) != withheld.end()) {
        throw Error(Error::Problem::Missing, std::format("The plugin \"{}\" requires the service \"{}\", which an embedded app does not reach. A plugin that runs in an embedded app marks the service as optional and works without it.", entry.id, service));
    }

    throw Error(Error::Problem::Missing, std::format("The plugin \"{}\" requires the service \"{}\", which no plugin provides. Add a plugin that provides it.", entry.id, service));
}

void PluginSet::checkScope(PluginDefinition::Scope scope) const {
    for (const std::unique_ptr<Entry>& entry : entries) {
        if (isProcess(*entry) == (scope == PluginDefinition::Scope::Process)) {
            continue;
        }

        if (scope == PluginDefinition::Scope::Process) {
            throw Error(Error::Problem::Scope, std::format("The plugin \"{}\" starts with each engine, so it joins the plugins of the engine instead of those of the process.", entry->id));
        }

        throw Error(Error::Problem::Scope, std::format("The plugin \"{}\" belongs to the process, so it joins the plugins of the process, which start before the first engine.", entry->id));
    }
}

// The stages and the launch phases order the hooks of the plugins of the process and of the set together, as the scope that starts the set runs them.
void PluginSet::checkHooks(PluginDefinition::Scope scope) const {
    static constexpr std::array kPhases{PluginDefinition::kEarly, PluginDefinition::kPlatform, PluginDefinition::kReady};

    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const HaylenLaunchHook& hook : std::span(entry->definition.launchHooks, entry->definition.launchHookCount)) {
            if (std::ranges::find(kPhases, getText(hook.phase)) == kPhases.end()) {
                throw Error(Error::Problem::Stage, std::format("The plugin \"{}\" hooks the launch phase \"{}\", which the process does not have.", entry->id, getText(hook.phase)));
            }

            if (!isProcess(*entry)) {
                throw Error(Error::Problem::Stage, std::format("The plugin \"{}\" hooks the launch phase \"{}\", which only plugins of the process hook.", entry->id, getText(hook.phase)));
            }
        }
    }

    std::vector<StageRunner::Participant> participants;
    for (const Entry* entry : sortByRequirements(findProcess(scope))) {
        participants.push_back({.id = entry->id, .definition = &entry->definition});
    }

    // The order throws the first hook that it cannot place.
    const StageRunner order(participants);
}

void PluginSet::checkWrappers() const {
    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            if ((provision.flags & HAYLEN_PROVISION_WRAPS) == 0) {
                continue;
            }

            const std::string_view service = getText(provision.service);
            const Entry* provider = resolve(service);
            if (provider == nullptr && isProcess(*entry) && Engine::provides(service)) {
                throw Error(Error::Problem::EngineService, std::format("The plugin \"{}\" of the process wraps the service \"{}\", which each engine provides. A plugin of the process wraps only services of the process, since it starts before any engine.", entry->id, service));
            }

            if (provider == nullptr && !reaches(service) && !Engine::provides(service)) {
                if (std::ranges::find(withheld, service) != withheld.end()) {
                    throw Error(Error::Problem::Missing, std::format("The plugin \"{}\" wraps the service \"{}\", which an embedded app does not reach. Leave the plugin out of the embedded app.", entry->id, service));
                }

                throw Error(Error::Problem::Missing, std::format("The plugin \"{}\" wraps the service \"{}\", which no plugin provides. Add a plugin that provides it.", entry->id, service));
            }

            static_cast<void>(sortWrappers(service));
        }
    }
}

// The engine took these services from the process before the plugins of the set start, so it would never reach what a plugin of an engine gives in their place.
void PluginSet::checkProcessServices() const {
    for (const std::unique_ptr<Entry>& entry : entries) {
        if (isProcess(*entry)) {
            continue;
        }

        for (const HaylenServiceProvision& provision : std::span(entry->definition.provisions, entry->definition.provisionCount)) {
            const std::string_view service = getText(provision.service);
            if (ProcessServices::contains(service)) {
                const std::string_view verb = (provision.flags & HAYLEN_PROVISION_WRAPS) != 0 ? "wraps" : "provides";
                throw Error(Error::Problem::ProcessService, std::format("The plugin \"{0}\" starts with each engine and {1} the service \"{2}\", which the engine takes from the process before its plugins start, so the app would never use the plugin. Give \"{2}\" from a plugin of the process instead, such as the one that \"processEntry\" of the \"engine\" part of a \"plugin.json\" names.", entry->id, verb, service));
            }
        }
    }
}

std::string_view PluginSet::getText(HaylenString text) noexcept {
    return text.size == 0 ? std::string_view() : std::string_view(text.data, text.size);
}

bool PluginSet::isProcess(const Entry& entry) noexcept {
    return entry.definition.scope == HAYLEN_PLUGIN_SCOPE_PROCESS;
}

bool PluginSet::isOfEngine(const HaylenServiceRequirement& requirement) noexcept {
    return (requirement.flags & HAYLEN_REQUIREMENT_ENGINE) != 0;
}

bool PluginSet::names(HaylenNames list, std::string_view id) noexcept {
    return std::ranges::any_of(std::span(list.items, list.count), [id](HaylenString name) { return getText(name) == id; });
}

std::string PluginSet::quote(const std::vector<Entry*>& plugins) {
    std::string text;
    for (std::size_t index = 0; index < plugins.size(); ++index) {
        if (index > 0) {
            text += index + 1 == plugins.size() ? " and " : ", ";
        }

        text += std::format("\"{}\"", plugins[index]->id);
    }

    return text;
}

} // namespace haylen::core
