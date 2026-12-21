// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `f60c982d0cd273d003401f7043c460353683e7146970d7f6764363a2fac58d03`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/ui/LanguageProviderClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.LanguageProvider`, whose object fills the table of the contract with the functions of the class.
class LanguageProviderProvider {
  public:
    virtual ~LanguageProviderProvider() = default;

    LanguageProviderProvider(const LanguageProviderProvider&) = delete;
    LanguageProviderProvider& operator=(const LanguageProviderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LanguageProviderClient getClient() noexcept {
        return LanguageProviderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LanguageProviderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LanguageProviderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void suggest(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void hover(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void signature(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void findActions(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void format(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void diagnose(const LanguageProviderClient::Request& request, HaylenCallback done) = 0;
    virtual void cancel(std::uint64_t id) = 0;

  protected:
    LanguageProviderProvider() = default;

  private:
    static HaylenResult suggestEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "suggest", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "suggest");
            static_cast<LanguageProviderProvider*>(self)->suggest(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult hoverEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "hover", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "hover");
            static_cast<LanguageProviderProvider*>(self)->hover(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult signatureEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "signature", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "signature");
            static_cast<LanguageProviderProvider*>(self)->signature(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult findActionsEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "findActions", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "findActions");
            static_cast<LanguageProviderProvider*>(self)->findActions(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult formatEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "format", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "format");
            static_cast<LanguageProviderProvider*>(self)->format(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult diagnoseEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "diagnose", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&] {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "diagnose");
            static_cast<LanguageProviderProvider*>(self)->diagnose(LanguageProviderClient::Request::fromC(*request), done);
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, uint64_t id, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "cancel", {}}, [&] { static_cast<LanguageProviderProvider*>(self)->cancel(id); });
    }

    [[nodiscard]] static const HaylenUiLanguageProviderTable& getTable() noexcept {
        static constexpr HaylenUiLanguageProviderTable table{.suggest = &LanguageProviderProvider::suggestEntry, .hover = &LanguageProviderProvider::hoverEntry, .signature = &LanguageProviderProvider::signatureEntry, .findActions = &LanguageProviderProvider::findActionsEntry, .format = &LanguageProviderProvider::formatEntry, .diagnose = &LanguageProviderProvider::diagnoseEntry, .cancel = &LanguageProviderProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::ui
