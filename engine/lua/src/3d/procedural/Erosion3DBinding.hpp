#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/core/FloatBuffer.hpp"

namespace haylen::lua::procedural3d {

// Installs the functions of `haylen.procedural3d` that wear grids of heights.
class Erosion3DBinding final {
  public:
    // Sets the functions on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kFields{"heights", "width", "depth", "spacing", "rain", "slides"};
    static constexpr std::array<std::string_view, 9> kRainFields{"seed", "drops", "steps", "inertia", "capacity", "erosion", "deposition", "gravity", "radius"};
    static constexpr std::array<std::string_view, 3> kSlidesFields{"passes", "restAngle", "rate"};

    // Heights with what wears them, which a job keeps for itself.
    struct Ground {
        std::vector<float> heights{};
        haylen::procedural3d::Erosion3D::Grid grid{};
        haylen::procedural3d::Erosion3D::Options options{};
    };

    // The worn heights and the marks as the buffers that Lua takes.
    struct Result {
        std::shared_ptr<haylen::core::FloatBuffer> heights{};
        std::shared_ptr<haylen::core::FloatBuffer> worn{};
        std::shared_ptr<haylen::core::FloatBuffer> settled{};
    };

    [[nodiscard]] static Ground readGround(lua_State* L, std::span<const std::string_view> extra);
    [[nodiscard]] static std::shared_ptr<haylen::core::FloatBuffer> toBuffer(std::span<const float> values);
    [[nodiscard]] static Result wear(Ground ground);
    static void pushResult(lua_State* L, const Result& result);

    static int erode(lua_State* L);
    static int erodeAsync(lua_State* L);
};

} // namespace haylen::lua::procedural3d
