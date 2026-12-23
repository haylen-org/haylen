#include "math/ChoiceBinding.hpp"

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/ShuffleBag.hpp"
#include "haylen/math/WeightedChoice.hpp"

namespace haylen::lua {

template <> struct Type<haylen::math::ShuffleBag> {
    static constexpr const char* kName = "haylen.ShuffleBag";
    using Storage = haylen::math::ShuffleBag;
};

template <> struct Type<haylen::math::WeightedChoice> {
    static constexpr const char* kName = "haylen.WeightedChoice";
    using Storage = haylen::math::WeightedChoice;
};

} // namespace haylen::lua

namespace haylen::lua::math {

// Each object keeps its items and its own generator in its user value, and a generator passed to a draw takes the place of its own.
haylen::math::Random& ChoiceBinding::generatorOf(lua_State* L, int index, haylen::math::Random& own) {
    return lua_isnoneornil(L, index) ? own : lua::Userdata::check<haylen::math::Random>(L, index);
}

void ChoiceBinding::pushItem(lua_State* L, std::size_t item) {
    lua::Userdata::pushField(L, 1, "items");
    lua_rawgeti(L, -1, static_cast<lua_Integer>(item + 1));
    lua_remove(L, -2);
}

// Creates a bag with `newShuffleBag(items, {counts = {...}, seed = n})`, where item `i` goes into the bag `counts[i]` times.
int ChoiceBinding::newShuffleBag(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto size = static_cast<std::size_t>(lua_rawlen(L, 1));
    std::vector<std::uint32_t> counts(size, 1);
    std::optional<lua_Integer> seed;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kBagFields});
        fields.read("counts", counts);
        fields.read("seed", seed);
    }

    if (counts.size() != size) {
        return luaL_argerror(L, 2, "expected one count per item");
    }

    lua::Userdata::emplace<haylen::math::ShuffleBag>(L, counts);
    const int bag = lua_gettop(L);
    lua::Userdata::setField(L, bag, "items", 1);

    if (seed) {
        lua::Userdata::emplace<haylen::math::Random>(L, static_cast<std::uint64_t>(*seed));
    } else {
        lua::Userdata::emplace<haylen::math::Random>(L);
    }

    lua::Userdata::setField(L, bag, "random", -1);
    lua_settop(L, bag);
    return 1;
}

int ChoiceBinding::bagNext(lua_State* L) {
    haylen::math::ShuffleBag& bag = lua::Userdata::check<haylen::math::ShuffleBag>(L, 1);
    lua::Userdata::pushField(L, 1, "random");
    haylen::math::Random& own = lua::Userdata::check<haylen::math::Random>(L, -1);
    pushItem(L, bag.next(generatorOf(L, 2, own)));
    return 1;
}

int ChoiceBinding::bagRefill(lua_State* L) {
    lua::Userdata::check<haylen::math::ShuffleBag>(L, 1).refill();
    return 0;
}

int ChoiceBinding::bagRemaining(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ShuffleBag>(L, 1).getRemaining());
    return 1;
}

int ChoiceBinding::bagSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ShuffleBag>(L, 1).size());
    return 1;
}

// Creates a choice with `newWeightedChoice(items, weights, seed)`, where the seed is optional.
int ChoiceBinding::newWeightedChoice(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto weights = lua::Stack::read<std::vector<float>>(L, 2);
    if (weights.size() != lua_rawlen(L, 1)) {
        return luaL_argerror(L, 2, "expected one weight per item");
    }

    const std::optional<lua_Integer> seed = lua_isnoneornil(L, 3) ? std::nullopt : std::optional(luaL_checkinteger(L, 3));

    lua::Userdata::emplace<haylen::math::WeightedChoice>(L, weights);
    const int choice = lua_gettop(L);
    lua::Userdata::setField(L, choice, "items", 1);

    if (seed) {
        lua::Userdata::emplace<haylen::math::Random>(L, static_cast<std::uint64_t>(*seed));
    } else {
        lua::Userdata::emplace<haylen::math::Random>(L);
    }

    lua::Userdata::setField(L, choice, "random", -1);
    lua_settop(L, choice);
    return 1;
}

int ChoiceBinding::choicePick(lua_State* L) {
    const haylen::math::WeightedChoice& choice = lua::Userdata::check<haylen::math::WeightedChoice>(L, 1);
    lua::Userdata::pushField(L, 1, "random");
    haylen::math::Random& own = lua::Userdata::check<haylen::math::Random>(L, -1);
    pushItem(L, choice.pick(generatorOf(L, 2, own)));
    return 1;
}

int ChoiceBinding::choiceProbability(lua_State* L) {
    const auto item = lua::Stack::read<std::size_t>(L, 2);
    luaL_argcheck(L, item >= 1, 2, "expected an item number from 1");
    lua::Stack::push(L, lua::Userdata::check<haylen::math::WeightedChoice>(L, 1).getProbability(item - 1));
    return 1;
}

int ChoiceBinding::choiceSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::WeightedChoice>(L, 1).size());
    return 1;
}

void ChoiceBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::math::ShuffleBag>(L).function("next", &lua::Binding::native<&bagNext>).function("refill", &lua::Binding::native<&bagRefill>).property("remaining", &lua::Binding::native<&bagRemaining>).property("size", &lua::Binding::native<&bagSize>).install();
    lua::ClassBuilder<haylen::math::WeightedChoice>(L).function("pick", &lua::Binding::native<&choicePick>).function("probability", &lua::Binding::native<&choiceProbability>).property("size", &lua::Binding::native<&choiceSize>).install();
}

void ChoiceBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newShuffleBag>);
    lua_setfield(L, -2, "newShuffleBag");
    lua_pushcfunction(L, &lua::Binding::native<&newWeightedChoice>);
    lua_setfield(L, -2, "newWeightedChoice");
}

} // namespace haylen::lua::math
