#pragma once

#include <functional>
#include <map>
#include <string>

struct lua_State;

namespace haylen::lua::animation {

// The mask of a layer of an animator of either dimension, a table of the weights of bones by their names, which the animator checks against its skeleton.
class BoneWeights final {
  public:
    // Reads the table at the index. Throws `std::invalid_argument` for a value that is not a table, a key that is not a name and a weight that is not a number.
    [[nodiscard]] static std::map<std::string, float, std::less<>> read(lua_State* L, int index);

  private:
    static constexpr const char* kError = "The mask of a layer is a table of the weights of bones by their names, such as {Spine = 1, Neck = 0.5}.";
};

} // namespace haylen::lua::animation
