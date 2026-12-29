// The command "haylen engine contract" generates this file from `engine/contract/spatial3d.json`, and the digest of the rest of the file is `6b9cb8a4d62d3d3b33f5d18f946046f1b914ae3bf78d466a68599f89b44346e1`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/spatial/Indexes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::spatial3d {

// The base of an implementation of `haylen.spatial3d.Indexes3D`, whose object fills the table of the contract with the functions of the class.
class Indexes3DProvider {
  public:
    virtual ~Indexes3DProvider() = default;

    Indexes3DProvider(const Indexes3DProvider&) = delete;
    Indexes3DProvider& operator=(const Indexes3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Indexes3DClient getClient() noexcept {
        return Indexes3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Indexes3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Indexes3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Indexes3DClient getInner() const noexcept {
        return Indexes3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Indexes3DClient::Options& options) = 0;
    virtual void release(HaylenHandle index) = 0;
    virtual void set(HaylenHandle index, std::uint64_t id, haylen::math::Box3D bounds) = 0;
    virtual void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds) = 0;
    virtual void setSphere(HaylenHandle index, std::uint64_t id, haylen::math::Vec3 center, float radius) = 0;
    [[nodiscard]] virtual bool removeEntry(HaylenHandle index, std::uint64_t id) = 0;
    virtual void clear(HaylenHandle index) = 0;
    virtual void build(HaylenHandle index) = 0;
    [[nodiscard]] virtual std::uint64_t getCount(HaylenHandle index) = 0;
    virtual void query(HaylenHandle index, haylen::math::Box3D area, HaylenSink entries) = 0;
    virtual void querySphere(HaylenHandle index, haylen::math::Vec3 center, float radius, HaylenSink entries) = 0;
    virtual void queryPoint(HaylenHandle index, haylen::math::Vec3 point, HaylenSink entries) = 0;
    virtual void queryFrustum(HaylenHandle index, const haylen::math::Mat4& viewProjection, Indexes3DClient::DepthRange depthRange, HaylenSink entries) = 0;
    virtual void raycast(HaylenHandle index, haylen::math::Vec3 from, haylen::math::Vec3 to, std::uint32_t limit, HaylenSink hits) = 0;
    virtual void nearest(HaylenHandle index, haylen::math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) = 0;

  protected:
    Indexes3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenSpatial3DIndexes3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_SPATIAL3D_INDEXES3D_OPTIONS_TYPE, "haylen.spatial3d.Indexes3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Indexes3DProvider*>(self)->getKnownChains(), Indexes3DClient::kName, "create");
            *result = static_cast<Indexes3DProvider*>(self)->create(owner, Indexes3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "release", {}}, [&] { static_cast<Indexes3DProvider*>(self)->release(index); });
    }

    static HaylenResult setEntry(void* self, HaylenHandle index, uint64_t id, HaylenBox3D bounds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "set", {}}, [&] { static_cast<Indexes3DProvider*>(self)->set(index, id, haylen::core::ContractValues::fromC(bounds)); });
    }

    static HaylenResult setAllEntry(void* self, HaylenHandle index, const uint64_t* ids, size_t idsCount, const HaylenBox3D* bounds, size_t boundsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "setAll", {}}, [&] { static_cast<Indexes3DProvider*>(self)->setAll(index, idsCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(ids, idsCount), boundsCount == 0 ? std::span<const HaylenBox3D>() : std::span<const HaylenBox3D>(bounds, boundsCount)); });
    }

    static HaylenResult setSphereEntry(void* self, HaylenHandle index, uint64_t id, HaylenVec3 center, float radius, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "setSphere", {}}, [&] { static_cast<Indexes3DProvider*>(self)->setSphere(index, id, haylen::core::ContractValues::fromC(center), radius); });
    }

    static HaylenResult removeEntryEntry(void* self, HaylenHandle index, uint64_t id, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "removeEntry", {}}, [&] { *result = static_cast<Indexes3DProvider*>(self)->removeEntry(index, id); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "clear", {}}, [&] { static_cast<Indexes3DProvider*>(self)->clear(index); });
    }

    static HaylenResult buildEntry(void* self, HaylenHandle index, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "build", {}}, [&] { static_cast<Indexes3DProvider*>(self)->build(index); });
    }

    static HaylenResult getCountEntry(void* self, HaylenHandle index, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "getCount", {}}, [&] { *result = static_cast<Indexes3DProvider*>(self)->getCount(index); });
    }

    static HaylenResult queryEntry(void* self, HaylenHandle index, HaylenBox3D area, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "query", {}}, [&] { static_cast<Indexes3DProvider*>(self)->query(index, haylen::core::ContractValues::fromC(area), entries); });
    }

    static HaylenResult querySphereEntry(void* self, HaylenHandle index, HaylenVec3 center, float radius, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "querySphere", {}}, [&] { static_cast<Indexes3DProvider*>(self)->querySphere(index, haylen::core::ContractValues::fromC(center), radius, entries); });
    }

    static HaylenResult queryPointEntry(void* self, HaylenHandle index, HaylenVec3 point, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "queryPoint", {}}, [&] { static_cast<Indexes3DProvider*>(self)->queryPoint(index, haylen::core::ContractValues::fromC(point), entries); });
    }

    static HaylenResult queryFrustumEntry(void* self, HaylenHandle index, HaylenMat4 viewProjection, uint32_t depthRange, HaylenSink entries, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "queryFrustum", {}}, [&] { static_cast<Indexes3DProvider*>(self)->queryFrustum(index, haylen::core::ContractValues::fromC(viewProjection), static_cast<Indexes3DClient::DepthRange>(depthRange), entries); });
    }

    static HaylenResult raycastEntry(void* self, HaylenHandle index, HaylenVec3 from, HaylenVec3 to, uint32_t limit, HaylenSink hits, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "raycast", {}}, [&] { static_cast<Indexes3DProvider*>(self)->raycast(index, haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to), limit, hits); });
    }

    static HaylenResult nearestEntry(void* self, HaylenHandle index, HaylenVec3 point, uint32_t count, float maxDistance, HaylenSink neighbors, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Indexes3DClient::kName, "nearest", {}}, [&] { static_cast<Indexes3DProvider*>(self)->nearest(index, haylen::core::ContractValues::fromC(point), count, maxDistance, neighbors); });
    }

    [[nodiscard]] static const HaylenSpatial3DIndexes3DTable& getTable() noexcept {
        static constexpr HaylenSpatial3DIndexes3DTable table{.create = &Indexes3DProvider::createEntry, .release = &Indexes3DProvider::releaseEntry, .set = &Indexes3DProvider::setEntry, .setAll = &Indexes3DProvider::setAllEntry, .setSphere = &Indexes3DProvider::setSphereEntry, .removeEntry = &Indexes3DProvider::removeEntryEntry, .clear = &Indexes3DProvider::clearEntry, .build = &Indexes3DProvider::buildEntry, .getCount = &Indexes3DProvider::getCountEntry, .query = &Indexes3DProvider::queryEntry, .querySphere = &Indexes3DProvider::querySphereEntry, .queryPoint = &Indexes3DProvider::queryPointEntry, .queryFrustum = &Indexes3DProvider::queryFrustumEntry, .raycast = &Indexes3DProvider::raycastEntry, .nearest = &Indexes3DProvider::nearestEntry};
        return table;
    }
};

} // namespace haylen::spatial3d
