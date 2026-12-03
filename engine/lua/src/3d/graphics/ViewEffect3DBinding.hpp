#pragma once

#include <memory>
#include <type_traits>

#include "haylen/3d/graphics/Antialiasing3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// The parts that the Lua classes of the effects of the screen of 3D views and of the methods of antialiasing share: their options as properties, how each runs on the device of the engine with `support()`, and the effect that `addEffect` takes, whichever class it is.
class ViewEffect3DBinding final {
  public:
    // Reads an option of the effect or the method, which is a property of its Lua object.
    template <typename Effect, auto Field> static int getOption(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<Effect>(L, 1).getOptions().*Field);
        return 1;
    }

    // Writes an option of the effect or the method, whose other options keep their values, through the check of its options.
    template <typename Effect, auto Field> static int setOption(lua_State* L) {
        Effect& effect = lua::Userdata::check<Effect>(L, 1);
        typename Effect::Options options = effect.getOptions();
        using Value = std::remove_cvref_t<decltype(options.*Field)>;
        options.*Field = lua::Stack::read<Value>(L, 3);
        effect.setOptions(options);
        return 0;
    }

    // Returns how the effect or the method runs on the device of the engine with `support()`, a table with its `state`, `'supported'`, `'fallback'` or `'unsupported'`, and the `reason` of the last two.
    template <typename Effect> static int support(lua_State* L) {
        pushSupport(L, lua::Userdata::check<Effect>(L, 1).getSupport(getTier(L), getCapabilities(L)));
        return 1;
    }

    // The effect of any of the Lua classes of the effects at the index, which raises an argument error for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::ViewEffect3D> checkEffect(lua_State* L, int index);

    // The method of any of the Lua classes of the methods of antialiasing at the index, which raises an argument error for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::Antialiasing3D> checkAntialiasing(lua_State* L, int index);

    // The effect of any of the Lua classes of the effects of the lens at the index, which raises an argument error for any other value.
    [[nodiscard]] static std::shared_ptr<haylen::graphics3d::PostEffect3D> checkPostEffect(lua_State* L, int index);

  private:
    [[nodiscard]] static haylen::graphics3d::Tier3D getTier(lua_State* L);
    [[nodiscard]] static const haylen::gpu::Device::Capabilities& getCapabilities(lua_State* L);
    static void pushSupport(lua_State* L, const haylen::graphics3d::ViewEffect3D::Support& support);
};

} // namespace haylen::lua::graphics3d
