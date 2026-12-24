#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveBackendsProvider.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::core {
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::storage {

// Moves the save slots of the app between the device and the stores outside it that plugins add to `haylen.storage.SaveBackends`, such as the cloud saves of a platform. Each operation answers once on the frame thread, with the failure of the slot or of the backend, a backend that leaves before it answers fails the operation, and nothing reaches an owner that ended.
class CloudSaves final {
  public:
    using Backends = core::NamedRegistry<SaveBackendsProvider, SaveBackendClient>;

    CloudSaves(SaveSlots& slots, const Backends& registry) noexcept : saveSlots(slots), backends(registry) {}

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

    // The answer of one operation, which reaches its owner once, from the backend or from the end of the backend.
    template <typename T> class Answer final {
      public:
        Answer(UserStorage::Done<T> function, core::Lifetime holder) : done(std::move(function)), owner(std::move(holder)) {}

        // Fails the operation once the backend leaves its registry before it answered.
        static void watch(const std::shared_ptr<Answer>& answer, const Backend& backend);

        // Answers with the result, or drops it once the operation was answered or its owner ended.
        void settle(core::Result<T> result);

        [[nodiscard]] bool isAnswered() const noexcept {
            return answered;
        }

      private:
        UserStorage::Done<T> done;
        core::Lifetime owner;
        core::Connection removal;
        bool answered = false;
    };

    [[nodiscard]] Backend find(std::string_view backend) const;
    static void upload(const Backend& found, const std::string& slot, const std::string& bytes, const std::shared_ptr<Answer<void>>& answer);
    static void importDownload(SaveSlots& slots, const std::string& slot, std::string bytes, SaveSlots::ImportPolicy policy, const std::shared_ptr<Answer<bool>>& answer, const core::Lifetime& owner);

    SaveSlots& saveSlots;
    const Backends& backends;
};

} // namespace haylen::storage
