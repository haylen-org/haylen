// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `4133ebd3d0b8bfcb66cb4d722549ebfcad3340359f361f5d7c6556b3f27e5ed8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/ClipboardClient.hpp"

namespace haylen::platform {

// The base of an implementation of `haylen.platform.Clipboard`, whose object fills the table of the contract with the functions of the class.
class ClipboardProvider {
  public:
    virtual ~ClipboardProvider() = default;

    ClipboardProvider(const ClipboardProvider&) = delete;
    ClipboardProvider& operator=(const ClipboardProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ClipboardClient getClient() noexcept {
        return ClipboardClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void setText(std::string_view text, HaylenCallback answer) = 0;
    [[nodiscard]] virtual std::string_view getText() noexcept = 0;
    virtual void readText(HaylenCallback contents) = 0;

  protected:
    ClipboardProvider() = default;

  private:
    static HaylenResult setTextEntry(void* self, HaylenString text, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "setText", {}}, [&] { static_cast<ClipboardProvider*>(self)->setText(haylen::core::ContractValues::fromC(text), answer); });
    }

    static HaylenString getTextEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "getText", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ClipboardProvider*>(self)->getText()); });
    }

    static HaylenResult readTextEntry(void* self, HaylenCallback contents, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "readText", {}}, [&] { static_cast<ClipboardProvider*>(self)->readText(contents); });
    }

    [[nodiscard]] static const HaylenPlatformClipboardTable& getTable() noexcept {
        static constexpr HaylenPlatformClipboardTable table{.setText = &ClipboardProvider::setTextEntry, .getText = &ClipboardProvider::getTextEntry, .readText = &ClipboardProvider::readTextEntry};
        return table;
    }
};

} // namespace haylen::platform
