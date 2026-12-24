#include "haylen/animation/StateGraph.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::animation {

// Parses `expression := disjunction`, `disjunction := conjunction ("or" conjunction)*`, `conjunction := negation ("and" negation)*`, `negation := "not" negation | comparison` and `comparison := operand (operator operand)?`, where an operand is a number, which may start with a minus, `true`, `false`, a parameter, `name.x`, `name.y` or an expression in parentheses.
class StateGraph::Parser final {
  public:
    Parser(StateGraph& owner, const core::JsonReader& condition, std::string_view source) : graph(owner), reader(condition), text(source) {}

    std::size_t parse() {
        const std::size_t root = disjunction();
        skipSpaces();

        if (position < text.size()) {
            fail("has an unexpected \"" + std::string(text.substr(position)) + "\"");
        }

        return root;
    }

    std::vector<std::size_t> triggers;

  private:
    // The operators of a comparison by their symbols, a longer symbol before a shorter one that starts it, so `<=` reads before `<`, and both `~=` and `!=` compare for a difference.
    class Operators final : public core::EnumTable<Term::Op, Operators> {
      public:
        static constexpr std::array<Entry, 7> kNames{{{"==", Value::Equal}, {"~=", Value::NotEqual}, {"!=", Value::NotEqual}, {"<=", Value::LessEqual}, {">=", Value::GreaterEqual}, {"<", Value::Less}, {">", Value::Greater}}};
    };

    [[noreturn]] void fail(const std::string& problem) const {
        reader.failBecause(problem + ".");
    }

    void skipSpaces() noexcept {
        while (position < text.size() && std::isspace(static_cast<unsigned char>(text[position])) != 0) {
            ++position;
        }
    }

    [[nodiscard]] std::string_view peekWord() {
        skipSpaces();
        std::size_t end = position;
        while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) != 0 || text[end] == '_' || text[end] == '.')) {
            ++end;
        }

        return text.substr(position, end - position);
    }

    bool acceptWord(std::string_view word) {
        if (peekWord() != word) {
            return false;
        }

        position += word.size();
        return true;
    }

    std::size_t add(Term term) {
        graph.terms.push_back(term);
        return graph.terms.size() - 1;
    }

    std::size_t disjunction() {
        std::size_t left = conjunction();
        while (acceptWord("or")) {
            left = add({.op = Term::Op::Or, .left = left, .right = conjunction()});
        }

        return left;
    }

    std::size_t conjunction() {
        std::size_t left = negation();
        while (acceptWord("and")) {
            left = add({.op = Term::Op::And, .left = left, .right = negation()});
        }

        return left;
    }

    std::size_t negation() {
        if (acceptWord("not")) {
            return add({.op = Term::Op::Not, .left = negation()});
        }

        return comparison();
    }

    std::size_t comparison() {
        const std::size_t left = operand();
        skipSpaces();
        for (const auto& [symbol, op] : Operators::kNames) {
            if (text.substr(position, symbol.size()) == symbol) {
                position += symbol.size();
                return add({.op = op, .left = left, .right = operand()});
            }
        }

        return left;
    }

    std::size_t operand() {
        skipSpaces();

        if (position < text.size() && text[position] == '(') {
            ++position;
            const std::size_t inner = disjunction();
            skipSpaces();

            if (position >= text.size() || text[position] != ')') {
                fail("misses a closing parenthesis");
            }

            ++position;
            return inner;
        }

        // A minus belongs to the number right after it.
        const bool negative = position < text.size() && text[position] == '-';
        if (negative) {
            ++position;
        }

        const std::string_view word = peekWord();
        const bool number = !word.empty() && (std::isdigit(static_cast<unsigned char>(word.front())) != 0 || word.front() == '.');
        if (negative && !number) {
            fail("has an unexpected \"-\"");
        }

        if (word.empty()) {
            fail(position < text.size() ? "has an unexpected \"" + std::string(text.substr(position, 1)) + "\"" : "ends too early");
        }

        position += word.size();

        if (word == "true" || word == "false") {
            return add({.op = Term::Op::Constant, .constant = word == "true" ? 1.0F : 0.0F});
        }

        if (number) {
            const std::string digits(word);
            char* end = nullptr;
            const float value = std::strtof(digits.c_str(), &end);
            if (end != digits.c_str() + digits.size() || !std::isfinite(value)) {
                fail("has a number it cannot read, \"" + digits + "\"");
            }

            return add({.op = Term::Op::Constant, .constant = negative ? -value : value});
        }

        // A vector takes its component after a dot, and a trigger the condition reads is consumed when its transition fires.
        const std::size_t dot = word.find('.');
        const std::string_view name = word.substr(0, dot);
        const Parameter* parameter = graph.findParameter(name);
        if (parameter == nullptr) {
            fail("names the unknown parameter \"" + std::string(name) + "\"");
        }

        std::size_t slot = parameter->slot;
        if (parameter->kind == Kind::Vector) {
            const std::string_view component = dot == std::string_view::npos ? std::string_view{} : word.substr(dot + 1);
            if (component != "x" && component != "y") {
                fail("reads the vector \"" + std::string(name) + "\" without \".x\" or \".y\"");
            }

            slot += component == "y" ? 1U : 0U;
        } else if (dot != std::string_view::npos) {
            fail("reads a component of \"" + std::string(name) + "\", which is no vector");
        }

        if (parameter->kind == Kind::Trigger && std::ranges::find(triggers, parameter->slot) == triggers.end()) {
            triggers.push_back(parameter->slot);
        }

        return add({.op = Term::Op::Value, .slot = slot});
    }

    StateGraph& graph;
    const core::JsonReader& reader;
    std::string_view text;
    std::size_t position = 0;
};

// Reads a machine with the machines inside it depth first, so the states of a machine follow one another, and orders the transitions of every machine once they are all read.
class StateGraph::Reader final {
  public:
    Reader(StateGraph& owner, std::optional<core::JsonReader> namedTrees) : graph(owner), trees(std::move(namedTrees)) {}

    void readParameters(const core::JsonReader& list) {
        list.requireObject();
        std::vector<std::string> names;
        for (const auto& [name, value] : list.getValue().items()) {
            names.push_back(name);
        }

        // Parameters keep the order of their names, so slots never depend on the order of a table.
        std::ranges::sort(names);
        for (const std::string& name : names) {
            const core::JsonReader value = list.at(name);
            Parameter parameter{.name = name, .slot = graph.valueCount};
            const core::Json& json = value.getValue();
            if (json.is_number()) {
                parameter.value[0] = value.readFloat();
            } else if (json.is_boolean()) {
                parameter.kind = Kind::Boolean;
                parameter.value[0] = value.readBool() ? 1.0F : 0.0F;
            } else if (json.is_string() && core::EnumNames<Kind>::fromName(json.get_ref<const std::string&>()) == Kind::Trigger) {
                parameter.kind = Kind::Trigger;
            } else if (json.is_array() && json.size() == 2) {
                const math::Vec2 vector = value.readVec2();
                parameter.kind = Kind::Vector;
                parameter.value = {vector.x, vector.y};
            } else {
                value.fail("a number, a boolean, \"trigger\" or a vector of two numbers");
            }

            graph.valueCount += parameter.kind == Kind::Vector ? 2 : 1;
            graph.parameters.push_back(std::move(parameter));
        }
    }

    // Reads the states of a machine, in the order of their names, then its initial state and its transitions, and returns the machine.
    std::size_t readMachine(const core::JsonReader& reader, const std::string& path, std::size_t depth) {
        const std::size_t machine = graph.machines.size();
        graph.machines.push_back({.name = path, .first = graph.states.size()});
        const std::string prefix = path.empty() ? std::string() : path + kPathSeparator;
        const core::JsonReader stateList = reader.at("states");
        stateList.requireObject();
        if (stateList.size() == 0) {
            stateList.fail("one state or more");
        }

        std::vector<std::string> names;
        for (const auto& [name, value] : stateList.getValue().items()) {
            names.push_back(name);
        }

        std::ranges::sort(names);
        for (const std::string& name : names) {
            readState(stateList.at(name), name, prefix, depth);
        }

        graph.machines[machine].end = graph.states.size();
        const std::optional<core::JsonReader> start = reader.find("initial");
        graph.machines[machine].initial = start ? resolveState(*start, prefix) : graph.machines[machine].first;
        if (const std::optional<core::JsonReader> list = reader.find("transitions")) {
            list->requireList();
            for (std::size_t index = 0; index < list->size(); ++index) {
                readTransition(list->item(index), machine, prefix, depth);
            }
        }

        return machine;
    }

    // Orders the transitions by their priority, the transitions of an outer machine first among one priority, and keeps the order of the description among the rest.
    void finish() {
        // clang-format off
        std::ranges::stable_sort(ordered, [](const Ordered& left, const Ordered& right) {
            if (left.transition.priority != right.transition.priority) {
                return left.transition.priority > right.transition.priority;
            }

            return left.depth < right.depth;
        });
        // clang-format on

        for (Ordered& entry : ordered) {
            graph.transitions.push_back(std::move(entry.transition));
        }
    }

  private:
    struct Ordered {
        Transition transition;
        std::size_t depth = 0;
    };

    void readState(const core::JsonReader& reader, const std::string& name, const std::string& prefix, std::size_t depth) {
        if (name.empty() || name == kAnyState || name.find(kPathSeparator) != std::string::npos) {
            reader.failBecause("needs another name, since no state takes the name \"any\", which a transition from every other state names, an empty name or a \"/\", which joins the names of machines and their states.");
        }

        reader.requireObject({"clip", "points", "by", "tree", "machine"});
        const int plays = (reader.find("clip") ? 1 : 0) + (reader.find("points") ? 1 : 0) + (reader.find("tree") ? 1 : 0) + (reader.find("machine") ? 1 : 0);
        if (plays != 1) {
            reader.failBecause("plays a \"clip\", the \"points\" of a blend space or a \"tree\", or holds a \"machine\", one of them.");
        }

        if (const std::optional<core::JsonReader> machine = reader.find("machine")) {
            machine->requireObject({"states", "initial", "transitions"});
            static_cast<void>(readMachine(*machine, prefix + name, depth + 1));
            return;
        }

        State state{.name = prefix + name};
        if (const std::optional<core::JsonReader> clip = reader.find("clip")) {
            state.clip = clip->readText();
        } else if (const std::optional<core::JsonReader> tree = reader.find("tree")) {
            // clang-format off
            const auto slot = [this](const core::JsonReader& parameterName, BlendTree::Use use) {
                return findSlot(parameterName, use);
            };
            // clang-format on
            state.tree = graph.trees.size();
            graph.trees.push_back(BlendTree::parse(*tree, trees, slot));
        } else {
            readPoints(reader, state);
        }

        graph.states.push_back(std::move(state));
    }

    void readPoints(const core::JsonReader& reader, State& state) const {
        state.by = findSlot(reader.at("by"), BlendTree::Use::Vector);
        const core::JsonReader points = reader.at("points");
        points.requireList();
        if (points.size() < 2) {
            points.fail("a list of two points or more");
        }

        for (std::size_t index = 0; index < points.size(); ++index) {
            const core::JsonReader point = points.item(index);
            point.requireObject({"clip", "at"});
            const math::Vec2 at = point.at("at").readVec2();
            if (at.isZero()) {
                point.at("at").failBecause("points nowhere, while a directional blend space picks its points by their directions.");
            }

            state.points.push_back({.clip = point.at("clip").readText(), .at = at});
        }
    }

    // The slot of the parameter that the reader names, of the kind that the use needs.
    [[nodiscard]] std::size_t findSlot(const core::JsonReader& reader, BlendTree::Use use) const {
        const Parameter* parameter = graph.findParameter(reader.readText());
        const Kind kind = use == BlendTree::Use::Number ? Kind::Number : use == BlendTree::Use::Vector ? Kind::Vector : Kind::Trigger;
        if (parameter == nullptr || parameter->kind != kind) {
            reader.fail("the name of a " + std::string(core::EnumNames<Kind>::name(kind)) + " parameter");
        }

        return parameter->slot;
    }

    // The state of a name inside the machine of the prefix, or the state that a machine of that name enters.
    [[nodiscard]] std::size_t resolveState(const core::JsonReader& reader, const std::string& prefix) const {
        const std::optional<std::size_t> state = graph.findState(prefix + reader.readText());
        if (!state) {
            reader.failBecause("names no state or machine of the graph.");
        }

        return *state;
    }

    void readTransition(const core::JsonReader& entry, std::size_t machine, const std::string& prefix, std::size_t depth) {
        entry.requireObject({"from", "to", "when", "exitTime", "atEnd", "fade", "curve", "sync", "priority"});
        Transition transition{.first = graph.machines[machine].first, .end = graph.machines[machine].end, .fromAny = true};
        if (const std::optional<core::JsonReader> from = entry.find("from"); from && from->readText() != kAnyState) {
            const std::string path = prefix + from->readText();
            const auto nested = std::ranges::find(graph.machines, path, &Machine::name);
            transition.fromAny = false;
            if (nested != graph.machines.end()) {
                transition.first = nested->first;
                transition.end = nested->end;
            } else {
                transition.first = resolveState(*from, prefix);
                transition.end = transition.first + 1;
            }
        }

        transition.to = resolveState(entry.at("to"), prefix);
        if (const std::optional<core::JsonReader> when = entry.find("when")) {
            const std::string condition = when->readText();
            Parser parser(graph, *when, condition);
            transition.condition = parser.parse();
            transition.triggers = std::move(parser.triggers);
        }

        transition.exitTime = entry.readBool("atEnd", false) ? 1.0F : (entry.find("exitTime") ? entry.at("exitTime").readFloat(0.0F, std::numeric_limits<float>::max()) : 0.0F);
        transition.fade.seconds = entry.find("fade") ? entry.at("fade").readFloat(0.0F, std::numeric_limits<float>::max()) : 0.0F;
        entry.readInto("curve", transition.fade.curve);
        entry.readInto("sync", transition.fade.sync);
        entry.readInto("priority", transition.priority);
        ordered.push_back({.transition = std::move(transition), .depth = depth});
    }

    StateGraph& graph;
    std::optional<core::JsonReader> trees;
    std::vector<Ordered> ordered;
};

void StateGraph::describe(core::TypeBuilder<StateGraph>& type) {
    type.name("StateGraph");
}

StateGraph StateGraph::parse(const core::JsonReader& description) {
    description.requireObject({"parameters", "trees", "states", "transitions", "initial"});
    StateGraph graph;
    Reader reader(graph, description.find("trees"));
    if (const std::optional<core::JsonReader> trees = description.find("trees")) {
        trees->requireObject();
    }
    if (const std::optional<core::JsonReader> parameters = description.find("parameters")) {
        reader.readParameters(*parameters);
    }

    static_cast<void>(reader.readMachine(description, std::string(), 0));
    reader.finish();
    graph.initial = graph.machines.front().initial;
    return graph;
}

const StateGraph::Parameter* StateGraph::findParameter(std::string_view name) const noexcept {
    const auto found = std::ranges::find(parameters, name, &Parameter::name);
    return found != parameters.end() ? &*found : nullptr;
}

std::optional<std::size_t> StateGraph::findState(std::string_view name) const noexcept {
    const auto found = std::ranges::find(states, name, &State::name);
    if (found != states.end()) {
        return static_cast<std::size_t>(found - states.begin());
    }

    const auto machine = std::ranges::find(machines, name, &Machine::name);
    if (machine != machines.end() && !name.empty()) {
        return machine->initial;
    }

    return std::nullopt;
}

// A search by breadth finds the fewest transitions, trying the transitions of each state in the order a player tries them.
std::optional<std::vector<std::size_t>> StateGraph::findRoute(std::size_t from, std::size_t to) const {
    std::vector<std::optional<std::size_t>> reachedBy(states.size());
    std::vector<std::size_t> cameFrom(states.size(), 0);
    std::vector<bool> reached(states.size(), false);
    std::vector<std::size_t> frontier{from};
    reached[from] = true;
    for (std::size_t next = 0; next < frontier.size() && !reached[to]; ++next) {
        const std::size_t state = frontier[next];
        for (std::size_t index = 0; index < transitions.size(); ++index) {
            const Transition& transition = transitions[index];
            if (transition.leaves(state) && !reached[transition.to]) {
                reached[transition.to] = true;
                reachedBy[transition.to] = index;
                cameFrom[transition.to] = state;
                frontier.push_back(transition.to);
            }
        }
    }

    if (!reached[to]) {
        return std::nullopt;
    }

    std::vector<std::size_t> route;
    for (std::size_t state = to; state != from; state = cameFrom[state]) {
        route.push_back(*reachedBy[state]);
    }

    std::ranges::reverse(route);
    return route;
}

float StateGraph::valueOf(std::size_t term, const std::vector<float>& values) const noexcept {
    const Term& node = terms[term];
    return node.op == Term::Op::Constant ? node.constant : node.op == Term::Op::Value ? values[node.slot] : (evaluate(term, values) ? 1.0F : 0.0F);
}

bool StateGraph::evaluate(std::size_t condition, const std::vector<float>& values) const noexcept {
    const Term& node = terms[condition];
    switch (node.op) {
    case Term::Op::Constant:
        return node.constant != 0.0F;
    case Term::Op::Value:
        return values[node.slot] != 0.0F;
    case Term::Op::Not:
        return !evaluate(node.left, values);
    case Term::Op::And:
        return evaluate(node.left, values) && evaluate(node.right, values);
    case Term::Op::Or:
        return evaluate(node.left, values) || evaluate(node.right, values);
    case Term::Op::Equal:
        return valueOf(node.left, values) == valueOf(node.right, values);
    case Term::Op::NotEqual:
        return valueOf(node.left, values) != valueOf(node.right, values);
    case Term::Op::Less:
        return valueOf(node.left, values) < valueOf(node.right, values);
    case Term::Op::LessEqual:
        return valueOf(node.left, values) <= valueOf(node.right, values);
    case Term::Op::Greater:
        return valueOf(node.left, values) > valueOf(node.right, values);
    case Term::Op::GreaterEqual:
        break;
    }

    return valueOf(node.left, values) >= valueOf(node.right, values);
}

float StateGraph::angleBetween(float first, float second) noexcept {
    return std::fabs(std::remainder(first - second, std::numbers::pi_v<float> * 2.0F));
}

std::size_t StateGraph::nearestPoint(const State& state, math::Vec2 direction) noexcept {
    if (direction.isZero()) {
        return 0;
    }

    const float angle = direction.getAngle();
    std::size_t nearest = 0;
    for (std::size_t index = 1; index < state.points.size(); ++index) {
        if (angleBetween(angle, state.points[index].at.getAngle()) < angleBetween(angle, state.points[nearest].at.getAngle())) {
            nearest = index;
        }
    }

    return nearest;
}

std::size_t StateGraph::pickPoint(const State& state, const std::vector<float>& values, std::size_t current) const noexcept {
    const std::size_t slot = *state.by;
    const math::Vec2 vector{values[slot], values[slot + 1]};
    const std::size_t nearest = nearestPoint(state, vector);
    if (vector.isZero() || nearest == current) {
        return current;
    }

    // The margin grows with the angle between the current point and the point nearest it, so points spread wide keep a wide margin.
    const float currentAngle = state.points[current].at.getAngle();
    float gap = std::numbers::pi_v<float>;
    for (std::size_t index = 0; index < state.points.size(); ++index) {
        if (index != current) {
            gap = std::min(gap, angleBetween(currentAngle, state.points[index].at.getAngle()));
        }
    }

    const float angle = vector.getAngle();
    const float toCurrent = angleBetween(angle, currentAngle);
    const float toNearest = angleBetween(angle, state.points[nearest].at.getAngle());
    return toCurrent <= toNearest + gap * kHysteresis ? current : nearest;
}

std::vector<std::string> StateGraph::getClipNames() const {
    std::vector<std::string> names;
    for (const State& state : states) {
        if (!state.clip.empty() && std::ranges::find(names, state.clip) == names.end()) {
            names.push_back(state.clip);
        }

        if (state.tree) {
            for (std::string& clip : trees[*state.tree].getClipNames()) {
                if (std::ranges::find(names, clip) == names.end()) {
                    names.push_back(std::move(clip));
                }
            }
        }

        for (const Point& point : state.points) {
            if (std::ranges::find(names, point.clip) == names.end()) {
                names.push_back(point.clip);
            }
        }
    }

    return names;
}

// The listeners trade places first, so they stay with this graph once the two descriptions trade places and `fresh` holds the description that went.
// A listener of a state may replace the graph again or move any of its players, so the players report the states they entered once they all follow the graph.
void StateGraph::replace(StateGraph fresh) {
    listeners->checking.emit(fresh);
    std::swap(listeners, fresh.listeners);
    std::swap(*this, fresh);

    core::FailureList failures;
    failures.add(listeners->replaced.emitCollecting(fresh));
    failures.add(listeners->followed.emitCollecting());
    failures.raise();
}

core::Connection StateGraph::onChecking(core::Signal<const StateGraph&>::Slot slot, core::Signal<const StateGraph&>::Options options) const {
    return listeners->checking.connect(std::move(slot), std::move(options));
}

core::Connection StateGraph::onReplaced(core::Signal<const StateGraph&>::Slot slot, core::Signal<const StateGraph&>::Options options) const {
    return listeners->replaced.connect(std::move(slot), std::move(options));
}

core::Connection StateGraph::onFollowed(core::Signal<>::Slot slot, core::Signal<>::Options options) const {
    return listeners->followed.connect(std::move(slot), std::move(options));
}

} // namespace haylen::animation
