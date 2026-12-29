#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/graphics/TextureSimulation.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::TextureSimulation> {
    static constexpr const char* kName = "haylen.TextureSimulation";
    using Storage = haylen::graphics::TextureSimulation;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Binds the simulations by textures of `haylen.graphics`: `newTextureSimulation` and the `TextureSimulation` class, whose uniforms and textures read and write as fields by name.
class TextureSimulationBinding final {
  public:
    static void install(lua_State* L);
    static int newTextureSimulation(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kOptionFields{"width", "height", "states", "uniforms"};
    static constexpr std::array<std::string_view, 2> kStateFields{"program", "format"};
    static constexpr std::array<std::string_view, 2> kStepFields{"count", "programs"};

    // Reads the states from the field `states` of the options at the index, a table of the options of each state by its name, in the order of their names.
    [[nodiscard]] static std::vector<haylen::graphics::TextureSimulation::State> readStates(lua_State* L, int index);

    static int step(lua_State* L);
    static int write(lua_State* L);
    static int texture(lua_State* L);
    static int set(lua_State* L);
    static int get(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int shader(lua_State* L);
    static int states(lua_State* L);
    static int ready(lua_State* L);
};

} // namespace haylen::lua::graphics
