// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `3fc85e743f2107765db23195dd5844ddf30ad588b924fdfc410312b9fd301509`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/input/FilterClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.Filter`, whose object fills the table of the contract with the functions of the class.
class FilterProvider {
  public:
    virtual ~FilterProvider() = default;

    FilterProvider(const FilterProvider&) = delete;
    FilterProvider& operator=(const FilterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FilterClient getClient() noexcept {
        return FilterClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool filter(const FilterClient::Input& input) = 0;

  protected:
    FilterProvider() = default;

  private:
    static HaylenResult filterEntry(void* self, const HaylenInputFilterInput* input, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, FilterClient::kName, "filter", {{input == nullptr ? nullptr : &input->header, HAYLEN_INPUT_FILTER_INPUT_TYPE, "haylen.input.Filter.Input"}}}, [&] {
            core::ContractChain::requireKnown(input->header.next, static_cast<FilterProvider*>(self)->getKnownChains(), FilterClient::kName, "filter");
            *result = static_cast<FilterProvider*>(self)->filter(FilterClient::Input::fromC(*input));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputFilterTable& getTable() noexcept {
        static constexpr HaylenInputFilterTable table{.filter = &FilterProvider::filterEntry};
        return table;
    }
};

} // namespace haylen::input
