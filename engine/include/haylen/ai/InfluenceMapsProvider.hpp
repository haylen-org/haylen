// The command "haylen engine contract" generates this file from `engine/contract/ai.json`, and the digest of the rest of the file is `ab5ba0ef433ff61317a131f46467e3c6b064a95df283e10823356a91d989b7b5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/ai/Falloff.hpp"
#include "haylen/ai/InfluenceMapsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ai {

// The base of an implementation of `haylen.ai.InfluenceMaps`, whose object fills the table of the contract with the functions of the class.
class InfluenceMapsProvider {
  public:
    virtual ~InfluenceMapsProvider() = default;

    InfluenceMapsProvider(const InfluenceMapsProvider&) = delete;
    InfluenceMapsProvider& operator=(const InfluenceMapsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] InfluenceMapsClient getClient() noexcept {
        return InfluenceMapsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static InfluenceMapsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<InfluenceMapsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] InfluenceMapsClient getInner() const noexcept {
        return InfluenceMapsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const InfluenceMapsClient::Options& options) = 0;
    virtual void release(HaylenHandle map) = 0;
    [[nodiscard]] virtual float getCell(HaylenHandle map, std::int32_t column, std::int32_t row) = 0;
    virtual void setCell(HaylenHandle map, std::int32_t column, std::int32_t row, float value) = 0;
    [[nodiscard]] virtual float sample(HaylenHandle map, haylen::math::Vec2 position) = 0;
    virtual void stamp(HaylenHandle map, haylen::math::Vec2 center, float strength, float radius, Falloff falloff) = 0;
    virtual void propagate(HaylenHandle map, float decay, float momentum) = 0;
    virtual void scale(HaylenHandle map, float factor) = 0;
    virtual void addMap(HaylenHandle map, HaylenHandle other, float weight) = 0;
    virtual void fill(HaylenHandle map, float value) = 0;
    [[nodiscard]] virtual InfluenceMapsClient::Spot findHighest(HaylenHandle map, haylen::math::Vec2 center, float radius) = 0;
    [[nodiscard]] virtual InfluenceMapsClient::Spot findLowest(HaylenHandle map, haylen::math::Vec2 center, float radius) = 0;

  protected:
    InfluenceMapsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAiInfluenceMapsOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_AI_INFLUENCE_MAPS_OPTIONS_TYPE, "haylen.ai.InfluenceMaps.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<InfluenceMapsProvider*>(self)->getKnownChains(), InfluenceMapsClient::kName, "create");
            *result = static_cast<InfluenceMapsProvider*>(self)->create(owner, InfluenceMapsClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle map, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "release", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->release(map); });
    }

    static HaylenResult getCellEntry(void* self, HaylenHandle map, int32_t column, int32_t row, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "getCell", {}}, [&] { *result = static_cast<InfluenceMapsProvider*>(self)->getCell(map, column, row); });
    }

    static HaylenResult setCellEntry(void* self, HaylenHandle map, int32_t column, int32_t row, float value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "setCell", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->setCell(map, column, row, value); });
    }

    static HaylenResult sampleEntry(void* self, HaylenHandle map, HaylenVec2 position, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "sample", {}}, [&] { *result = static_cast<InfluenceMapsProvider*>(self)->sample(map, haylen::core::ContractValues::fromC(position)); });
    }

    static HaylenResult stampEntry(void* self, HaylenHandle map, HaylenVec2 center, float strength, float radius, uint32_t falloff, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "stamp", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->stamp(map, haylen::core::ContractValues::fromC(center), strength, radius, static_cast<Falloff>(falloff)); });
    }

    static HaylenResult propagateEntry(void* self, HaylenHandle map, float decay, float momentum, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "propagate", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->propagate(map, decay, momentum); });
    }

    static HaylenResult scaleEntry(void* self, HaylenHandle map, float factor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "scale", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->scale(map, factor); });
    }

    static HaylenResult addMapEntry(void* self, HaylenHandle map, HaylenHandle other, float weight, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "addMap", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->addMap(map, other, weight); });
    }

    static HaylenResult fillEntry(void* self, HaylenHandle map, float value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "fill", {}}, [&] { static_cast<InfluenceMapsProvider*>(self)->fill(map, value); });
    }

    static HaylenResult findHighestEntry(void* self, HaylenHandle map, HaylenVec2 center, float radius, HaylenAiInfluenceMapsSpot* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "findHighest", {}}, [&] { *result = InfluenceMapsClient::Spot::toC(static_cast<InfluenceMapsProvider*>(self)->findHighest(map, haylen::core::ContractValues::fromC(center), radius)); });
    }

    static HaylenResult findLowestEntry(void* self, HaylenHandle map, HaylenVec2 center, float radius, HaylenAiInfluenceMapsSpot* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, InfluenceMapsClient::kName, "findLowest", {}}, [&] { *result = InfluenceMapsClient::Spot::toC(static_cast<InfluenceMapsProvider*>(self)->findLowest(map, haylen::core::ContractValues::fromC(center), radius)); });
    }

    [[nodiscard]] static const HaylenAiInfluenceMapsTable& getTable() noexcept {
        static constexpr HaylenAiInfluenceMapsTable table{.create = &InfluenceMapsProvider::createEntry, .release = &InfluenceMapsProvider::releaseEntry, .getCell = &InfluenceMapsProvider::getCellEntry, .setCell = &InfluenceMapsProvider::setCellEntry, .sample = &InfluenceMapsProvider::sampleEntry, .stamp = &InfluenceMapsProvider::stampEntry, .propagate = &InfluenceMapsProvider::propagateEntry, .scale = &InfluenceMapsProvider::scaleEntry, .addMap = &InfluenceMapsProvider::addMapEntry, .fill = &InfluenceMapsProvider::fillEntry, .findHighest = &InfluenceMapsProvider::findHighestEntry, .findLowest = &InfluenceMapsProvider::findLowestEntry};
        return table;
    }
};

} // namespace haylen::ai
