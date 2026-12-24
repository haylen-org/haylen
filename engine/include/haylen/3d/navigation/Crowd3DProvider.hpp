// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `5196c01ae624a465a8f39c31d8fa373cf17b3f975d397e83bc89afa78c5bccb7`.
#pragma once

#include <cstdint>
#include <span>
#include <type_traits>

#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// The base of an implementation of `haylen.navigation3d.Crowd3D`, whose object fills the table of the contract with the functions of the class.
class Crowd3DProvider {
  public:
    virtual ~Crowd3DProvider() = default;

    Crowd3DProvider(const Crowd3DProvider&) = delete;
    Crowd3DProvider& operator=(const Crowd3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Crowd3DClient getClient() noexcept {
        return Crowd3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Crowd3DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<Crowd3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t addFilter(const AreaCosts3D& filter) = 0;
    virtual void setFilter(std::uint32_t index, const AreaCosts3D& filter) = 0;
    [[nodiscard]] virtual std::uint32_t addAgent(const Crowd3DClient::Agent& agent) = 0;
    virtual void setAgent(std::uint32_t agent, const Crowd3DClient::Agent& values) = 0;
    [[nodiscard]] virtual bool removeAgent(std::uint32_t agent) = 0;
    [[nodiscard]] virtual bool hasAgent(std::uint32_t agent) noexcept = 0;
    virtual void readAgents(HaylenSink agents) noexcept = 0;
    [[nodiscard]] virtual bool setTarget(std::uint32_t agent, haylen::math::Vec3 target) = 0;
    virtual void setVelocity(std::uint32_t agent, haylen::math::Vec3 velocity) = 0;
    virtual void clearTarget(std::uint32_t agent) = 0;
    [[nodiscard]] virtual bool setPosition(std::uint32_t agent, haylen::math::Vec3 position) = 0;
    [[nodiscard]] virtual bool completeLink(std::uint32_t /*agent*/) {
        return false;
    }
    virtual void step(float deltaSeconds) = 0;
    [[nodiscard]] virtual Crowd3DClient::AgentFacts getAgent(std::uint32_t agent) = 0;
    virtual void readLinkEntries(HaylenSink /*entries*/) noexcept {}
    virtual void drawDebug(haylen::debug::DebugDrawClient /*target*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
    }
    virtual void release() noexcept = 0;

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Crowd3DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenResult addFilterEntry(void* self, const HaylenNavigation3DAreaCosts3D* filter, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "addFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE, "haylen.navigation3d.AreaCosts3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Crowd3DProvider*>(self)->getKnownChains(), Crowd3DClient::kName, "addFilter");
            *result = static_cast<Crowd3DProvider*>(self)->addFilter(AreaCosts3D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult setFilterEntry(void* self, uint32_t index, const HaylenNavigation3DAreaCosts3D* filter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "setFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION3D_AREA_COSTS3D_TYPE, "haylen.navigation3d.AreaCosts3D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Crowd3DProvider*>(self)->getKnownChains(), Crowd3DClient::kName, "setFilter");
            static_cast<Crowd3DProvider*>(self)->setFilter(index, AreaCosts3D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult addAgentEntry(void* self, const HaylenNavigation3DCrowd3DAgent* agent, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "addAgent", {{agent == nullptr ? nullptr : &agent->header, HAYLEN_NAVIGATION3D_CROWD3D_AGENT_TYPE, "haylen.navigation3d.Crowd3D.Agent"}}}, [&] {
            haylen::core::ContractChain::requireKnown(agent->header.next, static_cast<Crowd3DProvider*>(self)->getKnownChains(), Crowd3DClient::kName, "addAgent");
            *result = static_cast<Crowd3DProvider*>(self)->addAgent(Crowd3DClient::Agent::fromC(*agent));
        });
        // clang-format on
    }

    static HaylenResult setAgentEntry(void* self, uint32_t agent, const HaylenNavigation3DCrowd3DAgent* values, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "setAgent", {{values == nullptr ? nullptr : &values->header, HAYLEN_NAVIGATION3D_CROWD3D_AGENT_TYPE, "haylen.navigation3d.Crowd3D.Agent"}}}, [&] {
            haylen::core::ContractChain::requireKnown(values->header.next, static_cast<Crowd3DProvider*>(self)->getKnownChains(), Crowd3DClient::kName, "setAgent");
            static_cast<Crowd3DProvider*>(self)->setAgent(agent, Crowd3DClient::Agent::fromC(*values));
        });
        // clang-format on
    }

    static HaylenResult removeAgentEntry(void* self, uint32_t agent, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "removeAgent", {}}, [&] { *result = static_cast<Crowd3DProvider*>(self)->removeAgent(agent); });
    }

    static bool hasAgentEntry(void* self, uint32_t agent) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "hasAgent", {}}, [&]() noexcept { return static_cast<Crowd3DProvider*>(self)->hasAgent(agent); });
    }

    static void readAgentsEntry(void* self, HaylenSink agents) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "readAgents", {}}, [&]() noexcept { static_cast<Crowd3DProvider*>(self)->readAgents(agents); });
    }

    static HaylenResult setTargetEntry(void* self, uint32_t agent, HaylenVec3 target, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "setTarget", {}}, [&] { *result = static_cast<Crowd3DProvider*>(self)->setTarget(agent, haylen::core::ContractValues::fromC(target)); });
    }

    static HaylenResult setVelocityEntry(void* self, uint32_t agent, HaylenVec3 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "setVelocity", {}}, [&] { static_cast<Crowd3DProvider*>(self)->setVelocity(agent, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult clearTargetEntry(void* self, uint32_t agent, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "clearTarget", {}}, [&] { static_cast<Crowd3DProvider*>(self)->clearTarget(agent); });
    }

    static HaylenResult setPositionEntry(void* self, uint32_t agent, HaylenVec3 position, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "setPosition", {}}, [&] { *result = static_cast<Crowd3DProvider*>(self)->setPosition(agent, haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult completeLinkEntry(void* self, uint32_t agent, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "completeLink", {}}, [&] { *result = static_cast<Crowd3DProvider*>(self)->completeLink(agent); });
    }

    static HaylenResult stepEntry(void* self, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "step", {}}, [&] { static_cast<Crowd3DProvider*>(self)->step(deltaSeconds); });
    }

    static HaylenResult getAgentEntry(void* self, uint32_t agent, HaylenNavigation3DCrowd3DAgentFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "getAgent", {}}, [&] { *result = Crowd3DClient::AgentFacts::toC(static_cast<Crowd3DProvider*>(self)->getAgent(agent)); });
    }

    static void readLinkEntriesEntry(void* self, HaylenSink entries) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "readLinkEntries", {}}, [&]() noexcept { static_cast<Crowd3DProvider*>(self)->readLinkEntries(entries); });
    }

    static HaylenResult drawDebugEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "drawDebug", {}}, [&] {
            haylen::core::ContractArguments::require(target, Crowd3DClient::kName, "drawDebug", "target");
            static_cast<Crowd3DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd3DClient::kName, "release", {}}, [&]() noexcept { static_cast<Crowd3DProvider*>(self)->release(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenNavigation3DCrowd3DTable*>(object.table)->addFilter == &Crowd3DProvider::addFilterEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenNavigation3DCrowd3DTable makeTable() noexcept {
        HaylenNavigation3DCrowd3DTable made{.addFilter = &Crowd3DProvider::addFilterEntry, .setFilter = &Crowd3DProvider::setFilterEntry, .addAgent = &Crowd3DProvider::addAgentEntry, .setAgent = &Crowd3DProvider::setAgentEntry, .removeAgent = &Crowd3DProvider::removeAgentEntry, .hasAgent = &Crowd3DProvider::hasAgentEntry, .readAgents = &Crowd3DProvider::readAgentsEntry, .setTarget = &Crowd3DProvider::setTargetEntry, .setVelocity = &Crowd3DProvider::setVelocityEntry, .clearTarget = &Crowd3DProvider::clearTargetEntry, .setPosition = &Crowd3DProvider::setPositionEntry, .completeLink = &Crowd3DProvider::completeLinkEntry, .step = &Crowd3DProvider::stepEntry, .getAgent = &Crowd3DProvider::getAgentEntry, .readLinkEntries = &Crowd3DProvider::readLinkEntriesEntry, .drawDebug = &Crowd3DProvider::drawDebugEntry, .release = &Crowd3DProvider::releaseEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::completeLink), decltype(&Crowd3DProvider::completeLink)>; }) {
            made.completeLink = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::readLinkEntries), decltype(&Crowd3DProvider::readLinkEntries)>; }) {
            made.readLinkEntries = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::drawDebug), decltype(&Crowd3DProvider::drawDebug)>; }) {
            made.drawDebug = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenNavigation3DCrowd3DTable& getTable() noexcept {
        static constexpr HaylenNavigation3DCrowd3DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenNavigation3DCrowd3DTable* table;
};

} // namespace haylen::navigation3d
