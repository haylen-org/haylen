#include "haylen/animation/StateGraph.hpp"

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonNumber.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <numbers>
#include <stdexcept>

namespace haylen::animation {

// Parses `expression := disjunction`, `disjunction := conjunction ("or" conjunction)*`, `conjunction := negation ("and" negation)*`, `negation := "not" negation | comparison` and `comparison := operand (operator operand)?`, where an operand is a number, `true`, `false`, a parameter, `name.x`, `name.y` or an expression in parentheses.
class StateGraph::Parser final {
  public:
    Parser(StateGraph& owner, std::string_view source, std::string_view where) : graph(owner), text(source), context(where) {}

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
        throw std::invalid_argument("The condition \"" + std::string(text) + "\" of " + std::string(context) + " " + problem + ".");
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

        const std::string_view word = peekWord();
        if (word.empty()) {
            fail(position < text.size() ? "has an unexpected \"" + std::string(text.substr(position, 1)) + "\"" : "ends too early");
        }

        position += word.size();

        if (word == "true" || word == "false") {
            return add({.op = Term::Op::Constant, .constant = word == "true" ? 1.0F : 0.0F});
        }

        if (std::isdigit(static_cast<unsigned char>(word.front())) != 0 || word.front() == '.') {
            const std::string digits(word);
            char* end = nullptr;
            const float number = std::strtof(digits.c_str(), &end);
            if (end != digits.c_str() + digits.size() || !std::isfinite(number)) {
                fail("has a number it cannot read, \"" + digits + "\"");
            }

            return add({.op = Term::Op::Constant, .constant = number});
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
    std::string_view text;
    std::string_view context;
    std::size_t position = 0;
};

StateGraph StateGraph::parse(const core::Json& description) {
    if (!description.is_object()) {
        throw std::invalid_argument("A state graph description must be an object with \"parameters\", \"states\" and \"transitions\".");
    }

    for (const auto& [key, value] : description.items()) {
        if (key != "parameters" && key != "states" && key != "transitions" && key != "initial") {
            throw std::invalid_argument("Unknown option \"" + key + "\".");
        }
    }

    StateGraph graph;
    // Parameters and states keep the order of their names, so slots and indices never depend on the order of a table.
    const std::map<std::string, core::Json> parameterList = description.value("parameters", core::Json::object()).get<std::map<std::string, core::Json>>();
    for (const auto& [name, value] : parameterList) {
        Parameter parameter{.name = name, .slot = graph.valueCount};
        if (value.is_number()) {
            parameter.value[0] = core::JsonNumber::toFloat(value);
        } else if (value.is_boolean()) {
            parameter.kind = Kind::Boolean;
            parameter.value[0] = value.get<bool>() ? 1.0F : 0.0F;
        } else if (value.is_string() && core::EnumNames<Kind>::fromName(value.get_ref<const std::string&>()) == Kind::Trigger) {
            parameter.kind = Kind::Trigger;
        } else if (value.is_array() && value.size() == 2 && value[0].is_number() && value[1].is_number()) {
            parameter.kind = Kind::Vector;
            parameter.value = {core::JsonNumber::toFloat(value[0]), core::JsonNumber::toFloat(value[1])};
        } else {
            throw std::invalid_argument("The parameter \"" + name + "\" must start as a number, a boolean, \"trigger\" or a vector of two numbers.");
        }

        graph.valueCount += parameter.kind == Kind::Vector ? 2 : 1;
        graph.parameters.push_back(std::move(parameter));
    }

    const core::Json stateList = description.value("states", core::Json::object());
    if (!stateList.is_object() || stateList.empty()) {
        throw std::invalid_argument("A state graph needs at least one state.");
    }

    for (const auto& [name, value] : stateList.get<std::map<std::string, core::Json>>()) {
        State state{.name = name};
        if (name == kAnyState) {
            throw std::invalid_argument("No state takes the name \"any\", since a transition from \"any\" leaves every other state.");
        }

        if (!value.is_object()) {
            throw std::invalid_argument("The state \"" + name + "\" must be an object with a \"clip\" or the \"points\" of a blend space.");
        }

        for (const auto& [key, field] : value.items()) {
            if (key != "clip" && key != "points" && key != "by") {
                throw std::invalid_argument("The state \"" + name + "\" has the unknown key \"" + key + "\".");
            }
        }

        if (value.contains("clip") == value.contains("points")) {
            throw std::invalid_argument("The state \"" + name + "\" plays a \"clip\" or the \"points\" of a blend space, one of the two.");
        }

        if (value.contains("clip")) {
            state.clip = value.at("clip").get<std::string>();
            graph.states.push_back(std::move(state));
            continue;
        }

        const Parameter* by = graph.findParameter(value.value("by", std::string()));
        if (by == nullptr || by->kind != Kind::Vector) {
            throw std::invalid_argument("The blend space of the state \"" + name + "\" needs \"by\", the name of a vector parameter.");
        }

        state.by = by->slot;
        const core::Json& points = value.at("points");
        if (!points.is_array() || points.size() < 2) {
            throw std::invalid_argument("The blend space of the state \"" + name + "\" needs a list of two points or more in \"points\".");
        }

        for (std::size_t index = 0; index < points.size(); ++index) {
            const core::Json& point = points[index];
            const bool valid = point.is_object() && point.size() == 2 && point.contains("clip") && point.at("clip").is_string() && point.contains("at") && point.at("at").is_array() && point.at("at").size() == 2 && point.at("at")[0].is_number() && point.at("at")[1].is_number();
            const math::Vec2 at = valid ? math::Vec2{core::JsonNumber::toFloat(point.at("at")[0]), core::JsonNumber::toFloat(point.at("at")[1])} : math::Vec2{};
            if (!valid || at.isZero() || !std::isfinite(at.x) || !std::isfinite(at.y)) {
                throw std::invalid_argument("The point " + std::to_string(index + 1) + " of the state \"" + name + "\" needs a \"clip\" and \"at\", a vector of two numbers that points away from zero, since a blend space picks its points by their directions.");
            }

            state.points.push_back({.clip = point.at("clip").get<std::string>(), .at = at});
        }

        graph.states.push_back(std::move(state));
    }

    const std::string initial = description.value("initial", graph.states.front().name);
    const std::optional<std::size_t> start = graph.findState(initial);
    if (!start) {
        throw std::invalid_argument("The initial state \"" + initial + "\" does not exist.");
    }

    graph.initial = *start;

    std::size_t number = 0;
    for (const core::Json& entry : description.value("transitions", core::Json::array())) {
        ++number;
        const std::string where = "the transition " + std::to_string(number);

        if (!entry.is_object()) {
            throw std::invalid_argument("The transition " + std::to_string(number) + " must be an object with \"from\" and \"to\".");
        }

        for (const auto& [key, field] : entry.items()) {
            if (key != "from" && key != "to" && key != "when" && key != "exitTime" && key != "atEnd" && key != "fade" && key != "curve" && key != "sync") {
                throw std::invalid_argument("The transition " + std::to_string(number) + " has the unknown key \"" + key + "\".");
            }
        }

        Transition transition;
        const std::string from = entry.value("from", std::string(kAnyState));
        if (from != kAnyState) {
            transition.from = graph.findState(from);
            if (!transition.from) {
                throw std::invalid_argument("The transition " + std::to_string(number) + " starts from the unknown state \"" + from + "\".");
            }
        }

        const std::string to = entry.value("to", std::string());
        const std::optional<std::size_t> target = graph.findState(to);
        if (!target) {
            throw std::invalid_argument("The transition " + std::to_string(number) + " goes to the unknown state \"" + to + "\".");
        }

        transition.to = *target;
        if (entry.contains("when")) {
            const std::string condition = entry.at("when").get<std::string>();
            Parser parser(graph, condition, where);
            transition.condition = parser.parse();
            transition.triggers = std::move(parser.triggers);
        }

        transition.exitTime = entry.value("atEnd", false) ? 1.0F : core::JsonNumber::toFloat(entry, "exitTime", 0.0F);
        transition.fade.seconds = core::JsonNumber::toFloat(entry, "fade", 0.0F);
        if (!(transition.exitTime >= 0.0F && transition.fade.seconds >= 0.0F)) {
            throw std::invalid_argument("The transition " + std::to_string(number) + " needs an exit time and a fade of at least 0.");
        }

        if (entry.contains("curve")) {
            const core::Json& curve = entry.at("curve");
            const std::optional<math::Easing::Type> eased = curve.is_string() ? core::EnumNames<math::Easing::Type>::fromName(curve.get_ref<const std::string&>()) : std::nullopt;
            if (!eased) {
                throw std::invalid_argument("The transition " + std::to_string(number) + " needs a \"curve\" that names an easing, such as \"sineInOut\".");
            }

            transition.fade.curve = *eased;
        }

        if (entry.contains("sync") && !entry.at("sync").is_boolean()) {
            throw std::invalid_argument("The transition " + std::to_string(number) + " needs a \"sync\" of true or false.");
        }

        transition.fade.sync = entry.value("sync", false);

        graph.transitions.push_back(std::move(transition));
    }

    return graph;
}

const StateGraph::Parameter* StateGraph::findParameter(std::string_view name) const noexcept {
    const auto found = std::ranges::find(parameters, name, &Parameter::name);
    return found != parameters.end() ? &*found : nullptr;
}

std::optional<std::size_t> StateGraph::findState(std::string_view name) const noexcept {
    const auto found = std::ranges::find(states, name, &State::name);
    return found != states.end() ? std::optional(static_cast<std::size_t>(found - states.begin())) : std::nullopt;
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

        for (const Point& point : state.points) {
            if (std::ranges::find(names, point.clip) == names.end()) {
                names.push_back(point.clip);
            }
        }
    }

    return names;
}

} // namespace haylen::animation
