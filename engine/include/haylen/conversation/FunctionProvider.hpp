// The command "haylen engine contract" generates this file from `engine/contract/conversation.json`, and the digest of the rest of the file is `e607ddbd4f603b6a0f6f47f2f585ce5f59b98ce3a768b1721ecdcd2d38b2b2d9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/conversation/FunctionClient.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::conversation {

// The base of an implementation of `haylen.conversation.Function`, whose object fills the table of the contract with the functions of the class.
class FunctionProvider {
  public:
    virtual ~FunctionProvider() = default;

    FunctionProvider(const FunctionProvider&) = delete;
    FunctionProvider& operator=(const FunctionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FunctionClient getClient() noexcept {
        return FunctionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FunctionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FunctionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const haylen::core::Variant& call(const haylen::core::Variant& arguments) = 0;

  protected:
    FunctionProvider() = default;

  private:
    static HaylenResult callEntry(void* self, HaylenVariant arguments, HaylenVariant* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FunctionClient::kName, "call", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<FunctionProvider*>(self)->call(haylen::core::ContractValues::fromC(arguments))); });
    }

    [[nodiscard]] static const HaylenConversationFunctionTable& getTable() noexcept {
        static constexpr HaylenConversationFunctionTable table{.call = &FunctionProvider::callEntry};
        return table;
    }
};

} // namespace haylen::conversation
