#include "haylen/storage/CloudSaves.hpp"

#include <format>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "core/ContractAnswer.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::storage {

CloudSaves::Backend CloudSaves::find(std::string_view backend) const {
    if (!backends.contains(backend)) {
        throw std::invalid_argument(std::format("No save backend is named \"{}\". Add the plugin that adds it to the app.", backend));
    }

    const auto entry = backends.resolve(backend);
    return {.name = std::string(backend), .client = entry.client, .lifetime = entry.lifetime};
}

template <typename Reply, typename T, typename Read> void CloudSaves::ask(core::JobSystem& jobs, const Backend& backend, std::string refused, core::Lifetime owner, UserStorage::Done<T> done, Read read, const std::function<void(HaylenCallback answered)>& call) {
    // clang-format off
    core::ContractAnswer<Reply>::ask(jobs, {.name = std::format("The save backend \"{}\"", backend.name), .lifetime = backend.lifetime}, std::move(owner), [refused = std::move(refused), done = std::move(done), read = std::move(read)](const core::Result<const Reply*>& answer) {
        if (!answer.isOk()) {
            done(answer.getFailure());
            return;
        }

        const Reply& reply = *answer.getValue();
        if (core::ContractFailure::isGiven(reply.code, reply.message)) {
            done(core::ContractFailure::read(reply.code, std::string(reply.message), refused));
            return;
        }

        done(read(reply));
    }, call);
    // clang-format on
}

// The slot leaves the device as the bytes of its file, which the backend stores as they are.
void CloudSaves::push(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner) {
    Backend found = find(backend);
    // clang-format off
    std::ignore = saveSlots.exportSlotAsync(slot, [&system = jobs, found = std::move(found), slot, done = std::move(done), owner](core::Result<std::optional<std::string>> exported) {
        if (!exported.isOk()) {
            done(std::move(exported).getFailure());
            return;
        }

        const std::optional<std::string>& bytes = exported.getValue();
        if (!bytes) {
            done(core::Failure{.message = std::format("The device holds no save slot \"{}\" to push.", slot)});
            return;
        }

        const std::string refused = std::format("The save backend \"{}\" could not store the save slot \"{}\".", found.name, slot);
        ask<SaveBackendClient::Done, void>(system, found, refused, owner, done, [](const SaveBackendClient::Done&) { return core::Result<void>(); }, [&](HaylenCallback uploaded) {
            found.client.uploadSlot(slot, std::as_bytes(std::span(*bytes)), uploaded);
        });
    }, owner);
    // clang-format on
}

// A slot that the backend lacks leaves the slot of the device as it is.
void CloudSaves::pull(std::string_view backend, std::string slot, SaveSlots::ImportPolicy policy, UserStorage::Done<bool> done, core::Lifetime owner) {
    const Backend found = find(backend);
    const std::string refused = std::format("The save backend \"{}\" could not read the save slot \"{}\".", found.name, slot);
    // clang-format off
    UserStorage::Done<std::optional<std::string>> downloaded = [&slots = saveSlots, slot, policy, done = std::move(done), owner](core::Result<std::optional<std::string>> download) {
        if (!download.isOk()) {
            done(std::move(download).getFailure());
            return;
        }

        std::optional<std::string> bytes = std::move(download).getValue();
        if (!bytes) {
            done(false);
            return;
        }

        std::ignore = slots.importSlotAsync(slot, std::move(*bytes), policy, done, owner);
    };
    const auto read = [](const SaveBackendClient::Downloaded& reply) -> core::Result<std::optional<std::string>> {
        return reply.found ? std::optional(std::string(reinterpret_cast<const char*>(reply.bytes.data()), reply.bytes.size())) : std::nullopt;
    };
    ask<SaveBackendClient::Downloaded, std::optional<std::string>>(jobs, found, refused, std::move(owner), std::move(downloaded), read, [&](HaylenCallback answered) {
        found.client.downloadSlot(slot, answered);
    });
    // clang-format on
}

void CloudSaves::listRemote(std::string_view backend, UserStorage::Done<std::vector<std::string>> done, core::Lifetime owner) {
    const Backend found = find(backend);
    const std::string refused = std::format("The save backend \"{}\" could not list its save slots.", found.name);
    // clang-format off
    const auto read = [name = found.name](const SaveBackendClient::Listed& reply) -> core::Result<std::vector<std::string>> {
        if (reply.slots.getKind() != core::Variant::Kind::List) {
            return core::Failure{.message = std::format("The save backend \"{}\" listed its save slots in something other than a list of their names.", name)};
        }

        std::vector<std::string> slots;
        for (const core::Variant& slot : reply.slots.getList()) {
            if (slot.getKind() != core::Variant::Kind::String) {
                return core::Failure{.message = std::format("The save backend \"{}\" listed a save slot by something other than its name.", name)};
            }

            slots.push_back(slot.getString());
        }

        return slots;
    };
    // clang-format on
    ask<SaveBackendClient::Listed, std::vector<std::string>>(jobs, found, refused, std::move(owner), std::move(done), read, [&](HaylenCallback listed) { found.client.listSlots(listed); });
}

void CloudSaves::removeRemote(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner) {
    const Backend found = find(backend);
    const std::string refused = std::format("The save backend \"{}\" could not remove the save slot \"{}\".", found.name, slot);
    const auto read = [](const SaveBackendClient::Done&) { return core::Result<void>(); };
    ask<SaveBackendClient::Done, void>(jobs, found, refused, std::move(owner), std::move(done), read, [&](HaylenCallback removed) { found.client.removeSlot(slot, removed); });
}

} // namespace haylen::storage
