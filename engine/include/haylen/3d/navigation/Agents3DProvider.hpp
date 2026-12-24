// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `f7120fd0c4183dc841fbf7b40eb3b706b789c376f26873b78c7278e1ab345948`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.Agents3D`, whose object fills the table of the contract with the functions of the class.
class Agents3DProvider {
  public:
    virtual ~Agents3DProvider() = default;

    Agents3DProvider(const Agents3DProvider&) = delete;
    Agents3DProvider& operator=(const Agents3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Agents3DClient getClient() noexcept {
        return Agents3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Agents3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Agents3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool walkTo(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 point) = 0;
    virtual void steer(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 velocity) = 0;
    virtual void stop(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual bool completeLink(std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual Agents3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts3D& filter) = 0;
    [[nodiscard]] virtual AreaCosts3D getFilter(std::uint64_t tree, std::uint64_t node) = 0;
    virtual void listen(std::uint64_t tree, std::uint64_t node, Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner) = 0;

  protected:
    Agents3DProvider() = default;

  private:
    static HaylenResult walkToEntry(void* self, uint64_t tree, uint64_t node, HaylenVec3 point, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "walkTo", {}}, [&] { *result = static_cast<Agents3DProvider*>(self)->walkTo(tree, node, haylen::core::ContractValues::fromC(point)); });
    }

    static HaylenResult steerEntry(void* self, uint64_t tree, uint64_t node, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "steer", {}}, [&] { static_cast<Agents3DProvider*>(self)->steer(tree, node, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult stopEntry(void* self, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "stop", {}}, [&] { static_cast<Agents3DProvider*>(self)->stop(tree, node); });
    }

    static HaylenResult completeLinkEntry(void* self, uint64_t tree, uint64_t node, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "completeLink", {}}, [&] { *result = static_cast<Agents3DProvider*>(self)->completeLink(tree, node); });
    }

    static HaylenResult getFactsEntry(void* self, uint64_t tree, uint64_t node, HaylenNavigation3DAgents3DFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "getFacts", {}}, [&] { *result = Agents3DClient::Facts::toC(static_cast<Agents3DProvider*>(self)->getFacts(tree, node)); });
    }

    static HaylenResult setFilterEntry(void* self, uint64_t tree, uint64_t node, const HaylenNavigation3DAreaCosts3D* filter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "setFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE, "haylen.navigation3d.AreaCosts3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Agents3DProvider*>(self)->getKnownChains(), Agents3DClient::kName, "setFilter");
            static_cast<Agents3DProvider*>(self)->setFilter(tree, node, AreaCosts3D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult getFilterEntry(void* self, uint64_t tree, uint64_t node, HaylenNavigation3DAreaCosts3D* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "getFilter", {}}, [&] { *result = AreaCosts3D::toC(static_cast<Agents3DProvider*>(self)->getFilter(tree, node)); });
    }

    static HaylenResult listenEntry(void* self, uint64_t tree, uint64_t node, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Agents3DClient::kName, "listen", {}}, [&] { static_cast<Agents3DProvider*>(self)->listen(tree, node, static_cast<Agents3DClient::Event>(event), heard, owner); });
    }

    [[nodiscard]] static const HaylenNavigation3DAgents3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DAgents3DTable table{.walkTo = &Agents3DProvider::walkToEntry, .steer = &Agents3DProvider::steerEntry, .stop = &Agents3DProvider::stopEntry, .completeLink = &Agents3DProvider::completeLinkEntry, .getFacts = &Agents3DProvider::getFactsEntry, .setFilter = &Agents3DProvider::setFilterEntry, .getFilter = &Agents3DProvider::getFilterEntry, .listen = &Agents3DProvider::listenEntry};
        return table;
    }
};

} // namespace haylen::navigation3d
