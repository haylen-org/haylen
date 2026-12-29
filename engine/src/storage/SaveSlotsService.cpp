#include "storage/SaveSlotsService.hpp"

#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void SaveSlotsService::start(SaveSlots& saves, const core::Owners& value) noexcept {
    slots = &saves;
    owners = value;
}

void SaveSlotsService::stop() {
    alive.end();
    callbacks.clear();
}

void SaveSlotsService::write(const SaveSlotsClient::Save& save, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, save.owner, [&](HaylenHandle pending) {
        ContractRefusal::run([&] {
            core::Json data = StoredJson::parse(save.data, "The data of a save slot");
            core::Json summary = save.summary.empty() ? core::Json::object() : StoredJson::parse(save.summary, "The summary of a save slot");
            static_cast<void>(slots->writeAsync(std::string(save.slot), std::move(data), std::move(summary), [this, pending](const core::Result<SaveSlots::Info>& result) {
                const auto failure = core::ContractFailure::of(result);
                const SaveSlots::Info info = result.isOk() ? result.getValue() : SaveSlots::Info{};
                const std::string shown = info.summary.dump();
                callbacks.answer(pending, SaveSlotsClient::Written{.info = describe(info, shown), .code = failure.code, .message = failure.message});
            }, alive.getLifetime()));
        });
    });
    // clang-format on
}

void SaveSlotsService::read(std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(slots->readAsync(std::string(slot), [this, pending](const core::Result<std::optional<core::Json>>& result) {
            const auto failure = core::ContractFailure::of(result);
            const bool found = result.isOk() && result.getValue().has_value();
            const std::string data = found ? result.getValue()->dump() : std::string{};
            callbacks.answer(pending, SaveSlotsClient::Loaded{.found = found, .data = data, .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void SaveSlotsService::remove(std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(slots->removeAsync(std::string(slot), [this, pending](const core::Result<bool>& result) {
            const auto failure = core::ContractFailure::of(result);
            callbacks.answer(pending, SaveSlotsClient::Removed{.removed = result.isOk() && result.getValue(), .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void SaveSlotsService::list(HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(slots->listAsync([this, pending](const core::Result<std::vector<SaveSlots::Info>>& result) {
            const auto failure = core::ContractFailure::of(result);
            std::vector<std::string> summaries;
            const std::vector<HaylenStorageSaveSlotsInfo> infos = result.isOk() ? describeAll(result.getValue(), summaries) : std::vector<HaylenStorageSaveSlotsInfo>{};
            callbacks.answer(pending, SaveSlotsClient::Listing{.slots = infos, .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void SaveSlotsService::exportSlot(std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(slots->exportSlotAsync(std::string(slot), [this, pending](const core::Result<std::optional<std::string>>& result) {
            const auto failure = core::ContractFailure::of(result);
            const bool found = result.isOk() && result.getValue().has_value();
            const std::string_view bytes = found ? std::string_view(*result.getValue()) : std::string_view();
            callbacks.answer(pending, SaveSlotsClient::Exported{.found = found, .bytes = std::as_bytes(std::span(bytes)), .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void SaveSlotsService::importSlot(std::string_view slot, std::span<const std::byte> bytes, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) {
    const SaveSlots::ImportPolicy asked = readPolicy(policy);
    std::string file(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(slots->importSlotAsync(std::string(slot), std::move(file), asked, [this, pending](const core::Result<SaveSlots::SyncState>& result) {
            const auto failure = core::ContractFailure::of(result);
            const auto state = result.isOk() ? core::ContractEnums::convert<SaveSlotsClient::SyncState>(result.getValue(), "state of a save slot") : SaveSlotsClient::SyncState::Unchanged;
            callbacks.answer(pending, SaveSlotsClient::Imported{.state = state, .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

SaveSlots::ImportPolicy SaveSlotsService::readPolicy(SaveSlotsClient::ImportPolicy policy) {
    return core::ContractEnums::convert<SaveSlots::ImportPolicy>(policy, "policy of an import");
}

std::vector<HaylenStorageSaveSlotsInfo> SaveSlotsService::describeAll(const std::vector<SaveSlots::Info>& slots, std::vector<std::string>& summaries) {
    summaries.reserve(slots.size());
    std::vector<HaylenStorageSaveSlotsInfo> infos;
    infos.reserve(slots.size());
    for (const SaveSlots::Info& info : slots) {
        summaries.push_back(info.summary.dump());
        infos.push_back(SaveSlotsClient::Info::toC(describe(info, summaries.back())));
    }

    return infos;
}

SaveSlotsClient::Info SaveSlotsService::describe(const SaveSlots::Info& info, const std::string& summary) noexcept {
    return {.slot = info.slot, .id = info.id, .savedAt = info.savedAt, .summary = summary, .version = info.version, .recovered = info.recovered, .damaged = info.damaged};
}

} // namespace haylen::storage
