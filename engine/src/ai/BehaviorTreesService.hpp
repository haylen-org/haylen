#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/ai/BehaviorTree.hpp"
#include "haylen/ai/BehaviorTreesProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::ai {

class AiPlugin;

// The provider of `haylen.ai.BehaviorTrees`, which keeps the behavior trees of plugins by their handles and knows the nodes of plugins that tick, so a node reaches its children and the blackboard of its tree through the key of its step. A tree ends once it is released or its owner ends.
class BehaviorTreesService final : public BehaviorTreesProvider {
  public:
    // The node of a plugin that ticks, which leaves the nodes that tick when the scope ends.
    class Ticking final {
      public:
        Ticking(const Ticking&) = delete;
        Ticking& operator=(const Ticking&) = delete;
        ~Ticking();

      private:
        friend class BehaviorTreesService;

        explicit Ticking(BehaviorTreesService& owner) noexcept : service(owner) {}

        BehaviorTreesService& service;
    };

    explicit BehaviorTreesService(const AiPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Gives each node of a plugin the key that its steps carry.
    [[nodiscard]] std::uint64_t makeKey() noexcept {
        return nextNode++;
    }

    // Marks the node of the key as ticking with its children and the blackboard of its tree until the scope ends.
    [[nodiscard]] Ticking enter(std::uint64_t node, BehaviorTree::Children& children, Blackboard& blackboard);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const BehaviorTreesClient::Options& options) override;
    void release(HaylenHandle tree) override;
    [[nodiscard]] BehaviorStatus tick(HaylenHandle tree, float deltaSeconds) override;
    void reset(HaylenHandle tree) override;
    [[nodiscard]] const core::Variant& getValue(HaylenHandle tree, std::string_view key) override;
    void setValue(HaylenHandle tree, std::string_view key, const core::Variant& value) override;
    [[nodiscard]] BehaviorStatus tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) override;
    void resetChild(std::uint64_t node, std::uint32_t index) override;
    [[nodiscard]] const core::Variant& getNodeValue(std::uint64_t node, std::string_view key) override;
    void setNodeValue(std::uint64_t node, std::string_view key, const core::Variant& value) override;

  private:
    // A tree with the owner that ends it. A node may release its tree while it ticks, so the tick keeps the tree until it returns.
    struct Held {
        std::shared_ptr<BehaviorTree> tree;
        core::Lifetime owner;
    };

    // A node of a plugin that ticks, with what its tick reaches.
    struct Active {
        std::uint64_t node = 0;
        BehaviorTree::Children* children = nullptr;
        Blackboard* blackboard = nullptr;
    };

    // Descriptions nest at most this deep, so a tree that a plugin describes never runs out of the native stack while it is read or ticked.
    static constexpr int kMaxDepth = 256;

    // Reads a description of a node. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a description that names no kind, a kind that the engine and the plugins lack, or a key that its kind does not take.
    [[nodiscard]] BehaviorTree::Node readNode(const core::Variant& description, int depth) const;
    [[nodiscard]] std::vector<BehaviorTree::Node> readChildren(const core::Variant& description, int depth) const;
    // Reads a count. Throws `std::invalid_argument` for a value that is no whole number or does not fit in the count of a node.
    [[nodiscard]] static int readCount(const core::Variant& value, std::string_view kind);
    [[nodiscard]] static float readNumber(const core::Variant& value, std::string_view kind, std::string_view key);
    [[nodiscard]] static const core::Variant& readValue(const Blackboard& blackboard, std::string_view key);

    // Returns the tree of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const std::shared_ptr<BehaviorTree>& find(HaylenHandle tree);
    // Returns the node of the key while it ticks, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a node that does not tick.
    [[nodiscard]] Active& findActive(std::uint64_t node);

    const AiPlugin& plugin;
    core::Engine* engine = nullptr;
    std::map<HaylenHandle, Held> trees;
    std::vector<Active> active;
    HaylenHandle next = 1;
    std::uint64_t nextNode = 1;
};

} // namespace haylen::ai
