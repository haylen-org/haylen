#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The values that apps and plugins add under names, such as the font families, the text effects and the icons of rich text, each until its owner ends or its connection is disconnected. The value added last under a name answers it, and the one before it answers again once that one leaves or is blocked. Only the frame thread uses it.
template <typename Value> class NamedStack final {
  public:
    NamedStack() = default;

    NamedStack(const NamedStack&) = delete;
    NamedStack& operator=(const NamedStack&) = delete;

    // Adds a value over the ones of its name. An owner without a source keeps the value until its connection is disconnected.
    Connection add(std::string name, Value value, Lifetime owner) {
        removeEnded();
        auto entry = std::make_shared<Entry>(*this, std::move(name), std::move(value), std::move(owner));
        entries.push_back(entry);
        ++revision;
        return Connection(entry);
    }

    // Tells whether a value holds the name whose owner does not retire, which a registry whose names hold one value each asks before it adds another one.
    [[nodiscard]] bool isHeld(std::string_view name) const noexcept {
        return std::ranges::any_of(entries, [name](const std::shared_ptr<Entry>& entry) { return entry->name == name && entry->isConnected() && !entry->owner.isRetiring(); });
    }

    // Adds a value in the place of the one that the same owner, or none, gave the name, so an owner that adds a name again and again never piles its values up.
    Connection put(std::string name, Value value, Lifetime owner) {
        const auto before = std::ranges::find_if(entries, [&](const std::shared_ptr<Entry>& entry) { return entry->isConnected() && entry->name == name && entry->owner == owner; });
        const std::shared_ptr<Entry> replaced = before != entries.end() ? *before : nullptr;
        Connection connection = add(std::move(name), std::move(value), std::move(owner));
        if (replaced != nullptr) {
            replaced->disconnect();
        }

        return connection;
    }

    // Returns the value that answers the name, which stays until the next call that is not const, or null when none does.
    [[nodiscard]] const Value* find(std::string_view name) const noexcept {
        for (const std::shared_ptr<Entry>& entry : std::views::reverse(entries)) {
            if (entry->name == name && entry->isAnswering()) {
                return &entry->value;
            }
        }

        return nullptr;
    }

    // Returns the value that answers the name of another one once that one leaves, or null when none does.
    [[nodiscard]] const Value* findUnder(const Value& over) const noexcept {
        const auto above = std::ranges::find_if(entries, [&over](const std::shared_ptr<Entry>& entry) { return entry->value == over; });
        if (above == entries.end()) {
            return nullptr;
        }

        for (const std::shared_ptr<Entry>& entry : std::views::reverse(std::ranges::subrange(entries.begin(), above))) {
            if (entry->name == (*above)->name && entry->isAnswering()) {
                return &entry->value;
            }
        }

        return nullptr;
    }

    // Puts a value in the place of another one, with its name, its owner and its connection.
    void replace(const Value& current, Value next) {
        const auto found = std::ranges::find_if(entries, [&current](const std::shared_ptr<Entry>& entry) { return entry->value == current; });
        if (found != entries.end()) {
            (*found)->value = std::move(next);
            ++revision;
        }
    }

    // Returns the names that a value answers, in the order they were first added.
    [[nodiscard]] std::vector<std::string> getNames() const {
        std::vector<std::string> names;
        for (const std::shared_ptr<Entry>& entry : entries) {
            if (entry->isAnswering() && std::ranges::find(names, entry->name) == names.end()) {
                names.push_back(entry->name);
            }
        }

        return names;
    }

    // Grows whenever a name starts or stops answering with a value, so what keeps the values of names takes them again. A value whose owner ended goes and counts here or when another one is added or leaves.
    [[nodiscard]] std::uint64_t getRevision() {
        revision += static_cast<std::uint64_t>(std::ranges::count_if(entries, [](const std::shared_ptr<Entry>& entry) { return entry->connected && entry->owner.isEnded(); }));
        removeEnded();
        return revision;
    }

    // Lets every value go, whose connections then end nothing.
    void clear() noexcept {
        entries.clear();
        ++revision;
    }

  private:
    // A value with the link of its connection.
    struct Entry final : Connection::Link {
        Entry(NamedStack& holder, std::string added, Value kept, Lifetime lifetime) : stack(holder), name(std::move(added)), value(std::move(kept)), owner(std::move(lifetime)) {}

        void disconnect() override {
            if (connected) {
                connected = false;
                ++stack.revision;
                stack.removeEnded();
            }
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool state) override {
            if (blocked != state) {
                blocked = state;
                ++stack.revision;
            }
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
        [[nodiscard]] bool isAnswering() const noexcept {
            return isConnected() && !blocked;
        }

        NamedStack& stack;
        std::string name;
        Value value;
        Lifetime owner;
        bool connected = true;
        bool blocked = false;
    };

    void removeEnded() noexcept {
        std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
    }

    std::vector<std::shared_ptr<Entry>> entries;
    std::uint64_t revision = 0;
};

} // namespace haylen::core
