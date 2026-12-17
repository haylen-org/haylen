#include "core/kernel/LifetimesService.hpp"

#include <limits>
#include <memory>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// An owner holds the place of its slot plus one in its low half, so 0 names no owner, and the generation of the slot in its high half, so an owner that ended never names the owner that takes its slot next.
HaylenOwner LifetimesService::encode(std::size_t index, std::uint32_t generation) noexcept {
    return (static_cast<HaylenOwner>(generation) << 32U) | static_cast<HaylenOwner>(index + 1);
}

// Answers the place of the slot of an owner that lives, or nothing for an owner that ended or that the service never made.
std::optional<std::size_t> LifetimesService::locate(HaylenOwner owner) const noexcept {
    const HaylenOwner place = owner & std::numeric_limits<std::uint32_t>::max();
    if (place == 0 || place > slots.size()) {
        return std::nullopt;
    }

    const auto index = static_cast<std::size_t>(place - 1);
    const Slot& slot = slots[index];
    const bool current = slot.source != nullptr && static_cast<std::uint32_t>(owner >> 32U) == slot.generation;
    return current ? std::optional(index) : std::nullopt;
}

ContractError LifetimesService::stale() {
    return ContractError(HAYLEN_RESULT_STALE, "The owner ended, or the service \"haylen.core.Lifetimes\" never made it, so nothing registers under it. Make an owner with \"Lifetimes.create\".");
}

HaylenOwner LifetimesService::create(const LifetimesClient::Options& options) {
    const std::scoped_lock lock(mutex);
    const std::optional<std::size_t> parent = locate(options.parent);
    if (options.parent != 0 && !parent) {
        throw stale();
    }

    std::size_t index = slots.size();
    if (!vacant.empty()) {
        index = vacant.back();
        vacant.pop_back();
    } else {
        slots.emplace_back();
    }

    Slot& slot = slots[index];
    slot.source = std::make_unique<LifetimeSource>();
    const HaylenOwner owner = encode(index, slot.generation);
    if (parent) {
        slots[*parent].children.push_back(owner);
    }

    return owner;
}

// The actions run once the lock is released, so an action that registers or ends another owner reaches the service again, and the owners made under the owner end after it.
void LifetimesService::end(HaylenOwner target) noexcept {
    std::vector<std::function<void()>> actions;
    std::vector<HaylenOwner> children;
    {
        const std::scoped_lock lock(mutex);
        const std::optional<std::size_t> index = locate(target);
        if (!index) {
            return;
        }

        Slot& slot = slots[*index];
        slot.source->end();
        slot.source.reset();
        ++slot.generation;
        actions = std::exchange(slot.actions, {});
        children = std::exchange(slot.children, {});
        vacant.push_back(*index);
    }

    for (const std::function<void()>& action : actions) {
        action();
    }

    for (const HaylenOwner child : children) {
        end(child);
    }
}

bool LifetimesService::isEnded(HaylenOwner target) noexcept {
    const std::scoped_lock lock(mutex);
    return target != 0 && !locate(target);
}

Lifetime LifetimesService::toLifetime(HaylenOwner owner) const {
    if (owner == 0) {
        return {};
    }

    const std::scoped_lock lock(mutex);
    const std::optional<std::size_t> index = locate(owner);
    if (!index) {
        throw stale();
    }

    return slots[*index].source->getLifetime();
}

void LifetimesService::onEnd(HaylenOwner owner, std::function<void()> action) {
    if (owner == 0) {
        return;
    }

    const std::scoped_lock lock(mutex);
    const std::optional<std::size_t> index = locate(owner);
    if (!index) {
        throw stale();
    }

    slots[*index].actions.push_back(std::move(action));
}

// The callback is released right after it runs, or with the service when the process ends before its owner.
void LifetimesService::onEnd(HaylenOwner target, HaylenCallback callback) {
    auto held = std::make_shared<ContractCallback>(callback);
    if (!held->isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The function \"Lifetimes.onEnd\" needs a callback.");
    }

    if (target == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The owner 0 never ends, so nothing waits for its end. Name an owner that \"Lifetimes.create\" made.");
    }

    // clang-format off
    onEnd(target, [this, held, target] {
        const HaylenCoreLifetimesEnded form = LifetimesClient::Ended::toC({.target = target, .next = nullptr});
        try {
            held->invoke(form.header);
        } catch (...) {
            report(std::current_exception());
        }

        held->release();
    });
    // clang-format on
}

void LifetimesService::releaseOnEnd(HaylenOwner owner, const std::shared_ptr<ContractCallback>& callback) {
    // clang-format off
    onEnd(owner, [weak = std::weak_ptr(callback)] {
        if (const std::shared_ptr<ContractCallback> ended = weak.lock()) {
            ended->release();
        }
    });
    // clang-format on
}

} // namespace haylen::core
