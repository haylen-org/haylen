// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `428cced460f3d978cf82a04d92d00cc301c05e571933d8061ac252d097365f73`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/content/UpdateScreenClient.hpp"
#include "haylen/content/UpdateScreensClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.UpdateScreens`, whose object fills the table of the contract with the functions of the class.
class UpdateScreensProvider {
  public:
    virtual ~UpdateScreensProvider() = default;

    UpdateScreensProvider(const UpdateScreensProvider&) = delete;
    UpdateScreensProvider& operator=(const UpdateScreensProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] UpdateScreensClient getClient() noexcept {
        return UpdateScreensClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static UpdateScreensProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<UpdateScreensProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(UpdateScreenClient screen, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle screen) = 0;
    virtual void perform(UpdateScreensClient::Action action) = 0;

  protected:
    UpdateScreensProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject screen, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreensClient::kName, "add", {}}, [&] { *result = static_cast<UpdateScreensProvider*>(self)->add(UpdateScreenClient(screen), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle screen, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreensClient::kName, "remove", {}}, [&] { static_cast<UpdateScreensProvider*>(self)->remove(screen); });
    }

    static HaylenResult performEntry(void* self, uint32_t action, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, UpdateScreensClient::kName, "perform", {}}, [&] { static_cast<UpdateScreensProvider*>(self)->perform(static_cast<UpdateScreensClient::Action>(action)); });
    }

    [[nodiscard]] static const HaylenContentUpdateScreensTable& getTable() noexcept {
        static constexpr HaylenContentUpdateScreensTable table{.add = &UpdateScreensProvider::addEntry, .remove = &UpdateScreensProvider::removeEntry, .perform = &UpdateScreensProvider::performEntry};
        return table;
    }
};

} // namespace haylen::content
