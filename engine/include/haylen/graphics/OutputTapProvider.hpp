// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `caf95ff9908730e7afb113a9c3e13316991098cbae7de405aaa31f3bc38d68d0`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/OutputTapClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.OutputTap`, whose object fills the table of the contract with the functions of the class.
class OutputTapProvider {
  public:
    virtual ~OutputTapProvider() = default;

    OutputTapProvider(const OutputTapProvider&) = delete;
    OutputTapProvider& operator=(const OutputTapProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] OutputTapClient getClient() noexcept {
        return OutputTapClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static OutputTapProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<OutputTapProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void tap(const OutputTapClient::Image& image) = 0;

  protected:
    OutputTapProvider() = default;

  private:
    static HaylenResult tapEntry(void* self, const HaylenGraphicsOutputTapImage* image, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, OutputTapClient::kName, "tap", {{image == nullptr ? nullptr : &image->header, HAYLEN_GRAPHICS_OUTPUT_TAP_IMAGE_TYPE, "haylen.graphics.OutputTap.Image"}}}, [&] {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<OutputTapProvider*>(self)->getKnownChains(), OutputTapClient::kName, "tap");
            static_cast<OutputTapProvider*>(self)->tap(OutputTapClient::Image::fromC(*image));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphicsOutputTapTable& getTable() noexcept {
        static constexpr HaylenGraphicsOutputTapTable table{.tap = &OutputTapProvider::tapEntry};
        return table;
    }
};

} // namespace haylen::graphics
