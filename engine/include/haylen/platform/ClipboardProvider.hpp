// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `d0c179047cfd7d3a298c46b685ffac201928072ea2477aae85acddb3248e0fa7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ClipboardProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ClipboardProvider*>(object.self) : nullptr;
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
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "setText", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<ClipboardProvider*>(self)->setText(haylen::core::ContractValues::fromC(text), answer);
        });
        // clang-format on
    }

    static HaylenString getTextEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "getText", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ClipboardProvider*>(self)->getText()); });
    }

    static HaylenResult readTextEntry(void* self, HaylenCallback contents, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ClipboardClient::kName, "readText", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(contents);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<ClipboardProvider*>(self)->readText(contents);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenPlatformClipboardTable& getTable() noexcept {
        static constexpr HaylenPlatformClipboardTable table{.setText = &ClipboardProvider::setTextEntry, .getText = &ClipboardProvider::getTextEntry, .readText = &ClipboardProvider::readTextEntry};
        return table;
    }
};

} // namespace haylen::platform
