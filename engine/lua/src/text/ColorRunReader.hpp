#pragma once

#include <array>
#include <string_view>
#include <vector>

#include "haylen/text/ColorRun.hpp"

struct lua_State;

namespace haylen::lua::text {

// Reads the colors of the ranges of a text from the option `colors` of its style, a list of tables such as `{from = 0, to = 5, color = '#FFC8861E'}`, which the text of 2D and of 3D takes.
class ColorRunReader final {
  public:
    static constexpr std::array<std::string_view, 1> kFields{"colors"};

    // Writes the ranges of the style table at the index into the list, which stays as it is without them.
    static void read(lua_State* L, int index, std::vector<haylen::text::ColorRun>& colors);

  private:
    static constexpr std::array<std::string_view, 3> kRunFields{"from", "to", "color"};
};

} // namespace haylen::lua::text
