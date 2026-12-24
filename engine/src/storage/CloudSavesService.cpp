#include "storage/CloudSavesService.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/SaveBackendClient.hpp"
#include "haylen/storage/SaveSlotsClient.hpp"
#include "storage/SaveSlotsService.hpp"

namespace haylen::storage {

void CloudSavesService::start(CloudSaves& saves, const core::LifetimesService& owners) noexcept {
    cloud = &saves;
    lifetimes = &owners;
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

void CloudSavesService::push(std::string_view backend, std::string_view slot, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        ask([&] { cloud->push(backend, std::string(slot), makeDone(pending), alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::pull(std::string_view backend, std::string_view slot, SaveSlotsClient::ImportPolicy policy, HaylenOwner owner, HaylenCallback answer) {
    const SaveSlots::ImportPolicy asked = SaveSlotsService::readPolicy(policy);
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const core::Result<bool>& result) {
            const auto failure = core::ContractFailure::of(result);
            callbacks.answer(pending, SaveSlotsClient::Imported{.replaced = result.isOk() && result.getValue(), .code = failure.code, .message = failure.message});
        };
        ask([&] { cloud->pull(backend, std::string(slot), asked, done, alive.getLifetime()); });
    });
    // clang-format on
}

void CloudSavesService::list(std::string_view backend, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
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
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        ask([&] { cloud->removeRemote(backend, std::string(slot), makeDone(pending), alive.getLifetime()); });
    });
    // clang-format on
}

} // namespace haylen::storage
