// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `077993ed61294ec4cc0b3987838ffc9d34abd641aaf0363fb2a1c9738a5c2fc3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/GuiAnchorClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.GuiAnchor`, whose object fills the table of the contract with the functions of the class.
class GuiAnchorProvider {
  public:
    virtual ~GuiAnchorProvider() = default;

    GuiAnchorProvider(const GuiAnchorProvider&) = delete;
    GuiAnchorProvider& operator=(const GuiAnchorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] GuiAnchorClient getClient() noexcept {
        return GuiAnchorClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static GuiAnchorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<GuiAnchorProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual GuiAnchorClient::Spot locate(const GuiAnchorClient::Frame& frame) = 0;
    virtual void release() noexcept = 0;

  protected:
    GuiAnchorProvider() = default;

  private:
    static HaylenResult locateEntry(void* self, const HaylenUiGuiAnchorFrame* frame, HaylenUiGuiAnchorSpot* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, GuiAnchorClient::kName, "locate", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_UI_GUI_ANCHOR_FRAME_TYPE, "haylen.ui.GuiAnchor.Frame"}}}, [&] {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<GuiAnchorProvider*>(self)->getKnownChains(), GuiAnchorClient::kName, "locate");
            *result = GuiAnchorClient::Spot::toC(static_cast<GuiAnchorProvider*>(self)->locate(GuiAnchorClient::Frame::fromC(*frame)));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, GuiAnchorClient::kName, "release", {}}, [&]() noexcept { static_cast<GuiAnchorProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenUiGuiAnchorTable& getTable() noexcept {
        static constexpr HaylenUiGuiAnchorTable table{.locate = &GuiAnchorProvider::locateEntry, .release = &GuiAnchorProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::ui
