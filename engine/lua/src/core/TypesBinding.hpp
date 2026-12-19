#pragma once

#include <string_view>

#include "haylen/core/TypeDescriptor.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.types`, which lists the types of the type registry and describes each one with its base, its properties and its methods, so tools such as editors and inspectors work on any type of the app.
class TypesBinding final {
  public:
    static void install(lua_State* L);

  private:
    [[nodiscard]] static std::string_view describeKind(const haylen::core::TypeDescriptor::Property& property) noexcept;
    static void pushProperty(lua_State* L, const haylen::core::TypeDescriptor::Property& property);
    static void pushMethod(lua_State* L, const haylen::core::TypeDescriptor::Method& method);

    static int list(lua_State* L);
    static int describe(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
