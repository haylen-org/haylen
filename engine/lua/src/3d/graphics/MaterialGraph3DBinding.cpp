#include "3d/graphics/MaterialGraph3DBinding.hpp"

#include <lua.hpp>

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::lua::graphics3d {

void MaterialGraph3DBinding::install(lua_State* L) {
    lua::ClassBuilder<MaterialGraph3D>(L).function("addParameter", &lua::Binding::native<&addParameter>).function("addFunction", &lua::Binding::native<&addFunction>).function("addSubgraph", &lua::Binding::native<&addSubgraph>).function("removeParameter", &lua::Binding::native<&removeParameter>).function("removeFunction", &lua::Binding::native<&removeFunction>).function("removeSubgraph", &lua::Binding::native<&removeSubgraph>).function("addNode", &lua::Binding::native<&addNode>).function("removeNode", &lua::Binding::native<&removeNode>).function("setInput", &lua::Binding::native<&setInput>).function("document", &lua::Binding::native<&getDocument>).function("problems", &lua::Binding::native<&getProblems>).function("saveAsync", &lua::Binding::native<&saveAsync>).property("text", &lua::Binding::native<&getText>).property("features", &lua::Binding::native<&getFeatures>, &lua::Binding::native<&setFeatures>).install();
}

int MaterialGraph3DBinding::create(lua_State* L) {
    const auto text = lua::Stack::read<std::optional<std::string>>(L, 1);
    lua::Userdata::emplace<MaterialGraph3D>(L, std::make_shared<MaterialGraph3D>(text ? MaterialGraph3D::parse(*text, "newMaterialGraph") : MaterialGraph3D()));
    return 1;
}

int MaterialGraph3DBinding::addParameter(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    MaterialGraph3D::Parameter parameter;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kParameterFields})) {
        fields->read("type", parameter.type);
        fields->read("color", parameter.color);
        fields->read("range", parameter.range);
        fields->read("unit", parameter.unit);
        fields->read("group", parameter.group);
    }

    graph.addParameter(name, parameter);
    return 0;
}

int MaterialGraph3DBinding::addFunction(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const lua::Options fields(L, 3, {kFunctionFields});
    MaterialGraph3D::Function function{.inputs = readPorts(L, fields, "inputs")};
    fields.read("returns", function.returns);
    fields.read("code", function.code);
    graph.addFunction(name, function);
    return 0;
}

int MaterialGraph3DBinding::addSubgraph(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto name = lua::Stack::read<std::string>(L, 2);
    const lua::Options fields(L, 3, {kSubgraphFields});
    graph.addSubgraph(name, {.inputs = readPorts(L, fields, "inputs"), .outputs = readPorts(L, fields, "outputs")});
    return 0;
}

int MaterialGraph3DBinding::removeParameter(lua_State* L) {
    lua::Userdata::check<MaterialGraph3D>(L, 1).removeParameter(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int MaterialGraph3DBinding::removeFunction(lua_State* L) {
    lua::Userdata::check<MaterialGraph3D>(L, 1).removeFunction(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int MaterialGraph3DBinding::removeSubgraph(lua_State* L) {
    lua::Userdata::check<MaterialGraph3D>(L, 1).removeSubgraph(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int MaterialGraph3DBinding::addNode(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto type = lua::Stack::read<std::string>(L, 2);
    MaterialGraph3D::NodeOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kNodeFields})) {
        fields->read("id", options.id);
        options.inputs = readInputs(L, *fields);
        fields->read("texture", options.texture);
        fields->read("steps", options.steps);
        fields->read("name", options.name);
        fields->read("subgraph", options.subgraph);
    }

    lua::Stack::push(L, graph.addNode(type, options));
    return 1;
}

int MaterialGraph3DBinding::removeNode(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto id = lua::Stack::read<std::string>(L, 2);
    graph.removeNode(id, readPlace(L, 3));
    return 0;
}

// A `nil` value gives the input its default again.
int MaterialGraph3DBinding::setInput(lua_State* L) {
    MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto id = lua::Stack::read<std::string>(L, 2);
    const auto input = lua::Stack::read<std::string>(L, 3);
    const std::string subgraph = readPlace(L, 5);
    if (lua_isnoneornil(L, 4)) {
        graph.removeInput(id, input, subgraph);
        return 0;
    }

    graph.setInput(id, input, readInput(L, 4), subgraph);
    return 0;
}

int MaterialGraph3DBinding::getDocument(lua_State* L) {
    lua::JsonConverter::push(L, lua::Userdata::check<MaterialGraph3D>(L, 1).getDocument());
    return 1;
}

int MaterialGraph3DBinding::getText(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<MaterialGraph3D>(L, 1).getText());
    return 1;
}

int MaterialGraph3DBinding::getFeatures(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<MaterialGraph3D>(L, 1).getFeatures());
    return 1;
}

int MaterialGraph3DBinding::setFeatures(lua_State* L) {
    lua::Userdata::check<MaterialGraph3D>(L, 1).setFeatures(lua::Stack::read<std::optional<std::vector<std::string>>>(L, 3));
    return 0;
}

int MaterialGraph3DBinding::getProblems(lua_State* L) {
    const std::vector<MaterialGraph3D::Problem> problems = lua::Userdata::check<MaterialGraph3D>(L, 1).findProblems();
    lua_createtable(L, static_cast<int>(problems.size()), 0);
    for (const MaterialGraph3D::Problem& problem : problems) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, problem.message);
        lua_setfield(L, -2, "message");
        if (!problem.node.empty()) {
            lua::Stack::push(L, problem.node);
            lua_setfield(L, -2, "node");
        }

        if (!problem.subgraph.empty()) {
            lua::Stack::push(L, problem.subgraph);
            lua_setfield(L, -2, "subgraph");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(lua_rawlen(L, -2)) + 1);
    }

    return 1;
}

int MaterialGraph3DBinding::saveAsync(lua_State* L) {
    const MaterialGraph3D& graph = lua::Userdata::check<MaterialGraph3D>(L, 1);
    const auto path = lua::Stack::read<std::string>(L, 2);
    lua::Promise::checkOptions(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const haylen::platform::DevelopmentSession* session = engine.getDevelopmentSession();
    if (session == nullptr || !session->hasServer()) {
        promise.reject(haylen::core::Failure{.code = "unsupported", .message = R"(A material graph saves only while the app runs in development with its server. Run the app with "haylen app run".)"});
        promise.push(L);
        return 1;
    }

    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    graph.save(engine, path, [promise](const std::optional<haylen::core::AppError>& failure) {
        if (!failure) {
            promise.resolve(true);
            return;
        }

        if (failure->getCode() != haylen::core::AppError::Code::Syntax) {
            promise.reject(failure->getMessage());
            return;
        }

        promise.reject(haylen::core::Failure{.code = "shaderFailed", .message = failure->getMessage(), .data = {{"path", failure->getFile()}, {"line", failure->getLine()}}});
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graph:saveAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

std::string MaterialGraph3DBinding::readPlace(lua_State* L, int index) {
    std::string subgraph;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kPlaceFields})) {
        fields->read("subgraph", subgraph);
    }

    return subgraph;
}

MaterialGraph3DBinding::MaterialGraph3D::Input MaterialGraph3DBinding::readInput(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        return lua::Stack::read<float>(L, index);
    }

    if (lua::Userdata::test<haylen::math::Vec2>(L, index) != nullptr) {
        return lua::Stack::read<haylen::math::Vec2>(L, index);
    }

    if (lua::Userdata::test<haylen::math::Vec3>(L, index) != nullptr) {
        return lua::Stack::read<haylen::math::Vec3>(L, index);
    }

    if (lua::Userdata::test<haylen::math::Vec4>(L, index) != nullptr) {
        return lua::Stack::read<haylen::math::Vec4>(L, index);
    }

    if (!lua_istable(L, index)) {
        lua::ValueCheck::failType(L, index, "number, vector or link");
    }

    // A list of numbers is the vector of its length, as every option of vectors takes one.
    switch (lua_rawlen(L, index)) {
    case 0:
        break;
    case 2:
        return lua::Stack::read<haylen::math::Vec2>(L, index);
    case 3:
        return lua::Stack::read<haylen::math::Vec3>(L, index);
    default:
        return lua::Stack::read<haylen::math::Vec4>(L, index);
    }

    MaterialGraph3D::Link link;
    const lua::Options fields(L, index, {kLinkFields});
    fields.read("node", link.node);
    fields.read("parameter", link.parameter);
    fields.read("output", link.output);
    fields.read("channels", link.channels);
    return link;
}

template <typename Read> void MaterialGraph3DBinding::readEntries(lua_State* L, const lua::Options& options, const char* field, Read&& read) {
    if (!options.push(field)) {
        return;
    }

    lua::Table::requireType(L, field, LUA_TTABLE);
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING) {
            throw std::invalid_argument(std::format("The option \"{}\" maps names to values, while it holds a key that is no name.", field));
        }

        const auto name = lua::Stack::read<std::string>(L, -2);
        lua::ValueCheck::inField(field, [&name, &read] { lua::ValueCheck::inField(name, [&name, &read] { read(name); }); });
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
}

std::map<std::string, MaterialGraph3DBinding::MaterialGraph3D::Input> MaterialGraph3DBinding::readInputs(lua_State* L, const lua::Options& options) {
    std::map<std::string, MaterialGraph3D::Input> inputs;
    readEntries(L, options, "inputs", [L, &inputs](const std::string& name) { inputs[name] = readInput(L, -1); });
    return inputs;
}

std::map<std::string, MaterialGraph3DBinding::MaterialGraph3D::ValueType> MaterialGraph3DBinding::readPorts(lua_State* L, const lua::Options& options, const char* field) {
    std::map<std::string, MaterialGraph3D::ValueType> ports;
    readEntries(L, options, field, [L, &ports](const std::string& name) { ports[name] = lua::Stack::read<MaterialGraph3D::ValueType>(L, -1); });
    return ports;
}

} // namespace haylen::lua::graphics3d
