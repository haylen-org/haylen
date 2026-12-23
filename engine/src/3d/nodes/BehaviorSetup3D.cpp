#include "haylen/3d/nodes/BehaviorSetup3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Utf8.hpp"

namespace haylen::nodes3d {

BehaviorSetup3D::BehaviorSetup3D(const BehaviorGraphData3D& graph, std::size_t index) : data(graph), place(index) {}

std::optional<bool> BehaviorSetup3D::readBool(std::string_view id) const {
    const core::Json* value = findSetting(id);
    if (value == nullptr || value->size() != 1 || !value->front().is_boolean()) {
        return std::nullopt;
    }

    return value->front().get<bool>();
}

std::optional<std::int32_t> BehaviorSetup3D::readInt(std::string_view id) const {
    const core::Json* value = findSetting(id);
    if (value == nullptr || value->size() != 1) {
        return std::nullopt;
    }

    return toInt(value->front());
}

std::optional<std::vector<std::int32_t>> BehaviorSetup3D::readInts(std::string_view id) const {
    const core::Json* value = findSetting(id);
    if (value == nullptr) {
        return std::nullopt;
    }

    std::vector<std::int32_t> numbers;
    numbers.reserve(value->size());
    for (const core::Json& element : *value) {
        const std::optional<std::int32_t> number = toInt(element);
        if (!number) {
            return std::nullopt;
        }

        numbers.push_back(*number);
    }

    return numbers;
}

std::optional<std::string> BehaviorSetup3D::readText(std::string_view id) const {
    const core::Json* value = findSetting(id);
    if (value == nullptr || value->size() != 1 || !value->front().is_string()) {
        return std::nullopt;
    }

    return value->front().get<std::string>();
}

std::size_t BehaviorSetup3D::readIndex(std::string_view id, std::size_t count) const {
    const std::optional<std::int32_t> index = readInt(id);
    if (!index || *index < 0 || static_cast<std::size_t>(*index) >= count) {
        fail(std::format("needs a whole number \"{}\" in its configuration from 0 to below {}", id, count));
    }

    return static_cast<std::size_t>(*index);
}

std::optional<BehaviorValue3D::Type> BehaviorSetup3D::findInput(std::string_view id) const {
    const BehaviorGraphData3D::Input* source = findSource(id);
    if (source == nullptr) {
        return std::nullopt;
    }

    return types[static_cast<std::size_t>(source - data.nodes[place].inputs.data())];
}

BehaviorValue3D::Type BehaviorSetup3D::getInput(std::string_view id) const {
    const std::optional<BehaviorValue3D::Type> type = findInput(id);
    if (!type) {
        fail(std::format("lacks its input \"{}\"", id));
    }

    return *type;
}

std::size_t BehaviorSetup3D::addInput(std::string_view id, BehaviorValue3D::Type type) {
    if (!checkDeclared(data.declarations[data.nodes[place].declaration].inputs, id, type)) {
        return 0;
    }

    const BehaviorValue3D::Type found = getInput(id);
    if (found != type) {
        fail(std::format("takes a value of the type \"{}\" in its input \"{}\", which needs the type \"{}\"", core::EnumNames<BehaviorValue3D::Type>::name(found), id, core::EnumNames<BehaviorValue3D::Type>::name(type)));
    }

    checkCount(declared.size(), "inputs");
    declared.push_back(static_cast<std::size_t>(findSource(id) - data.nodes[place].inputs.data()));
    return declared.size() - 1;
}

void BehaviorSetup3D::addParameters(const BehaviorPointer3D& pointer, std::initializer_list<std::string_view> reserved) {
    for (const BehaviorPointer3D::Parameter& parameter : pointer.getParameters()) {
        if (std::ranges::find(reserved, parameter.id) != reserved.end()) {
            fail(std::format("names a parameter of its pointer \"{}\", which is an input of its own", parameter.id));
        }

        addInput(parameter.id, parameter.type);
    }
}

std::size_t BehaviorSetup3D::addOutput(std::string_view id, BehaviorValue3D::Type type) {
    return addOutput(id, BehaviorGraphData3D::Constant{.value = BehaviorValue3D::getDefault(type)});
}

std::size_t BehaviorSetup3D::addOutput(std::string_view id, BehaviorGraphData3D::Constant value) {
    checkDeclared(data.declarations[data.nodes[place].declaration].outputs, id, value.value.type);
    checkCount(outputs.size(), "outputs");
    outputs.push_back({.id = std::string(id), .value = std::move(value)});
    return outputs.size() - 1;
}

std::size_t BehaviorSetup3D::addEntry(std::string_view id) {
    checkCount(entries.size(), "input flows");
    entries.emplace_back(id);
    return entries.size() - 1;
}

std::size_t BehaviorSetup3D::addFlow(std::string_view id) {
    checkCount(flows.size(), "output flows");
    flows.emplace_back(id);
    return flows.size() - 1;
}

std::vector<std::string> BehaviorSetup3D::getFlowIds() const {
    std::vector<std::string> ids;
    ids.reserve(data.nodes[place].flows.size());
    for (const BehaviorGraphData3D::Flow& flow : data.nodes[place].flows) {
        ids.push_back(flow.id);
    }

    std::ranges::sort(ids, precedes);
    return ids;
}

void BehaviorSetup3D::fail(std::string_view problem, std::string_view reason) const {
    const std::string& operation = data.declarations[data.nodes[place].declaration].operation;
    throw std::invalid_argument(std::format("The node {} of the behavior graph, \"{}\", {}.{}{}", place, operation, problem, reason.empty() ? "" : " ", reason));
}

// A code point above U+FFFF takes two units that lie below those of the code points from U+E000 to U+FFFF, so those trade places in the order of the units.
bool BehaviorSetup3D::precedes(std::string_view left, std::string_view right) {
    std::size_t leftOffset = 0;
    std::size_t rightOffset = 0;
    while (leftOffset < left.size() && rightOffset < right.size()) {
        const char32_t leftPoint = core::Utf8::decode(left, leftOffset);
        const char32_t rightPoint = core::Utf8::decode(right, rightOffset);
        if (leftPoint == rightPoint) {
            continue;
        }

        const bool leftPair = leftPoint > 0xFFFF;
        const bool rightPair = rightPoint > 0xFFFF;
        if (leftPair != rightPair) {
            return leftPair ? rightPoint >= 0xE000 : leftPoint < 0xE000;
        }

        return leftPoint < rightPoint;
    }

    return leftOffset == left.size() && rightOffset < right.size();
}

bool BehaviorSetup3D::checkDeclared(const std::vector<BehaviorGraphData3D::Socket>& sockets, std::string_view id, BehaviorValue3D::Type type) {
    if (data.declarations[data.nodes[place].declaration].extension.empty()) {
        return true;
    }

    const bool holds = std::ranges::any_of(sockets, [id, type](const BehaviorGraphData3D::Socket& socket) { return socket.id == id && socket.value.value.type == type; });
    foreign = foreign || !holds;
    return holds;
}

void BehaviorSetup3D::clear() {
    declared.clear();
    outputs.clear();
    entries.clear();
    flows.clear();
    stateSize = 0;
    foreign = false;
    trigger.reset();
}

void BehaviorSetup3D::checkCount(std::size_t count, std::string_view sockets) const {
    if (count >= BehaviorGraph3D::kMaxSockets) {
        fail(std::format("needs more than the {} {} that a node of a behavior graph holds", BehaviorGraph3D::kMaxSockets, sockets));
    }
}

const core::Json* BehaviorSetup3D::findSetting(std::string_view id) const {
    const auto& configuration = data.nodes[place].configuration;
    const auto position = configuration.find(id);
    return position != configuration.end() && position->second.is_array() ? &position->second : nullptr;
}

const BehaviorGraphData3D::Input* BehaviorSetup3D::findSource(std::string_view id) const {
    const std::vector<BehaviorGraphData3D::Input>& sources = data.nodes[place].inputs;
    const auto position = std::ranges::find(sources, id, &BehaviorGraphData3D::Input::id);
    return position != sources.end() ? &*position : nullptr;
}

std::optional<std::int32_t> BehaviorSetup3D::toInt(const core::Json& value) {
    if (!value.is_number()) {
        return std::nullopt;
    }

    const auto number = value.get<double>();
    const bool fits = number >= std::numeric_limits<std::int32_t>::min() && number <= std::numeric_limits<std::int32_t>::max() && std::trunc(number) == number;
    return fits ? std::optional(static_cast<std::int32_t>(number)) : std::nullopt;
}

} // namespace haylen::nodes3d
