#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/ui/Style.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/StyleKey.hpp"

namespace haylen::ui {

// The resolved styles of one node by the states and conditions they were resolved for, each in storage that comes with the first style it holds and then stays, so a node that never changes its state holds one style, and a node that goes back to a set of states it had, such as a button that the pointer leaves, finds its style again without resolving or allocating. It also keeps the defaults of the kind of the node, the states and conditions that its style names and the theme roles that its layers set, for the paint revision of the context they were made in.
class StyleCache final {
  public:
    static constexpr std::size_t kCapacity = 8;

    // Returns the style resolved for the key at the revision, or null.
    [[nodiscard]] const ResolvedStyle* find(StyleKey key, std::uint64_t revision) noexcept;

    // Returns the place for the style of a key at the revision, the entry used longest ago, which the caller resolves into.
    [[nodiscard]] ResolvedStyle& store(StyleKey key, std::uint64_t revision);

    // Forgets every style and the defaults, and keeps their storage.
    void clearStyles() noexcept;

    // Forgets the theme roles too, which stay in place until the node reads its layers again, so it tells whether they changed.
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

    // The theme roles that the layers of the node set, in the order they apply, which the cache keeps for one revision.
    [[nodiscard]] bool hasCurrentRoles(std::uint64_t revision) const noexcept {
        return rolesCurrent && rolesRevision == revision;
    }
    void setCurrentRoles(std::uint64_t revision) noexcept {
        rolesCurrent = true;
        rolesRevision = revision;
    }
    [[nodiscard]] std::vector<std::shared_ptr<const Style>>& getRoles() noexcept {
        return roles;
    }

  private:
    struct Entry {
        StyleKey key;
        std::uint64_t revision = 0;
        std::uint64_t used = 0;
        bool valid = false;
        std::unique_ptr<ResolvedStyle> style;
    };

    std::array<Entry, kCapacity> entries{};
    std::uint64_t clock = 0;
    ComponentStyle defaults;
    StyleKey keys;
    std::uint64_t defaultsRevision = 0;
    bool current = false;
    std::vector<std::shared_ptr<const Style>> roles;
    std::uint64_t rolesRevision = 0;
    bool rolesCurrent = false;
};

} // namespace haylen::ui
