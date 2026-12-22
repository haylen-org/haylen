#pragma once

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::ui {

// The entries of the navigation by name, such as the effects of its transitions and the styles of its presentations and messages: the built-in entries and those that the app and its plugins add. The entry added last for a name answers, so a plugin covers a built-in entry, and the one before it answers again once it leaves.
template <typename T> class NavigationRegistry {
  public:
    // An entry that the navigation holds while it uses it, which answers nothing once it left, so the navigation never asks an entry that its owner removed.
    struct Played {
        std::shared_ptr<const T> entry;
        core::Connection connection;

        [[nodiscard]] const T* get() const noexcept {
            return connection.isConnected() ? entry.get() : nullptr;
        }
    };

    NavigationRegistry(const NavigationRegistry&) = delete;
    NavigationRegistry& operator=(const NavigationRegistry&) = delete;
    ~NavigationRegistry() = default;

    // Adds an entry under a name until the connection is disconnected or its owner ends. Throws `std::invalid_argument` for a missing entry or an empty name.
    [[nodiscard]] core::Connection add(std::string name, std::shared_ptr<const T> entry, core::Lifetime owner) {
        if (entry == nullptr) {
            throw std::invalid_argument(std::format("The {} \"{}\" was added without the object that answers for it.", noun, name));
        }

        if (name.empty()) {
            throw std::invalid_argument(std::format("A {} needs a name, such as \"{}\".", noun, example));
        }

        auto added = std::make_shared<Added>();
        added->owner = std::move(owner);
        entries.push_back({.name = std::move(name), .entry = std::move(entry), .added = added});
        return core::Connection(added);
    }

    // The entry that answers a name, held while the navigation uses it. Throws `std::invalid_argument` for a name that no entry holds.
    [[nodiscard]] Played get(std::string_view name) {
        std::erase_if(entries, [](const Entry& entry) { return !entry.added->isConnected(); });
        for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
            if (entry->name == name) {
                return {.entry = entry->entry, .connection = core::Connection(entry->added)};
            }
        }

        throw std::invalid_argument(std::format("No {} is named \"{}\". {}", noun, name, usage));
    }

    // The entry that answers a name for a moment, such as the frame that asks it, or nothing when no entry holds the name.
    [[nodiscard]] const T* find(std::string_view name) const noexcept {
        for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
            if (entry->name == name && entry->added->isConnected()) {
                return entry->entry.get();
            }
        }

        return nullptr;
    }

  protected:
    // The noun names an entry in the sentences of the failures, the example is a name that the sentence of an empty name shows, and the usage is the sentence that a name that no entry holds ends with.
    NavigationRegistry(std::string_view entryNoun, std::string_view exampleName, std::string_view usageSentence) : noun(entryNoun), example(exampleName), usage(usageSentence) {}

    // Adds an entry that stays for the life of the registry.
    void addBuiltIn(std::string_view name, std::shared_ptr<const T> entry) {
        entries.push_back({.name = std::string(name), .entry = std::move(entry), .added = std::make_shared<Added>()});
    }

  private:
    struct Added final : core::Connection::Link {
        core::Lifetime owner;
        bool connected = true;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool) override {
            throw std::logic_error("An entry of the navigation cannot be blocked. Disconnect it to remove it.");
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }
    };

    struct Entry {
        std::string name;
        std::shared_ptr<const T> entry;
        std::shared_ptr<Added> added;
    };

    std::string noun;
    std::string example;
    std::string usage;
    std::vector<Entry> entries;
};

} // namespace haylen::ui
