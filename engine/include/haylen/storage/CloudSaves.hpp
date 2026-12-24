#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsProvider.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::core {
class JobSystem;
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::storage {

// Moves the save slots of the app between the device and the stores outside it that plugins add to `haylen.storage.SaveBackends`, such as the cloud saves of a platform. Each operation answers once on the frame thread, with the failure of the slot or of the backend, a backend that leaves or lets the call go before it answers fails the operation, and nothing reaches an owner that ended.
class CloudSaves final {
  public:
    using Backends = core::NamedRegistry<SaveBackendsProvider, SaveBackendClient>;

    CloudSaves(core::JobSystem& system, SaveSlots& slots, const Backends& registry) noexcept : jobs(system), saveSlots(slots), backends(registry) {}

    // Each throws `std::invalid_argument` for a backend that no plugin added. Uploads the slot of the device, and fails for a slot that the device lacks.
    void push(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner = {});
    // Downloads the slot and imports it by the policy, and answers whether it replaced the slot of the device, which it does not when the backend lacks the slot.
    void pull(std::string_view backend, std::string slot, SaveSlots::ImportPolicy policy, UserStorage::Done<bool> done, core::Lifetime owner = {});
    // Answers the names of the slots that the backend holds.
    void listRemote(std::string_view backend, UserStorage::Done<std::vector<std::string>> done, core::Lifetime owner = {});
    // Removes the slot from the backend, keeping the slot of the device.
    void removeRemote(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner = {});

  private:
    // A backend that an operation found, with the lifetime that ends when it leaves its registry.
    struct Backend {
        std::string name;
        SaveBackendClient client{};
        core::Lifetime lifetime{};
    };

    [[nodiscard]] Backend find(std::string_view backend) const;
    // Asks the backend and answers what `read` makes of its reply, or its failure after the sentence that says what it could not do.
    template <typename Reply, typename T, typename Read> static void ask(core::JobSystem& jobs, const Backend& backend, std::string refused, core::Lifetime owner, UserStorage::Done<T> done, Read read, const std::function<void(HaylenCallback answered)>& call);

    core::JobSystem& jobs;
    SaveSlots& saveSlots;
    const Backends& backends;
};

} // namespace haylen::storage
