// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `c722d73152cabc11784ed28a75427fbd28ede7d72aee6222ca97d1e701af3a00`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/UsersClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Users`, whose object fills the table of the contract with the functions of the class.
class UsersProvider {
  public:
    virtual ~UsersProvider() = default;

    UsersProvider(const UsersProvider&) = delete;
    UsersProvider& operator=(const UsersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UsersClient getClient() noexcept {
        return UsersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UsersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UsersProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] UsersClient getInner() const noexcept {
        return UsersClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual std::uint32_t add(const UsersClient::Pairing& pairing, HaylenOwner owner) = 0;
    virtual void pair(std::uint32_t user, const UsersClient::Pairing& pairing) = 0;
    virtual void remove(std::uint32_t user) noexcept = 0;
    [[nodiscard]] virtual std::uint32_t getGamepadUser(std::uint32_t gamepad) noexcept = 0;
    [[nodiscard]] virtual bool isLost(std::uint32_t user) = 0;

  protected:
    UsersProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenInputUsersPairing* pairing, HaylenOwner owner, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UsersClient::kName, "add", {{pairing == nullptr ? nullptr : &pairing->header, HAYLEN_INPUT_USERS_PAIRING_TYPE, "haylen.input.Users.Pairing"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pairing->header.next, static_cast<UsersProvider*>(self)->getKnownChains(), UsersClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, UsersClient::kName, "add", "owner");
            *result = static_cast<UsersProvider*>(self)->add(UsersClient::Pairing::fromC(*pairing), owner);
        });
        // clang-format on
    }

    static HaylenResult pairEntry(void* self, uint32_t user, const HaylenInputUsersPairing* pairing, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UsersClient::kName, "pair", {{pairing == nullptr ? nullptr : &pairing->header, HAYLEN_INPUT_USERS_PAIRING_TYPE, "haylen.input.Users.Pairing"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pairing->header.next, static_cast<UsersProvider*>(self)->getKnownChains(), UsersClient::kName, "pair");
            static_cast<UsersProvider*>(self)->pair(user, UsersClient::Pairing::fromC(*pairing));
        });
        // clang-format on
    }

    static void removeEntry(void* self, uint32_t user) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UsersClient::kName, "remove", {}}, [&]() noexcept { static_cast<UsersProvider*>(self)->remove(user); });
    }

    static uint32_t getGamepadUserEntry(void* self, uint32_t gamepad) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UsersClient::kName, "getGamepadUser", {}}, [&]() noexcept { return static_cast<UsersProvider*>(self)->getGamepadUser(gamepad); });
    }

    static HaylenResult isLostEntry(void* self, uint32_t user, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UsersClient::kName, "isLost", {}}, [&] { *result = static_cast<UsersProvider*>(self)->isLost(user); });
    }

    [[nodiscard]] static const HaylenInputUsersTable& getTable() noexcept {
        static constexpr HaylenInputUsersTable table{.add = &UsersProvider::addEntry, .pair = &UsersProvider::pairEntry, .remove = &UsersProvider::removeEntry, .getGamepadUser = &UsersProvider::getGamepadUserEntry, .isLost = &UsersProvider::isLostEntry};
        return table;
    }
};

} // namespace haylen::input
