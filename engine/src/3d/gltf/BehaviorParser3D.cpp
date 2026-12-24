#include "3d/gltf/BehaviorParser3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::gltf {

using nodes3d::BehaviorGraph3D;
using nodes3d::BehaviorGraphData3D;
using nodes3d::BehaviorValue3D;

BehaviorGraphData3D BehaviorParser3D::parse(const core::Json& graph) {
    BehaviorParser3D parser;
    try {
        parser.data.name = graph.contains("name") ? readText(graph, "name", "The behavior graph") : std::string();
        parser.readTypes(graph);
        parser.readVariables(graph);
        parser.readEvents(graph);
        parser.readDeclarations(graph);
        parser.readNodes(graph);
        return std::move(parser.data);
    } catch (const std::invalid_argument& error) {
        return {.name = std::move(parser.data.name), .problem = error.what()};
    }
}

void BehaviorParser3D::readTypes(const core::Json& graph) {
    const core::Json* list = findList(graph, "types", BehaviorGraph3D::kMaxValues);
    if (list == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The type {} of the behavior graph", index);
        const std::string signature = readText(readItem((*list)[index], owner), "signature", owner);
        const std::optional<BehaviorValue3D::Type> type = core::EnumNames<BehaviorValue3D::Type>::fromName(signature);
        if (!type) {
            fail(std::format("{} has the signature \"{}\", which \"KHR_interactivity\" does not define.", owner, signature));
        }

        if (*type != BehaviorValue3D::Type::Custom && std::ranges::find(data.types, *type) != data.types.end()) {
            fail(std::format("The behavior graph lists the type \"{}\" twice.", signature));
        }

        data.types.push_back(*type);
    }
}

void BehaviorParser3D::readVariables(const core::Json& graph) {
    const core::Json* list = findList(graph, "variables", BehaviorGraph3D::kMaxValues);
    if (list == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The variable {} of the behavior graph", index);
        const core::Json& item = readItem((*list)[index], owner);
        const BehaviorValue3D::Type type = readType(item, owner);
        data.variables.push_back({.name = item.contains("name") ? readText(item, "name", owner) : std::string(), .value = readConstant(item, type, owner)});
    }
}

void BehaviorParser3D::readEvents(const core::Json& graph) {
    const core::Json* list = findList(graph, "events", BehaviorGraph3D::kMaxValues);
    if (list == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The event {} of the behavior graph", index);
        const core::Json& item = readItem((*list)[index], owner);
        BehaviorGraphData3D::Event event;
        event.id = item.contains("id") ? readText(item, "id", owner) : std::string();
        event.name = item.contains("name") ? readText(item, "name", owner) : std::string();
        event.sockets = readSockets(item, "values", owner, true);
        data.events.push_back(std::move(event));
    }
}

void BehaviorParser3D::readDeclarations(const core::Json& graph) {
    const core::Json* list = findList(graph, "declarations", BehaviorGraph3D::kMaxNodes);
    if (list == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The declaration {} of the behavior graph", index);
        const core::Json& item = readItem((*list)[index], owner);
        BehaviorGraphData3D::Declaration declaration;
        declaration.operation = readText(item, "op", owner);
        if (!item.contains("extension")) {
            if (item.contains("inputValueSockets") || item.contains("outputValueSockets")) {
                fail(std::format("{} gives sockets to the operation \"{}\", which only an operation of another extension declares.", owner, declaration.operation));
            }

            data.declarations.push_back(std::move(declaration));
            continue;
        }

        declaration.extension = readText(item, "extension", owner);
        if (declaration.extension.empty()) {
            fail(std::format("{} names an extension without a name.", owner));
        }

        declaration.inputs = readSockets(item, "inputValueSockets", owner, false);
        declaration.outputs = readSockets(item, "outputValueSockets", owner, false);
        data.declarations.push_back(std::move(declaration));
    }
}

void BehaviorParser3D::readNodes(const core::Json& graph) {
    const core::Json* list = findList(graph, "nodes", BehaviorGraph3D::kMaxNodes);
    if (list == nullptr) {
        return;
    }

    for (std::size_t index = 0; index < list->size(); ++index) {
        const std::string owner = std::format("The node {} of the behavior graph", index);
        const core::Json& item = readItem((*list)[index], owner);
        BehaviorGraphData3D::Node node;
        node.declaration = readIndex(item, "declaration", owner);
        if (const core::Json* configuration = findObject(item, "configuration", owner)) {
            for (const auto& [id, setting] : configuration->items()) {
                const auto value = setting.is_object() ? setting.find("value") : setting.end();
                if (!setting.is_object() || value == setting.end() || !value->is_array() || value->empty()) {
                    fail(std::format("{} needs the value \"{}\" of its configuration as an object with a list \"value\".", owner, id));
                }

                node.configuration.emplace(id, *value);
            }
        }

        readInputs(item, owner, node);
        readFlows(item, owner, node);
        data.nodes.push_back(std::move(node));
    }
}

void BehaviorParser3D::readInputs(const core::Json& object, const std::string& owner, BehaviorGraphData3D::Node& node) const {
    const core::Json* inputs = findObject(object, "values", owner);
    if (inputs == nullptr) {
        return;
    }

    for (const auto& [id, input] : inputs->items()) {
        const std::string name = std::format("The input \"{}\" of the node {} of the behavior graph", id, data.nodes.size());
        BehaviorGraphData3D::Input read{.id = id};
        const bool hasNode = readItem(input, name).contains("node");
        const bool hasValue = input.contains("value");
        if (hasNode && hasValue) {
            fail(std::format("{} takes both a value of its own and the value of a node, and it takes only one of them.", name));
        }

        if (hasNode) {
            read.node = readIndex(input, "node", name);
            read.socket = input.contains("socket") ? readText(input, "socket", name) : "value";
            if (input.contains("type")) {
                read.type = readType(input, name);
            }
        } else {
            read.type = readType(input, name);
            read.value = readConstant(input, *read.type, name);
        }

        node.inputs.push_back(std::move(read));
    }
}

void BehaviorParser3D::readFlows(const core::Json& object, const std::string& owner, BehaviorGraphData3D::Node& node) {
    const core::Json* flows = findObject(object, "flows", owner);
    if (flows == nullptr) {
        return;
    }

    for (const auto& [id, flow] : flows->items()) {
        const std::string name = std::format("{}, in its flow \"{}\",", owner, id);
        BehaviorGraphData3D::Flow read{.id = id, .node = readIndex(readItem(flow, name), "node", name)};
        if (flow.contains("socket")) {
            read.socket = readText(flow, "socket", name);
        }

        node.flows.push_back(std::move(read));
    }
}

std::vector<BehaviorGraphData3D::Socket> BehaviorParser3D::readSockets(const core::Json& object, std::string_view key, const std::string& owner, bool hasValues) const {
    std::vector<BehaviorGraphData3D::Socket> sockets;
    const core::Json* values = findObject(object, key, owner);
    if (values == nullptr) {
        return sockets;
    }

    for (const auto& [id, socket] : values->items()) {
        const std::string name = std::format("{}, in its value \"{}\",", owner, id);
        const BehaviorValue3D::Type type = readType(readItem(socket, name), name);
        sockets.push_back({.id = id, .value = hasValues ? readConstant(socket, type, name) : BehaviorGraphData3D::Constant{.value = BehaviorValue3D::getDefault(type)}});
    }

    return sockets;
}

// The extension that defines a custom type also defines how its values look, so the reader leaves them alone.
BehaviorGraphData3D::Constant BehaviorParser3D::readConstant(const core::Json& object, BehaviorValue3D::Type type, const std::string& owner) const {
    BehaviorGraphData3D::Constant constant{.value = BehaviorValue3D::getDefault(type)};
    const auto value = object.find("value");
    if (value == object.end() || type == BehaviorValue3D::Type::Custom) {
        return constant;
    }

    const std::string_view typeName = core::EnumNames<BehaviorValue3D::Type>::name(type);
    const std::size_t count = type == BehaviorValue3D::Type::Ref ? 1 : BehaviorValue3D::getCount(type);
    if (!value->is_array() || value->size() != count) {
        fail(std::format("{} needs its \"value\" as a list of {}, as the type \"{}\" holds them.", owner, count == 1 ? "1 element" : std::format("{} elements", count), typeName));
    }

    const core::Json& first = value->front();
    if (type == BehaviorValue3D::Type::Bool) {
        if (!first.is_boolean()) {
            fail(std::format("{} needs true or false in its \"value\".", owner));
        }

        constant.value = BehaviorValue3D::fromBool(first.get<bool>());
        return constant;
    }

    if (type == BehaviorValue3D::Type::Ref) {
        if (!first.is_string() || !isPointer(first.get_ref<const std::string&>())) {
            fail(std::format("{} needs a JSON pointer in its \"value\", such as \"/nodes/0\".", owner));
        }

        constant.pointer = first.get<std::string>();
        return constant;
    }

    for (std::size_t index = 0; index < count; ++index) {
        const core::Json& element = (*value)[index];
        if (!element.is_number()) {
            fail(std::format("{} needs numbers in its \"value\".", owner));
        }

        constant.value.numbers[index] = element.get<double>();
    }

    const double number = constant.value.numbers[0];
    if (type == BehaviorValue3D::Type::Int && (number != std::trunc(number) || number < std::numeric_limits<std::int32_t>::min() || number > std::numeric_limits<std::int32_t>::max())) {
        fail(std::format("{} needs a whole number of 32 bits in its \"value\".", owner));
    }

    return constant;
}

BehaviorValue3D::Type BehaviorParser3D::readType(const core::Json& object, const std::string& owner) const {
    const std::size_t index = readIndex(object, "type", owner);
    if (index >= data.types.size()) {
        fail(std::format("{} names the type {}, and the graph lists {}.", owner, index, data.types.size()));
    }

    return data.types[index];
}

const core::Json* BehaviorParser3D::findList(const core::Json& graph, std::string_view key, std::size_t limit) {
    const auto list = graph.find(key);
    if (list == graph.end()) {
        return nullptr;
    }

    if (!list->is_array() || list->empty()) {
        fail(std::format("The behavior graph needs its \"{}\" as a list that is not empty.", key));
    }

    if (list->size() > limit) {
        fail(std::format("The behavior graph holds {} elements in its \"{}\", and Haylen runs graphs of up to {}.", list->size(), key, limit));
    }

    return &*list;
}

const core::Json* BehaviorParser3D::findObject(const core::Json& object, std::string_view key, const std::string& owner) {
    const auto found = object.find(key);
    if (found == object.end()) {
        return nullptr;
    }

    if (!found->is_object() || found->empty()) {
        fail(std::format("{} needs its \"{}\" as an object that is not empty.", owner, key));
    }

    return &*found;
}

const core::Json& BehaviorParser3D::readItem(const core::Json& item, const std::string& owner) {
    if (!item.is_object()) {
        fail(std::format("{} is no JSON object.", owner));
    }

    return item;
}

std::string BehaviorParser3D::readText(const core::Json& object, std::string_view key, const std::string& owner) {
    const auto text = object.find(key);
    if (text == object.end() || !text->is_string()) {
        fail(std::format("{} needs a text \"{}\".", owner, key));
    }

    return text->get<std::string>();
}

std::size_t BehaviorParser3D::readIndex(const core::Json& object, std::string_view key, const std::string& owner) {
    const auto index = object.find(key);
    const double number = index != object.end() && index->is_number() ? index->get<double>() : -1.0;
    if (number < 0.0 || number != std::trunc(number) || number > std::numeric_limits<std::int32_t>::max()) {
        fail(std::format("{} needs a whole number \"{}\" of 0 or more.", owner, key));
    }

    return static_cast<std::size_t>(number);
}

bool BehaviorParser3D::isPointer(std::string_view text) noexcept {
    if (!text.empty() && text.front() != '/') {
        return false;
    }

    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] == '~' && (index + 1 == text.size() || (text[index + 1] != '0' && text[index + 1] != '1'))) {
            return false;
        }
    }

    return true;
}

void BehaviorParser3D::fail(const std::string& sentence) {
    throw std::invalid_argument(sentence);
}

} // namespace haylen::gltf
