#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/storage/SaveSlots.hpp"
#include "haylen/storage/SaveSlotsProvider.hpp"

namespace haylen::storage {

// The provider of `haylen.storage.SaveSlots`, which hands plugins of every language the save slots that the storage plugin owns, with their data as JSON text.
class SaveSlotsService final : public SaveSlotsProvider {
  public:
    void start(SaveSlots& saves, const core::Owners& value) noexcept;

    // Releases the callbacks that wait, once the storage finished its operations.
    void stop();

    void write(const SaveSlotsClient::Save& save, HaylenCallback answer) override;
    void read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override;
    void remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override;
    void list(HaylenOwner owner, HaylenCallback answer) override;
    void exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) override;
    void importSlot(std::string_view slot, std::span<const std::byte> bytes, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) override;

    // Reads a policy of the contract. Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` for a number that is none.
    [[nodiscard]] static SaveSlots::ImportPolicy readPolicy(SaveSlotsClient::ImportPolicy policy);

    // Returns the info of a slot for the contract, which borrows its texts from the info and from the summary that the caller keeps.
    [[nodiscard]] static SaveSlotsClient::Info describe(const SaveSlots::Info& info, const std::string& summary) noexcept;

    // Describes a list of slots for the contract, whose texts stay in the slots and in `summaries` while it is used.
    [[nodiscard]] static std::vector<HaylenStorageSaveSlotsInfo> describeAll(const std::vector<SaveSlots::Info>& slots, std::vector<std::string>& summaries);

  private:
    SaveSlots* slots = nullptr;
    std::optional<core::Owners> owners;
    core::PendingCallbacks callbacks;
    core::LifetimeSource alive;
};

} // namespace haylen::storage
