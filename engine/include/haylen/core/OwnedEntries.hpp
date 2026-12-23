#pragma once

#include <algorithm>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The entries that apps and plugins add by name to a registry while the app runs, such as the component types of nodes and the component kinds of the UI, each until its connection disconnects or its owner ends. A hot reload runs the new code of a module before what the old code added ends, so an entry that a reload adds under the name of one that lives waits for it to leave and takes its place, and a reload that fails changes nothing. The type `Entry` has a `getName`.
template <typename Entry> class OwnedEntries final {
  public:
    // The registry that holds the entries, which outlives them.
    class Holder {
      public:
        // Puts the entry in the registry. Throws `std::invalid_argument` for a name that another entry holds.
        virtual void addEntry(const std::shared_ptr<Entry>& entry) = 0;

        // Takes the entry out of the registry with everything that it made there.
        virtual void removeEntry(const Entry& entry) = 0;

        // Moves the definition of the entry that a hot reload added into the one that holds its name, which goes on in its place with everything that it made. Returns `false` when the held entry cannot go on, which then leaves before the added one joins.
        virtual bool takeOver(Entry& held, Entry& added) = 0;

      protected:
        ~Holder() = default;
    };

    explicit OwnedEntries(Holder& registry) noexcept : holder(registry) {}
    ~OwnedEntries() {
        release(waiting);
        release(owned);
    }

    OwnedEntries(const OwnedEntries&) = delete;
    OwnedEntries& operator=(const OwnedEntries&) = delete;

    Connection add(std::shared_ptr<Entry> entry, const Lifetime& owner) {
        const bool waits = entry != nullptr && canWait(entry->getName());
        if (!waits) {
            holder.addEntry(entry);
        }

        // An owner that ended already takes the entry out at once.
        auto link = std::make_shared<Link>(*this, std::move(entry));
        (waits ? waiting : owned).push_back(link);
        if (owner.hasOwner()) {
            // clang-format off
            link->ownerEnd = owner.onEnd([weak = std::weak_ptr<Link>(link)] {
                if (const std::shared_ptr<Link> held = weak.lock()) {
                    held->disconnect();
                }
            });
            // clang-format on
        }

        return Connection(link);
    }

    // A hot reload runs its code from here until `endReload`.
    void beginReload() noexcept {
        reloading = true;
    }
    [[nodiscard]] bool isReloading() const noexcept {
        return reloading;
    }

    // Whether an entry of the name would wait for the one that holds it, which only the first that a hot reload adds does.
    [[nodiscard]] bool canWait(std::string_view name) const {
        return reloading && find(owned, name) != owned.end() && find(waiting, name) == waiting.end();
    }

    // Ends the hot reload and calls `refuse` with every entry that still waits, whose name belongs to an entry that did not leave.
    template <typename Refuse> void endReload(Refuse refuse) {
        if (!reloading) {
            return;
        }

        reloading = false;
        const Links refused = std::exchange(waiting, {});
        release(refused);
        for (const std::shared_ptr<Link>& link : refused) {
            refuse(std::as_const(*link->entry));
        }
    }

    // Takes every entry out of the registry, whose connections then end nothing.
    void clear() {
        reloading = false;
        release(std::exchange(waiting, {}));
        const Links leaving = std::exchange(owned, {});
        release(leaving);
        for (const std::shared_ptr<Link>& link : leaving) {
            holder.removeEntry(*link->entry);
        }
    }

  private:
    // An entry until it leaves. Blocking it changes nothing, since its registry decides when it works.
    class Link final : public Connection::Link {
      public:
        Link(OwnedEntries& registry, std::shared_ptr<Entry> added) noexcept : entries(&registry), entry(std::move(added)) {}

        void disconnect() override {
            OwnedEntries* const registry = std::exchange(entries, nullptr);
            if (registry != nullptr) {
                ownerEnd.disconnect();
                registry->remove(*this);
            }
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return entries != nullptr;
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

      private:
        friend class OwnedEntries;

        OwnedEntries* entries;
        std::shared_ptr<Entry> entry;
        Connection ownerEnd;
        bool blocked = false;
    };

    using Links = std::vector<std::shared_ptr<Link>>;

    [[nodiscard]] static auto find(const Links& links, std::string_view name) {
        return std::ranges::find_if(links, [name](const std::shared_ptr<Link>& link) { return link->entry->getName() == name; });
    }

    static void release(const Links& links) {
        for (const std::shared_ptr<Link>& link : links) {
            link->entries = nullptr;
            link->ownerEnd.disconnect();
        }
    }

    // The link goes last, since it holds the entry that the registry lets go of, and the caller of `Link::disconnect` holds the link until it returns.
    void remove(Link& link) {
        // clang-format off
        const auto isLink = [&link](const std::shared_ptr<Link>& held) {
            return held.get() == &link;
        };
        // clang-format on
        if (std::erase_if(waiting, isLink) != 0) {
            return;
        }

        std::shared_ptr<Link> successor;
        if (const auto found = find(waiting, link.entry->getName()); found != waiting.end()) {
            successor = *found;
            waiting.erase(found);
            owned.push_back(successor);
        }

        // The entry that goes on stays in the registry, and the link of the added one holds it from here on.
        if (successor && holder.takeOver(*link.entry, *successor->entry)) {
            successor->entry = link.entry;
            std::erase_if(owned, isLink);
            return;
        }

        holder.removeEntry(*link.entry);
        if (successor && successor->isConnected()) {
            holder.addEntry(successor->entry);
        }

        std::erase_if(owned, isLink);
    }

    Holder& holder;
    Links owned;

    // The entries that the hot reload added under the names of entries that have yet to leave.
    Links waiting;
    bool reloading = false;
};

} // namespace haylen::core
