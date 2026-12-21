#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The types of userdata that `snapshots.add` of `haylen.snapshots` takes as parts, each an object that keeps its states through a `core::StatePart`, such as a timer scheduler. A binding adds its type when it installs, and the part of an object keeps the object alive while the part lives.
class SnapshotSubjects final {
  public:
    // Makes the part of the userdata at the index, which the snapshots keep under the name.
    using Maker = std::unique_ptr<haylen::core::SnapshotPartProvider> (*)(lua_State* L, int index, std::string_view name);

    template <typename T> static void add(lua_State* L) {
        addMaker(L, Type<T>::kName, &make<T>);
    }

    // Adds a type whose part keeps more than the states of its object, such as a tree of nodes that also keeps the data tables of its nodes.
    template <typename T> static void add(lua_State* L, Maker maker) {
        addMaker(L, Type<T>::kName, maker);
    }

    // Returns the part of the userdata at index, or nothing when no binding added its type.
    [[nodiscard]] static std::unique_ptr<haylen::core::SnapshotPartProvider> find(lua_State* L, int index, std::string_view name);

  private:
    static constexpr const char* kRegistryKey = "haylen.snapshotSubjects";

    template <typename T> class Part final : public haylen::core::StatePart<T> {
      public:
        Part(lua_State* L, int index) : haylen::core::StatePart<T>(Userdata::check<T>(L, index)), object(L, index) {}

      private:
        Reference object;
    };

    template <typename T> static std::unique_ptr<haylen::core::SnapshotPartProvider> make(lua_State* L, int index, std::string_view) {
        return std::make_unique<Part<T>>(L, index);
    }

    static void addMaker(lua_State* L, const char* name, Maker maker);
};

} // namespace haylen::lua
