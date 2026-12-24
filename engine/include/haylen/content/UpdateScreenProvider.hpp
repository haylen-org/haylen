// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `c9fd588c2260a3a7a12c8552edeb9f6c846dfc1a4155e350bef0bb5a5d71af8c`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/UpdateScreenClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.UpdateScreen`, whose object fills the table of the contract with the functions of the class.
class UpdateScreenProvider {
  public:
    virtual ~UpdateScreenProvider() = default;

    UpdateScreenProvider(const UpdateScreenProvider&) = delete;
    UpdateScreenProvider& operator=(const UpdateScreenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UpdateScreenClient getClient() noexcept {
        return UpdateScreenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UpdateScreenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UpdateScreenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void show() = 0;
    virtual void update(const UpdateScreenClient::Progress& progress) = 0;
    virtual void render() = 0;
    virtual void hide() noexcept = 0;

  protected:
    UpdateScreenProvider() = default;

  private:
    static HaylenResult showEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreenClient::kName, "show", {}}, [&] { static_cast<UpdateScreenProvider*>(self)->show(); });
    }

    static HaylenResult updateEntry(void* self, const HaylenContentUpdateScreenProgress* progress, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreenClient::kName, "update", {{progress == nullptr ? nullptr : &progress->header, HAYLEN_CONTENT_UPDATE_SCREEN_PROGRESS_TYPE, "haylen.content.UpdateScreen.Progress"}}}, [&] {
            haylen::core::ContractChain::requireKnown(progress->header.next, static_cast<UpdateScreenProvider*>(self)->getKnownChains(), UpdateScreenClient::kName, "update");
            static_cast<UpdateScreenProvider*>(self)->update(UpdateScreenClient::Progress::fromC(*progress));
        });
        // clang-format on
    }

    static HaylenResult renderEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreenClient::kName, "render", {}}, [&] { static_cast<UpdateScreenProvider*>(self)->render(); });
    }

    static void hideEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, UpdateScreenClient::kName, "hide", {}}, [&]() noexcept { static_cast<UpdateScreenProvider*>(self)->hide(); });
    }

    [[nodiscard]] static const HaylenContentUpdateScreenTable& getTable() noexcept {
        static constexpr HaylenContentUpdateScreenTable table{.show = &UpdateScreenProvider::showEntry, .update = &UpdateScreenProvider::updateEntry, .render = &UpdateScreenProvider::renderEntry, .hide = &UpdateScreenProvider::hideEntry};
        return table;
    }
};

} // namespace haylen::content
