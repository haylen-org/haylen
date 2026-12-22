// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `a0da1497e18766e01bcf265dd2dd1744f8f026c46ed1935fc737f68386df98a3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/StepTypeClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The base of an implementation of `haylen.conversation.StepType`, whose object fills the table of the contract with the functions of the class.
class StepTypeProvider {
  public:
    virtual ~StepTypeProvider() = default;

    StepTypeProvider(const StepTypeProvider&) = delete;
    StepTypeProvider& operator=(const StepTypeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] StepTypeClient getClient() noexcept {
        return StepTypeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static StepTypeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<StepTypeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& run(const haylen::core::Variant& arguments, const haylen::core::Variant& variables) = 0;

  protected:
    StepTypeProvider() = default;

  private:
    static HaylenResult runEntry(void* self, HaylenVariant arguments, HaylenVariant variables, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, StepTypeClient::kName, "run", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<StepTypeProvider*>(self)->run(haylen::core::ContractValues::fromC(arguments), haylen::core::ContractValues::fromC(variables))); });
    }

    [[nodiscard]] static const HaylenConversationStepTypeTable& getTable() noexcept {
        static constexpr HaylenConversationStepTypeTable table{.run = &StepTypeProvider::runEntry};
        return table;
    }
};

} // namespace haylen::conversation
