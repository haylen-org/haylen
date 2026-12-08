#pragma once

#include <lua.hpp>

#include <concepts>
#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/ui/GuiAnchor.hpp"

namespace haylen::lua {

// Lets the userdata of a bound type that derives from `ui::GuiAnchor` anchor the GUIs of `haylen.ui`, whose `gui:anchorTo` takes a value of any recorded type, such as the anchors of `haylen.graphics3d`, so a plugin anchors GUIs to anything of its own without the UI knowing of it.
class GuiAnchorConverter final {
  public:
    // Records the type in its metatable at the index, the one that `ClassBuilder` built for it.
    template <SharedBound T>
        requires std::derived_from<T, haylen::ui::GuiAnchor>
    static void record(lua_State* L, int metatable) {
        lua_pushlightuserdata(L, &source<T>);
        lua_setfield(L, metatable, kField);
    }

    // Returns the anchor of the userdata at the index, and raises a Lua error that names the argument for a value of a type that was not recorded or an anchor that was released.
    [[nodiscard]] static std::shared_ptr<haylen::ui::GuiAnchor> check(lua_State* L, int index);

  private:
    // How the userdata of a recorded type hands over its anchor.
    struct Source {
        std::shared_ptr<haylen::ui::GuiAnchor> (*share)(void* storage) = nullptr;
    };

    template <typename T> [[nodiscard]] static std::shared_ptr<haylen::ui::GuiAnchor> share(void* storage) {
        return *static_cast<std::shared_ptr<T>*>(storage);
    }

    template <typename T> static inline Source source{&share<T>};

    static constexpr const char* kField = "__guiAnchor";
};

} // namespace haylen::lua
