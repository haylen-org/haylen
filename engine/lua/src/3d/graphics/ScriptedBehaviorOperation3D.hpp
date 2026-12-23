#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/core/Json.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

// What a node of a behavior graph runs for an operation that a script adds with `graphics3d.addBehaviorOperation`. The registry of the operations keeps the script, so a node of a graph that still runs does nothing once the operation left.
class ScriptedBehaviorOperation3D final : public haylen::nodes3d::BehaviorOperation3D {
  public:
    // A value that a node takes or gives, by its id in the file.
    struct Socket {
        std::string id{};
        haylen::nodes3d::BehaviorValue3D::Type type = haylen::nodes3d::BehaviorValue3D::Type::Float;
    };

    // The sockets of a node, in the order that its values and flows take.
    struct Sockets {
        std::vector<Socket> inputs{};
        std::vector<Socket> outputs{};
        std::vector<std::string> entries{};
        std::vector<std::string> flows{};
    };

    enum class Trigger : std::uint8_t {
        None,
        Start,
        Tick,
    };

    // The operation that a script describes, whose function runs its nodes, and the function that gives the sockets of a node by its configuration, or none for an operation whose nodes all have the same ones.
    struct Script {
        std::string name{};
        lua_State* main = nullptr;
        std::shared_ptr<lua::Owners::Function> run{};
        std::shared_ptr<lua::Owners::Function> describe{};
        Sockets sockets{};
        std::size_t stateCount = 0;
        Trigger trigger = Trigger::None;
    };

    // Reads the operation of the table at the index, whose functions the owner at an index keeps, or none for 0. Throws `std::invalid_argument` with the key that it cannot use.
    [[nodiscard]] static Script read(lua_State* L, int index, int owner, std::string_view name);

    // Declares the sockets of a node, or answers null for a configuration that the function of the script gives none for, whose node does nothing.
    [[nodiscard]] static std::unique_ptr<haylen::nodes3d::BehaviorOperation3D> make(const std::shared_ptr<const Script>& script, haylen::nodes3d::BehaviorSetup3D& setup);

    ScriptedBehaviorOperation3D(const std::shared_ptr<const Script>& source, Sockets declared, haylen::core::Json settings);

    void evaluate(haylen::nodes3d::BehaviorCall3D& call) const override;
    void activate(haylen::nodes3d::BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const override;

    [[nodiscard]] const Sockets& getSockets() const noexcept {
        return sockets;
    }

    // The configuration of the node, an object with the list of the values of each of its keys.
    [[nodiscard]] const haylen::core::Json& getConfiguration() const noexcept {
        return configuration;
    }

    // How many numbers the graph keeps for the node.
    [[nodiscard]] std::size_t getStateCount() const noexcept {
        return stateCount;
    }

    // Whether the node runs for a flow or a trigger, since a node without both only gives values.
    [[nodiscard]] bool isActive() const noexcept {
        return active;
    }

  private:
    static constexpr std::array<std::string_view, 4> kSocketFields{"inputs", "outputs", "entries", "flows"};
    static constexpr std::array<std::string_view, 4> kScriptFields{"sockets", "state", "trigger", "run"};
    static constexpr std::array<std::string_view, 2> kValueFields{"id", "type"};

    [[nodiscard]] static Sockets readSockets(lua_State* L, int index, std::string_view name);
    [[nodiscard]] static std::vector<Socket> readValues(lua_State* L, int index, const char* field, std::string_view name);

    // Calls the function of the script that gives the sockets with the configuration and the types of the inputs of the node. Returns whether it gave them.
    [[nodiscard]] static bool askSockets(const Script& script, const haylen::core::Json& configuration, const haylen::nodes3d::BehaviorSetup3D& setup, Sockets& sockets);

    void run(haylen::nodes3d::BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const;

    std::weak_ptr<const Script> script;
    Sockets sockets;
    haylen::core::Json configuration;
    std::size_t stateCount = 0;
    bool active = false;
};

} // namespace haylen::lua::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::lua::graphics3d::ScriptedBehaviorOperation3D::Trigger> : EnumTable<haylen::lua::graphics3d::ScriptedBehaviorOperation3D::Trigger> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"start", Value::Start}, {"tick", Value::Tick}}};
};

} // namespace haylen::core
