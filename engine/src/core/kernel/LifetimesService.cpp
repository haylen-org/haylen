#include "core/kernel/LifetimesService.hpp"

#include <limits>
#include <memory>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::core {

debug::ObjectCounter& LifetimesService::counter = *new debug::ObjectCounter("Owner", debug::ObjectCounter::Kind::Native);

// An owner or an action holds the place of its slot plus one in its low half, so 0 names nothing, and the generation of the slot in its high half, so one that left never names the one that takes its slot next.
std::uint64_t LifetimesService::encode(std::size_t index, std::uint32_t generation) noexcept {
    return (static_cast<std::uint64_t>(generation) << 32U) | static_cast<std::uint64_t>(index + 1);
}

std::optional<std::size_t> LifetimesService::decode(std::uint64_t value, std::size_t count) noexcept {
    const std::uint64_t place = value & std::numeric_limits<std::uint32_t>::max();
    if (place == 0 || place > count) {
        return std::nullopt;
    }

    return static_cast<std::size_t>(place - 1);
}

// Answers the place of the slot of an owner that lives, or nothing for an owner that ended or that the service never made.
std::optional<std::size_t> LifetimesService::locate(HaylenOwner owner) const noexcept {
    const std::optional<std::size_t> index = decode(owner, slots.size());
    if (!index) {
        return std::nullopt;
    }

    const Slot& slot = slots[*index];
    const bool current = slot.source != nullptr && static_cast<std::uint32_t>(owner >> 32U) == slot.generation;
    return current ? index : std::nullopt;
}

std::optional<std::size_t> LifetimesService::locateAction(HaylenHandle action) const noexcept {
    const std::optional<std::size_t> index = decode(action, actions.size());
    if (!index) {
        return std::nullopt;
    }

    const EndAction& entry = actions[*index];
    const bool current = entry.waiting && static_cast<std::uint32_t>(action >> 32U) == entry.generation;
    return current ? index : std::nullopt;
}

// Every owner ends while the slots and the actions are still there, since the actions that the ends run reach the service, such as the end of an owner made under another.
LifetimesService::~LifetimesService() {
    for (std::size_t index = 0;; ++index) {
        HaylenOwner owner = 0;
        {
            const std::scoped_lock lock(mutex);
            if (index >= slots.size()) {
                break;
            }

            const Slot& slot = slots[index];
            owner = slot.source != nullptr ? encode(index, slot.generation) : 0;
        }

        end(owner);
    }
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
    slot.counted.emplace(counter);
    const HaylenOwner owner = encode(index, slot.generation);
    if (parent) {
        const Lifetime above = slots[*parent].source->getLifetime();
        slot.parent = ScopedConnection(above.onEnd([this, owner] { end(owner); }));
    }

    return owner;
}

// The source ends once the lock is released, so an action that its lifetime runs may register or end another owner through the service, such as the action that ends an owner made under it. An owner that ends first takes its action out of the owner it was made under.
void LifetimesService::end(HaylenOwner target) noexcept {
    std::unique_ptr<LifetimeSource> source;
    ScopedConnection parent;
    {
        const std::scoped_lock lock(mutex);
        const std::optional<std::size_t> index = locate(target);
        if (!index) {
            return;
        }

        Slot& slot = slots[*index];
        source = std::move(slot.source);
        slot.counted.reset();
        parent = std::move(slot.parent);
        ++slot.generation;
        vacant.push_back(*index);
    }

    parent.disconnect();
    source->end();
}

void LifetimesService::retire(HaylenOwner target) noexcept {
    setRetiring(target, true);
}

void LifetimesService::cancelRetirement(HaylenOwner target) noexcept {
    setRetiring(target, false);
}

void LifetimesService::setRetiring(HaylenOwner target, bool value) noexcept {
    const std::scoped_lock lock(mutex);
    if (const std::optional<std::size_t> index = locate(target)) {
        slots[*index].source->setRetiring(value);
    }
}

bool LifetimesService::isEnded(HaylenOwner target) noexcept {
    const std::scoped_lock lock(mutex);
    return target != 0 && !locate(target);
}

bool LifetimesService::isRetiring(HaylenOwner target) noexcept {
    const std::scoped_lock lock(mutex);
    const std::optional<std::size_t> index = locate(target);
    return index && slots[*index].source->getLifetime().isRetiring();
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

Connection LifetimesService::onEnd(HaylenOwner owner, std::function<void()> action) {
    const Lifetime lifetime = toLifetime(owner);
    return lifetime.onEnd(std::move(action));
}

// The action leaves its slot before its callback runs, so a removal from inside the callback does nothing. The callback is released right after it runs, when the action is removed, or with the service when the process ends before its owner.
HaylenHandle LifetimesService::addEndAction(HaylenOwner target, HaylenCallback callback) {
    auto held = std::make_shared<ContractCallback>(callback);
    if (!held->isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The function \"Lifetimes.addEndAction\" needs a callback.");
    }

    if (target == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, "The owner 0 never ends, so nothing waits for its end. Name an owner that \"Lifetimes.create\" made.");
    }

    const Lifetime lifetime = toLifetime(target);
    HaylenHandle handle = 0;
    {
        const std::scoped_lock lock(mutex);
        std::size_t index = actions.size();
        if (!vacantActions.empty()) {
            index = vacantActions.back();
            vacantActions.pop_back();
        } else {
            actions.emplace_back();
        }

        EndAction& action = actions[index];
        action.waiting = true;
        handle = encode(index, action.generation);
    }

    // clang-format off
    Connection connection = lifetime.onEnd([this, held, target, handle] {
        removeEndAction(handle);
        const HaylenCoreLifetimesEnded form = LifetimesClient::Ended::toC({.target = target, .next = nullptr});
        try {
            held->invoke(form.header);
        } catch (...) {
            report(std::current_exception());
        }

        held->release();
    });
    // clang-format on

    const std::scoped_lock lock(mutex);
    const std::optional<std::size_t> index = locateAction(handle);
    if (index) {
        actions[*index].ending = ScopedConnection(std::move(connection));
    }

    return handle;
}

// The connection disconnects once the lock is released, since the callback it releases may reach the service again.
void LifetimesService::removeEndAction(HaylenHandle action) noexcept {
    ScopedConnection removed;
    {
        const std::scoped_lock lock(mutex);
        const std::optional<std::size_t> index = locateAction(action);
        if (!index) {
            return;
        }

        EndAction& entry = actions[*index];
        removed = std::move(entry.ending);
        entry.waiting = false;
        ++entry.generation;
        vacantActions.push_back(*index);
    }

    removed.disconnect();
}

std::size_t LifetimesService::getEndActionCount() const noexcept {
    const std::scoped_lock lock(mutex);
    return actions.size() - vacantActions.size();
}

std::shared_ptr<ContractCallback> LifetimesService::releaseOnEnd(HaylenOwner owner, ContractCallback callback) {
    auto held = std::make_shared<Held>(std::move(callback));
    std::shared_ptr<ContractCallback> holder(held, &held->callback);
    // clang-format off
    held->ending = ScopedConnection(onEnd(owner, [weak = std::weak_ptr(holder)] {
        if (const std::shared_ptr<ContractCallback> ended = weak.lock()) {
            ended->release();
        }
    }));
    // clang-format on
    return holder;
}

} // namespace haylen::core
