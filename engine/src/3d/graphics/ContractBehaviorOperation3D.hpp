#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorOperation3D.hpp"
#include "haylen/3d/nodes/BehaviorSetup3D.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::graphics3d {

// What a node of a behavior graph runs for an operation that a plugin adds to `haylen.graphics3d.BehaviorOperations3D`, which does nothing once the operation left.
class ContractBehaviorOperation3D final : public nodes3d::BehaviorOperation3D {
  public:
    // Asks the plugin for the sockets of the node and declares them, or answers null for a configuration that the operation does not know, whose node does nothing.
    [[nodiscard]] static std::unique_ptr<nodes3d::BehaviorOperation3D> make(BehaviorOperation3DClient client, const core::Lifetime& added, nodes3d::BehaviorSetup3D& setup);

    ContractBehaviorOperation3D(BehaviorOperation3DClient client, core::Lifetime added, const BehaviorOperation3DClient::Node& given);
    ~ContractBehaviorOperation3D() override;

    void evaluate(nodes3d::BehaviorCall3D& call) const override;
    void activate(nodes3d::BehaviorCall3D& call, std::size_t entry, std::uint32_t step) const override;

  private:
    // A socket that the plugin declares, with a copy of its text.
    struct Declared {
        BehaviorOperation3DClient::SocketKind kind{};
        std::string id{};
        BehaviorCall3DClient::ValueType type{};
    };

    static void collect(void* user, const void* item);
    static void declare(nodes3d::BehaviorSetup3D& setup, const Declared& socket);

    BehaviorOperation3DClient operation;
    core::Lifetime lifetime;
    BehaviorOperation3DClient::Node node;
};

} // namespace haylen::graphics3d
