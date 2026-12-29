#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

namespace haylen::math {
class Random;
}

namespace haylen::lua::math {
// Installs the `ShuffleBag` and `WeightedChoice` classes of `haylen.math`, which deal the Lua values they were made with.
class ChoiceBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newShuffleBag` and `newWeightedChoice` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    // Returns the generator of a seed, or one whose numbers differ in every run without a seed.
    [[nodiscard]] static haylen::math::Random makeRandom(std::optional<lua_Integer> seed);

  private:
    static constexpr std::array<std::string_view, 2> kBagFields{"counts", "seed"};
    static constexpr std::array<std::string_view, 1> kChoiceFields{"seed"};

    // Returns the generator passed at `index`, or the one the object owns.
    [[nodiscard]] static haylen::math::Random& generatorOf(lua_State* L, int index, haylen::math::Random& own);
    static void pushItem(lua_State* L, std::size_t item);

    static int newShuffleBag(lua_State* L);
    static int bagNext(lua_State* L);
    static int bagRefill(lua_State* L);
    static int bagRemaining(lua_State* L);
    static int bagSize(lua_State* L);

    static int newWeightedChoice(lua_State* L);
    static int choicePick(lua_State* L);
    static int choiceProbability(lua_State* L);
    static int choiceSize(lua_State* L);
};

} // namespace haylen::lua::math
