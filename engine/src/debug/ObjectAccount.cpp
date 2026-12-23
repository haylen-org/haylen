#include "haylen/debug/ObjectAccount.hpp"

#include <algorithm>
#include <utility>

#include "haylen/debug/ObjectCounter.hpp"

namespace haylen::debug {

ObjectAccount::Scope::Scope(std::shared_ptr<ObjectAccount> account) noexcept : outer(std::exchange(getThreadAccount(), std::move(account))) {}

ObjectAccount::Scope::~Scope() {
    getThreadAccount() = std::move(outer);
}

const std::shared_ptr<ObjectAccount>& ObjectAccount::getCurrent() noexcept {
    return getThreadAccount();
}

std::shared_ptr<ObjectAccount>& ObjectAccount::getThreadAccount() noexcept {
    thread_local std::shared_ptr<ObjectAccount> account;
    return account;
}

void ObjectAccount::add(const ObjectCounter& kind, std::int64_t count, std::int64_t bytes) {
    const std::scoped_lock lock(mutex);
    const auto found = std::ranges::find(slots, &kind, &Slot::kind);
    Slot& slot = found != slots.end() ? *found : slots.emplace_back(Slot{.kind = &kind});
    slot.count += count;
    slot.bytes += bytes;
}

std::vector<ObjectAccount::Entry> ObjectAccount::getEntries() const {
    std::vector<Entry> entries;
    {
        const std::scoped_lock lock(mutex);
        for (const Slot& slot : slots) {
            if (slot.count > 0) {
                entries.push_back({.name = slot.kind->getName(), .count = static_cast<std::uint64_t>(slot.count), .bytes = slot.bytes});
            }
        }
    }

    std::ranges::sort(entries, {}, &Entry::name);
    return entries;
}

} // namespace haylen::debug
