#pragma once

#include <lua.hpp>
#include <memory>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/SnapshotPartProvider.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::core::Snapshots> {
    static constexpr const char* kName = "haylen.Snapshots";
    using Storage = std::shared_ptr<haylen::core::Snapshots>;
};

} // namespace haylen::lua

namespace haylen::lua::core {

// Installs `haylen.snapshots`, the parts of the state of a simulation that a network model saves at every step, takes back to a step and compares between machines: parts that scripts write as tables of methods, objects of the engine that keep their own states, such as a timer scheduler, the plain tables of the state of the game that the app marks, the hashes of each step, the report of a desync and the mark of the steps that play again. The functions work on the snapshots of the app, and `newSnapshots` makes a `Snapshots` object with the same functions as methods.
class SnapshotsBinding final {
  public:
    static void install(lua_State* L);

  private:
    // A function of the snapshots with the place of its first argument, which follows the snapshots of a method and starts the arguments of a function of the module.
    using Function = int (*)(lua_State* L, haylen::core::Snapshots& snapshots, int first);

    // Empties the snapshots that a script made once their owner ends.
    class Ending final : public haylen::core::Connection::Link {
      public:
        explicit Ending(std::weak_ptr<haylen::core::Snapshots> value) noexcept : snapshots(std::move(value)) {}

        void disconnect() override {
            if (const std::shared_ptr<haylen::core::Snapshots> held = snapshots.lock()) {
                held->clear();
            }

            snapshots.reset();
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return !snapshots.expired();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

      private:
        std::weak_ptr<haylen::core::Snapshots> snapshots;
    };

    template <Function Run> static int ofApp(lua_State* L);
    template <Function Run> static int ofObject(lua_State* L);

    static int open(lua_State* L);
    static int add(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int addTable(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int save(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int restore(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int discard(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int hasStep(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int hash(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int hashes(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int compare(lua_State* L, haylen::core::Snapshots& snapshots, int first);
    static int newSnapshots(lua_State* L);
    static int setResimulating(lua_State* L);
    static int resimulating(lua_State* L);
    static int setSimulating(lua_State* L);
    static int simulating(lua_State* L);

    // Adds the part that the binding made from the arguments with the owner of the options, the third of them, and pushes its connection.
    static int addPart(lua_State* L, haylen::core::Snapshots& snapshots, int first, std::unique_ptr<haylen::core::SnapshotPartProvider> part);
};

} // namespace haylen::lua::core
