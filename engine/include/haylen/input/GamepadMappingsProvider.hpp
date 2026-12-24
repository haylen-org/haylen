// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `6f76ff7c46e7d6e0f735ec8c0219e1305062e619d998455b18d26097d7dc5a50`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/GamepadMappingsClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.GamepadMappings`, whose object fills the table of the contract with the functions of the class.
class GamepadMappingsProvider {
  public:
    virtual ~GamepadMappingsProvider() = default;

    GamepadMappingsProvider(const GamepadMappingsProvider&) = delete;
    GamepadMappingsProvider& operator=(const GamepadMappingsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GamepadMappingsClient getClient() noexcept {
        return GamepadMappingsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GamepadMappingsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GamepadMappingsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t add(const GamepadMappingsClient::Mapping& mapping, HaylenOwner owner) = 0;
    virtual void remove(std::uint32_t mapping) noexcept = 0;

  protected:
    GamepadMappingsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, const HaylenInputGamepadMappingsMapping* mapping, HaylenOwner owner, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GamepadMappingsClient::kName, "add", {{mapping == nullptr ? nullptr : &mapping->header, HAYLEN_INPUT_GAMEPAD_MAPPINGS_MAPPING_TYPE, "haylen.input.GamepadMappings.Mapping"}}}, [&] {
            haylen::core::ContractChain::requireKnown(mapping->header.next, static_cast<GamepadMappingsProvider*>(self)->getKnownChains(), GamepadMappingsClient::kName, "add");
            *result = static_cast<GamepadMappingsProvider*>(self)->add(GamepadMappingsClient::Mapping::fromC(*mapping), owner);
        });
        // clang-format on
    }

    static void removeEntry(void* self, uint32_t mapping) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GamepadMappingsClient::kName, "remove", {}}, [&]() noexcept { static_cast<GamepadMappingsProvider*>(self)->remove(mapping); });
    }

    [[nodiscard]] static const HaylenInputGamepadMappingsTable& getTable() noexcept {
        static constexpr HaylenInputGamepadMappingsTable table{.add = &GamepadMappingsProvider::addEntry, .remove = &GamepadMappingsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::input
