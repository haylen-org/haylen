// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `ed84bf1be87765cedf2804c8a34b9d8488a915f90b14d4f558ee301240de4fc3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/text/EffectClient.hpp"
#include "haylen/text/EffectParametersClient.hpp"

namespace haylen::text {

// The base of an implementation of `haylen.text.Effect`, whose object fills the table of the contract with the functions of the class.
class EffectProvider {
  public:
    virtual ~EffectProvider() = default;

    EffectProvider(const EffectProvider&) = delete;
    EffectProvider& operator=(const EffectProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectClient getClient() noexcept {
        return EffectClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void apply(const EffectClient::Run& run, EffectParametersClient parameters) = 0;

  protected:
    EffectProvider() = default;

  private:
    static HaylenResult applyEntry(void* self, const HaylenTextEffectRun* run, HaylenObject parameters, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectClient::kName, "apply", {{run == nullptr ? nullptr : &run->header, HAYLEN_TEXT_EFFECT_RUN_TYPE, "haylen.text.Effect.Run"}}}, [&] {
            haylen::core::ContractChain::requireKnown(run->header.next, static_cast<EffectProvider*>(self)->getKnownChains(), EffectClient::kName, "apply");
            haylen::core::ContractArguments::require(parameters, EffectClient::kName, "apply", "parameters");
            static_cast<EffectProvider*>(self)->apply(EffectClient::Run::fromC(*run), EffectParametersClient(parameters));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenTextEffectTable& getTable() noexcept {
        static constexpr HaylenTextEffectTable table{.apply = &EffectProvider::applyEntry};
        return table;
    }
};

} // namespace haylen::text
