#pragma once

#include <string_view>

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/CloudSaves.hpp"
#include "haylen/storage/CloudSavesProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::storage {

// The provider of `haylen.storage.CloudSaves`, which lets plugins of every language move the save slots of the app to the backends that other plugins added, as `storage.pushSlotAsync` and its siblings do.
class CloudSavesService final : public CloudSavesProvider {
  public:
    void start(CloudSaves& saves, const core::LifetimesService& owners) noexcept;

    // Releases the callbacks that wait, once the backends left.
    void stop();

    void push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override;
    void pull(std::string_view backend, std::string_view slot, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override;
    void list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) override;
    void remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) override;

  private:
    // Starts a call on a backend and answers `notFound` for one that no plugin added.
    template <typename Call> static void ask(Call&& call);

    // Answers a call that returns nothing.
    [[nodiscard]] UserStorage::Done<void> makeDone(HaylenHandle pending);

    CloudSaves* cloud = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;
};

} // namespace haylen::storage
