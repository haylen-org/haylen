#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace haylen::core {

// How a registry that holds one entry for each name hands a name over from an owner that retires. The type `Entry` has a `name`, an `owner`, an `isConnected` and a `previous`, the entry whose name it took, which answers again when the entry leaves before it.
class NameSuccession final {
  public:
    template <typename Entry> using Entries = std::map<std::string, std::shared_ptr<Entry>, std::less<>>;

    // Puts the entry under its name, or returns `false` and changes nothing while an entry whose owner does not retire holds the name.
    template <typename Entry> [[nodiscard]] static bool join(Entries<Entry>& entries, std::shared_ptr<Entry> entry) {
        std::shared_ptr<Entry>& place = entries[entry->name];
        std::shared_ptr<Entry> held = findLiving(place);
        if (held != nullptr && !held->owner.isRetiring()) {
            return false;
        }

        // What left on its own before leaves the chain, so it never grows.
        if (held != nullptr) {
            held->previous = findLiving(held->previous);
        }

        entry->previous = std::move(held);
        place = std::move(entry);
        return true;
    }

    // Takes the entry out from under its name, whose caller holds the entry until this returns.
    template <typename Entry> static void leave(Entries<Entry>& entries, const Entry& entry) {
        const auto place = entries.find(entry.name);
        if (place == entries.end()) {
            return;
        }

        std::shared_ptr<Entry>* link = &place->second;
        while (*link != nullptr && link->get() != &entry) {
            link = &(*link)->previous;
        }

        if (*link != nullptr) {
            *link = findLiving(entry.previous);
        }

        if (place->second == nullptr) {
            entries.erase(place);
        }
    }

    // Returns the entry, or the last one before it that lives, or null.
    template <typename Entry> [[nodiscard]] static std::shared_ptr<Entry> findLiving(std::shared_ptr<Entry> entry) {
        while (entry != nullptr && !entry->isConnected()) {
            entry = entry->previous;
        }

        return entry;
    }
};

} // namespace haylen::core
