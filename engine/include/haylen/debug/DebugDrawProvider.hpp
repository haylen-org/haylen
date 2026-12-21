// The command "haylen engine contract" generates this file from `engine/contract/debug.json`, and the digest of the rest of the file is `94cda328bc3e5c20bfbed67d5a15b0b8b8f428d8b4252ba9b3fe8b01426a2ce0`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::debug {

// The base of an implementation of `haylen.debug.DebugDraw`, whose object fills the table of the contract with the functions of the class.
class DebugDrawProvider {
  public:
    virtual ~DebugDrawProvider() = default;

    DebugDrawProvider(const DebugDrawProvider&) = delete;
    DebugDrawProvider& operator=(const DebugDrawProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DebugDrawClient getClient() noexcept {
        return DebugDrawClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DebugDrawProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DebugDrawProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual DrawingDestination getDestination() noexcept = 0;
    [[nodiscard]] virtual float getUnitSize() noexcept = 0;
    virtual void drawLine(haylen::math::Vec3 from, haylen::math::Vec3 to, float thickness, haylen::math::Color color) noexcept = 0;
    virtual void drawPolyline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept = 0;
    virtual void drawOutline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept = 0;
    virtual void drawCircle(haylen::math::Vec3 center, float radius, haylen::math::Color color) noexcept = 0;
    virtual void drawRing(haylen::math::Vec3 center, float radius, float thickness, haylen::math::Color color) noexcept = 0;
    virtual void drawArc(haylen::math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, haylen::math::Color color) noexcept = 0;
    virtual void drawText(haylen::math::Vec3 position, std::string_view text, float size, haylen::math::Color color) noexcept = 0;
    virtual void setDepthTest(bool enabled) noexcept = 0;

  protected:
    DebugDrawProvider() = default;

  private:
    static uint32_t getDestinationEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "getDestination", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<DebugDrawProvider*>(self)->getDestination()); });
    }

    static float getUnitSizeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "getUnitSize", {}}, [&]() noexcept { return static_cast<DebugDrawProvider*>(self)->getUnitSize(); });
    }

    static void drawLineEntry(void* self, HaylenVec3 from, HaylenVec3 to, float thickness, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawLine", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawLine(haylen::core::ContractValues::fromC(from), haylen::core::ContractValues::fromC(to), thickness, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawPolylineEntry(void* self, const HaylenVec3* points, size_t pointsCount, float thickness, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawPolyline", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawPolyline(pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(points, pointsCount), thickness, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawOutlineEntry(void* self, const HaylenVec3* points, size_t pointsCount, float thickness, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawOutline", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawOutline(pointsCount == 0 ? std::span<const HaylenVec3>() : std::span<const HaylenVec3>(points, pointsCount), thickness, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawCircleEntry(void* self, HaylenVec3 center, float radius, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawCircle", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawCircle(haylen::core::ContractValues::fromC(center), radius, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawRingEntry(void* self, HaylenVec3 center, float radius, float thickness, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawRing", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawRing(haylen::core::ContractValues::fromC(center), radius, thickness, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawArcEntry(void* self, HaylenVec3 center, float radius, float thickness, float startAngle, float endAngle, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawArc", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawArc(haylen::core::ContractValues::fromC(center), radius, thickness, startAngle, endAngle, haylen::core::ContractValues::fromC(color)); });
    }

    static void drawTextEntry(void* self, HaylenVec3 position, HaylenString text, float size, HaylenColor color) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "drawText", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->drawText(haylen::core::ContractValues::fromC(position), haylen::core::ContractValues::fromC(text), size, haylen::core::ContractValues::fromC(color)); });
    }

    static void setDepthTestEntry(void* self, bool enabled) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DebugDrawClient::kName, "setDepthTest", {}}, [&]() noexcept { static_cast<DebugDrawProvider*>(self)->setDepthTest(enabled); });
    }

    [[nodiscard]] static const HaylenDebugDebugDrawTable& getTable() noexcept {
        static constexpr HaylenDebugDebugDrawTable table{.getDestination = &DebugDrawProvider::getDestinationEntry, .getUnitSize = &DebugDrawProvider::getUnitSizeEntry, .drawLine = &DebugDrawProvider::drawLineEntry, .drawPolyline = &DebugDrawProvider::drawPolylineEntry, .drawOutline = &DebugDrawProvider::drawOutlineEntry, .drawCircle = &DebugDrawProvider::drawCircleEntry, .drawRing = &DebugDrawProvider::drawRingEntry, .drawArc = &DebugDrawProvider::drawArcEntry, .drawText = &DebugDrawProvider::drawTextEntry, .setDepthTest = &DebugDrawProvider::setDepthTestEntry};
        return table;
    }
};

} // namespace haylen::debug
