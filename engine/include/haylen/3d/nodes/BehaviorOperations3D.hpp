#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::nodes3d {

class BehaviorSetup3D;

// The operations that the nodes of behavior graphs run, by their names, such as `math/add`. It starts with those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability`, and a plugin adds the ones that an extension of its own defines. It belongs to the frame thread, where graphs compile, and a graph keeps the operations that it compiled with.
class BehaviorOperations3D final {
  public:
    // Makes what a node runs from its configuration and the types of its inputs, and declares its sockets. It throws through `BehaviorSetup3D::fail` for a node that breaks the rules of the operation.
    using Factory = std::function<std::unique_ptr<BehaviorOperation3D>(BehaviorSetup3D& setup)>;

    BehaviorOperations3D();
    ~BehaviorOperations3D();

    BehaviorOperations3D(const BehaviorOperations3D&) = delete;
    BehaviorOperations3D& operator=(const BehaviorOperations3D&) = delete;

    // Adds an operation that an extension of glTF defines, which leaves with its connection or with its owner. Throws `std::invalid_argument` for an extension without a name, for an operation without its domain, such as `spawner/spawn`, and for one that the registry holds already.
    core::Connection add(std::string_view extension, std::string_view name, Factory factory, core::Lifetime owner = {});

    // Removes every operation but those of the engine, such as when the plugin that keeps the registry stops, so nothing of a script or of another plugin outlives it here.
    void removeAdded();

    // The factory of an operation, or null for one that the registry does not hold. An empty extension names the operations of `KHR_interactivity`.
    [[nodiscard]] const Factory* find(std::string_view extension, std::string_view name) const;

    // Counts the operations that joined and left, so whoever keeps compiled graphs knows when a new one would run other operations.
    [[nodiscard]] std::uint64_t getVersion() const noexcept {
        return version;
    }

    // Adds an operation of the engine, which never leaves.
    void addBuiltIn(std::string_view extension, std::string_view name, Factory factory);

  private:
    struct Entry final : core::Connection::Link {
        BehaviorOperations3D* operations = nullptr;
        std::string name;
        Factory factory;
        core::Lifetime owner;
        std::shared_ptr<Entry> previous;
        bool builtIn = false;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return operations != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    [[nodiscard]] static std::string getKey(std::string_view extension, std::string_view name);

    std::map<std::string, std::shared_ptr<Entry>, std::less<>> entries;
    std::uint64_t version = 0;
};

} // namespace haylen::nodes3d
