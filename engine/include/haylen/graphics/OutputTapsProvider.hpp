// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `710e01e1cfdc4daf9ebe5f031f134db841038bc42c8394ba7362d440a1339673`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/OutputTapClient.hpp"
#include "haylen/graphics/OutputTapsClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.OutputTaps`, whose object fills the table of the contract with the functions of the class.
class OutputTapsProvider {
  public:
    virtual ~OutputTapsProvider() = default;

    OutputTapsProvider(const OutputTapsProvider&) = delete;
    OutputTapsProvider& operator=(const OutputTapsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] OutputTapsClient getClient() noexcept {
        return OutputTapsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static OutputTapsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<OutputTapsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] OutputTapsClient getInner() const noexcept {
        return OutputTapsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(OutputTapClient tap, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle tap) = 0;

  protected:
    OutputTapsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenObject tap, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, OutputTapsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<OutputTapClient>(tap, OutputTapsClient::kName, "add", "tap");
            haylen::core::ContractArguments::requireOwner(owner, OutputTapsClient::kName, "add", "owner");
            *result = static_cast<OutputTapsProvider*>(self)->add(OutputTapClient(tap), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle tap, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, OutputTapsClient::kName, "remove", {}}, [&] { static_cast<OutputTapsProvider*>(self)->remove(tap); });
    }

    [[nodiscard]] static const HaylenGraphicsOutputTapsTable& getTable() noexcept {
        static constexpr HaylenGraphicsOutputTapsTable table{.add = &OutputTapsProvider::addEntry, .remove = &OutputTapsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics
