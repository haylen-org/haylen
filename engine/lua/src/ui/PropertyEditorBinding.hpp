#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::ui {

// Adds the property editors of scripts with `ui.addPropertyEditor`, whose functions show a value in the fields of a cell and read a change of a field back into a value, so tools such as the inspector show the values of the app with the editors of the app.
class PropertyEditorBinding final {
  public:
    // Adds an editor from `{type | property, cell, show, read[, accepts][, owner]}` and returns its connection. The editor ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    // The functions of an editor, which its owner keeps, so a function that refers to its owner never keeps it alive.
    struct Functions {
        std::shared_ptr<lua::Owners::Function> show;
        std::shared_ptr<lua::Owners::Function> read;
        std::shared_ptr<lua::Owners::Function> accepts;
        lua_State* main = nullptr;
    };

    static constexpr std::array<std::string_view, 7> kFields{"type", "property", "cell", "show", "read", "accepts", "owner"};

    // Reads the function of an option of the table at index 1, or nothing for a missing one.
    [[nodiscard]] static std::shared_ptr<lua::Owners::Function> readFunction(lua_State* L, const char* name, int owner);
    static void pushField(lua_State* L, const haylen::ui::PropertyEditors::Field& field);
    static void show(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value, haylen::core::Json& fields);
    [[nodiscard]] static haylen::core::Variant read(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Json& value);
    [[nodiscard]] static bool accepts(const Functions& functions, const haylen::ui::PropertyEditors::Field& field, const haylen::core::Variant& value);

    // Pushes the function and returns whether it still exists, which it does not once its owner ended.
    [[nodiscard]] static bool push(lua_State* L, const std::shared_ptr<lua::Owners::Function>& function);
};

} // namespace haylen::lua::ui
