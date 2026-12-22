#include "ai/PluginBehavior.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

#include "ai/BehaviorTreesService.hpp"

namespace haylen::ai {

PluginBehavior::PluginBehavior(Kind found, core::Variant settings, BehaviorTreesService& service) : kind(std::move(found)), options(std::move(settings)), trees(service), key(service.makeKey()) {
    const std::uint32_t size = kind.client.getMemorySize();
    if (size > kMaxMemory) {
        throw std::invalid_argument(std::format("The kind of behavior node \"{}\" asks for {} bytes of memory for each node, while a node keeps at most {} bytes.", kind.name, size, kMaxMemory));
    }

    memory.assign(size, std::byte{0});
    memoryView = varn::dataview::DataView::wrap(memory.data(), memory.size(), {});
}

BehaviorStatus PluginBehavior::tick(BehaviorTree::Children& children, Blackboard& blackboard, float deltaSeconds) {
    if (kind.lifetime.isEnded()) {
        throw std::logic_error(std::format("The kind of behavior node \"{}\" left its registry while a behavior tree still held a node of it. Remove a kind of behavior node once the trees that hold its nodes ended.", kind.name));
    }

    const BehaviorTreesService::Ticking ticking = trees.enter(key, children, blackboard);
    const BehaviorNodeClient::Step step{.node = key, .options = options, .memory = memoryView.handle(), .childCount = static_cast<std::uint32_t>(children.size()), .deltaSeconds = deltaSeconds, .next = nullptr};
    return kind.client.tick(step);
}

void PluginBehavior::reset() {
    std::ranges::fill(memory, std::byte{0});
}

} // namespace haylen::ai
