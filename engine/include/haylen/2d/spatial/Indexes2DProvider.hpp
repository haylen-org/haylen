// The command "haylen engine contract" generates this file from `engine/contract/spatial2d.json`, and the digest of the rest of the file is `04d6a41f5d9336fb61f2c52da9a7bef724e6de724faaaac25e41631807dd4149`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/spatial/Indexes2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::spatial2d {

// The base of an implementation of `haylen.spatial2d.Indexes2D`, whose object fills the table of the contract with the functions of the class.
class Indexes2DProvider {
  public:
    virtual ~Indexes2DProvider() = default;

    Indexes2DProvider(const Indexes2DProvider&) = delete;
    Indexes2DProvider& operator=(const Indexes2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Indexes2DClient getClient() noexcept {
        return Indexes2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Indexes2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Indexes2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Indexes2DClient getInner() const noexcept {
        return Indexes2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Indexes2DClient::Options& options) = 0;
    virtual void release(HaylenHandle index) = 0;
    virtual void set(HaylenHandle index, std::uint64_t id, haylen::math::Rect2D bounds) = 0;
    virtual void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds) = 0;
    virtual void setCircle(HaylenHandle index, std::uint64_t id, haylen::math::Vec2 center, float radius) = 0;
    [[nodiscard]] virtual bool removeEntry(HaylenHandle index, std::uint64_t id) = 0;
    virtual void clear(HaylenHandle index) = 0;
    virtual void build(HaylenHandle index) = 0;
    [[nodiscard]] virtual std::uint64_t getCount(HaylenHandle index) = 0;
    virtual void query(HaylenHandle index, haylen::math::Rect2D area, HaylenSink entries) = 0;
    virtual void queryCircle(HaylenHandle index, haylen::math::Vec2 center, float radius, HaylenSink entries) = 0;
    virtual void queryPoint(HaylenHandle index, haylen::math::Vec2 point, HaylenSink entries) = 0;
    virtual void raycast(HaylenHandle index, haylen::math::Vec2 from, haylen::math::Vec2 to, std::uint32_t limit, HaylenSink hits) = 0;
    virtual void nearest(HaylenHandle index, haylen::math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) = 0;

  protected:
    Indexes2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenSpatial2DIndexes2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_SPATIAL2D_INDEXES2D_OPTIONS_TYPE, "haylen.spatial2d.Indexes2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Indexes2DProvider*>(self)->getKnownChains(), Indexes2DClient::kName, "create");
            *result = static_cast<Indexes2DProvider*>(self)->create(owner, Indexes2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "release", {}}, [&] { static_cast<Indexes2DProvider*>(self)->release(index); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle index, uint64_t id, HaylenRect bounds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "set", {}}, [&] { static_cast<Indexes2DProvider*>(self)->set(index, id, haylen::core::ContractValues::fromC(bounds)); });
    }

    static HaylenResult setAllEntry(void* self, HaylenHandle index, const uint64_t* ids, size_t idsCount, const HaylenRect* bounds, size_t boundsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "setAll", {}}, [&] { static_cast<Indexes2DProvider*>(self)->setAll(index, idsCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(ids, idsCount), boundsCount == 0 ? std::span<const HaylenRect>() : std::span<const HaylenRect>(bounds, boundsCount)); });
    }

    static HaylenResult setCircleEntry(void* self, HaylenHandle index, uint64_t id, HaylenVec2 center, float radius, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "setCircle", {}}, [&] { static_cast<Indexes2DProvider*>(self)->setCircle(index, id, haylen::core::ContractValues::fromC(center), radius); });
    }

    static HaylenResult removeEntryEntry(void* self, HaylenHandle index, uint64_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "removeEntry", {}}, [&] { *result = static_cast<Indexes2DProvider*>(self)->removeEntry(index, id); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "clear", {}}, [&] { static_cast<Indexes2DProvider*>(self)->clear(index); });
    }

    static HaylenResult buildEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "build", {}}, [&] { static_cast<Indexes2DProvider*>(self)->build(index); });
    }

    static HaylenResult getCountEntry(void* self, HaylenHandle index, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "getCount", {}}, [&] { *result = static_cast<Indexes2DProvider*>(self)->getCount(index); });
    }

    static HaylenResult queryEntry(void* self, HaylenHandle index, HaylenRect area, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "query", {}}, [&] { static_cast<Indexes2DProvider*>(self)->query(index, haylen::core::ContractValues::fromC(area), entries); });
    }

    static HaylenResult queryCircleEntry(void* self, HaylenHandle index, HaylenVec2 center, float radius, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "queryCircle", {}}, [&] { static_cast<Indexes2DProvider*>(self)->queryCircle(index, haylen::core::ContractValues::fromC(center), radius, entries); });
    }

    static HaylenResult queryPointEntry(void* self, HaylenHandle index, HaylenVec2 point, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "queryPoint", {}}, [&] { static_cast<Indexes2DProvider*>(self)->queryPoint(index, haylen::core::ContractValues::fromC(point), entries); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle index, HaylenVec2 from, HaylenVec2 to, uint32_t limit, HaylenSink hits, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "raycast", {}}, [&] { static_cast<Indexes2DProvider*>(self)->raycast(index, haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to), limit, hits); });
    }

    static HaylenResult nearestEntry(void* self, HaylenHandle index, HaylenVec2 point, uint32_t count, float maxDistance, HaylenSink neighbors, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes2DClient::kName, "nearest", {}}, [&] { static_cast<Indexes2DProvider*>(self)->nearest(index, haylen::core::ContractValues::fromC(point), count, maxDistance, neighbors); });
    }

    [[nodiscard]] static const HaylenSpatial2DIndexes2DTable& getTable() noexcept {
        static constexpr HaylenSpatial2DIndexes2DTable table{.create = &Indexes2DProvider::createEntry, .release = &Indexes2DProvider::releaseEntry, .set = &Indexes2DProvider::setEntry, .setAll = &Indexes2DProvider::setAllEntry, .setCircle = &Indexes2DProvider::setCircleEntry, .removeEntry = &Indexes2DProvider::removeEntryEntry, .clear = &Indexes2DProvider::clearEntry, .build = &Indexes2DProvider::buildEntry, .getCount = &Indexes2DProvider::getCountEntry, .query = &Indexes2DProvider::queryEntry, .queryCircle = &Indexes2DProvider::queryCircleEntry, .queryPoint = &Indexes2DProvider::queryPointEntry, .raycast = &Indexes2DProvider::raycastEntry, .nearest = &Indexes2DProvider::nearestEntry};
        return table;
    }
};

} // namespace haylen::spatial2d
