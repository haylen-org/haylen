#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

// The resolved styles of one node by the states and conditions they were resolved for, in storage that keeps its capacity, so a node that goes back to a set of states it had, such as a button that the pointer leaves, finds its style again without resolving or allocating. It also keeps the defaults of the kind of the node and the states and conditions that its style names, for the paint revision of the context they were made in.
class StyleCache final {
  public:
    static constexpr std::size_t kCapacity = 8;

    // Returns the style resolved for the key at the revision, or null.
    [[nodiscard]] const ResolvedStyle* find(StyleKey key, std::uint64_t revision) noexcept;

    // Returns the place for the style of a key at the revision, the entry used longest ago, which the caller resolves into.
    [[nodiscard]] ResolvedStyle& store(StyleKey key, std::uint64_t revision) noexcept;

    // Forgets every style and the defaults, and keeps their storage.
    void clear() noexcept;

    // The defaults of the kind and the names that every layer of the style holds, which the cache keeps for one revision.
    [[nodiscard]] bool isCurrent(std::uint64_t revision) const noexcept {
        return current && defaultsRevision == revision;
    }
    void setCurrent(std::uint64_t revision, StyleKey value) noexcept {
        current = true;
        defaultsRevision = revision;
        keys = value;
    }
    [[nodiscard]] ComponentStyle& getDefaults() noexcept {
        return defaults;
    }
    [[nodiscard]] StyleKey getKeys() const noexcept {
        return keys;
    }

  private:
    struct Entry {
        StyleKey key;
        std::uint64_t revision = 0;
        std::uint64_t used = 0;
        bool valid = false;
        ResolvedStyle style;
    };

    std::array<Entry, kCapacity> entries{};
    std::uint64_t clock = 0;
    ComponentStyle defaults;
    StyleKey keys;
    std::uint64_t defaultsRevision = 0;
    bool current = false;
};

} // namespace haylen::ui
