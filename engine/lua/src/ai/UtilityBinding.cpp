#include "ai/UtilityBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/ai/AiPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::lua {

template <> struct Type<lua::ai::UtilityBinding::Scripted> {
    static constexpr const char* kName = "haylen.UtilitySelector";
    using Storage = lua::ai::UtilityBinding::Scripted;
};

} // namespace haylen::lua

namespace haylen::lua::ai {

// Lends the calling thread to the inputs for the length of one call, restoring the outer one when an input scores the same selector again.
class UtilityBinding::CallerScope final {
  public:
    CallerScope(Scripted& selector, lua_State* L) : owner(selector), outer(std::exchange(selector.caller, L)) {}
    ~CallerScope() {
        owner.caller = outer;
    }

    CallerScope(const CallerScope&) = delete;
    CallerScope& operator=(const CallerScope&) = delete;

  private:
    Scripted& owner;
    lua_State* outer;
};

haylen::ai::ResponseCurve UtilityBinding::readCurve(lua_State* L, int index) {
    haylen::ai::ResponseCurve curve;
    if (lua_isnoneornil(L, index)) {
        return curve;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kCurveFields});
    std::string shape = "linear";
    fields.read("shape", shape);
    readShape(L, shape, curve);
    fields.read("slope", curve.slope);
    fields.read("exponent", curve.exponent);
    fields.read("shift", curve.shift);
    fields.read("offset", curve.offset);
    return curve;
}

// A shape with a dot is a shape of response curves that a plugin added, and the other names are the shapes of the engine.
void UtilityBinding::readShape(lua_State* L, const std::string& name, haylen::ai::ResponseCurve& curve) {
    if (name.find('.') != std::string::npos) {
        const auto& plugin = lua::Runtime::getEngine(L).getService<haylen::ai::AiPlugin>();
        if (!plugin.hasCurveShape(name)) {
            throw std::runtime_error(std::format("No shape of response curves is named \"{}\". Add the plugin that adds it to the app.", name));
        }

        curve.shape = haylen::ai::ResponseCurve::Shape::Added;
        curve.addedShape = plugin.findCurveShape(name);
        return;
    }

    const auto shape = haylen::core::EnumNames<haylen::ai::ResponseCurve::Shape>::fromName(name);
    if (!shape || *shape == haylen::ai::ResponseCurve::Shape::Added) {
        throw std::runtime_error(std::format("Unknown curve shape \"{}\". A shape is \"linear\", \"polynomial\", \"logistic\", \"logit\", \"normal\" or the name of a shape that a plugin added, such as \"ballistics.arc\".", name));
    }

    curve.shape = *shape;
}

float UtilityBinding::callInput(Scripted& self, lua_Integer input) {
    lua_State* L = self.caller;
    lua::Userdata::pushField(L, 1, "inputs");
    lua_rawgeti(L, -1, input);
    lua_remove(L, -2);
    lua_pushvalue(L, 2);
    lua_call(L, 1, 1);
    int isNumber = 0;
    const auto value = lua::Converter<float>::fromNumber(lua_tonumberx(L, -1, &isNumber));
    if (isNumber == 0) {
        throw std::runtime_error(std::format("A utility input must return a number, not {}.", luaL_typename(L, -1)));
    }

    lua_pop(L, 1);
    return value;
}

std::size_t UtilityBinding::readOption(lua_State* L, int index, const haylen::ai::UtilitySelector& selector) {
    const std::vector<haylen::ai::UtilitySelector::Option>& available = selector.getOptions();
    if (lua_type(L, index) == LUA_TSTRING) {
        const std::string_view name = lua::Stack::read<std::string_view>(L, index);
        for (std::size_t option = 0; option < available.size(); ++option) {
            if (available[option].name == name) {
                return option;
            }
        }

        luaL_argerror(L, index, "unknown option");
    }

    const auto option = lua::Stack::read<std::size_t>(L, index);
    luaL_argcheck(L, option >= 1 && option <= available.size(), index, "no option with this number");
    return option - 1;
}

// Builds a selector with `newUtilitySelector({{name, weight, considerations = {{name, input = function(context) end, minimum, maximum, curve}}}})`.
int UtilityBinding::newSelector(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    Scripted& self = lua::Userdata::emplace<Scripted>(L);
    const int owner = lua_gettop(L);
    lua_newtable(L);
    const int inputs = lua_gettop(L);
    lua::Userdata::setField(L, owner, "inputs", inputs);
    Scripted* scripted = &self;

    const lua_Integer optionCount = luaL_len(L, 1);
    for (lua_Integer entry = 1; entry <= optionCount; ++entry) {
        lua_rawgeti(L, 1, entry);
        const int table = lua_gettop(L);
        if (!lua_istable(L, table)) {
            throw std::runtime_error(std::format("An option of a utility selector must be a table, not {}.", luaL_typename(L, table)));
        }

        const lua::Options tableFields(L, table, {kOptionFields});
        haylen::ai::UtilitySelector::Option option;
        tableFields.read("name", option.name);
        tableFields.read("weight", option.weight);

        if (lua_getfield(L, table, "considerations") != LUA_TTABLE) {
            throw std::runtime_error(std::format("The \"considerations\" of an option of a utility selector must be a table, not {}.", luaL_typename(L, -1)));
        }

        const int considerations = lua_gettop(L);
        const lua_Integer considerationCount = luaL_len(L, considerations);
        for (lua_Integer factor = 1; factor <= considerationCount; ++factor) {
            lua_rawgeti(L, considerations, factor);
            const int description = lua_gettop(L);
            if (!lua_istable(L, description)) {
                throw std::runtime_error(std::format("A consideration of a utility selector must be a table, not {}.", luaL_typename(L, description)));
            }

            const lua::Options descriptionFields(L, description, {kConsiderationFields});
            haylen::ai::UtilitySelector::Consideration& consideration = option.considerations.emplace_back();
            descriptionFields.read("name", consideration.name);
            descriptionFields.read("minimum", consideration.minimum);
            descriptionFields.read("maximum", consideration.maximum);
            lua_getfield(L, description, "curve");
            consideration.curve = readCurve(L, -1);
            lua_pop(L, 1);

            if (lua_getfield(L, description, "input") != LUA_TFUNCTION) {
                throw std::runtime_error(std::format("The \"input\" of a consideration of a utility selector must be a function, not {}.", luaL_typename(L, -1)));
            }

            const lua_Integer input = luaL_len(L, inputs) + 1;
            lua_rawseti(L, inputs, input);
            consideration.input = [scripted, input] { return callInput(*scripted, input); };
            lua_pop(L, 1);
        }

        lua_settop(L, inputs);
        self.selector.add(std::move(option));
    }

    lua_settop(L, owner);
    return 1;
}

std::optional<haylen::ai::UtilitySelector::RandomChoice> UtilityBinding::readChoice(lua_State* L, int index) {
    const std::optional<lua::Options> options = lua::Options::find(L, index, {kChoiceFields});
    if (!options) {
        return std::nullopt;
    }

    if (!options->push("random")) {
        throw std::invalid_argument("A choice at random needs the option \"random\", a generator of \"m.random\". Leave the options out to choose the best option.");
    }

    haylen::ai::UtilitySelector::RandomChoice choice{.random = lua::Userdata::check<haylen::math::Random>(L, -1)};
    options->read("tolerance", choice.tolerance);
    return choice;
}

// Chooses with `choose(context)`, or at random among the options scoring at least `tolerance` times the best with `choose(context, {random, tolerance})`, and returns the name and score of the choice or `nil`.
int UtilityBinding::choose(lua_State* L) {
    Scripted& self = lua::Userdata::check<Scripted>(L, 1);
    lua_settop(L, 3);
    const std::optional<haylen::ai::UtilitySelector::RandomChoice> random = readChoice(L, 3);
    const CallerScope caller(self, L);

    const std::optional<haylen::ai::UtilitySelector::Choice> choice = random ? self.selector.choose(*random) : self.selector.choose();
    if (!choice) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, self.selector.getOptions()[choice->index].name);
    lua::Stack::push(L, choice->score);
    return 2;
}

// Scores one option with `score(option, context)`, where the option is its name or number.
int UtilityBinding::score(lua_State* L) {
    Scripted& self = lua::Userdata::check<Scripted>(L, 1);
    const std::size_t option = readOption(L, 2, self.selector);
    lua_settop(L, 3);
    lua_remove(L, 2);
    const CallerScope caller(self, L);
    lua::Stack::push(L, self.selector.score(option));
    return 1;
}

int UtilityBinding::options(lua_State* L) {
    const Scripted& self = lua::Userdata::check<Scripted>(L, 1);
    lua_createtable(L, static_cast<int>(self.selector.size()), 0);
    for (std::size_t option = 0; option < self.selector.size(); ++option) {
        lua::Stack::push(L, self.selector.getOptions()[option].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(option + 1));
    }

    return 1;
}

void UtilityBinding::install(lua_State* L) {
    lua::ClassBuilder<Scripted>(L).function("choose", &lua::Binding::native<&choose>).function("score", &lua::Binding::native<&score>).property("options", &lua::Binding::native<&options>).install();
}

void UtilityBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newSelector>);
    lua_setfield(L, -2, "newUtilitySelector");
}

} // namespace haylen::lua::ai
