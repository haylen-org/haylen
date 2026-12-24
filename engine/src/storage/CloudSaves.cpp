#include "haylen/storage/CloudSaves.hpp"

#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "core/ContractFailure.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::storage {

template <typename T> void CloudSaves::Answer<T>::watch(const std::shared_ptr<Answer>& answer, const Backend& backend) {
    // clang-format off
    answer->removal = backend.lifetime.onEnd([living = std::weak_ptr<Answer>(answer), name = backend.name] {
        if (const std::shared_ptr<Answer> waiting = living.lock()) {
            waiting->settle(core::Failure{.message = std::format("The save backend \"{}\" was removed before it answered.", name)});
        }
    });
    // clang-format on
}

template <typename T> void CloudSaves::Answer<T>::settle(core::Result<T> result) {
    if (std::exchange(answered, true) || owner.isEnded()) {
        return;
    }

    removal.disconnect();
    done(std::move(result));
}

CloudSaves::Backend CloudSaves::find(std::string_view backend) const {
    if (!backends.contains(backend)) {
        throw std::invalid_argument(std::format("No save backend is named \"{}\". Add the plugin that adds it to the app.", backend));
    }

    const auto entry = backends.resolve(backend);
    return {.name = std::string(backend), .client = entry.client, .lifetime = entry.lifetime};
}

// The slot leaves the device as the bytes of its file, which the backend stores as they are.
void CloudSaves::push(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner) {
    Backend found = find(backend);
    auto answer = std::make_shared<Answer<void>>(std::move(done), owner);
    // clang-format off
    std::ignore = saveSlots.exportSlotAsync(slot, [found = std::move(found), slot, answer](core::Result<std::optional<std::string>> exported) {
        if (!exported.isOk()) {
            answer->settle(std::move(exported).getFailure());
            return;
        }

        const std::optional<std::string>& bytes = exported.getValue();
        if (!bytes) {
            answer->settle(core::Failure{.message = std::format("The device holds no save slot \"{}\" to push.", slot)});
            return;
        }

        upload(found, slot, *bytes, answer);
    }, owner);
    // clang-format on
}

void CloudSaves::upload(const Backend& found, const std::string& slot, const std::string& bytes, const std::shared_ptr<Answer<void>>& answer) {
    if (found.lifetime.isEnded()) {
        answer->settle(core::Failure{.message = std::format("The save backend \"{}\" was removed before it answered.", found.name)});
        return;
    }

    Answer<void>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Done&)> uploaded = [answer, name = found.name, slot](const SaveBackendClient::Done& reply) {
        if (core::ContractFailure::isGiven(reply.code, reply.message)) {
            answer->settle(core::ContractFailure::read(reply.code, std::string(reply.message), std::format("The save backend \"{}\" could not store the save slot \"{}\".", name, slot)));
            return;
        }

        answer->settle(core::Result<void>());
    };
    // clang-format on

    try {
        found.client.uploadSlot(slot, std::as_bytes(std::span(bytes)), core::ContractCallback::make(std::move(uploaded)));
    } catch (const core::ContractError& error) {
        answer->settle(core::Failure::from(error));
    }
}

// A slot that the backend lacks leaves the slot of the device as it is, and a download that arrives once the operation failed, such as after the backend left with the storage, imports nothing.
void CloudSaves::pull(std::string_view backend, std::string slot, SaveSlots::ImportPolicy policy, UserStorage::Done<bool> done, core::Lifetime owner) {
    const Backend found = find(backend);
    auto answer = std::make_shared<Answer<bool>>(std::move(done), owner);
    Answer<bool>::watch(answer, found);
    SaveSlots& slots = saveSlots;
    // clang-format off
    std::function<void(const SaveBackendClient::Downloaded&)> downloaded = [answer, name = found.name, slot, policy, owner, &slots](const SaveBackendClient::Downloaded& reply) {
        if (answer->isAnswered()) {
            return;
        }

        if (core::ContractFailure::isGiven(reply.code, reply.message)) {
            answer->settle(core::ContractFailure::read(reply.code, std::string(reply.message), std::format("The save backend \"{}\" could not read the save slot \"{}\".", name, slot)));
            return;
        }

        if (!reply.found) {
            answer->settle(false);
            return;
        }

        std::string bytes(reinterpret_cast<const char*>(reply.bytes.data()), reply.bytes.size());
        importDownload(slots, slot, std::move(bytes), policy, answer, owner);
    };
    // clang-format on

    try {
        found.client.downloadSlot(slot, core::ContractCallback::make(std::move(downloaded)));
    } catch (const core::ContractError& error) {
        answer->settle(core::Failure::from(error));
    }
}

void CloudSaves::importDownload(SaveSlots& slots, const std::string& slot, std::string bytes, SaveSlots::ImportPolicy policy, const std::shared_ptr<Answer<bool>>& answer, const core::Lifetime& owner) {
    // clang-format off
    std::ignore = slots.importSlotAsync(slot, std::move(bytes), policy, [answer](core::Result<bool> imported) { answer->settle(std::move(imported)); }, owner);
    // clang-format on
}

void CloudSaves::listRemote(std::string_view backend, UserStorage::Done<std::vector<std::string>> done, core::Lifetime owner) {
    const Backend found = find(backend);
    auto answer = std::make_shared<Answer<std::vector<std::string>>>(std::move(done), owner);
    Answer<std::vector<std::string>>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Listed&)> listed = [answer, name = found.name](const SaveBackendClient::Listed& reply) {
        if (core::ContractFailure::isGiven(reply.code, reply.message)) {
            answer->settle(core::ContractFailure::read(reply.code, std::string(reply.message), std::format("The save backend \"{}\" could not list its save slots.", name)));
            return;
        }

        if (reply.slots.getKind() != core::Variant::Kind::List) {
            answer->settle(core::Failure{.message = std::format("The save backend \"{}\" listed its save slots in something other than a list of their names.", name)});
            return;
        }

        std::vector<std::string> slots;
        for (const core::Variant& slot : reply.slots.getList()) {
            if (slot.getKind() != core::Variant::Kind::String) {
                answer->settle(core::Failure{.message = std::format("The save backend \"{}\" listed a save slot by something other than its name.", name)});
                return;
            }

            slots.push_back(slot.getString());
        }

        answer->settle(std::move(slots));
    };
    // clang-format on

    try {
        found.client.listSlots(core::ContractCallback::make(std::move(listed)));
    } catch (const core::ContractError& error) {
        answer->settle(core::Failure::from(error));
    }
}

void CloudSaves::removeRemote(std::string_view backend, std::string slot, UserStorage::Done<void> done, core::Lifetime owner) {
    const Backend found = find(backend);
    auto answer = std::make_shared<Answer<void>>(std::move(done), owner);
    Answer<void>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Done&)> removed = [answer, name = found.name, slot](const SaveBackendClient::Done& reply) {
        if (core::ContractFailure::isGiven(reply.code, reply.message)) {
            answer->settle(core::ContractFailure::read(reply.code, std::string(reply.message), std::format("The save backend \"{}\" could not remove the save slot \"{}\".", name, slot)));
            return;
        }

        answer->settle(core::Result<void>());
    };
    // clang-format on

    try {
        found.client.removeSlot(slot, core::ContractCallback::make(std::move(removed)));
    } catch (const core::ContractError& error) {
        answer->settle(core::Failure::from(error));
    }
}

} // namespace haylen::storage
