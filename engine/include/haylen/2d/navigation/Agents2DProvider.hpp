// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `8eed0e3ae0b19dccda6eef9d0d696afe6a217836dc8694407c576559e3348db7`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/navigation/Agents2DClient.hpp"
#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.Agents2D`, whose object fills the table of the contract with the functions of the class.
class Agents2DProvider {
  public:
    virtual ~Agents2DProvider() = default;

    Agents2DProvider(const Agents2DProvider&) = delete;
    Agents2DProvider& operator=(const Agents2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Agents2DClient getClient() noexcept {
        return Agents2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Agents2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Agents2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Agents2DClient getInner() const noexcept {
        return Agents2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) = 0;
    virtual void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 velocity) = 0;
    virtual void stop(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual bool completeLink(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual Agents2DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts2D& filter) = 0;
    [[nodiscard]] virtual AreaCosts2D getFilter(std::uint64_t tree, std::uint64_t node) = 0;

  protected:
    Agents2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult walkToEntry(void* self, uint64_t tree, uint64_t node, HaylenVec2 point, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "walkTo", {}}, [&] { *result = static_cast<Agents2DProvider*>(self)->walkTo(tree, node, haylen::core::ContractValues::fromC(point)); });
    }

    static HaylenResult steerEntry(void* self, uint64_t tree, uint64_t node, HaylenVec2 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "steer", {}}, [&] { static_cast<Agents2DProvider*>(self)->steer(tree, node, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult stopEntry(void* self, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "stop", {}}, [&] { static_cast<Agents2DProvider*>(self)->stop(tree, node); });
    }

    static HaylenResult completeLinkEntry(void* self, uint64_t tree, uint64_t node, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "completeLink", {}}, [&] { *result = static_cast<Agents2DProvider*>(self)->completeLink(tree, node); });
    }

    static HaylenResult getFactsEntry(void* self, uint64_t tree, uint64_t node, HaylenNavigation2DAgents2DFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "getFacts", {}}, [&] { *result = Agents2DClient::Facts::toC(static_cast<Agents2DProvider*>(self)->getFacts(tree, node)); });
    }

    static HaylenResult setFilterEntry(void* self, uint64_t tree, uint64_t node, const HaylenNavigation2DAreaCosts2D* filter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "setFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE, "haylen.navigation2d.AreaCosts2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Agents2DProvider*>(self)->getKnownChains(), Agents2DClient::kName, "setFilter");
            static_cast<Agents2DProvider*>(self)->setFilter(tree, node, AreaCosts2D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult getFilterEntry(void* self, uint64_t tree, uint64_t node, HaylenNavigation2DAreaCosts2D* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents2DClient::kName, "getFilter", {}}, [&] { *result = AreaCosts2D::toC(static_cast<Agents2DProvider*>(self)->getFilter(tree, node)); });
    }

    [[nodiscard]] static const HaylenNavigation2DAgents2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DAgents2DTable table{.walkTo = &Agents2DProvider::walkToEntry, .steer = &Agents2DProvider::steerEntry, .stop = &Agents2DProvider::stopEntry, .completeLink = &Agents2DProvider::completeLinkEntry, .getFacts = &Agents2DProvider::getFactsEntry, .setFilter = &Agents2DProvider::setFilterEntry, .getFilter = &Agents2DProvider::getFilterEntry};
        return table;
    }
};

} // namespace haylen::navigation2d
