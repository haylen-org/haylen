// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `6d31e32881a370cdada8fbc1631d71de89c10bcc754569197931f9cf9a8c5f9a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.PresentationStyle`, whose object fills the table of the contract with the functions of the class.
class PresentationStyleProvider {
  public:
    virtual ~PresentationStyleProvider() = default;

    PresentationStyleProvider(const PresentationStyleProvider&) = delete;
    PresentationStyleProvider& operator=(const PresentationStyleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PresentationStyleClient getClient() noexcept {
        return PresentationStyleClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PresentationStyleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PresentationStyleProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual PresentationStyleClient::Traits describe() = 0;
    [[nodiscard]] virtual std::string_view adapt(const PresentationStyleClient::Frame& frame) = 0;
    [[nodiscard]] virtual PresentationStyleClient::Layout layout(const PresentationStyleClient::Frame& frame) = 0;

  protected:
    PresentationStyleProvider() = default;

  private:
    static HaylenResult describeEntry(void* self, HaylenUiPresentationStyleTraits* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresentationStyleClient::kName, "describe", {}}, [&] { *result = PresentationStyleClient::Traits::toC(static_cast<PresentationStyleProvider*>(self)->describe()); });
    }

    static HaylenResult adaptEntry(void* self, const HaylenUiPresentationStyleFrame* frame, HaylenString* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresentationStyleClient::kName, "adapt", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_UI_PRESENTATION_STYLE_FRAME_TYPE, "haylen.ui.PresentationStyle.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<PresentationStyleProvider*>(self)->getKnownChains(), PresentationStyleClient::kName, "adapt");
            *result = haylen::core::ContractValues::toC(static_cast<PresentationStyleProvider*>(self)->adapt(PresentationStyleClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    static HaylenResult layoutEntry(void* self, const HaylenUiPresentationStyleFrame* frame, HaylenUiPresentationStyleLayout* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PresentationStyleClient::kName, "layout", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_UI_PRESENTATION_STYLE_FRAME_TYPE, "haylen.ui.PresentationStyle.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<PresentationStyleProvider*>(self)->getKnownChains(), PresentationStyleClient::kName, "layout");
            *result = PresentationStyleClient::Layout::toC(static_cast<PresentationStyleProvider*>(self)->layout(PresentationStyleClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiPresentationStyleTable& getTable() noexcept {
        static constexpr HaylenUiPresentationStyleTable table{.describe = &PresentationStyleProvider::describeEntry, .adapt = &PresentationStyleProvider::adaptEntry, .layout = &PresentationStyleProvider::layoutEntry};
        return table;
    }
};

} // namespace haylen::ui
