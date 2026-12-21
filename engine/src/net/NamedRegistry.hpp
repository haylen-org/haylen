#pragma once

#include <format>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::net {

// The provider of a registry of the network whose entries code finds by name, the transports, the matchmakers and the authenticators that plugins add under the owners they name. A name starts with the id of a plugin and a dot, and one entry holds a name at a time.
template <typename Provider, typename Client> class NamedRegistry final : public Provider {
  public:
    // The noun names an entry in the sentences of the failures, such as "transport", and the example is a name that the sentence of a wrong name shows.
    NamedRegistry(std::string_view noun, std::string_view example, std::string_view service) : entryNoun(noun), exampleName(example), serviceName(service) {}

    // Takes the owners of the kernel once the engine starts the network.
    void start(core::LifetimesClient lifetimes) {
        entries.emplace(serviceName, lifetimes);
    }

    // Removes every entry, which the stop of the network needs.
    void stop() noexcept {
        entries.reset();
        names.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, Client entry, HaylenOwner owner) override {
        core::ContractRegistry<Client>& registry = require();
        const std::size_t dot = name.find('.');
        if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} \"{}\" needs a name that starts with the id of its plugin and a dot, such as \"{}\".", entryNoun, name, exampleName));
        }

        if (findLive(name)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} \"{}\" was already added. Each name holds one {}.", entryNoun, name, entryNoun));
        }

        forgetEnded();
        const HaylenHandle handle = registry.add(entry, owner);
        names.emplace(handle, std::string(name));
        return handle;
    }

    void remove(HaylenHandle handle) override {
        require().remove(handle);
        names.erase(handle);
    }

    [[nodiscard]] Client find(std::string_view name) override {
        const std::optional<Client> found = findLive(name);
        if (!found) {
            throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("No {} is named \"{}\". Add the plugin that provides it to the app.", entryNoun, name));
        }

        return *found;
    }

  private:
    [[nodiscard]] core::ContractRegistry<Client>& require() {
        if (!entries) {
            throw std::logic_error("The network plugin has not started.");
        }

        return *entries;
    }

    // Only the entries that are still added are visited, so the name of an entry whose owner ended finds nothing.
    [[nodiscard]] std::optional<Client> findLive(std::string_view name) {
        std::optional<Client> found;
        // clang-format off
        require().forEach([this, name, &found](HaylenHandle handle, const Client& entry) {
            const auto named = names.find(handle);
            if (named != names.end() && named->second == name) {
                found = entry;
            }
        });
        // clang-format on
        return found;
    }

    // Lets go of the names of the entries whose owners removed them.
    void forgetEnded() {
        std::map<HaylenHandle, std::string> live;
        // clang-format off
        require().forEach([this, &live](HaylenHandle handle, const Client&) {
            live.emplace(handle, names.at(handle));
        });
        // clang-format on
        names = std::move(live);
    }

    std::string entryNoun;
    std::string exampleName;
    std::string serviceName;
    std::optional<core::ContractRegistry<Client>> entries;
    std::map<HaylenHandle, std::string> names;
};

} // namespace haylen::net
