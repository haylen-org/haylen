// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `70f603fdf0071a773645ca913e1e05cce9aa9ed02fdd442f58d23e84170446c9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.ComponentChildren`, whose object fills the table of the contract with the functions of the class.
class ComponentChildrenProvider {
  public:
    virtual ~ComponentChildrenProvider() = default;

    ComponentChildrenProvider(const ComponentChildrenProvider&) = delete;
    ComponentChildrenProvider& operator=(const ComponentChildrenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentChildrenClient getClient() noexcept {
        return ComponentChildrenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentChildrenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentChildrenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t getCount() noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 measure(std::uint32_t index, haylen::math::Vec2 available) = 0;
    virtual void place(std::uint32_t index, haylen::math::Rect2D bounds) = 0;

  protected:
    ComponentChildrenProvider() = default;

  private:
    static uint32_t getCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ComponentChildrenClient::kName, "getCount", {}}, [&]() noexcept { return static_cast<ComponentChildrenProvider*>(self)->getCount(); });
    }

    static HaylenResult measureEntry(void* self, uint32_t index, HaylenVec2 available, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentChildrenClient::kName, "measure", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<ComponentChildrenProvider*>(self)->measure(index, haylen::core::ContractValues::fromC(available))); });
    }

    static HaylenResult placeEntry(void* self, uint32_t index, HaylenRect bounds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentChildrenClient::kName, "place", {}}, [&] { static_cast<ComponentChildrenProvider*>(self)->place(index, haylen::core::ContractValues::fromC(bounds)); });
    }

    [[nodiscard]] static const HaylenUiComponentChildrenTable& getTable() noexcept {
        static constexpr HaylenUiComponentChildrenTable table{.getCount = &ComponentChildrenProvider::getCountEntry, .measure = &ComponentChildrenProvider::measureEntry, .place = &ComponentChildrenProvider::placeEntry};
        return table;
    }
};

} // namespace haylen::ui
