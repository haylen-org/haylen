#include "haylen/3d/graphics/MaterialGraph3D.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <set>
#include <stdexcept>
#include <utility>

#include "3d/gltf/ObjectWriter3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::graphics3d {

MaterialGraph3D::MaterialGraph3D() : document(core::Json{{"nodes", core::Json::object()}}) {}

MaterialGraph3D MaterialGraph3D::parse(std::string_view text, std::string_view name) {
    MaterialGraph3D graph;
    graph.document = core::JsonValidator::parse(text, name, kMaxDepth);
    checkShape(graph.document, name);
    if (!graph.document.contains("nodes")) {
        graph.document["nodes"] = core::Json::object();
    }

    return graph;
}

// The parts that the engine walks have the shape of a graph, while the compiler checks everything else.
void MaterialGraph3D::checkShape(const core::Json& document, std::string_view name) {
    // clang-format off
    const auto check = [name](bool holds, std::string_view what) {
        if (!holds) {
            throw std::invalid_argument(std::format("The material graph \"{}\" {}", name, what));
        }
    };
    const auto checkNodes = [&check](const core::Json& holder) {
        const auto nodes = holder.find("nodes");
        check(nodes == holder.end() || nodes->is_object(), R"(needs "nodes", an object that maps the id of each node to the node.)");
        for (const core::Json& node : nodes == holder.end() ? core::Json::object() : *nodes) {
            check(node.is_object() && node.contains("type") && node.at("type").is_string(), R"(needs a "type" in every node, such as "multiply".)");
            check(!node.contains("inputs") || node.at("inputs").is_object(), R"(needs the "inputs" of every node to be an object that maps the name of each input to its value.)");
        }
    };
    // clang-format on

    check(document.is_object(), "is no JSON object.");
    for (const auto& [key, section] : document.items()) {
        if (key == "features") {
            check(section.is_array() && std::ranges::all_of(section, &core::Json::is_string), R"(needs "features" to be a list of the features of 3D it draws with, such as ["shadows"].)");
            const auto names = section.get<std::vector<std::string>>();
            const std::vector<std::string_view> views(names.begin(), names.end());
            static_cast<void>(Features3D::of(views, std::format("The \"features\" of the material graph \"{}\"", name)));
            continue;
        }

        check(key == "parameters" || key == "nodes" || key == "functions" || key == "subgraphs", std::format("holds the key \"{}\", while a graph takes \"features\", \"parameters\", \"nodes\", \"functions\" and \"subgraphs\".", key));
        check(section.is_object() && std::ranges::all_of(section, &core::Json::is_object), std::format("needs \"{}\" to be an object that maps each name to an object.", key));
    }

    checkNodes(document);
    if (const auto subgraphs = document.find("subgraphs"); subgraphs != document.end()) {
        std::ranges::for_each(*subgraphs, checkNodes);
    }
}

// The names become names of the shader language, which keeps the prefixes of the engine and double underscores for itself.
void MaterialGraph3D::checkName(std::string_view name, std::string_view subject) {
    const auto isLetter = [](char letter) { return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z'); };
    const auto isPart = [&isLetter](char letter) { return isLetter(letter) || (letter >= '0' && letter <= '9') || letter == '_'; };
    const bool reserved = name.starts_with("haylen_") || name.starts_with("graph_") || name.starts_with("gl_") || name.find("__") != std::string_view::npos;
    if (name.empty() || !isLetter(name.front()) || !std::ranges::all_of(name, isPart) || reserved) {
        throw std::invalid_argument(std::format("The name \"{}\" of a {} of a material graph needs letters, digits and single underscores, starts with a letter and does not start with \"haylen_\", \"graph_\" or \"gl_\".", name, subject));
    }
}

core::Json MaterialGraph3D::writePorts(const std::map<std::string, ValueType>& ports, std::string_view subject) {
    core::Json written = core::Json::object();
    for (const auto& [name, type] : ports) {
        checkName(name, subject);
        if (type == ValueType::Texture) {
            throw std::invalid_argument(std::format("The value \"{}\" of a {} of a material graph is \"float\", \"vec2\", \"vec3\" or \"vec4\", since only a parameter is a texture.", name, subject));
        }

        written[name] = core::EnumNames<ValueType>::name(type);
    }

    return written;
}

core::Json MaterialGraph3D::writeInput(const Input& value) {
    if (const float* number = std::get_if<float>(&value)) {
        return gltf::ObjectWriter3D::number(*number);
    }

    if (const Link* link = std::get_if<Link>(&value)) {
        if (link->node.empty() == link->parameter.empty()) {
            throw std::invalid_argument(R"(A link of a material graph names either the "node" or the "parameter" that its value comes from.)");
        }

        core::Json written = core::Json::object();
        for (const auto& [key, text] : {std::pair{"node", &link->node}, std::pair{"parameter", &link->parameter}, std::pair{"output", &link->output}, std::pair{"channels", &link->channels}}) {
            if (!text->empty()) {
                written[key] = *text;
            }
        }

        return written;
    }

    if (const math::Vec2* vector = std::get_if<math::Vec2>(&value)) {
        return gltf::ObjectWriter3D::numbers(*vector);
    }

    if (const math::Vec3* vector = std::get_if<math::Vec3>(&value)) {
        return gltf::ObjectWriter3D::numbers(*vector);
    }

    return gltf::ObjectWriter3D::numbers(std::get<math::Vec4>(value));
}

void MaterialGraph3D::setFeatures(const std::optional<std::vector<std::string>>& names) {
    if (!names) {
        document.erase("features");
        return;
    }

    const std::vector<std::string_view> views(names->begin(), names->end());
    static_cast<void>(Features3D::of(views, "The \"features\" of the material graph"));
    document["features"] = *names;
}

std::optional<std::vector<std::string>> MaterialGraph3D::getFeatures() const {
    const auto features = document.find("features");
    return features != document.end() ? std::optional(features->get<std::vector<std::string>>()) : std::nullopt;
}

void MaterialGraph3D::addParameter(const std::string& name, const Parameter& parameter) {
    checkName(name, "parameter");
    if (parameter.color && parameter.type != ValueType::Vec3 && parameter.type != ValueType::Vec4) {
        throw std::invalid_argument(std::format("The parameter \"{}\" of a material graph is a color only as a \"vec3\" or a \"vec4\".", name));
    }

    core::Json written{{"type", core::EnumNames<ValueType>::name(parameter.type)}};
    if (parameter.color) {
        written["color"] = true;
    }

    if (parameter.range) {
        written["range"] = gltf::ObjectWriter3D::numbers(math::Vec2{parameter.range->min, parameter.range->max});
    }

    if (!parameter.unit.empty()) {
        written["unit"] = parameter.unit;
    }

    if (!parameter.group.empty()) {
        written["group"] = parameter.group;
    }

    core::JsonValidator::requireWritable(written);
    document["parameters"][name] = std::move(written);
}

void MaterialGraph3D::addFunction(const std::string& name, const Function& function) {
    checkName(name, "function");
    if (function.returns == ValueType::Texture) {
        throw std::invalid_argument(std::format("The function \"{}\" of a material graph returns a \"float\", \"vec2\", \"vec3\" or \"vec4\", never a texture.", name));
    }

    // The lines of the code are items of a list, so the file shows them as lines and the compiler names the line of a mistake.
    core::Json lines = core::Json::array();
    for (std::size_t start = 0; start <= function.code.size();) {
        const std::size_t end = std::min(function.code.find('\n', start), function.code.size());
        lines.push_back(function.code.substr(start, end - start));
        start = end + 1;
    }

    core::Json written{{"inputs", writePorts(function.inputs, "function")}, {"returns", core::EnumNames<ValueType>::name(function.returns)}, {"code", std::move(lines)}};
    core::JsonValidator::requireWritable(written);
    document["functions"][name] = std::move(written);
}

void MaterialGraph3D::addSubgraph(const std::string& name, const Subgraph& subgraph) {
    checkName(name, "subgraph");
    if (const auto subgraphs = document.find("subgraphs"); subgraphs != document.end() && subgraphs->contains(name)) {
        throw std::invalid_argument(std::format("The material graph has a subgraph \"{}\" already. Remove it first or take another name.", name));
    }

    document["subgraphs"][name] = {{"inputs", writePorts(subgraph.inputs, "subgraph")}, {"outputs", writePorts(subgraph.outputs, "subgraph")}, {"nodes", core::Json::object()}};
}

void MaterialGraph3D::removeParameter(std::string_view name) {
    remove("parameters", name);
}

void MaterialGraph3D::removeFunction(std::string_view name) {
    remove("functions", name);
}

void MaterialGraph3D::removeSubgraph(std::string_view name) {
    remove("subgraphs", name);
}

// A section without entries leaves the document, so a graph that lost its last parameter is the graph that never had one.
void MaterialGraph3D::remove(std::string_view section, std::string_view name) {
    const auto entries = document.find(section);
    if (entries == document.end()) {
        return;
    }

    entries->erase(name);
    if (entries->empty()) {
        document.erase(entries);
    }
}

core::Json& MaterialGraph3D::getNodes(std::string_view subgraph) {
    if (subgraph.empty()) {
        return document.at("nodes");
    }

    const auto subgraphs = document.find("subgraphs");
    if (subgraphs == document.end() || !subgraphs->contains(subgraph)) {
        throw std::invalid_argument(std::format("The material graph has no subgraph \"{}\".", subgraph));
    }

    core::Json& nodes = subgraphs->at(subgraph)["nodes"];
    if (nodes.is_null()) {
        nodes = core::Json::object();
    }

    return nodes;
}

core::Json& MaterialGraph3D::getNode(std::string_view id, std::string_view subgraph) {
    core::Json& nodes = getNodes(subgraph);
    if (!nodes.contains(id)) {
        throw std::invalid_argument(std::format("The material graph has no node \"{}\".", id));
    }

    return nodes.at(id);
}

std::string MaterialGraph3D::addNode(const std::string& type, const NodeOptions& options) {
    core::Json& nodes = getNodes(options.subgraph);
    if (type.empty()) {
        throw std::invalid_argument(R"(A node of a material graph needs a type, such as "multiply".)");
    }

    std::string id = options.id;
    for (std::size_t number = nodes.size() + 1; options.id.empty() && (id.empty() || nodes.contains(id)); ++number) {
        id = std::format("{}{}", type, number);
    }

    if (nodes.contains(id)) {
        throw std::invalid_argument(std::format("The material graph has a node \"{}\" already.", id));
    }

    core::Json node{{"type", type}};
    for (const auto& [input, value] : options.inputs) {
        node["inputs"][input] = writeInput(value);
    }

    if (!options.texture.empty()) {
        node["texture"] = options.texture;
    }

    if (options.steps) {
        node["steps"] = *options.steps;
    }

    if (!options.name.empty()) {
        node["name"] = options.name;
    }

    core::JsonValidator::requireWritableKey(id);
    core::JsonValidator::requireWritable(node);
    nodes[id] = std::move(node);
    return id;
}

void MaterialGraph3D::removeNode(std::string_view id, std::string_view subgraph) {
    static_cast<void>(getNode(id, subgraph));
    core::Json& nodes = getNodes(subgraph);
    nodes.erase(id);
    for (core::Json& node : nodes) {
        const auto inputs = node.find("inputs");
        if (inputs == node.end()) {
            continue;
        }

        for (auto input = inputs->begin(); input != inputs->end();) {
            const bool reads = input->is_object() && input->value("node", core::Json()) == core::Json(id);
            input = reads ? inputs->erase(input) : std::next(input);
        }
    }
}

void MaterialGraph3D::setInput(std::string_view id, const std::string& input, const Input& value, std::string_view subgraph) {
    core::Json& node = getNode(id, subgraph);
    core::Json written = writeInput(value);
    core::JsonValidator::requireWritableKey(input);
    core::JsonValidator::requireWritable(written);
    node["inputs"][input] = std::move(written);
}

void MaterialGraph3D::removeInput(std::string_view id, std::string_view input, std::string_view subgraph) {
    core::Json& node = getNode(id, subgraph);
    if (const auto inputs = node.find("inputs"); inputs != node.end()) {
        inputs->erase(input);
    }
}

std::string MaterialGraph3D::getText() const {
    return document.dump(2) + "\n";
}

std::vector<MaterialGraph3D::Problem> MaterialGraph3D::findProblems() const {
    std::vector<Problem> problems;
    findNodeProblems(document.at("nodes"), {}, problems);
    if (const auto subgraphs = document.find("subgraphs"); subgraphs != document.end()) {
        for (const auto& [name, subgraph] : subgraphs->items()) {
            if (const auto nodes = subgraph.find("nodes"); nodes != subgraph.end()) {
                findNodeProblems(*nodes, name, problems);
            }
        }
    }

    const auto isOutput = [](const core::Json& node) { return std::ranges::find(kOutputs, node.at("type").get<std::string_view>()) != kOutputs.end(); };
    const auto outputs = std::ranges::count_if(document.at("nodes"), isOutput);
    if (outputs != 1) {
        problems.push_back({.message = std::format("The graph has {} outputs, while it needs one: a node of the type \"surface\", \"unlit\", \"toon\", \"hair\", \"particle\", \"sky\", \"fog\" or \"post\".", outputs)});
    }

    return problems;
}

void MaterialGraph3D::findNodeProblems(const core::Json& nodes, std::string_view subgraph, std::vector<Problem>& problems) const {
    const auto add = [&problems, subgraph](const std::string& id, std::string message) { problems.push_back({.node = id, .subgraph = std::string(subgraph), .message = std::move(message)}); };
    const auto parameters = document.find("parameters");
    for (const auto& [id, node] : nodes.items()) {
        if (const auto texture = node.find("texture"); texture != node.end()) {
            const bool known = texture->is_string() && parameters != document.end() && parameters->contains(texture->get<std::string>());
            if (!known || parameters->at(texture->get<std::string>()).value("type", core::Json()) != "texture") {
                add(id, std::format("The \"texture\" of the node \"{}\" names no parameter of the type \"texture\".", id));
            }
        }

        const auto inputs = node.find("inputs");
        if (inputs == node.end()) {
            continue;
        }

        for (const auto& [input, value] : inputs->items()) {
            if (std::string problem = findLinkProblem(nodes, value); !problem.empty()) {
                add(id, std::format("The input \"{}\" of the node \"{}\" {}", input, id, problem));
            }
        }
    }

    findCycles(nodes, subgraph, problems);
}

// What is wrong with the value of an input, as the end of the sentence that names the input, or an empty text.
std::string MaterialGraph3D::findLinkProblem(const core::Json& nodes, const core::Json& value) const {
    if (!value.is_object()) {
        const bool vector = value.is_array() && value.size() >= 2 && value.size() <= 4 && std::ranges::all_of(value, &core::Json::is_number);
        return value.is_number() || vector ? std::string{} : "takes a number, a list of 2 to 4 numbers or a link to a node or a parameter.";
    }

    const auto node = value.find("node");
    const auto parameter = value.find("parameter");
    if ((node == value.end()) == (parameter == value.end())) {
        return R"(needs a link with either a "node" or a "parameter".)";
    }

    if (node != value.end() && (!node->is_string() || !nodes.contains(node->get<std::string>()))) {
        return std::format("reads the node {}, which its graph lacks.", core::JsonValidator::quote(*node));
    }

    if (parameter != value.end()) {
        const auto parameters = document.find("parameters");
        if (!parameter->is_string() || parameters == document.end() || !parameters->contains(parameter->get<std::string>())) {
            return std::format("reads the parameter {}, which the graph lacks.", core::JsonValidator::quote(*parameter));
        }

        if (parameters->at(parameter->get<std::string>()).value("type", core::Json()) == "texture") {
            return std::format("reads the parameter {}, which is a texture. Read it with a node of the type \"texture\".", core::JsonValidator::quote(*parameter));
        }
    }

    if (const auto channels = value.find("channels"); channels != value.end()) {
        const std::string text = channels->is_string() ? channels->get<std::string>() : std::string{};
        const bool sized = !text.empty() && text.size() <= 4;
        if (!sized || (text.find_first_not_of("xyzw") != std::string::npos && text.find_first_not_of("rgba") != std::string::npos)) {
            return std::format("picks the channels {}, while \"channels\" takes one to four letters of \"xyzw\" or of \"rgba\".", core::JsonValidator::quote(*channels));
        }
    }

    return {};
}

// Takes out the nodes whose links all lead to nodes taken out before, so the nodes left form the cycles or read them, and those that no other node left reads go too.
void MaterialGraph3D::findCycles(const core::Json& nodes, std::string_view subgraph, std::vector<Problem>& problems) {
    std::map<std::string, std::set<std::string>> reads;
    for (const auto& [id, node] : nodes.items()) {
        std::set<std::string>& sources = reads[id];
        for (const core::Json& value : node.value("inputs", core::Json::object())) {
            const auto source = value.is_object() ? value.find("node") : value.end();
            if (value.is_object() && source != value.end() && source->is_string() && nodes.contains(source->get<std::string>())) {
                sources.insert(source->get<std::string>());
            }
        }
    }

    std::map<std::string, std::set<std::string>> readers;
    for (const auto& [id, sources] : reads) {
        for (const std::string& source : sources) {
            readers[source].insert(id);
        }
    }

    std::vector<std::string> free;
    for (const auto& [id, sources] : reads) {
        if (sources.empty() || !readers.contains(id)) {
            free.push_back(id);
        }
    }

    // A node that goes leaves the lists of its sources and of its readers, each of which goes too once its own list is empty.
    while (!free.empty()) {
        const std::string id = std::move(free.back());
        free.pop_back();
        const auto sources = reads.extract(id);
        if (sources.empty()) {
            continue;
        }

        for (const std::string& source : sources.mapped()) {
            readers[source].erase(id);
            if (readers[source].empty()) {
                free.push_back(source);
            }
        }

        for (const std::string& reader : readers[id]) {
            const auto entry = reads.find(reader);
            entry->second.erase(id);
            if (entry->second.empty()) {
                free.push_back(reader);
            }
        }
    }

    if (reads.empty()) {
        return;
    }

    std::string names;
    for (const auto& [id, sources] : reads) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", id);
    }

    problems.push_back({.node = reads.begin()->first, .subgraph = std::string(subgraph), .message = std::format("The links between the nodes {} form a cycle, so none of them has a value. Remove one of the links.", names)});
}

bool MaterialGraph3D::canSave(const core::Engine& engine) {
    const platform::DevelopmentSession* session = engine.getDevelopmentSession();
    return session != nullptr && session->isConnected();
}

void MaterialGraph3D::save(const core::Engine& engine, std::string_view path, platform::DevelopmentSession::SaveHandler done, core::Lifetime owner) const {
    platform::DevelopmentSession* session = engine.getDevelopmentSession();
    if (session == nullptr || !session->hasServer()) {
        throw std::logic_error(R"(A material graph saves only through the development server, which compiles it. Run the app with "haylen app run" to save graphs.)");
    }

    const std::string file = io::Path::normalize(path);
    if (!file.starts_with(kFolder) || !file.ends_with(kExtension) || file.size() == kFolder.size() + kExtension.size()) {
        throw std::invalid_argument(std::format("A material graph saves under a path of the content such as \"shaders/lava.materialgraph\", not \"{}\".", path));
    }

    if (const std::vector<Problem> problems = findProblems(); !problems.empty()) {
        throw std::invalid_argument(problems.front().message);
    }

    session->saveSource(std::format("{}/{}", io::Path::kContentDirectory, file), getText(), std::move(done), owner);
}

} // namespace haylen::graphics3d
