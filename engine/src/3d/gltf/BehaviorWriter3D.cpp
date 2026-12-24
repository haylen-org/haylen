#include "3d/gltf/BehaviorWriter3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <span>
#include <stdexcept>
#include <utility>

#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::gltf {

using nodes3d::BehaviorGraphData3D;
using nodes3d::BehaviorValue3D;

BehaviorWriter3D::BehaviorWriter3D(const core::Json& source) : root(source.is_object() ? source : core::Json::object()) {}

core::Json BehaviorWriter3D::write(const BehaviorGraphData3D& graph, const core::Json& source) {
    BehaviorWriter3D writer(source);
    if (graph.problem.empty()) {
        writer.writeGraph(graph);
    }

    return std::move(writer.root);
}

void BehaviorWriter3D::writeGraph(const BehaviorGraphData3D& graph) {
    types = graph.types;
    // clang-format off
    const auto writeList = [this](std::string_view key, const auto& items, auto write) {
        const core::Json source = root.contains(key) ? root[key] : core::Json::array();
        core::Json list = core::Json::array();
        for (std::size_t index = 0; index < items.size(); ++index) {
            core::Json object = copyItem(source, index);
            (this->*write)(items[index], object);
            list.push_back(std::move(object));
        }

        ObjectWriter3D::set(root, key, std::move(list), core::Json::array());
    };
    // clang-format on
    writeList("variables", graph.variables, &BehaviorWriter3D::writeVariable);
    writeList("events", graph.events, &BehaviorWriter3D::writeEvent);
    writeList("declarations", graph.declarations, &BehaviorWriter3D::writeDeclaration);
    writeList("nodes", graph.nodes, &BehaviorWriter3D::writeNode);
    ObjectWriter3D::setName(root, graph.name);

    // The values above may have added types to the list, so it comes last.
    const core::Json source = root.contains("types") ? root["types"] : core::Json::array();
    core::Json list = core::Json::array();
    for (std::size_t index = 0; index < types.size(); ++index) {
        core::Json object = copyItem(source, index);
        object["signature"] = core::EnumNames<BehaviorValue3D::Type>::name(types[index]);
        list.push_back(std::move(object));
    }

    ObjectWriter3D::set(root, "types", std::move(list), core::Json::array());
}

void BehaviorWriter3D::writeVariable(const BehaviorGraphData3D::Variable& variable, core::Json& object) {
    ObjectWriter3D::setName(object, variable.name);
    writeConstant(object, variable.value);
}

void BehaviorWriter3D::writeEvent(const BehaviorGraphData3D::Event& event, core::Json& object) {
    ObjectWriter3D::set(object, "id", event.id, "");
    ObjectWriter3D::setName(object, event.name);
    writeSockets(object, "values", event.sockets);
}

void BehaviorWriter3D::writeDeclaration(const BehaviorGraphData3D::Declaration& declaration, core::Json& object) {
    object["op"] = declaration.operation;
    ObjectWriter3D::set(object, "extension", declaration.extension, "");
    writeSockets(object, "inputValueSockets", declaration.inputs);
    writeSockets(object, "outputValueSockets", declaration.outputs);
}

void BehaviorWriter3D::writeNode(const BehaviorGraphData3D::Node& node, core::Json& object) {
    object["declaration"] = node.declaration;
    core::Json configuration = core::Json::object();
    for (const auto& [id, value] : node.configuration) {
        configuration[id] = copyItem(copyItem(object, "configuration"), id);
        configuration[id]["value"] = value;
    }

    core::Json inputs = core::Json::object();
    for (const BehaviorGraphData3D::Input& input : node.inputs) {
        inputs[input.id] = copyItem(copyItem(object, "values"), input.id);
        writeInput(input, inputs[input.id]);
    }

    core::Json flows = core::Json::object();
    for (const BehaviorGraphData3D::Flow& flow : node.flows) {
        flows[flow.id] = copyItem(copyItem(object, "flows"), flow.id);
        writeFlow(flow, flows[flow.id]);
    }

    ObjectWriter3D::set(object, "configuration", std::move(configuration), core::Json::object());
    ObjectWriter3D::set(object, "values", std::move(inputs), core::Json::object());
    ObjectWriter3D::set(object, "flows", std::move(flows), core::Json::object());
}

void BehaviorWriter3D::writeInput(const BehaviorGraphData3D::Input& input, core::Json& object) {
    if (!input.node) {
        object.erase("node");
        object.erase("socket");
        writeConstant(object, input.value);
        return;
    }

    object.erase("value");
    object["node"] = *input.node;
    ObjectWriter3D::set(object, "socket", input.socket, "value");
    if (input.type) {
        writeType(object, *input.type);
    } else {
        object.erase("type");
    }
}

void BehaviorWriter3D::writeFlow(const BehaviorGraphData3D::Flow& flow, core::Json& object) {
    object["node"] = flow.node;
    ObjectWriter3D::set(object, "socket", flow.socket, "in");
}

void BehaviorWriter3D::writeSockets(core::Json& object, std::string_view key, const std::vector<BehaviorGraphData3D::Socket>& sockets) {
    const core::Json source = copyItem(object, key);
    core::Json values = core::Json::object();
    for (const BehaviorGraphData3D::Socket& socket : sockets) {
        values[socket.id] = copyItem(source, socket.id);
        writeConstant(values[socket.id], socket.value);
    }

    ObjectWriter3D::set(object, key, std::move(values), core::Json::object());
}

void BehaviorWriter3D::writeType(core::Json& object, BehaviorValue3D::Type type) {
    const auto named = object.find("type");
    if (named != object.end() && named->is_number() && named->get<std::size_t>() < types.size() && types[named->get<std::size_t>()] == type) {
        return;
    }

    const auto listed = std::ranges::find(types, type);
    object["type"] = static_cast<std::size_t>(std::distance(types.begin(), listed));
    if (listed == types.end()) {
        types.push_back(type);
    }
}

void BehaviorWriter3D::writeConstant(core::Json& object, const BehaviorGraphData3D::Constant& constant) {
    const BehaviorValue3D& value = constant.value;
    writeType(object, value.type);
    if (value.type == BehaviorValue3D::Type::Custom) {
        return;
    }

    object.erase("value");
    if (value.type == BehaviorValue3D::Type::Ref) {
        if (!constant.pointer.empty()) {
            object["value"] = core::Json::array({constant.pointer});
        }
        return;
    }

    const std::span<const double> numbers = std::span(value.numbers).first(BehaviorValue3D::getCount(value.type));
    // clang-format off
    // The types of floats start with no number, which a value without one tells, and JSON holds no other number that is not finite.
    if (value == BehaviorValue3D::getDefault(value.type) || std::ranges::all_of(numbers, [](double number) { return std::isnan(number); })) {
        return;
    }

    if (!std::ranges::all_of(numbers, [](double number) { return std::isfinite(number); })) {
        throw std::invalid_argument("A glTF file cannot hold a behavior graph with the value " + value.toText() + ". Give its variables, events and inputs finite numbers.");
    }
    // clang-format on

    if (value.type == BehaviorValue3D::Type::Bool) {
        object["value"] = core::Json::array({value.getBool()});
    } else if (value.type == BehaviorValue3D::Type::Int) {
        object["value"] = core::Json::array({value.getInt()});
    } else {
        object["value"] = numbers;
    }
}

core::Json BehaviorWriter3D::copyItem(const core::Json& holder, std::size_t index) {
    return holder.is_array() && index < holder.size() && holder[index].is_object() ? holder[index] : core::Json::object();
}

core::Json BehaviorWriter3D::copyItem(const core::Json& holder, std::string_view key) {
    const auto item = holder.is_object() ? holder.find(key) : holder.end();
    return item != holder.end() && item->is_object() ? *item : core::Json::object();
}

} // namespace haylen::gltf
