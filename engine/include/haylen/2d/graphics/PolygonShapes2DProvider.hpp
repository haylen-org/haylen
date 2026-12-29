// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `3a26e08b00e82acb972662aa5f2dfb7079a3b430d79f19d25bd8f0d2a0dce782`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/graphics/PolygonShapes2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.PolygonShapes2D`, whose object fills the table of the contract with the functions of the class.
class PolygonShapes2DProvider {
  public:
    virtual ~PolygonShapes2DProvider() = default;

    PolygonShapes2DProvider(const PolygonShapes2DProvider&) = delete;
    PolygonShapes2DProvider& operator=(const PolygonShapes2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PolygonShapes2DClient getClient() noexcept {
        return PolygonShapes2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PolygonShapes2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PolygonShapes2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PolygonShapes2DClient getInner() const noexcept {
        return PolygonShapes2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const PolygonShapes2DClient::Polygon& options) = 0;
    [[nodiscard]] virtual HaylenHandle createMorph(HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const PolygonShapes2DClient::Morph& options) = 0;
    virtual void release(HaylenHandle shape) = 0;
    virtual void setProgress(HaylenHandle shape, float progress) = 0;
    [[nodiscard]] virtual bool contains(HaylenHandle shape, haylen::math::Rect2D area, haylen::math::Vec2 point) = 0;

  protected:
    PolygonShapes2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DPolygonShapes2DPolygon* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PolygonShapes2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_POLYGON_TYPE, "haylen.graphics2d.PolygonShapes2D.Polygon"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<PolygonShapes2DProvider*>(self)->getKnownChains(), PolygonShapes2DClient::kName, "create");
            *result = static_cast<PolygonShapes2DProvider*>(self)->create(owner, PolygonShapes2DClient::Polygon::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult createMorphEntry(void* self, HaylenOwner owner, HaylenHandle start, HaylenHandle finish, const HaylenGraphics2DPolygonShapes2DMorph* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PolygonShapes2DClient::kName, "createMorph", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_POLYGON_SHAPES2D_MORPH_TYPE, "haylen.graphics2d.PolygonShapes2D.Morph"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<PolygonShapes2DProvider*>(self)->getKnownChains(), PolygonShapes2DClient::kName, "createMorph");
            *result = static_cast<PolygonShapes2DProvider*>(self)->createMorph(owner, start, finish, PolygonShapes2DClient::Morph::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle shape, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PolygonShapes2DClient::kName, "release", {}}, [&] { static_cast<PolygonShapes2DProvider*>(self)->release(shape); });
    }

    static HaylenResult setProgressEntry(void* self, HaylenHandle shape, float progress, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PolygonShapes2DClient::kName, "setProgress", {}}, [&] { static_cast<PolygonShapes2DProvider*>(self)->setProgress(shape, progress); });
    }

    static HaylenResult containsEntry(void* self, HaylenHandle shape, HaylenRect area, HaylenVec2 point, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PolygonShapes2DClient::kName, "contains", {}}, [&] { *result = static_cast<PolygonShapes2DProvider*>(self)->contains(shape, haylen::core::ContractValues::fromC(area), haylen::core::ContractValues::fromC(point)); });
    }

    [[nodiscard]] static const HaylenGraphics2DPolygonShapes2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DPolygonShapes2DTable table{.create = &PolygonShapes2DProvider::createEntry, .createMorph = &PolygonShapes2DProvider::createMorphEntry, .release = &PolygonShapes2DProvider::releaseEntry, .setProgress = &PolygonShapes2DProvider::setProgressEntry, .contains = &PolygonShapes2DProvider::containsEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
