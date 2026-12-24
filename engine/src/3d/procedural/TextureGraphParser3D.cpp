#include "3d/procedural/TextureGraphParser3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::procedural3d {

TextureGraph3D TextureGraphParser3D::readGraph(const core::Json& extension, std::size_t graph) {
    const auto list = extension.is_object() ? extension.find("procedurals") : extension.end();
    if (list == extension.end() || !list->is_array() || graph >= list->size()) {
        fail("the file does not hold it.");
    }

    return readGraphObject((*list)[graph], nullptr);
}

// A definition gives the interface of an operation, and a graph beside it that names the definition by its place computes it.
std::vector<TextureGraphParser3D::Definition> TextureGraphParser3D::readDefinitions(const core::Json& extension) {
    std::vector<Definition> definitions;
    const core::Json* list = extension.is_object() ? findList(extension, "procedural_definitions", kMaxDefinitions) : nullptr;
    if (list == nullptr) {
        return definitions;
    }

    for (const core::Json& item : *list) {
        const std::optional<std::size_t> place = item.is_object() ? readIndex(item, "nodedef") : std::nullopt;
        if (!place) {
            continue;
        }

        if (*place >= list->size() || !(*list)[*place].is_object()) {
            fail(std::format("the graph of its operations names the definition {}, which the file does not hold.", *place));
        }

        const core::Json& interface = (*list)[*place];
        const Ports inputs = readPorts(interface, "inputs", "a definition of its operations", nullptr, nullptr);
        Definition definition{.operation = readText(interface, "node"), .graph = readGraphObject(item, &inputs)};
        if (!definition.graph.outputs.empty()) {
            definition.type = definition.graph.outputs.front().type;
        }

        definitions.push_back(std::move(definition));
    }

    return definitions;
}

std::set<std::size_t> TextureGraphParser3D::findTextures(const core::Json& extension) {
    std::set<std::size_t> textures;
    const auto list = extension.is_object() ? extension.find("procedurals") : extension.end();
    const std::size_t count = list != extension.end() && list->is_array() ? list->size() : 0;
    for (std::size_t index = 0; index < count; ++index) {
        try {
            collectTextures(readGraph(extension, index), textures);
        } catch (const std::invalid_argument&) {
            // The load of the model reports the graph with its reason.
            continue;
        }
    }

    try {
        for (const Definition& definition : readDefinitions(extension)) {
            collectTextures(definition.graph, textures);
        }
    } catch (const std::invalid_argument&) {
        // Without its definitions no graph of the file paints.
        return {};
    }

    return textures;
}

void TextureGraphParser3D::collectTextures(const TextureGraph3D& graph, std::set<std::size_t>& textures) {
    // clang-format off
    const auto collect = [&textures](const Ports& ports) {
        for (const TextureGraph3D::Port& port : ports) {
            if (port.value && port.value->texture) {
                textures.insert(*port.value->texture);
            }
        }
    };
    // clang-format on

    collect(graph.inputs);
    collect(graph.outputs);
    for (const TextureGraph3D::Node& node : graph.nodes) {
        collect(node.inputs);
    }
}

// The names of the outputs of every node come first, since a link by place may point at a node after it.
TextureGraph3D TextureGraphParser3D::readGraphObject(const core::Json& object, const Ports* definedInputs) {
    if (!object.is_object()) {
        fail("it is no object.");
    }

    TextureGraph3D graph;
    graph.name = readText(object, "name");
    graph.inputs = definedInputs != nullptr ? *definedInputs : readPorts(object, "inputs", "it", nullptr, nullptr);

    const core::Json* nodes = findList(object, "nodes", kMaxNodes);
    const std::size_t count = nodes != nullptr ? nodes->size() : 0;
    for (std::size_t index = 0; index < count; ++index) {
        const core::Json& item = (*nodes)[index];
        const std::string owner = std::format("its node {}", index);
        if (!item.is_object()) {
            fail(owner + " is no object.");
        }

        TextureGraph3D::Node node{.name = readText(item, "name"), .operation = readText(item, "nodetype")};
        if (node.operation.empty()) {
            fail(owner + " names no operation.");
        }

        node.outputs = readPorts(item, "outputs", owner, nullptr, nullptr);
        if (node.outputs.empty()) {
            node.outputs.push_back({.name = "out", .type = readType(item, owner)});
        }

        graph.nodes.push_back(std::move(node));
    }

    for (std::size_t index = 0; index < count; ++index) {
        graph.nodes[index].inputs = readPorts((*nodes)[index], "inputs", std::format("its node {}", index), &graph.inputs, &graph.nodes);
    }

    graph.outputs = readPorts(object, "outputs", "it", &graph.inputs, &graph.nodes);
    return graph;
}

TextureGraphParser3D::Ports TextureGraphParser3D::readPorts(const core::Json& object, std::string_view key, const std::string& owner, const Ports* graphInputs, const std::vector<TextureGraph3D::Node>* nodes) {
    Ports ports;
    const auto found = object.find(key);
    if (found == object.end()) {
        return ports;
    }

    if ((!found->is_object() && !found->is_array()) || found->size() > kMaxPorts) {
        fail(std::format("the \"{}\" of {} must be an object or a list of at most {} ports.", key, owner, kMaxPorts));
    }

    if (found->is_object()) {
        for (const auto& [name, port] : found->items()) {
            checkName(name);
            ports.push_back(readPort(port, name, owner, graphInputs, nodes));
        }

        return ports;
    }

    for (const core::Json& port : *found) {
        ports.push_back(readPort(port, port.is_object() ? readText(port, "name") : std::string(), owner, graphInputs, nodes));
    }

    return ports;
}

TextureGraph3D::Port TextureGraphParser3D::readPort(const core::Json& object, std::string name, const std::string& owner, const Ports* graphInputs, const std::vector<TextureGraph3D::Node>* nodes) {
    const std::string portOwner = std::format("the port \"{}\" of {}", name, owner);
    if (!object.is_object()) {
        fail(portOwner + " is no object.");
    }

    TextureGraph3D::Port port{.name = std::move(name), .type = readType(object, portOwner)};
    if (const std::optional<std::size_t> node = nodes != nullptr ? readIndex(object, "node") : std::nullopt) {
        if (*node >= nodes->size()) {
            fail(std::format("{} reads the node {}, which the graph does not hold.", portOwner, *node));
        }

        port.node = node;
        const Ports& outputs = (*nodes)[*node].outputs;
        const auto output = object.find("output");
        if (output != object.end()) {
            port.output = readLink(*output, outputs, "output", portOwner);
        } else if (outputs.size() == 1) {
            port.output = outputs.front().name;
        } else {
            fail(std::format("{} reads the node {}, which has several outputs, and names none of them.", portOwner, *node));
        }

        return port;
    }

    if (const auto input = object.find("input"); input != object.end() && graphInputs != nullptr) {
        port.input = readLink(*input, *graphInputs, "input of the graph", portOwner);
        return port;
    }

    if (const std::optional<std::size_t> texture = readIndex(object, "texture")) {
        port.value = TextureGraph3D::Value{.texture = texture};
        return port;
    }

    if (const auto value = object.find("value"); value != object.end()) {
        port.value = readValue(*value, port.type, portOwner);
        return port;
    }

    // A definition of an operation may name the texture coordinates that its input takes from the mesh.
    const std::string property = readText(object, "defaultgeomprop");
    if (property == "UV0" || property == "UV1") {
        port.coordinates = property == "UV0" ? 0U : 1U;
    } else if (!property.empty()) {
        fail(std::format("{} reads \"{}\" of the surface, which a texture does not know.", portOwner, property));
    }

    return port;
}

// A number may come alone or in a list of one.
TextureGraph3D::Value TextureGraphParser3D::readValue(const core::Json& value, TextureGraph3D::Type type, const std::string& owner) {
    const core::Json& first = value.is_array() && !value.empty() ? value.front() : value;
    if (type == TextureGraph3D::Type::String && first.is_string()) {
        return {.text = first.get<std::string>()};
    }

    if (type == TextureGraph3D::Type::Filename && first.is_number_unsigned()) {
        return {.texture = first.get<std::size_t>()};
    }

    TextureGraph3D::Value read;
    const std::size_t lanes = TextureGraph3D::countLanes(type);
    const std::size_t count = value.is_array() ? value.size() : 1;
    if (lanes > 0 && lanes == count) {
        for (std::size_t lane = 0; lane < lanes; ++lane) {
            const core::Json& number = value.is_array() ? value[lane] : value;
            if (number.is_number()) {
                read.numbers.push_back(number.get<float>());
            } else if (number.is_boolean() && type == TextureGraph3D::Type::Boolean) {
                read.numbers.push_back(number.get<bool>() ? 1.0F : 0.0F);
            }
        }

        if (read.numbers.size() == lanes) {
            return read;
        }
    }

    fail(std::format("the value of {} is no value of the type \"{}\".", owner, core::EnumNames<TextureGraph3D::Type>::name(type)));
}

TextureGraph3D::Type TextureGraphParser3D::readType(const core::Json& object, const std::string& owner) {
    const std::string name = readText(object, "type");
    const std::optional<TextureGraph3D::Type> type = core::EnumNames<TextureGraph3D::Type>::fromName(name);
    if (!type) {
        fail(std::format("{} has the type \"{}\", which Haylen does not paint.", owner, name));
    }

    return *type;
}

std::string TextureGraphParser3D::readLink(const core::Json& link, const Ports& ports, const std::string& what, const std::string& owner) {
    if (link.is_number_unsigned() && link.get<std::size_t>() < ports.size()) {
        return ports[link.get<std::size_t>()].name;
    }

    if (link.is_string()) {
        std::string name = link.get<std::string>();
        if (std::ranges::find(ports, name, &TextureGraph3D::Port::name) != ports.end()) {
            return name;
        }
    }

    fail(std::format("{} reads an {} that does not exist.", owner, what));
}

const core::Json* TextureGraphParser3D::findList(const core::Json& object, std::string_view key, std::size_t limit) {
    const auto found = object.find(key);
    if (found == object.end()) {
        return nullptr;
    }

    if (!found->is_array() || found->size() > limit) {
        fail(std::format("its \"{}\" must be a list of at most {} items.", key, limit));
    }

    return &*found;
}

std::string TextureGraphParser3D::readText(const core::Json& object, std::string_view key) {
    const auto found = object.find(key);
    if (found == object.end() || !found->is_string()) {
        return {};
    }

    std::string text = found->get<std::string>();
    checkName(text);
    return text;
}

void TextureGraphParser3D::checkName(std::string_view name) {
    if (name.size() > kMaxNameLength) {
        fail(std::format("it holds a name of more than {} characters.", kMaxNameLength));
    }
}

std::optional<std::size_t> TextureGraphParser3D::readIndex(const core::Json& object, std::string_view key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_number_unsigned() ? std::optional(found->get<std::size_t>()) : std::nullopt;
}

void TextureGraphParser3D::fail(const std::string& sentence) {
    throw std::invalid_argument(sentence);
}

} // namespace haylen::procedural3d
