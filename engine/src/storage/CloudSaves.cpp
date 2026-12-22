#include "haylen/storage/CloudSaves.hpp"

#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <stdexcept>
#include <tuple>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/NamedRegistry.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::storage {

template <typename T> void CloudSaves::Answer<T>::watch(const std::shared_ptr<Answer>& answer, const Backend& backend) {
    // clang-format off
    answer->removal = backend.lifetime.onEnd([living = std::weak_ptr<Answer>(answer), name = backend.name] {
        if (const std::shared_ptr<Answer> waiting = living.lock()) {
            waiting->fail(std::format("The save backend \"{}\" was removed before it answered.", name));
        }
    });
    // clang-format on
}

template <typename T> void CloudSaves::Answer<T>::succeed(T value) {
    if (std::exchange(answered, true) || owner.isEnded()) {
        return;
    }

    removal.disconnect();
    done({.value = std::move(value), .error = {}});
}

template <typename T> void CloudSaves::Answer<T>::fail(std::string message) {
    if (std::exchange(answered, true) || owner.isEnded()) {
        return;
    }

    removal.disconnect();
    done({.value = std::nullopt, .error = std::move(message)});
}

CloudSaves::Backend CloudSaves::find(std::string_view backend) const {
    if (!backends.contains(backend)) {
        throw std::invalid_argument(std::format("No save backend is named \"{}\". Add the plugin that adds it to the app.", backend));
    }

    const auto entry = backends.resolve(backend);
    return {.name = std::string(backend), .client = entry.client, .lifetime = entry.lifetime};
}

// The slot leaves the device as the bytes of its file, which the backend stores as they are.
void CloudSaves::push(std::string_view backend, std::string slot, UserStorage::Done<std::monostate> done, core::Lifetime owner) {
    Backend found = find(backend);
    auto answer = std::make_shared<Answer<std::monostate>>(std::move(done), owner);
    // clang-format off
    std::ignore = saveSlots.exportSlotAsync(slot, [found = std::move(found), slot, answer](core::JobSystem::Result<std::optional<std::string>> exported) {
        if (!exported.isOk()) {
            answer->fail(std::move(exported.error));
            return;
        }

        if (!exported.value->has_value()) {
            answer->fail(std::format("The device holds no save slot \"{}\" to push.", slot));
            return;
        }

        upload(found, slot, **exported.value, answer);
    }, owner);
    // clang-format on
}

void CloudSaves::upload(const Backend& found, const std::string& slot, const std::string& bytes, const std::shared_ptr<Answer<std::monostate>>& answer) {
    if (found.lifetime.isEnded()) {
        answer->fail(std::format("The save backend \"{}\" was removed before it answered.", found.name));
        return;
    }

    Answer<std::monostate>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Done&)> uploaded = [answer, name = found.name, slot](const SaveBackendClient::Done& reply) {
        if (!reply.message.empty()) {
            answer->fail(std::format("The save backend \"{}\" could not store the save slot \"{}\". {}", name, slot, reply.message));
            return;
        }

        answer->succeed({});
    };
    // clang-format on

    try {
        found.client.uploadSlot(slot, std::as_bytes(std::span(bytes)), core::ContractCallback::make(std::move(uploaded)));
    } catch (const core::ContractError& error) {
        answer->fail(error.what());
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

        if (!reply.message.empty()) {
            answer->fail(std::format("The save backend \"{}\" could not read the save slot \"{}\". {}", name, slot, reply.message));
            return;
        }

        if (!reply.found) {
            answer->succeed(false);
            return;
        }

        std::string bytes(reinterpret_cast<const char*>(reply.bytes.data()), reply.bytes.size());
        importDownload(slots, slot, std::move(bytes), policy, answer, owner);
    };
    // clang-format on

    try {
        found.client.downloadSlot(slot, core::ContractCallback::make(std::move(downloaded)));
    } catch (const core::ContractError& error) {
        answer->fail(error.what());
    }
}

void CloudSaves::importDownload(SaveSlots& slots, const std::string& slot, std::string bytes, SaveSlots::ImportPolicy policy, const std::shared_ptr<Answer<bool>>& answer, const core::Lifetime& owner) {
    // clang-format off
    std::ignore = slots.importSlotAsync(slot, std::move(bytes), policy, [answer](core::JobSystem::Result<bool> imported) {
        if (!imported.isOk()) {
            answer->fail(std::move(imported.error));
            return;
        }

        answer->succeed(*imported.value);
    }, owner);
    // clang-format on
}

void CloudSaves::listRemote(std::string_view backend, UserStorage::Done<std::vector<std::string>> done, core::Lifetime owner) {
    const Backend found = find(backend);
    auto answer = std::make_shared<Answer<std::vector<std::string>>>(std::move(done), owner);
    Answer<std::vector<std::string>>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Listed&)> listed = [answer, name = found.name](const SaveBackendClient::Listed& reply) {
        if (!reply.message.empty()) {
            answer->fail(std::format("The save backend \"{}\" could not list its save slots. {}", name, reply.message));
            return;
        }

        if (reply.slots.getKind() != core::Variant::Kind::List) {
            answer->fail(std::format("The save backend \"{}\" listed its save slots in something other than a list of their names.", name));
            return;
        }

        std::vector<std::string> slots;
        for (const core::Variant& slot : reply.slots.getList()) {
            if (slot.getKind() != core::Variant::Kind::String) {
                answer->fail(std::format("The save backend \"{}\" listed a save slot by something other than its name.", name));
                return;
            }

            slots.push_back(slot.getString());
        }

        answer->succeed(std::move(slots));
    };
    // clang-format on

    try {
        found.client.listSlots(core::ContractCallback::make(std::move(listed)));
    } catch (const core::ContractError& error) {
        answer->fail(error.what());
    }
}

void CloudSaves::removeRemote(std::string_view backend, std::string slot, UserStorage::Done<std::monostate> done, core::Lifetime owner) {
    const Backend found = find(backend);
    auto answer = std::make_shared<Answer<std::monostate>>(std::move(done), owner);
    Answer<std::monostate>::watch(answer, found);
    // clang-format off
    std::function<void(const SaveBackendClient::Done&)> removed = [answer, name = found.name, slot](const SaveBackendClient::Done& reply) {
        if (!reply.message.empty()) {
            answer->fail(std::format("The save backend \"{}\" could not remove the save slot \"{}\". {}", name, slot, reply.message));
            return;
        }

        answer->succeed({});
    };
    // clang-format on

    try {
        found.client.removeSlot(slot, core::ContractCallback::make(std::move(removed)));
    } catch (const core::ContractError& error) {
        answer->fail(error.what());
    }
}

} // namespace haylen::storage
