#include "haylen/storage/CloudSaves.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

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

void CloudSaves::fetch(const Backend& backend, const std::string& slot, const core::Lifetime& owner, UserStorage::Done<Received> done) {
    const std::string refused = std::format("The save backend \"{}\" could not read the save slot \"{}\".", backend.name, slot);
    // clang-format off
    const auto read = [](const SaveBackendClient::Downloaded& reply) -> core::Result<Received> {
        return Received{.found = reply.found, .bytes = std::string(reinterpret_cast<const char*>(reply.bytes.data()), reply.bytes.size()), .version = std::string(reply.version)};
    };
    ask<SaveBackendClient::Downloaded, Received>(jobs, backend, refused, owner, std::move(done), read, [&](HaylenCallback answered) {
        backend.client.downloadSlot(slot, answered);
    });
    // clang-format on
}

void CloudSaves::download(const Backend& backend, const std::string& slot, const core::Lifetime& owner, UserStorage::Done<Download> done) {
    // clang-format off
    fetch(backend, slot, owner, [&storage = userStorage, &slots = saveSlots, name = backend.name, slot, owner, done = std::move(done)](core::Result<Received> reply) {
        if (!reply.isOk()) {
            done(std::move(reply).getFailure());
            return;
        }

        if (!reply.getValue().found) {
            done(Download{});
            return;
        }

        std::ignore = storage.queue([&slots, name, slot, given = std::move(reply).getValue()] {
            std::optional<SaveCopy> copy = SaveCopy::parse(given.bytes);
            if (!copy) {
                throw std::runtime_error(std::format("The copy of the save slot \"{}\" in the save backend \"{}\" is damaged or another version of Haylen saved it, so this app cannot read it. Remove it with \"storage.removeRemoteSlotAsync\" and push the slot again.", slot, name));
            }

            SaveSlots::requireKnownVersion(slot, copy->getVersion(), slots.getVersion());
            return Download{.copy = std::move(copy), .version = given.version};
        }, done, UserStorage::Durability::Atomic, owner);
    });
    // clang-format on
}

void CloudSaves::push(std::string_view backend, std::string slot, UserStorage::Done<Synced> done, core::Lifetime owner) {
    start(std::make_shared<Exchange>(Exchange{.backend = find(backend), .slot = std::move(slot), .done = std::move(done), .owner = std::move(owner)}));
}

void CloudSaves::resolve(std::string_view backend, std::string slot, Resolution resolution, UserStorage::Done<Synced> done, core::Lifetime owner) {
    // Merged data that cannot be saved fails here, where the app hands it over.
    if (resolution.choice == Choice::Merge) {
        std::ignore = saveSlots.makeCopy(resolution.data, resolution.summary);
    }

    start(std::make_shared<Exchange>(Exchange{.backend = find(backend), .slot = std::move(slot), .done = std::move(done), .owner = std::move(owner), .resolution = std::move(resolution)}));
}

void CloudSaves::start(const std::shared_ptr<Exchange>& exchange) {
    // clang-format off
    std::ignore = userStorage.queue([&slots = saveSlots, slot = exchange->slot] {
        return slots.share(slot);
    }, [this, exchange](core::Result<std::optional<SaveCopy>> shared) {
        if (!shared.isOk()) {
            exchange->done(std::move(shared).getFailure());
            return;
        }

        exchange->device = std::move(shared).getValue();
        if (!exchange->device) {
            exchange->done(core::Failure{.message = std::format("The device holds no save slot \"{}\" to push.", exchange->slot)});
            return;
        }

        compare(exchange);
    }, UserStorage::Durability::Durable, exchange->owner);
    // clang-format on
}

void CloudSaves::compare(const std::shared_ptr<Exchange>& exchange) {
    // clang-format off
    download(exchange->backend, exchange->slot, exchange->owner, [this, exchange](core::Result<Download> cloud) {
        if (!cloud.isOk()) {
            exchange->done(std::move(cloud).getFailure());
            return;
        }

        exchange->cloud = std::move(cloud).getValue();
        decide(exchange);
    });
    // clang-format on
}

std::optional<SaveCopy> CloudSaves::choose(const Exchange& exchange) const {
    if (!exchange.resolution || !exchange.cloud.copy) {
        return std::nullopt;
    }

    const Resolution& resolution = *exchange.resolution;
    const SaveCopy& device = *exchange.device;
    const SaveCopy& cloud = *exchange.cloud.copy;
    if (device.getId() != resolution.device || cloud.getId() != resolution.cloud) {
        return std::nullopt;
    }

    SaveCopy chosen = resolution.choice == Choice::Keep ? device : resolution.choice == Choice::Replace ? cloud : saveSlots.makeCopy(resolution.data, resolution.summary);
    SaveCopy settled = SaveCopy::settle(std::move(chosen), device, cloud);
    settled.markShared();
    return settled;
}

void CloudSaves::decide(const std::shared_ptr<Exchange>& exchange) {
    if (std::optional<SaveCopy> chosen = choose(*exchange)) {
        upload(exchange, std::move(*chosen));
        return;
    }

    exchange->resolution.reset();
    const SaveCopy::Origin origin = exchange->cloud.copy ? exchange->device->compare(*exchange->cloud.copy) : SaveCopy::Origin::Ahead;
    switch (origin) {
    case SaveCopy::Origin::Same:
        answer(*exchange, SaveSlots::SyncState::Unchanged);
        return;
    case SaveCopy::Origin::Behind:
        answer(*exchange, SaveSlots::SyncState::Behind);
        return;
    case SaveCopy::Origin::Apart:
        answer(*exchange, SaveSlots::SyncState::Conflict);
        return;
    case SaveCopy::Origin::Ahead:
        upload(exchange, *exchange->device);
        return;
    }
}

void CloudSaves::upload(const std::shared_ptr<Exchange>& exchange, SaveCopy copy) {
    // clang-format off
    std::ignore = userStorage.queue([slot = exchange->slot, copy] {
        return SaveSlots::textOf(slot, copy);
    }, [this, exchange, copy](const core::Result<std::string>& text) {
        if (!text.isOk()) {
            exchange->done(text.getFailure());
            return;
        }

        send(exchange, copy, text.getValue());
    }, UserStorage::Durability::Atomic, exchange->owner);
    // clang-format on
}

// The backend takes the copy before the device does, so a device that stops in between finds it there, as a copy that goes on from its own.
void CloudSaves::send(const std::shared_ptr<Exchange>& exchange, const SaveCopy& copy, const std::string& text) {
    const std::string refused = std::format("The save backend \"{}\" could not store the save slot \"{}\".", exchange->backend.name, exchange->slot);
    // clang-format off
    UserStorage::Done<void> stored = [this, exchange, copy](const core::Result<void>& result) {
        if (result.isOk()) {
            finish(exchange, copy);
        } else if (result.getFailure().code == kChanged && ++exchange->uploads < kMaxUploads) {
            compare(exchange);
        } else {
            exchange->done(result.getFailure());
        }
    };
    ask<SaveBackendClient::Done, void>(jobs, exchange->backend, refused, exchange->owner, std::move(stored), [](const SaveBackendClient::Done&) { return core::Result<void>(); }, [&](HaylenCallback uploaded) {
        exchange->backend.client.uploadSlot(exchange->slot, std::as_bytes(std::span(text)), exchange->cloud.version, uploaded);
    });
    // clang-format on
}

// A write of the app that came during the upload stays on the device, and the comparison that starts again tells how it stands to the choice.
void CloudSaves::finish(const std::shared_ptr<Exchange>& exchange, SaveCopy copy) {
    exchange->cloud.copy = std::move(copy);
    if (!exchange->resolution) {
        answer(*exchange, SaveSlots::SyncState::Stored);
        return;
    }

    const SaveSlots::SyncState state = exchange->resolution->choice == Choice::Keep ? SaveSlots::SyncState::Stored : SaveSlots::SyncState::Replaced;
    // clang-format off
    std::ignore = userStorage.queue([&slots = saveSlots, slot = exchange->slot, seen = exchange->device->getId(), chosen = *exchange->cloud.copy] {
        return slots.replace(slot, seen, chosen);
    }, [this, exchange, state](const core::Result<bool>& replaced) {
        if (!replaced.isOk()) {
            exchange->done(replaced.getFailure());
            return;
        }

        if (!replaced.getValue()) {
            start(exchange);
            return;
        }

        exchange->device = exchange->cloud.copy;
        answer(*exchange, state);
    }, UserStorage::Durability::Durable, exchange->owner);
    // clang-format on
}

void CloudSaves::answer(const Exchange& exchange, SaveSlots::SyncState state) {
    saveSlots.report(exchange.slot, state);
    Synced synced{.state = state, .device = SaveSlots::infoOf(exchange.slot, *exchange.device)};
    if (exchange.cloud.copy) {
        synced.cloud = SaveSlots::infoOf(exchange.slot, *exchange.cloud.copy);
    }

    exchange.done(std::move(synced));
}

// A slot that the backend lacks leaves the slot of the device as it is.
void CloudSaves::pull(std::string_view backend, std::string slot, UserStorage::Done<Synced> done, core::Lifetime owner) {
    // clang-format off
    download(find(backend), slot, owner, [&storage = userStorage, &slots = saveSlots, slot, owner, done = std::move(done)](core::Result<Download> cloud) {
        if (!cloud.isOk()) {
            done(std::move(cloud).getFailure());
            return;
        }

        std::ignore = storage.queue([&slots, slot, copy = std::move(cloud).getValue().copy] {
            Synced synced;
            if (copy) {
                synced.state = slots.accept(slot, *copy, SaveSlots::ImportPolicy::Refuse);
                synced.cloud = SaveSlots::infoOf(slot, *copy);
            }

            slots.report(slot, synced.state);
            synced.device = slots.getInfo(slot);
            return synced;
        }, done, UserStorage::Durability::Durable, owner);
    });
    // clang-format on
}

void CloudSaves::readRemote(std::string_view backend, std::string slot, UserStorage::Done<std::optional<SaveSlots::Stored>> done, core::Lifetime owner) {
    // clang-format off
    download(find(backend), slot, owner, [slot, done = std::move(done)](const core::Result<Download>& cloud) {
        if (!cloud.isOk()) {
            done(cloud.getFailure());
            return;
        }

        const std::optional<SaveCopy>& copy = cloud.getValue().copy;
        done(copy ? std::optional(SaveSlots::Stored{.data = copy->getData(), .info = SaveSlots::infoOf(slot, *copy)}) : std::nullopt);
    });
    // clang-format on
}

void CloudSaves::listRemote(std::string_view backend, UserStorage::Done<std::vector<SaveSlots::Info>> done, core::Lifetime owner) {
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
    UserStorage::Done<std::vector<std::string>> listed = [this, found, owner, done = std::move(done)](core::Result<std::vector<std::string>> names) {
        if (!names.isOk()) {
            done(std::move(names).getFailure());
            return;
        }

        const auto listing = std::make_shared<Listing>(Listing{.backend = found, .names = std::move(names).getValue(), .infos = {}, .done = done, .owner = owner});
        if (listing->names.empty()) {
            done(std::vector<SaveSlots::Info>{});
            return;
        }

        listing->infos.resize(listing->names.size());
        for (std::size_t lane = 0; lane < std::min(kDownloadsAtOnce, listing->names.size()); ++lane) {
            describeNext(listing);
        }
    };
    ask<SaveBackendClient::Listed, std::vector<std::string>>(jobs, found, refused, owner, std::move(listed), read, [&](HaylenCallback answered) { found.client.listSlots(answered); });
    // clang-format on
}

void CloudSaves::describeNext(const std::shared_ptr<Listing>& listing) {
    if (listing->failed || listing->asked == listing->names.size()) {
        return;
    }

    const std::size_t place = listing->asked++;
    const std::string& slot = listing->names[place];
    using Described = std::optional<SaveSlots::Info>;
    // clang-format off
    const auto note = [this, listing, place](core::Result<Described> described) {
        if (listing->failed) {
            return;
        }

        if (!described.isOk()) {
            listing->failed = true;
            listing->done(std::move(described).getFailure());
            return;
        }

        listing->infos[place] = std::move(described).getValue();
        if (++listing->answered < listing->names.size()) {
            describeNext(listing);
            return;
        }

        std::vector<SaveSlots::Info> slots;
        for (Described& info : listing->infos) {
            if (info) {
                slots.push_back(std::move(*info));
            }
        }

        listing->done(std::move(slots));
    };
    fetch(listing->backend, slot, listing->owner, [&storage = userStorage, slot, note, owner = listing->owner](core::Result<Received> reply) {
        if (!reply.isOk()) {
            note(std::move(reply).getFailure());
            return;
        }

        if (!reply.getValue().found) {
            note(Described{});
            return;
        }

        std::ignore = storage.queue([slot, given = std::move(reply).getValue()]() -> Described {
            const std::optional<SaveCopy> copy = SaveCopy::parse(given.bytes);
            return copy ? SaveSlots::infoOf(slot, *copy) : SaveSlots::Info{.slot = slot, .id = {}, .damaged = true};
        }, note, UserStorage::Durability::Atomic, owner);
    });
    // clang-format on
}

void CloudSaves::removeRemote(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner) {
    const Backend found = find(backend);
    const std::string refused = std::format("The save backend \"{}\" could not remove the save slot \"{}\".", found.name, slot);
    const auto read = [](const SaveBackendClient::Done&) { return core::Result<void>(); };
    ask<SaveBackendClient::Done, void>(jobs, found, refused, std::move(owner), std::move(done), read, [&](HaylenCallback removed) { found.client.removeSlot(slot, removed); });
}

} // namespace haylen::storage
