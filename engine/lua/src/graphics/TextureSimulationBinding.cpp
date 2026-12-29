#include "graphics/TextureSimulationBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "graphics/ShaderValueBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics {

using haylen::graphics::TextureSimulation;

// The order of the names stays the same from run to run, unlike the order of the keys of a table.
std::vector<TextureSimulation::State> TextureSimulationBinding::readStates(lua_State* L, int index) {
    std::vector<TextureSimulation::State> states;
    lua_getfield(L, index, "states");
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The \"states\" of \"graphics.newTextureSimulation\" name each state with a table of its options, such as {position = {}, velocity = {}}.");
    }

    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || !lua_istable(L, -1)) {
            throw std::invalid_argument("The \"states\" of \"graphics.newTextureSimulation\" name each state with a table of its options, such as {position = {}, velocity = {}}.");
        }

        const int entry = lua_gettop(L);
        TextureSimulation::State state{.name = lua::Stack::read<std::string>(L, -2)};
        state.sampling = lua::TypeConverter::readTextureOptions(L, entry, {kStateFields});
        const lua::Options fields = lua::Options::unchecked(L, entry);
        fields.read("program", state.program);
        fields.read("format", state.format);
        states.push_back(std::move(state));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    std::ranges::sort(states, {}, &TextureSimulation::State::name);
    return states;
}

// Makes a simulation with `newTextureSimulation(shader, options)`, whose options are its `width`, its `height`, its `states` and its `uniforms`, the values of the uniforms and textures of the shader by name.
int TextureSimulationBinding::newTextureSimulation(lua_State* L) {
    auto shader = lua::Stack::read<haylen::graphics::Shader>(L, 1);
    const lua::Options fields(L, 2, {kOptionFields});
    TextureSimulation::Options options{.shader = std::move(shader), .states = readStates(L, 2)};
    fields.read("width", options.width);
    fields.read("height", options.height);
    haylen::graphics::ShaderValues values;
    if (fields.push("uniforms")) {
        if (!lua_istable(L, -1)) {
            throw std::invalid_argument("The \"uniforms\" of \"graphics.newTextureSimulation\" name each uniform and texture of the shader with its value, such as {speed = 0.5}.");
        }

        ShaderValueBinding::readValues(L, lua_gettop(L), options.shader, values, std::span<const std::string_view>());
        lua_pop(L, 1);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    if (const std::optional<std::string> refusal = TextureSimulation::getRefusal(engine.getGraphics(), options.states)) {
        throw lua::CodedError("unsupported", *refusal);
    }

    TextureSimulation simulation(engine.getFrameComposer(), std::move(options));
    simulation.setValues(std::move(values));
    lua::Stack::push(L, std::move(simulation));
    return 1;
}

// Steps the simulation with `simulation:step([options])`, a count of steps or a table of `count` and `programs`, which name the program of each state that the steps update.
int TextureSimulationBinding::step(lua_State* L) {
    TextureSimulation& simulation = lua::Userdata::check<TextureSimulation>(L, 1);
    haylen::graphics::FrameComposer& composer = lua::Runtime::getEngine(L).getFrameComposer();
    if (lua_type(L, 2) == LUA_TNUMBER) {
        simulation.step(composer, lua::Stack::read<int>(L, 2));
        return 0;
    }

    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kStepFields});
    if (!fields) {
        simulation.step(composer);
        return 0;
    }

    int count = 1;
    fields->read("count", count);
    if (!fields->push("programs")) {
        simulation.step(composer, count);
        return 0;
    }

    luaL_checktype(L, -1, LUA_TTABLE);
    std::array<TextureSimulation::Update, TextureSimulation::kMaxStates> updates{};
    std::size_t used = 0;
    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING || used == updates.size()) {
            throw std::invalid_argument("The \"programs\" of a step name the program of each state that it updates, such as {pressure = 'jacobi'}.");
        }

        updates[used++] = {.state = lua::Stack::read<std::string_view>(L, -2), .program = lua::Stack::read<std::string_view>(L, -1)};
        lua_pop(L, 1);
    }

    if (used == 0) {
        throw std::invalid_argument("The \"programs\" of a step name at least one state. Leave them out to update every state.");
    }

    simulation.step(composer, count, std::span<const TextureSimulation::Update>(updates).first(used));
    return 0;
}

int TextureSimulationBinding::write(lua_State* L) {
    TextureSimulation& simulation = lua::Userdata::check<TextureSimulation>(L, 1);
    simulation.write(lua::Runtime::getEngine(L).getFrameComposer(), lua::Stack::read<std::string_view>(L, 2), lua::Stack::read<haylen::graphics::Texture>(L, 3));
    return 0;
}

int TextureSimulationBinding::texture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TextureSimulation>(L, 1).getTexture(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int TextureSimulationBinding::set(lua_State* L) {
    TextureSimulation& simulation = lua::Userdata::check<TextureSimulation>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    const ShaderValueBinding::Value value = ShaderValueBinding::read(L, 3, simulation.getOptions().shader, name);
    if (value.texture) {
        simulation.setTexture(name, value.image);
    } else {
        simulation.set(name, value.numbers);
    }

    return 0;
}

int TextureSimulationBinding::get(lua_State* L) {
    const TextureSimulation& simulation = lua::Userdata::check<TextureSimulation>(L, 1);
    ShaderValueBinding::push(L, simulation.getOptions().shader, simulation.getValues(), lua::Stack::read<std::string_view>(L, 2));
    return 1;
}

int TextureSimulationBinding::ready(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TextureSimulation>(L, 1).isReady(lua::Runtime::getEngine(L).getFrameComposer()));
    return 1;
}

int TextureSimulationBinding::width(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TextureSimulation>(L, 1).getOptions().width);
    return 1;
}

int TextureSimulationBinding::height(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TextureSimulation>(L, 1).getOptions().height);
    return 1;
}

int TextureSimulationBinding::shader(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<TextureSimulation>(L, 1).getOptions().shader);
    return 1;
}

int TextureSimulationBinding::states(lua_State* L) {
    const std::vector<TextureSimulation::State>& states = lua::Userdata::check<TextureSimulation>(L, 1).getOptions().states;
    lua_createtable(L, 0, static_cast<int>(states.size()));
    for (const TextureSimulation::State& state : states) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, state.program);
        lua_setfield(L, -2, "program");
        lua::Stack::push(L, state.format);
        lua_setfield(L, -2, "format");
        lua_setfield(L, -2, state.name.c_str());
    }

    return 1;
}

void TextureSimulationBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<TextureSimulation>(L)
        .function("step", &lua::Binding::native<&step>)
        .function("write", &lua::Binding::native<&write>)
        .function("texture", &lua::Binding::native<&texture>)
        .function("set", &lua::Binding::native<&set>)
        .function("get", &lua::Binding::native<&get>)
        .property("width", &lua::Binding::native<&width>)
        .property("height", &lua::Binding::native<&height>)
        .property("shader", &lua::Binding::native<&shader>)
        .property("states", &lua::Binding::native<&states>)
        .property("ready", &lua::Binding::native<&ready>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<TextureSimulation>>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics
