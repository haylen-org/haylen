#include "haylen/input/GlyphSets.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace haylen::input {

core::Connection GlyphSets::add(GlyphSet set, core::Lifetime owner) {
    auto entry = std::make_shared<Entry>();
    entry->set = std::move(set);
    entry->owner = std::move(owner);
    entries.push_back(entry);
    return core::Connection(entry);
}

// The sets answer from the one added last. The sets that ended leave before the sets answer, and a set that one of them adds while they answer joins the next request.
std::string GlyphSets::find(const Request& request) {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    for (std::size_t index = entries.size(); index > 0; --index) {
        const std::shared_ptr<Entry> entry = entries[index - 1];
        if (!entry->isConnected() || entry->isBlocked()) {
            continue;
        }

        std::string glyph = entry->set(request);
        if (!glyph.empty()) {
            return glyph;
        }
    }

    return {};
}

} // namespace haylen::input
