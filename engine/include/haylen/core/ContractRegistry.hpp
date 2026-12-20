#pragma once

#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

// Keeps the entries of a registry of the contract, each the client of an object that a plugin implements, such as a backend or a kind of asset, under the owner that the plugin names. The provider of the registry answers `add` with a handle and `remove` by it, and the end of an owner removes its entries through an end action of `haylen.core.Lifetimes`, which an entry that leaves first takes out of its owner, so an owner that lives long keeps nothing of the entries that left. A handle holds the place of its entry plus one in its low half and the generation of the place in its high half, so the handle of an entry that left fails with `HAYLEN_RESULT_STALE`. The registry lives on the frame thread, as the functions of a registry do.
template <typename Client> class ContractRegistry final {
  public:
    ContractRegistry(std::string_view service, LifetimesClient owners) : name(service), lifetimes(owners) {}
    ~ContractRegistry() {
        for (const Slot& slot : slots) {
            lifetimes.removeEndAction(slot.ending);
        }
    }

    ContractRegistry(const ContractRegistry&) = delete;
    ContractRegistry& operator=(const ContractRegistry&) = delete;

    // Adds the entry under the owner, which removes it when it ends, or under the owner 0 for an entry that stays until `remove`. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for an entry without its object and with `HAYLEN_RESULT_STALE` for an owner that ended.
    [[nodiscard]] HaylenHandle add(Client entry, HaylenOwner owner) {
        if (entry.getObject().table == nullptr) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" adds no entry without the object that the entry implements.", name));
        }

        std::size_t index = slots.size();
        if (!vacant.empty()) {
            index = vacant.back();
            vacant.pop_back();
        } else {
            slots.emplace_back();
        }

        Slot& slot = slots[index];
        slot.entry = entry;
        const HaylenHandle handle = encode(index, slot.generation);
        if (owner == 0) {
            return handle;
        }

        std::function<void(const LifetimesClient::Ended&)> ended = [this, handle](const LifetimesClient::Ended&) { remove(handle); };
        try {
            slots[index].ending = lifetimes.addEndAction(owner, ContractCallback::make<LifetimesClient::Ended>(std::move(ended)));
        } catch (...) {
            remove(handle);
            throw;
        }

        return handle;
    }

    // Removes the entry of the handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left.
    void remove(HaylenHandle handle) {
        const std::size_t index = require(handle);
        Slot& slot = slots[index];
        slot.entry.reset();
        ++slot.generation;
        vacant.push_back(index);
        lifetimes.removeEndAction(std::exchange(slot.ending, 0));
    }

    // Returns the client of the entry of the handle. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an entry that left.
    [[nodiscard]] Client get(HaylenHandle handle) const {
        return *slots[require(handle)].entry;
    }

    // Calls the function with the handle and the client of every entry, in the order of their places. An entry that the function adds may be visited, and an entry that it removes is not visited after it left.
    void forEach(const std::function<void(HaylenHandle, const Client&)>& visit) const {
        const std::size_t count = slots.size();
        for (std::size_t index = 0; index < count; ++index) {
            const Slot& slot = slots[index];
            if (!slot.entry) {
                continue;
            }

            const Client entry = *slot.entry;
            visit(encode(index, slot.generation), entry);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return slots.size() - vacant.size();
    }

  private:
    struct Slot {
        std::uint32_t generation = 0;
        std::optional<Client> entry;
        HaylenHandle ending = 0;
    };

    [[nodiscard]] static HaylenHandle encode(std::size_t index, std::uint32_t generation) noexcept {
        return (static_cast<HaylenHandle>(generation) << 32U) | static_cast<HaylenHandle>(index + 1);
    }

    [[nodiscard]] std::optional<std::size_t> locate(HaylenHandle handle) const noexcept {
        const HaylenHandle place = handle & std::numeric_limits<std::uint32_t>::max();
        if (place == 0 || place > slots.size()) {
            return std::nullopt;
        }

        const auto index = static_cast<std::size_t>(place - 1);
        const Slot& slot = slots[index];
        const bool current = slot.entry.has_value() && static_cast<std::uint32_t>(handle >> 32U) == slot.generation;
        return current ? std::optional(index) : std::nullopt;
    }

    [[nodiscard]] std::size_t require(HaylenHandle handle) const {
        const std::optional<std::size_t> index = locate(handle);
        if (!index) {
            throw ContractError(HAYLEN_RESULT_STALE, std::format("The entry of the service \"{}\" left, or the service never added it.", name));
        }

        return *index;
    }

    std::string name;
    LifetimesClient lifetimes;
    std::vector<Slot> slots;
    std::vector<std::size_t> vacant;
};

} // namespace haylen::core
