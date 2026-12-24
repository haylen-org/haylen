#include "MemorySaves.hpp"

#include <format>
#include <utility>

#include <haylen/core/ContractCallback.hpp>
#include <haylen/core/Variant.hpp>
#include <haylen/storage/SaveBackendClient.hpp>

namespace native_demo_plugin {

using haylen::core::ContractCallback;
using haylen::core::Variant;
using haylen::storage::SaveBackendClient;

// An upload that expects no content finds none, and one that expects another content than the stored one lost to another device.
void MemorySaves::uploadSlot(std::string_view slot, std::span<const std::byte> bytes, std::string_view expected, HaylenCallback done) {
    const ContractCallback held(done);
    const auto found = slots.find(slot);
    const std::string_view current = found != slots.end() ? std::string_view(found->second.version) : std::string_view();
    if (current != expected) {
        held.invoke(SaveBackendClient::Done::toC({.code = "conflict", .message = "Another device stored the slot first."}).header);
        return;
    }

    slots.insert_or_assign(std::string(slot), Stored{.version = std::format("upload-{}", ++uploads), .bytes = {bytes.begin(), bytes.end()}});
    held.invoke(SaveBackendClient::Done::toC({}).header);
}

void MemorySaves::downloadSlot(std::string_view slot, HaylenCallback done) {
    const ContractCallback held(done);
    const auto found = slots.find(slot);
    if (found == slots.end()) {
        held.invoke(SaveBackendClient::Downloaded::toC({}).header);
        return;
    }

    held.invoke(SaveBackendClient::Downloaded::toC({.found = true, .bytes = found->second.bytes, .version = found->second.version}).header);
}

void MemorySaves::removeSlot(std::string_view slot, HaylenCallback done) {
    const ContractCallback held(done);
    if (const auto found = slots.find(slot); found != slots.end()) {
        slots.erase(found);
    }

    held.invoke(SaveBackendClient::Done::toC({}).header);
}

void MemorySaves::listSlots(HaylenCallback done) {
    const ContractCallback held(done);
    std::vector<Variant> names;
    names.reserve(slots.size());
    for (const auto& [name, stored] : slots) {
        names.push_back(Variant::fromString(name));
    }

    held.invoke(SaveBackendClient::Listed::toC({.slots = Variant::fromList(std::move(names))}).header);
}

} // namespace native_demo_plugin
