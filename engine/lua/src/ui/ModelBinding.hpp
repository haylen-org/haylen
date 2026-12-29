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

// Installs `ui.newModel` with the classes `UiModel` and `UiModelFields`, the fields that the nodes of GUIs show and change through their `bind`, which Lua reads and writes in `model.fields`, apart from the methods of the model, and whose changes `on('change', listener, {owner})` hears at the end of the frame.
class ModelBinding final {
  public:
    // What `model:on` listens to.
    enum class Event : std::uint8_t {
        Change,
    };

    // The view of the fields of a model that `model.fields` gives, which holds the model.
    struct Fields {
        std::shared_ptr<haylen::ui::Model> model;
    };

    static void install(lua_State* L);

    // Makes a model from the table of fields at index 1 and pushes it.
    static int create(lua_State* L);

  private:
    static int getFields(lua_State* L);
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

template <> struct Type<ui::ModelBinding::Fields> {
    static constexpr const char* kName = "haylen.UiModelFields";
    using Storage = ui::ModelBinding::Fields;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::ui::ModelBinding::Event> : EnumTable<haylen::lua::ui::ModelBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"change", Value::Change}}};
};

} // namespace haylen::core
