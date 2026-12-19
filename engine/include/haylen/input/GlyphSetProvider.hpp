// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `52870ee358d8e3b3f9ccd47babf2d1bebd010c13c19ed146f7dfc45cde2a44ad`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/input/GlyphSetClient.hpp"

namespace haylen::input {

// The base of an implementation of `haylen.input.GlyphSet`, whose object fills the table of the contract with the functions of the class.
class GlyphSetProvider {
  public:
    virtual ~GlyphSetProvider() = default;

    GlyphSetProvider(const GlyphSetProvider&) = delete;
    GlyphSetProvider& operator=(const GlyphSetProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GlyphSetClient getClient() noexcept {
        return GlyphSetClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view find(const GlyphSetClient::Request& request) = 0;

  protected:
    GlyphSetProvider() = default;

  private:
    static HaylenResult findEntry(void* self, const HaylenInputGlyphSetRequest* request, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, GlyphSetClient::kName, "find", {{request == nullptr ? nullptr : &request->header, HAYLEN_INPUT_GLYPH_SET_REQUEST_TYPE, "haylen.input.GlyphSet.Request"}}}, [&] {
            core::ContractChain::requireKnown(request->header.next, static_cast<GlyphSetProvider*>(self)->getKnownChains(), GlyphSetClient::kName, "find");
            *result = core::ContractValues::toC(static_cast<GlyphSetProvider*>(self)->find(GlyphSetClient::Request::fromC(*request)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenInputGlyphSetTable& getTable() noexcept {
        static constexpr HaylenInputGlyphSetTable table{.find = &GlyphSetProvider::findEntry};
        return table;
    }
};

} // namespace haylen::input
