#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/ui/Model.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::ui {

// Installs `ui.model` and the `UiModel` class, the fields that the nodes of GUIs show and change through their `bind`, which Lua reads and writes as the fields of the object and whose changes `on('change', listener, {owner})` hears at the end of the frame.
class ModelBinding final {
  public:
    // What `model:on` listens to.
    enum class Event : std::uint8_t {
        Change,
    };

    static void install(lua_State* L);

    // Makes a model from the table of fields at index 1 and pushes it.
    static int create(lua_State* L);

  private:
    // The name of the method that listens, which no field takes, since the method would hide it.
    static constexpr std::string_view kListen = "on";

    static void checkField(std::string_view field);
    static int get(lua_State* L);
    static int set(lua_State* L);
    static int on(lua_State* L);
    static void callListener(lua_State* L, const lua::Owners::Function& listener, const std::string& field, const haylen::core::Json& value);
};

} // namespace haylen::lua::ui

namespace haylen::lua {

template <> struct Type<haylen::ui::Model> {
    static constexpr const char* kName = "haylen.UiModel";
    using Storage = std::shared_ptr<haylen::ui::Model>;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::ui::ModelBinding::Event> : EnumTable<haylen::lua::ui::ModelBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"change", Value::Change}}};
};

} // namespace haylen::core
