#include "storage/CloudSavesService.hpp"

#include <algorithm>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "haylen/storage/StoredJson.hpp"
#include "storage/ContractRefusal.hpp"
#include "storage/SaveSlotsService.hpp"

namespace haylen::storage {

void CloudSavesService::start(CloudSaves& saves, const SaveSlots& slots, const core::Owners& value) noexcept {
    cloud = &saves;
    saveSlots = &slots;
    owners = value;
}

void CloudSavesService::stop() {
    alive.end();
    callbacks.clear();
}

template <typename Call> void CloudSavesService::ask(Call&& call) {
    try {
        std::forward<Call>(call)();
    } catch (const std::invalid_argument& refusal) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, refusal.what());
    }
}

UserStorage::Done<void> CloudSavesService::makeDone(HaylenHandle pending) {
    // clang-format off
    return [this, pending](const core::Result<void>& result) {
        const auto failure = core::ContractFailure::of(result);
        callbacks.answer(pending, SaveBackendClient::Done{.code = failure.code, .message = failure.message});
    };
    // clang-format on
}

UserStorage::Done<CloudSaves::Synced> CloudSavesService::makeSynced(HaylenHandle pending) {
    // clang-format off
    return [this, pending](const core::Result<CloudSaves::Synced>& result) {
        const auto failure = core::ContractFailure::of(result);
        const CloudSaves::Synced synced = result.isOk() ? result.getValue() : CloudSaves::Synced{};
        const SaveSlots::Info device = synced.device.value_or(SaveSlots::Info{});
        const SaveSlots::Info copy = synced.cloud.value_or(SaveSlots::Info{});
        const std::string deviceSummary = device.summary.dump();
        const std::string cloudSummary = copy.summary.dump();
        const auto state = core::ContractEnums::convert<SaveSlotsClient::SyncState>(synced.state, "state of a save slot");
        callbacks.answer(pending, CloudSavesClient::Synced{.state = state, .device = SaveSlotsService::describe(device, deviceSummary), .cloud = SaveSlotsService::describe(copy, cloudSummary), .code = failure.code, .message = failure.message});
    };
    // clang-format on
}

void CloudSavesService::push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        ask([&] { cloud->push(backend, std::string(slot), makeSynced(pending), alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::pull(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        ask([&] { cloud->pull(backend, std::string(slot), makeSynced(pending), alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::resolve(std::string_view backend, const CloudSavesClient::Resolution& resolution, HaylenCallback answer) {
    CloudSaves::Resolution chosen{.device = std::string(resolution.device), .cloud = std::string(resolution.cloud), .choice = core::ContractEnums::convert<CloudSaves::Choice>(resolution.choice, "choice of a conflict")};
    if (chosen.choice == CloudSaves::Choice::Merge) {
        // clang-format off
        ContractRefusal::run([&] {
            chosen.data = StoredJson::parse(resolution.data, "The merged data of a save slot");
            chosen.summary = resolution.summary.empty() ? core::Json::object() : StoredJson::parse(resolution.summary, "The merged summary of a save slot");
            SaveSlots::requireSummary(chosen.summary);
        });
        // clang-format on
    }

    // clang-format off
    callbacks.begin(answer, *owners, resolution.owner, [&](HaylenHandle pending) {
        ask([&] { cloud->resolve(backend, std::string(resolution.slot), std::move(chosen), makeSynced(pending), alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::readRemote(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending, name = std::string(slot)](const core::Result<std::optional<SaveSlots::Stored>>& result) {
            const auto migrated = core::Result<std::optional<std::string>>::attempt([&]() -> std::optional<std::string> {
                if (!result.isOk() || !result.getValue()) {
                    return std::nullopt;
                }

                const SaveSlots::Stored& stored = *result.getValue();
                return saveSlots->migrate(name, stored.data, stored.info.version).dump();
            });
            const auto failure = result.isOk() ? core::ContractFailure::of(migrated) : core::ContractFailure::of(result);
            const bool found = migrated.isOk() && migrated.getValue().has_value();
            const std::string_view data = found ? std::string_view(*migrated.getValue()) : std::string_view();
            callbacks.answer(pending, SaveSlotsClient::Loaded{.found = found, .data = data, .code = failure.code, .message = failure.message});
        };
        ask([&] { cloud->readRemote(backend, std::string(slot), done, alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const core::Result<std::vector<std::string>>& result) {
            const auto failure = core::ContractFailure::of(result);
            std::vector<HaylenString> names;
            if (result.isOk()) {
                std::ranges::transform(result.getValue(), std::back_inserter(names), [](const std::string& name) { return core::ContractValues::toC(name); });
            }

            callbacks.answer(pending, CloudSavesClient::Listing{.slots = names, .code = failure.code, .message = failure.message});
        };
        ask([&] { cloud->listRemote(backend, done, alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::remove(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        ask([&] { cloud->removeRemote(backend, std::string(slot), makeDone(pending), alive.getLifetime()); });
    });
    // clang-format on
}

} // namespace haylen::storage
