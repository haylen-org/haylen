#pragma once

#include <algorithm>
#include <atomic>
#include <concepts>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The items that the engine, an app and its plugins add to a part of the engine, such as the shapers of text or the decoders of images, each until its owner ends or its connection is disconnected. The frame thread adds, and any thread may walk the list meanwhile, which allocates nothing. The revision grows whenever an item starts or stops answering, so what was made with the items is made again.
template <typename Item> class OwnedList final {
  public:
    OwnedList() = default;

    OwnedList(const OwnedList&) = delete;
    OwnedList& operator=(const OwnedList&) = delete;

    // Adds an item after the others. An owner without a source keeps the item until its connection is disconnected.
    Connection add(std::shared_ptr<Item> item, Lifetime owner) {
        auto entry = std::make_shared<Entry>(std::move(item), std::move(owner), changes);
        auto grown = std::make_shared<Entries>();

        const std::scoped_lock lock(mutex);
        for (const std::shared_ptr<Entry>& added : *entries) {
            if (added->isConnected()) {
                grown->push_back(added);
            }
        }

        grown->push_back(entry);
        owned.store(std::ranges::any_of(*grown, [](const std::shared_ptr<Entry>& added) { return added->owner.hasOwner(); }), std::memory_order_release);
        entries = std::move(grown);
        changes->fetch_add(1, std::memory_order_acq_rel);
        return Connection(entry);
    }

    // Calls the function with each item that answers, in the order they were added.
    template <std::invocable<Item&> Function> void forEach(Function&& function) const {
        const std::shared_ptr<const Entries> walked = getEntries();
        for (const std::shared_ptr<Entry>& entry : *walked) {
            if (entry->isAnswering()) {
                function(*entry->item);
            }
        }
    }

    // Calls the function with each item that answers, the item added last first.
    template <std::invocable<Item&> Function> void forEachFromLast(Function&& function) const {
        const std::shared_ptr<const Entries> walked = getEntries();
        for (auto entry = walked->rbegin(); entry != walked->rend(); ++entry) {
            if ((*entry)->isAnswering()) {
                function(*(*entry)->item);
            }
        }
    }

    // Returns the item added last that the predicate accepts, or null when it accepts none.
    template <std::predicate<Item&> Predicate> [[nodiscard]] std::shared_ptr<Item> findLast(Predicate&& accepts) const {
        const std::shared_ptr<const Entries> walked = getEntries();
        for (auto entry = walked->rbegin(); entry != walked->rend(); ++entry) {
            if ((*entry)->isAnswering() && accepts(*(*entry)->item)) {
                return (*entry)->item;
            }
        }

        return nullptr;
    }

    // Counts every item that was added, was disconnected, was blocked or let through again, or whose owner ended. A list whose items have no owners reads the count alone, so what checks it for every text costs nothing.
    [[nodiscard]] std::uint64_t getRevision() const {
        if (!owned.load(std::memory_order_acquire)) {
            return changes->load(std::memory_order_acquire);
        }

        const std::shared_ptr<const Entries> walked = getEntries();
        for (const std::shared_ptr<Entry>& entry : *walked) {
            entry->countEnd();
        }

        return changes->load(std::memory_order_acquire);
    }

  private:
    using Changes = std::atomic<std::uint64_t>;

    // An item with the link of its connection, whose state the frame thread changes while other threads walk the list.
    struct Entry final : Connection::Link {
        Entry(std::shared_ptr<Item> added, Lifetime lifetime, std::shared_ptr<Changes> counted) : item(std::move(added)), owner(std::move(lifetime)), changes(std::move(counted)) {}

        void disconnect() override {
            if (connected.exchange(false, std::memory_order_acq_rel)) {
                changes->fetch_add(1, std::memory_order_acq_rel);
            }
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected.load(std::memory_order_acquire) && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            if (blocked.exchange(value, std::memory_order_acq_rel) != value) {
                changes->fetch_add(1, std::memory_order_acq_rel);
            }
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked.load(std::memory_order_acquire);
        }
        [[nodiscard]] bool isAnswering() const noexcept {
            return isConnected() && !isBlocked();
        }

        // Counts the end of the owner once, as a disconnect of the item.
        void countEnd() {
            if (owner.isEnded()) {
                disconnect();
            }
        }

        std::shared_ptr<Item> item;
        Lifetime owner;
        std::shared_ptr<Changes> changes;
        std::atomic<bool> connected = true;
        std::atomic<bool> blocked = false;
    };

    using Entries = std::vector<std::shared_ptr<Entry>>;

    // The entries never change once a list holds them, so a walk keeps the ones it started with.
    [[nodiscard]] std::shared_ptr<const Entries> getEntries() const {
        const std::scoped_lock lock(mutex);
        return entries;
    }

    mutable std::mutex mutex;
    std::shared_ptr<const Entries> entries = std::make_shared<const Entries>();
    std::shared_ptr<Changes> changes = std::make_shared<Changes>(0);
    std::atomic<bool> owned = false;
};

} // namespace haylen::core
