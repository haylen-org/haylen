#include "haylen/conversation/ConversationState.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "core/VariantJson.hpp"

namespace haylen::conversation {

ConversationState::ConversationState(std::shared_ptr<const Conversation> graph, const Extensions& added, const core::Json& values, std::uint64_t seed) : conversation(std::move(graph)), extensions(added), variables(conversation->getVariables()), visits(conversation->getNodes().size(), 0), random(seed) {
    if (!values.is_null() && !values.is_object()) {
        throw std::invalid_argument("The variables of a conversation are an object of values by name.");
    }

    if (values.is_object()) {
        variables.update(values);
    }
}

ConversationState::Walking::Walking(ConversationState& held) : state(held) {
    if (state.walking) {
        throw std::logic_error("The conversation runs a function or a step now, so the code of that call cannot start it, go on or choose. Do it once the call returned, such as in a listener of a command.");
    }

    state.walking = true;
}

ConversationState::Walking::~Walking() {
    state.walking = false;
}

void ConversationState::start(std::string_view name) {
    const Walking walk(*this);
    const std::optional<std::size_t> found = conversation->findNode(name);
    if (!found) {
        throw std::invalid_argument(std::format("The conversation has no node \"{}\".", name));
    }

    // A start in the middle of a walk leaves the line and the choices of the node it stood at behind.
    started = true;
    finished = false;
    offering = false;
    choices.clear();
    line.reset();
    enter(*found);
    run();
}

void ConversationState::advance() {
    const Walking walk(*this);
    if (finished || !started) {
        throw std::logic_error("The conversation has finished. Start it again to go on.");
    }

    if (!choices.empty()) {
        throw std::logic_error("The conversation waits for a choice. Call \"choose\" with one of its choices.");
    }

    offering = false;
    run();
}

void ConversationState::choose(std::size_t place) {
    const Walking walk(*this);
    if (choices.empty()) {
        throw std::logic_error("The conversation offers no choices now.");
    }

    if (place >= choices.size()) {
        throw std::out_of_range(std::format("The conversation offers {} choices, so there is no choice {}.", choices.size(), place + 1));
    }

    const Conversation::Choice& choice = conversation->getNode(node).choices[choices[place].index];
    if (choice.once) {
        chosen.push_back(std::format("{}:{}", conversation->getNode(node).name, choices[place].index));
    }

    offering = false;
    choices.clear();
    line.reset();

    if (!choice.next) {
        finished = true;
        return;
    }

    enter(*choice.next);
    run();
}

bool ConversationState::refreshChoices() {
    const Walking walk(*this);
    if (!offering) {
        return false;
    }

    std::vector<Choice> allowed = findChoices();
    if (std::ranges::equal(allowed, choices, {}, &Choice::index, &Choice::index)) {
        return false;
    }

    choices = std::move(allowed);
    return true;
}

void ConversationState::enter(std::size_t target) {
    node = target;
    step = 0;
    ++visits[target];
}

// Steps run until a line shows, and a node without steps left offers its choices, goes to its next node or ends the walk. The line shown last stays until another one replaces it or the walk ends, so the choices that follow a line show with it.
void ConversationState::run() {
    for (std::size_t count = 0; count < kMaxSteps; ++count) {
        const Conversation::Node& current = conversation->getNode(node);
        if (step >= current.steps.size()) {
            choices = findChoices();

            if (!choices.empty()) {
                offering = true;
                return;
            }

            if (!current.next) {
                finished = true;
                line.reset();
                return;
            }

            enter(*current.next);
            continue;
        }

        const Conversation::Step& action = current.steps[step++];
        if (!allows(action.condition)) {
            continue;
        }

        switch (action.kind) {
        case Conversation::Step::Kind::Line: {
            const std::size_t pick = action.texts.size() == 1 ? 0 : static_cast<std::size_t>(random.range(0, static_cast<int>(action.texts.size()) - 1));
            line = Line{.speaker = action.speaker, .text = action.texts[pick], .tags = action.tags};
            return;
        }
        case Conversation::Step::Kind::Command:
            commands.push_back({.name = action.command, .arguments = action.arguments});
            break;
        case Conversation::Step::Kind::Set:
            for (const auto& [name, expression] : action.assignments) {
                variables[name] = evaluate(expression);
            }

            break;
        case Conversation::Step::Kind::Jump:
            enter(action.target);
            break;
        case Conversation::Step::Kind::Added:
            runAdded(action);
            break;
        }
    }

    finished = true;
    line.reset();
    throw std::logic_error(std::format("The conversation ran {} steps without a line in the node \"{}\", which looks like a loop of jumps.", kMaxSteps, conversation->getNode(node).name));
}

// The line before the choices stays, so a question shows with its answers.
std::vector<ConversationState::Choice> ConversationState::findChoices() const {
    std::vector<Choice> allowed;
    const Conversation::Node& current = conversation->getNode(node);
    for (std::size_t index = 0; index < current.choices.size(); ++index) {
        const Conversation::Choice& choice = current.choices[index];
        const bool spent = choice.once && std::ranges::find(chosen, std::format("{}:{}", current.name, index)) != chosen.end();
        if (!spent && allows(choice.condition)) {
            allowed.push_back({.index = index, .text = choice.text});
        }
    }

    return allowed;
}

core::Json ConversationState::lookup(std::string_view name) const {
    if (name.starts_with("visits.")) {
        return getVisits(name.substr(7));
    }

    const auto found = variables.find(name);
    return found == variables.end() ? core::Json() : *found;
}

bool ConversationState::allows(const std::optional<Expression>& condition) const {
    return !condition || Expression::isTrue(evaluate(*condition));
}

core::Json ConversationState::evaluate(const Expression& expression) const {
    return expression.evaluate([this](std::string_view key) { return lookup(key); }, [this](std::string_view name, std::span<const core::Json> arguments) { return call(name, arguments); });
}

core::Json ConversationState::call(std::string_view name, std::span<const core::Json> arguments) const {
    const std::shared_ptr<const Extensions::Function> function = extensions.findFunction(name);
    if (function == nullptr) {
        throw std::invalid_argument(std::format("The conversation calls the function \"{}\", which no plugin or script adds.", name));
    }

    return (*function)(arguments);
}

// A step of an added kind sets the variables that its answer names, and a kind that left with its owner fails the walk with its key.
void ConversationState::runAdded(const Conversation::Step& action) {
    const std::shared_ptr<const Extensions::StepType> type = extensions.findStepType(action.type);
    if (type == nullptr) {
        throw std::invalid_argument(std::format("The node \"{}\" of the conversation has a step of the kind \"{}\", which no plugin or script adds.", conversation->getNode(node).name, action.type));
    }

    const core::Json changes = (*type)(action.arguments, variables);
    if (changes.is_null()) {
        return;
    }

    if (!changes.is_object()) {
        throw std::invalid_argument(std::format("The kind of step \"{}\" of conversations answered {}, where it answers a map of the variables it sets or nothing.", action.type, changes.dump()));
    }

    variables.update(changes);
}

core::Variant ConversationState::getArguments() const {
    return core::VariantJson::fromJson(variables);
}

void ConversationState::setVariable(const std::string& name, core::Json value) {
    variables[name] = std::move(value);
}

std::int64_t ConversationState::getVisits(std::string_view name) const {
    const std::optional<std::size_t> found = conversation->findNode(name);
    return found ? visits[*found] : 0;
}

std::string_view ConversationState::getNodeName() const noexcept {
    return conversation->getNode(node).name;
}

// A listener that advances the state adds the commands of the steps it ran behind the ones that wait, so the delivery that runs already takes them in order.
void ConversationState::deliverCommands() {
    if (delivering || commanded.empty()) {
        return;
    }

    delivering = true;
    try {
        while (!commands.empty()) {
            const Command command = std::move(commands.front());
            commands.erase(commands.begin());
            commanded.emit(command.name, command.arguments);
        }
    } catch (...) {
        delivering = false;
        throw;
    }

    delivering = false;
}

core::Json ConversationState::save() const {
    core::Json visited = core::Json::object();
    for (std::size_t index = 0; index < visits.size(); ++index) {
        if (visits[index] > 0) {
            visited[conversation->getNode(index).name] = visits[index];
        }
    }

    core::Json shown = nullptr;
    if (line) {
        shown = {{"speaker", line->speaker}, {"text", line->text}, {"tags", line->tags}};
    }

    core::Json offered = core::Json::array();
    for (const Choice& choice : choices) {
        offered.push_back(choice.index);
    }

    core::Json waiting = core::Json::array();
    for (const Command& command : commands) {
        waiting.push_back({{"name", command.name}, {"arguments", command.arguments}});
    }

    math::Random::State state{};
    random.save(state);
    return {{"node", conversation->getNode(node).name}, {"step", step}, {"started", started}, {"finished", finished}, {"variables", variables}, {"visits", std::move(visited)}, {"chosen", chosen}, {"commands", std::move(waiting)}, {"line", std::move(shown)}, {"offering", offering}, {"choices", std::move(offered)}, {"random", std::vector<std::string>{std::to_string(state[0]), std::to_string(state[1]), std::to_string(state[2]), std::to_string(state[3])}}};
}

std::shared_ptr<ConversationState> ConversationState::restore(std::shared_ptr<const Conversation> graph, const Extensions& added, const core::Json& saved) {
    const core::JsonReader reader = core::JsonReader::fromSubject(saved, "saved conversation");
    auto restored = std::make_shared<ConversationState>(std::move(graph), added, core::Json(), 0);
    ConversationState& state = *restored;
    const core::JsonReader place = reader.at("node");
    const std::string name = place.readText();
    const std::optional<std::size_t> found = state.conversation->findNode(name);
    if (!found) {
        place.failBecause(std::format("names the node \"{}\", which the conversation lacks.", name));
    }

    state.node = *found;
    state.step = std::min(reader.at("step").readWhole<std::size_t>(), state.conversation->getNode(state.node).steps.size());
    state.started = reader.at("started").readBool();
    state.finished = reader.at("finished").readBool();
    state.offering = reader.at("offering").readBool();
    state.variables = reader.at("variables").requireObject().getValue();
    state.random.restore(readRandom(reader.at("random")));

    const core::JsonReader counts = reader.at("visits");
    for (const auto& [visited, count] : counts.requireObject().getValue().items()) {
        if (const std::optional<std::size_t> index = state.conversation->findNode(visited)) {
            state.visits[*index] = counts.at(visited).readInteger();
        }
    }

    state.chosen = readTexts(reader, "chosen");
    for (const core::JsonReader& item : readList(reader, "commands")) {
        const std::optional<core::JsonReader> arguments = item.find("arguments");
        state.commands.push_back({.name = item.at("name").readText(), .arguments = arguments ? arguments->getValue() : core::Json()});
    }

    if (const std::optional<core::JsonReader> shown = reader.find("line"); shown && !shown->getValue().is_null()) {
        state.line = Line{.speaker = shown->at("speaker").readText(), .text = shown->at("text").readText(), .tags = readTexts(*shown, "tags")};
    }

    const std::vector<Conversation::Choice>& offered = state.conversation->getNode(state.node).choices;
    for (const core::JsonReader& item : readList(reader, "choices")) {
        const auto index = item.readWhole<std::size_t>();
        if (index >= offered.size()) {
            item.failBecause(std::format("names the choice {}, which the node \"{}\" of the conversation lacks.", index + 1, name));
        }

        state.choices.push_back({.index = index, .text = offered[index].text});
    }

    return restored;
}

// A save that went through Lua holds its empty lists as empty tables, which come back as empty objects, and leaves out what was nil.
std::vector<core::JsonReader> ConversationState::readList(const core::JsonReader& saved, std::string_view key) {
    std::vector<core::JsonReader> items;
    const std::optional<core::JsonReader> list = saved.find(key);
    if (!list || (list->isObject() && list->size() == 0)) {
        return items;
    }

    list->requireList();
    for (std::size_t index = 0; index < list->size(); ++index) {
        items.push_back(list->item(index));
    }

    return items;
}

std::vector<std::string> ConversationState::readTexts(const core::JsonReader& saved, std::string_view key) {
    std::vector<std::string> texts;
    for (const core::JsonReader& item : readList(saved, key)) {
        texts.push_back(item.readText());
    }

    return texts;
}

// The numbers of the generator fill 64 bits, which the numbers of a save may not hold, so the save keeps them as texts.
math::Random::State ConversationState::readRandom(const core::JsonReader& saved) {
    math::Random::State state{};
    if (saved.requireList().size() != state.size()) {
        saved.fail(std::format("a list of {} whole numbers written as texts", state.size()));
    }

    for (std::size_t index = 0; index < state.size(); ++index) {
        const core::JsonReader item = saved.item(index);
        const std::string digits = item.readText();
        const char* end = digits.data() + digits.size();
        const std::from_chars_result read = std::from_chars(digits.data(), end, state[index]);
        if (read.ec != std::errc{} || read.ptr != end) {
            item.fail("a whole number from 0 written as a text");
        }
    }

    return state;
}

} // namespace haylen::conversation
