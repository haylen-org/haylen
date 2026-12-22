#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/ai/BehaviorNodeClient.hpp"
#include "haylen/ai/BehaviorTree.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Variant.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::ai {

class BehaviorTreesService;

// The behavior of a node of a kind that a plugin added to `haylen.ai.BehaviorNodes`, which keeps the memory of the node and ticks the kind with the key that `haylen.ai.BehaviorTrees` knows the node by while it ticks.
class PluginBehavior final : public BehaviorTree::Behavior {
  public:
    // A kind of behavior node that a plugin added, with the lifetime that ends when it leaves its registry.
    struct Kind {
        std::string name;
        BehaviorNodeClient client{};
        core::Lifetime lifetime{};
    };

    // The most memory that one node of a kind keeps, so a kind that asks for more fails where its tree is made.
    static constexpr std::uint32_t kMaxMemory = 64 * 1024;

    // Throws `std::invalid_argument` when the kind asks for more memory than `kMaxMemory`.
    PluginBehavior(Kind found, core::Variant settings, BehaviorTreesService& service);

    [[nodiscard]] BehaviorStatus tick(BehaviorTree::Children& children, Blackboard& blackboard, float deltaSeconds) override;
    void reset() override;

  private:
    Kind kind;
    core::Variant options;
    BehaviorTreesService& trees;
    std::uint64_t key = 0;
    std::vector<std::byte> memory;
    varn::dataview::DataView memoryView{};
};

} // namespace haylen::ai
