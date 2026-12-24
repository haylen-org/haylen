// The command "haylen engine contract" generates this file from `engine/contract/navigation2d.json`, and the digest of the rest of the file is `dadbea2d883a6d888f596da391e2c3c485c1200888a6d02f7eaffe2923f49fe2`.
#pragma once

#include <cstdint>
#include <span>
#include <type_traits>

#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d {

// The base of an implementation of `haylen.navigation2d.Crowd2D`, whose object fills the table of the contract with the functions of the class.
class Crowd2DProvider {
  public:
    virtual ~Crowd2DProvider() = default;

    Crowd2DProvider(const Crowd2DProvider&) = delete;
    Crowd2DProvider& operator=(const Crowd2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {table, this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Crowd2DClient getClient() noexcept {
        return Crowd2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Crowd2DProvider* findProvider(HaylenObject object) noexcept {
        return isOwn(object) ? static_cast<Crowd2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t addFilter(const AreaCosts2D& filter) = 0;
    virtual void setFilter(std::uint32_t index, const AreaCosts2D& filter) = 0;
    [[nodiscard]] virtual std::uint32_t addAgent(const Crowd2DClient::Agent& agent) = 0;
    virtual void setAgent(std::uint32_t agent, const Crowd2DClient::Agent& values) = 0;
    [[nodiscard]] virtual bool removeAgent(std::uint32_t agent) = 0;
    [[nodiscard]] virtual bool hasAgent(std::uint32_t agent) noexcept = 0;
    virtual void readAgents(HaylenSink agents) noexcept = 0;
    [[nodiscard]] virtual bool setTarget(std::uint32_t agent, haylen::math::Vec2 target) = 0;
    virtual void setVelocity(std::uint32_t agent, haylen::math::Vec2 velocity) = 0;
    virtual void clearTarget(std::uint32_t agent) = 0;
    [[nodiscard]] virtual bool setPosition(std::uint32_t agent, haylen::math::Vec2 position) = 0;
    [[nodiscard]] virtual bool completeLink(std::uint32_t /*agent*/) {
        return false;
    }
    virtual void step(float deltaSeconds) = 0;
    [[nodiscard]] virtual Crowd2DClient::AgentFacts getAgent(std::uint32_t agent) = 0;
    virtual void readLinkEntries(HaylenSink /*entries*/) noexcept {}
    virtual void drawDebug(haylen::debug::DebugDrawClient /*target*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The backend draws no debug view.");
    }
    virtual void release() noexcept = 0;

  protected:
    // Takes `this` of the final class that implements the interface, whose table leaves out every function that may be left out and that the class does not override.
    template <typename Implementation> explicit Crowd2DProvider(const Implementation* /*implementation*/) noexcept : table(&getTable<Implementation>()) {}

  private:
    static HaylenResult addFilterEntry(void* self, const HaylenNavigation2DAreaCosts2D* filter, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "addFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE, "haylen.navigation2d.AreaCosts2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Crowd2DProvider*>(self)->getKnownChains(), Crowd2DClient::kName, "addFilter");
            *result = static_cast<Crowd2DProvider*>(self)->addFilter(AreaCosts2D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult setFilterEntry(void* self, uint32_t index, const HaylenNavigation2DAreaCosts2D* filter, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "setFilter", {{filter == nullptr ? nullptr : &filter->header, HAYLEN_NAVIGATION2D_AREA_COSTS2D_TYPE, "haylen.navigation2d.AreaCosts2D"}}}, [&] {
            haylen::core::ContractChain::requireKnown(filter->header.next, static_cast<Crowd2DProvider*>(self)->getKnownChains(), Crowd2DClient::kName, "setFilter");
            static_cast<Crowd2DProvider*>(self)->setFilter(index, AreaCosts2D::fromC(*filter));
        });
        // clang-format on
    }

    static HaylenResult addAgentEntry(void* self, const HaylenNavigation2DCrowd2DAgent* agent, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "addAgent", {{agent == nullptr ? nullptr : &agent->header, HAYLEN_NAVIGATION2D_CROWD2D_AGENT_TYPE, "haylen.navigation2d.Crowd2D.Agent"}}}, [&] {
            haylen::core::ContractChain::requireKnown(agent->header.next, static_cast<Crowd2DProvider*>(self)->getKnownChains(), Crowd2DClient::kName, "addAgent");
            *result = static_cast<Crowd2DProvider*>(self)->addAgent(Crowd2DClient::Agent::fromC(*agent));
        });
        // clang-format on
    }

    static HaylenResult setAgentEntry(void* self, uint32_t agent, const HaylenNavigation2DCrowd2DAgent* values, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "setAgent", {{values == nullptr ? nullptr : &values->header, HAYLEN_NAVIGATION2D_CROWD2D_AGENT_TYPE, "haylen.navigation2d.Crowd2D.Agent"}}}, [&] {
            haylen::core::ContractChain::requireKnown(values->header.next, static_cast<Crowd2DProvider*>(self)->getKnownChains(), Crowd2DClient::kName, "setAgent");
            static_cast<Crowd2DProvider*>(self)->setAgent(agent, Crowd2DClient::Agent::fromC(*values));
        });
        // clang-format on
    }

    static HaylenResult removeAgentEntry(void* self, uint32_t agent, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "removeAgent", {}}, [&] { *result = static_cast<Crowd2DProvider*>(self)->removeAgent(agent); });
    }

    static bool hasAgentEntry(void* self, uint32_t agent) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "hasAgent", {}}, [&]() noexcept { return static_cast<Crowd2DProvider*>(self)->hasAgent(agent); });
    }

    static void readAgentsEntry(void* self, HaylenSink agents) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "readAgents", {}}, [&]() noexcept { static_cast<Crowd2DProvider*>(self)->readAgents(agents); });
    }

    static HaylenResult setTargetEntry(void* self, uint32_t agent, HaylenVec2 target, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "setTarget", {}}, [&] { *result = static_cast<Crowd2DProvider*>(self)->setTarget(agent, haylen::core::ContractValues::fromC(target)); });
    }

    static HaylenResult setVelocityEntry(void* self, uint32_t agent, HaylenVec2 velocity, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "setVelocity", {}}, [&] { static_cast<Crowd2DProvider*>(self)->setVelocity(agent, haylen::core::ContractValues::fromC(velocity)); });
    }

    static HaylenResult clearTargetEntry(void* self, uint32_t agent, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "clearTarget", {}}, [&] { static_cast<Crowd2DProvider*>(self)->clearTarget(agent); });
    }

    static HaylenResult setPositionEntry(void* self, uint32_t agent, HaylenVec2 position, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "setPosition", {}}, [&] { *result = static_cast<Crowd2DProvider*>(self)->setPosition(agent, haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult completeLinkEntry(void* self, uint32_t agent, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "completeLink", {}}, [&] { *result = static_cast<Crowd2DProvider*>(self)->completeLink(agent); });
    }

    static HaylenResult stepEntry(void* self, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "step", {}}, [&] { static_cast<Crowd2DProvider*>(self)->step(deltaSeconds); });
    }

    static HaylenResult getAgentEntry(void* self, uint32_t agent, HaylenNavigation2DCrowd2DAgentFacts* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "getAgent", {}}, [&] { *result = Crowd2DClient::AgentFacts::toC(static_cast<Crowd2DProvider*>(self)->getAgent(agent)); });
    }

    static void readLinkEntriesEntry(void* self, HaylenSink entries) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "readLinkEntries", {}}, [&]() noexcept { static_cast<Crowd2DProvider*>(self)->readLinkEntries(entries); });
    }

    static HaylenResult drawDebugEntry(void* self, HaylenObject target, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "drawDebug", {}}, [&] {
            haylen::core::ContractArguments::require(target, Crowd2DClient::kName, "drawDebug", "target");
            static_cast<Crowd2DProvider*>(self)->drawDebug(haylen::debug::DebugDrawClient(target));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Crowd2DClient::kName, "release", {}}, [&]() noexcept { static_cast<Crowd2DProvider*>(self)->release(); });
    }

    // The table of every class holds the same required functions, by which the provider knows its own objects.
    [[nodiscard]] static bool isOwn(HaylenObject object) noexcept {
        return object.table != nullptr && static_cast<const HaylenNavigation2DCrowd2DTable*>(object.table)->addFilter == &Crowd2DProvider::addFilterEntry;
    }

    template <typename Implementation> [[nodiscard]] static constexpr HaylenNavigation2DCrowd2DTable makeTable() noexcept {
        HaylenNavigation2DCrowd2DTable made{.addFilter = &Crowd2DProvider::addFilterEntry, .setFilter = &Crowd2DProvider::setFilterEntry, .addAgent = &Crowd2DProvider::addAgentEntry, .setAgent = &Crowd2DProvider::setAgentEntry, .removeAgent = &Crowd2DProvider::removeAgentEntry, .hasAgent = &Crowd2DProvider::hasAgentEntry, .readAgents = &Crowd2DProvider::readAgentsEntry, .setTarget = &Crowd2DProvider::setTargetEntry, .setVelocity = &Crowd2DProvider::setVelocityEntry, .clearTarget = &Crowd2DProvider::clearTargetEntry, .setPosition = &Crowd2DProvider::setPositionEntry, .completeLink = &Crowd2DProvider::completeLinkEntry, .step = &Crowd2DProvider::stepEntry, .getAgent = &Crowd2DProvider::getAgentEntry, .readLinkEntries = &Crowd2DProvider::readLinkEntriesEntry, .drawDebug = &Crowd2DProvider::drawDebugEntry, .release = &Crowd2DProvider::releaseEntry};
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::completeLink), decltype(&Crowd2DProvider::completeLink)>; }) {
            made.completeLink = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::readLinkEntries), decltype(&Crowd2DProvider::readLinkEntries)>; }) {
            made.readLinkEntries = nullptr;
        }
        if constexpr (requires { requires std::is_same_v<decltype(&Implementation::drawDebug), decltype(&Crowd2DProvider::drawDebug)>; }) {
            made.drawDebug = nullptr;
        }
        return made;
    }

    template <typename Implementation> [[nodiscard]] static const HaylenNavigation2DCrowd2DTable& getTable() noexcept {
        static constexpr HaylenNavigation2DCrowd2DTable made = makeTable<Implementation>();
        return made;
    }

    const HaylenNavigation2DCrowd2DTable* table;
};

} // namespace haylen::navigation2d
