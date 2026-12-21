#pragma once

#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/SlotMap.hpp"

namespace haylen::core {

// Keeps the entries of a registry of the contract, each the client of an object that a plugin implements, such as a backend or a kind of asset, under the owner that the plugin names. The provider of the registry answers `add` with a handle and `remove` by it, and the end of an owner removes its entries through an end action of `haylen.core.Lifetimes`, which an entry that leaves first takes out of its owner, so an owner that lives long keeps nothing of the entries that left. The handles are those of `SlotMap`, so the handle of an entry that left fails with `HAYLEN_RESULT_STALE`. The registry lives on the frame thread, as the functions of a registry do.
template <typename Client> class ContractRegistry final {
  public:
    ContractRegistry(std::string_view service, LifetimesClient owners) : name(service), lifetimes(owners) {}

    ~ContractRegistry() {
        // clang-format off
        slots.forEach([this](HaylenHandle, const Slot& slot) {
            lifetimes.removeEndAction(slot.ending);
        });
        // clang-format on
    }

    ContractRegistry(const ContractRegistry&) = delete;
    ContractRegistry& operator=(const ContractRegistry&) = delete;

    // Adds the entry under the owner, which removes it when it ends, or under the owner 0 for an entry that stays until `remove`. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for an entry without its object and with `HAYLEN_RESULT_STALE` for an owner that ended.
    [[nodiscard]] HaylenHandle add(Client entry, HaylenOwner owner) {
        if (entry.getObject().table == nullptr) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" adds no entry without the object that the entry implements.", name));
        }

        const HaylenHandle handle = slots.add({.entry = entry});
        if (owner == 0) {
            return handle;
        }

        std::function<void(const LifetimesClient::Ended&)> ended = [this, handle](const LifetimesClient::Ended&) { remove(handle); };
        try {
            slots.find(handle)->ending = lifetimes.addEndAction(owner, ContractCallback::make<LifetimesClient::Ended>(std::move(ended)));
        } catch (...) {
            remove(handle);
            throw;
        }

        return handle;
    }

    // Calls the function with the handle of every entry that leaves, by `remove` or by the end of its owner, after it left, so the provider forgets what it keeps of the entry, such as its name.
    void setLeaving(std::function<void(HaylenHandle)> value) {
        leaving = std::move(value);
    }

    // Removes the entry of the handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left.
    void remove(HaylenHandle handle) {
        const std::optional<Slot> removed = slots.remove(handle);
        if (!removed) {
            throw stale();
        }

        lifetimes.removeEndAction(removed->ending);
        if (leaving) {
            leaving(handle);
        }
    }

    // Returns the client of the entry of the handle, or nothing for an entry that left.
    [[nodiscard]] std::optional<Client> find(HaylenHandle handle) const {
        const Slot* slot = slots.find(handle);
        if (slot == nullptr) {
            return std::nullopt;
        }

        return slot->entry;
    }

    // Returns the client of the entry of the handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left.
    [[nodiscard]] Client get(HaylenHandle handle) const {
        const Slot* slot = slots.find(handle);
        if (slot == nullptr) {
            throw stale();
        }

        return slot->entry;
    }

    // Calls the function with the handle and the client of every entry, in the order of their places. An entry that the function adds may be visited, and an entry that it removes is not visited after it left.
    void forEach(const std::function<void(HaylenHandle, const Client&)>& visit) const {
        slots.forEach([&visit](HaylenHandle handle, const Slot& slot) { visit(handle, slot.entry); });
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return slots.size();
    }

  private:
    struct Slot {
        Client entry;
        HaylenHandle ending = 0;
    };

    [[nodiscard]] ContractError stale() const {
        return ContractError(HAYLEN_RESULT_STALE, std::format("The entry of the service \"{}\" left, or the service never added it.", name));
    }

    std::string name;
    LifetimesClient lifetimes;
    SlotMap<Slot> slots;
    std::function<void(HaylenHandle)> leaving;
};

} // namespace haylen::core
