#include "io/MountEntries.hpp"

#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"

namespace haylen::io {

// The end of an owner that outlives the entries never reaches them after they went.
MountEntries::~MountEntries() {
    for (auto& entry : entries) {
        entry.second.ending.disconnect();
        unmount(*entry.second.package);
    }
}

HaylenHandle MountEntries::add(std::shared_ptr<const Package> package, const core::Lifetime& owner) {
    const HaylenHandle handle = next++;
    entries.emplace(handle, Entry{.package = std::move(package), .ending = {}});

    // clang-format off
    core::Connection ending = owner.onEnd([this, handle] {
        end(handle);
    });
    // clang-format on

    // An owner that ended already unmounted the package at once.
    const auto added = entries.find(handle);
    if (added != entries.end()) {
        added->second.ending = std::move(ending);
    }

    return handle;
}

void MountEntries::remove(HaylenHandle handle, std::string_view subject) {
    const auto found = entries.find(handle);
    if (found == entries.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("{} was removed or its owner ended.", subject));
    }

    found->second.ending.disconnect();
    end(handle);
}

void MountEntries::end(HaylenHandle handle) {
    const auto found = entries.find(handle);
    if (found == entries.end()) {
        return;
    }

    unmount(*found->second.package);
    entries.erase(found);
}

} // namespace haylen::io
