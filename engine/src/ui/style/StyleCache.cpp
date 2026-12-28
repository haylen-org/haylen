#include "haylen/ui/style/StyleCache.hpp"

namespace haylen::ui {

const ResolvedStyle* StyleCache::find(StyleKey key, std::uint64_t revision) noexcept {
    for (Entry& entry : entries) {
        if (entry.valid && entry.key == key && entry.revision == revision) {
            entry.used = ++clock;
            return &entry.style;
        }
    }

    return nullptr;
}

ResolvedStyle& StyleCache::store(StyleKey key, std::uint64_t revision) noexcept {
    Entry* oldest = &entries.front();
    for (Entry& entry : entries) {
        if (!entry.valid) {
            oldest = &entry;
            break;
        }

        if (entry.used < oldest->used) {
            oldest = &entry;
        }
    }

    oldest->key = key;
    oldest->revision = revision;
    oldest->used = ++clock;
    oldest->valid = true;
    return oldest->style;
}

void StyleCache::clearStyles() noexcept {
    for (Entry& entry : entries) {
        entry.valid = false;
    }

    current = false;
}

void StyleCache::clear() noexcept {
    clearStyles();
    rolesCurrent = false;
}

} // namespace haylen::ui
