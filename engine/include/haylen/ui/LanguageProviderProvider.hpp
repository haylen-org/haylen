// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `cabe15e56de5a5beb40bc4f0b62e1f42fdc7063d5d60f35909f5a0371a5501ae`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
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

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void suggest(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no suggestions.");
    }
    virtual void hover(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no hints.");
    }
    virtual void signature(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no signatures.");
    }
    virtual void findActions(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no code actions.");
    }
    virtual void format(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language formats no text.");
    }
    virtual void diagnose(const LanguageProviderClient::Request& /*request*/, HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The language gives no diagnostics.");
    }
    virtual void cancel(std::uint64_t /*id*/) {}

  protected:
    LanguageProviderProvider() = default;

  private:
    static HaylenResult suggestEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "suggest", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "suggest");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->suggest(requestValue, done);
        });
        // clang-format on
    }

    static HaylenResult hoverEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "hover", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "hover");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->hover(requestValue, done);
        });
        // clang-format on
    }

    static HaylenResult signatureEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "signature", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "signature");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->signature(requestValue, done);
        });
        // clang-format on
    }

    static HaylenResult findActionsEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "findActions", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "findActions");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->findActions(requestValue, done);
        });
        // clang-format on
    }

    static HaylenResult formatEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "format", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "format");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->format(requestValue, done);
        });
        // clang-format on
    }

    static HaylenResult diagnoseEntry(void* self, const HaylenUiLanguageProviderRequest* request, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LanguageProviderClient::kName, "diagnose", {{request == nullptr ? nullptr : &request->header, HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE, "haylen.ui.LanguageProvider.Request"}}}, [&]() noexcept {
            if (request != nullptr && request->header.type == HAYLEN_UI_LANGUAGE_PROVIDER_REQUEST_TYPE) {
                static_cast<LanguageProviderProvider*>(self)->releaseChain(request->header.next);
            }
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(request->header.next, static_cast<LanguageProviderProvider*>(self)->getKnownChains(), LanguageProviderClient::kName, "diagnose");
            const auto requestValue = LanguageProviderClient::Request::fromC(*request);
            handed.pass();
            static_cast<LanguageProviderProvider*>(self)->diagnose(requestValue, done);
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
