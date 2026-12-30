#pragma once

#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::core {

// The provider of a registry of the contract whose entries code finds by name, such as the transports of the network or the modules of particles, which plugins add under the owners they name. A name starts with the id of a plugin and a dot, and one entry holds a name at a time. Each entry carries a lifetime that ends when it leaves, by `remove` or by the end of its owner, so code that keeps an entry that `resolve` found tells that it left instead of calling an object that is gone.
template <typename Provider, typename Client> class NamedRegistry final : public Provider {
  public:
    // An entry that `resolve` found, with the lifetime that ends when it leaves the registry.
    struct Entry {
        Client client{};
        Lifetime lifetime{};
    };

    // The noun names an entry in the sentences of the failures, such as "transport", the example is a name that the sentence of a wrong name shows, and the advice is the sentence that says what to do about a name that no entry holds.
    NamedRegistry(std::string_view noun, std::string_view example, std::string_view service, std::string_view advice = "Add the plugin that provides it to the app.") : entryNoun(noun), exampleName(example), serviceName(service), missingAdvice(advice) {}

    // Takes the owners of the kernel once the engine starts the plugin that provides the registry.
    void start(LifetimesClient lifetimes) {
        entries.emplace(serviceName, lifetimes);
        entries->setLeaving([this](HaylenHandle handle) { forget(handle); });
    }

    // Calls the function with the name of every entry that joins, and the entry with the lifetime that ends when it leaves, such as a provider that hands its entries to the part of the engine that runs them in the order they joined.
    void setAdding(std::function<void(std::string_view, const Entry&)> value) {
        adding = std::move(value);
    }

    // Removes every entry, which the stop of the plugin needs.
    void stop() noexcept {
        entries.reset();
        names.clear();
    }

    HaylenHandle add(std::string_view name, Client entry, HaylenOwner owner) override {
        requireStarted();
        const std::size_t dot = name.find('.');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The {} \"{}\" needs a name that starts with the id of its plugin and a dot, such as \"{}\".", entryNoun, name, exampleName));
        }

        if (names.contains(name)) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The {} \"{}\" was already added. Each name holds one {}.", entryNoun, name, entryNoun));
        }

        const HaylenHandle handle = entries->add(entry, owner);
        const auto added = names.emplace(std::string(name), Named{.handle = handle, .removal = std::make_unique<LifetimeSource>()}).first;
        if (adding) {
            adding(name, {.client = entry, .lifetime = added->second.removal->getLifetime()});
        }

        return handle;
    }

    void remove(HaylenHandle handle) override {
        requireStarted();
        entries->remove(handle);
    }

    [[nodiscard]] Client find(std::string_view name) override {
        return resolve(name).client;
    }

    // Finds the entry of the name with the lifetime that ends when it leaves. Throws `ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no entry holds.
    [[nodiscard]] Entry resolve(std::string_view name) const {
        requireStarted();
        const auto found = names.find(name);
        if (found == names.end()) {
            throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No {} is named \"{}\". {}", entryNoun, name, missingAdvice));
        }

        return {.client = entries->get(found->second.handle), .lifetime = found->second.removal->getLifetime()};
    }

    // Whether an entry holds the name.
    [[nodiscard]] bool contains(std::string_view name) const {
        requireStarted();
        return names.contains(name);
    }

  private:
    // The handle of a named entry and the source of its lifetime, which ends when the entry leaves.
    struct Named {
        HaylenHandle handle = 0;
        std::unique_ptr<LifetimeSource> removal;
    };

    void requireStarted() const {
        if (!entries) {
            throw std::logic_error(std::format("The service \"{}\" has not started yet. A plugin that uses it in its \"start\" requires it, so it starts after the plugin that provides it.", serviceName));
        }
    }

    // The entry left, by `remove` or by the end of its owner, so its name is free again and its lifetime ends.
    void forget(HaylenHandle handle) {
        std::erase_if(names, [handle](const auto& named) { return named.second.handle == handle; });
    }

    std::string entryNoun;
    std::string exampleName;
    std::string serviceName;
    std::string missingAdvice;
    std::optional<ContractRegistry<Client>> entries;
    std::map<std::string, Named, std::less<>> names;
    std::function<void(std::string_view, const Entry&)> adding;
};

} // namespace haylen::core
