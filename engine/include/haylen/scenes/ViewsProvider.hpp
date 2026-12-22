// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `d6840f27909ba1fefbd9cd1431fbb97193250c58a6243f39f6628f22671bea50`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/ViewsClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.Views`, whose object fills the table of the contract with the functions of the class.
class ViewsProvider {
  public:
    virtual ~ViewsProvider() = default;

    ViewsProvider(const ViewsProvider&) = delete;
    ViewsProvider& operator=(const ViewsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ViewsClient getClient() noexcept {
        return ViewsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ViewsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ViewsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;
    [[nodiscard]] virtual ViewsClient::View beginView(std::uint32_t index) = 0;
    virtual void endView(std::uint32_t index) = 0;

  protected:
    ViewsProvider() = default;

  private:
    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ViewsClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<ViewsProvider*>(self)->getCount(); });
    }

    static HaylenResult beginViewEntry(void* self, uint32_t index, HaylenScenesViewsView* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewsClient::kName, "beginView", {}}, [&] { *result = ViewsClient::View::toC(static_cast<ViewsProvider*>(self)->beginView(index)); });
    }

    static HaylenResult endViewEntry(void* self, uint32_t index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ViewsClient::kName, "endView", {}}, [&] { static_cast<ViewsProvider*>(self)->endView(index); });
    }

    [[nodiscard]] static const HaylenScenesViewsTable& getTable() noexcept {
        static constexpr HaylenScenesViewsTable table{.getCount = &ViewsProvider::getCountEntry, .beginView = &ViewsProvider::beginViewEntry, .endView = &ViewsProvider::endViewEntry};
        return table;
    }
};

} // namespace haylen::scenes
