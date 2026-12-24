// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `4f29870cacd7df431b43c83c4bc703508ab7a0161a5fbea2874a42b470720873`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ErrorScreenClient.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.ErrorScreen`, whose object fills the table of the contract with the functions of the class.
class ErrorScreenProvider {
  public:
    virtual ~ErrorScreenProvider() = default;

    ErrorScreenProvider(const ErrorScreenProvider&) = delete;
    ErrorScreenProvider& operator=(const ErrorScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ErrorScreenClient getClient() noexcept {
        return ErrorScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ErrorScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ErrorScreenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void show(const ErrorScreenClient::Error& stopped) = 0;
    virtual void update() = 0;
    virtual void render() = 0;
    virtual void hide() noexcept = 0;

  protected:
    ErrorScreenProvider() = default;

  private:
    static HaylenResult showEntry(void* self, const HaylenCoreErrorScreenError* stopped, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreenClient::kName, "show", {{stopped == nullptr ? nullptr : &stopped->header, HAYLEN_CORE_ERROR_SCREEN_ERROR_TYPE, "haylen.core.ErrorScreen.Error"}}}, [&] {
            core::ContractChain::requireKnown(stopped->header.next, static_cast<ErrorScreenProvider*>(self)->getKnownChains(), ErrorScreenClient::kName, "show");
            static_cast<ErrorScreenProvider*>(self)->show(ErrorScreenClient::Error::fromC(*stopped));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreenClient::kName, "update", {}}, [&] { static_cast<ErrorScreenProvider*>(self)->update(); });
    }

    static HaylenResult renderEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, ErrorScreenClient::kName, "render", {}}, [&] { static_cast<ErrorScreenProvider*>(self)->render(); });
    }

    static void hideEntry(void* self) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, ErrorScreenClient::kName, "hide", {}}, [&]() noexcept { static_cast<ErrorScreenProvider*>(self)->hide(); });
    }

    [[nodiscard]] static const HaylenCoreErrorScreenTable& getTable() noexcept {
        static constexpr HaylenCoreErrorScreenTable table{.show = &ErrorScreenProvider::showEntry, .update = &ErrorScreenProvider::updateEntry, .render = &ErrorScreenProvider::renderEntry, .hide = &ErrorScreenProvider::hideEntry};
        return table;
    }
};

} // namespace haylen::core
