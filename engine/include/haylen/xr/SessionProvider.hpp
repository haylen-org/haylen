// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `0b3b21e4265eb8ce754fc67ab1ab36f4d37c73c7c466be871f22f8ec74fc5762`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Session`, whose object fills the table of the contract with the functions of the class.
class SessionProvider {
  public:
    virtual ~SessionProvider() = default;

    SessionProvider(const SessionProvider&) = delete;
    SessionProvider& operator=(const SessionProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SessionClient getClient() noexcept {
        return SessionClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SessionProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SessionProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual SessionClient::State getState() noexcept = 0;
    [[nodiscard]] virtual SessionClient::Frame beginFrame() = 0;
    [[nodiscard]] virtual SessionClient::View getView(std::uint32_t index) = 0;
    [[nodiscard]] virtual SessionClient::Target getTarget(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::uint64_t addLayer(const SessionClient::LayerShape& shape) = 0;
    virtual void updateLayer(std::uint64_t layer, const SessionClient::LayerShape& shape) = 0;
    [[nodiscard]] virtual SessionClient::Target getLayerTarget(std::uint64_t layer, std::uint32_t face) = 0;
    virtual void removeLayer(std::uint64_t layer) = 0;
    [[nodiscard]] virtual SessionClient::Location locate(SessionClient::Space space, SessionClient::Space base) = 0;
    [[nodiscard]] virtual std::uint32_t getBoundsCount() noexcept = 0;
    [[nodiscard]] virtual haylen::math::Vec2 getBoundsPoint(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::uint32_t getInputCount() noexcept = 0;
    [[nodiscard]] virtual SessionClient::InputSource getInputSource(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::string_view getInputProfile(std::uint32_t index) = 0;
    virtual void pulse(std::uint64_t input, float strength, float seconds) = 0;
    virtual void endFrame() = 0;
    [[nodiscard]] virtual std::uint32_t getFrameRateCount() noexcept = 0;
    [[nodiscard]] virtual float getOfferedFrameRate(std::uint32_t index) = 0;
    [[nodiscard]] virtual float getFrameRate() noexcept = 0;
    virtual void requestFrameRate(float rate) = 0;
    virtual void requestViewScale(float scale) = 0;
    [[nodiscard]] virtual float getFoveation() noexcept = 0;
    virtual void setFoveation(float level) = 0;
    virtual void close() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    SessionProvider() = default;

  private:
    static uint32_t getStateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getState", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SessionProvider*>(self)->getState()); });
    }

    static HaylenResult beginFrameEntry(void* self, HaylenXrSessionFrame* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "beginFrame", {}}, [&] { *result = SessionClient::Frame::toC(static_cast<SessionProvider*>(self)->beginFrame()); });
    }

    static HaylenResult getViewEntry(void* self, uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getView", {}}, [&] { *result = SessionClient::View::toC(static_cast<SessionProvider*>(self)->getView(index)); });
    }

    static HaylenResult getTargetEntry(void* self, uint32_t index, HaylenXrSessionTarget* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getTarget", {}}, [&] { *result = SessionClient::Target::toC(static_cast<SessionProvider*>(self)->getTarget(index)); });
    }

    static HaylenResult addLayerEntry(void* self, const HaylenXrSessionLayerShape* shape, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "addLayer", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_XR_SESSION_LAYER_SHAPE_TYPE, "haylen.xr.Session.LayerShape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<SessionProvider*>(self)->getKnownChains(), SessionClient::kName, "addLayer");
            *result = static_cast<SessionProvider*>(self)->addLayer(SessionClient::LayerShape::fromC(*shape));
        });
        // clang-format on
    }

    static HaylenResult updateLayerEntry(void* self, uint64_t layer, const HaylenXrSessionLayerShape* shape, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "updateLayer", {{shape == nullptr ? nullptr : &shape->header, HAYLEN_XR_SESSION_LAYER_SHAPE_TYPE, "haylen.xr.Session.LayerShape"}}}, [&] {
            haylen::core::ContractChain::requireKnown(shape->header.next, static_cast<SessionProvider*>(self)->getKnownChains(), SessionClient::kName, "updateLayer");
            static_cast<SessionProvider*>(self)->updateLayer(layer, SessionClient::LayerShape::fromC(*shape));
        });
        // clang-format on
    }

    static HaylenResult getLayerTargetEntry(void* self, uint64_t layer, uint32_t face, HaylenXrSessionTarget* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getLayerTarget", {}}, [&] { *result = SessionClient::Target::toC(static_cast<SessionProvider*>(self)->getLayerTarget(layer, face)); });
    }

    static HaylenResult removeLayerEntry(void* self, uint64_t layer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "removeLayer", {}}, [&] { static_cast<SessionProvider*>(self)->removeLayer(layer); });
    }

    static HaylenResult locateEntry(void* self, uint32_t space, uint32_t base, HaylenXrSessionLocation* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "locate", {}}, [&] { *result = SessionClient::Location::toC(static_cast<SessionProvider*>(self)->locate(static_cast<SessionClient::Space>(space), static_cast<SessionClient::Space>(base))); });
    }

    static uint32_t getBoundsCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getBoundsCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getBoundsCount(); });
    }

    static HaylenResult getBoundsPointEntry(void* self, uint32_t index, HaylenVec2* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getBoundsPoint", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getBoundsPoint(index)); });
    }

    static uint32_t getInputCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getInputCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getInputCount(); });
    }

    static HaylenResult getInputSourceEntry(void* self, uint32_t index, HaylenXrSessionInputSource* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getInputSource", {}}, [&] { *result = SessionClient::InputSource::toC(static_cast<SessionProvider*>(self)->getInputSource(index)); });
    }

    static HaylenResult getInputProfileEntry(void* self, uint32_t index, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getInputProfile", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getInputProfile(index)); });
    }

    static HaylenResult pulseEntry(void* self, uint64_t input, float strength, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "pulse", {}}, [&] { static_cast<SessionProvider*>(self)->pulse(input, strength, seconds); });
    }

    static HaylenResult endFrameEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "endFrame", {}}, [&] { static_cast<SessionProvider*>(self)->endFrame(); });
    }

    static uint32_t getFrameRateCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getFrameRateCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getFrameRateCount(); });
    }

    static HaylenResult getOfferedFrameRateEntry(void* self, uint32_t index, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getOfferedFrameRate", {}}, [&] { *result = static_cast<SessionProvider*>(self)->getOfferedFrameRate(index); });
    }

    static float getFrameRateEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getFrameRate", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getFrameRate(); });
    }

    static HaylenResult requestFrameRateEntry(void* self, float rate, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "requestFrameRate", {}}, [&] { static_cast<SessionProvider*>(self)->requestFrameRate(rate); });
    }

    static HaylenResult requestViewScaleEntry(void* self, float scale, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "requestViewScale", {}}, [&] { static_cast<SessionProvider*>(self)->requestViewScale(scale); });
    }

    static float getFoveationEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getFoveation", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getFoveation(); });
    }

    static HaylenResult setFoveationEntry(void* self, float level, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "setFoveation", {}}, [&] { static_cast<SessionProvider*>(self)->setFoveation(level); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "close", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->close(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "release", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenXrSessionTable& getTable() noexcept {
        static constexpr HaylenXrSessionTable table{.getState = &SessionProvider::getStateEntry, .beginFrame = &SessionProvider::beginFrameEntry, .getView = &SessionProvider::getViewEntry, .getTarget = &SessionProvider::getTargetEntry, .addLayer = &SessionProvider::addLayerEntry, .updateLayer = &SessionProvider::updateLayerEntry, .getLayerTarget = &SessionProvider::getLayerTargetEntry, .removeLayer = &SessionProvider::removeLayerEntry, .locate = &SessionProvider::locateEntry, .getBoundsCount = &SessionProvider::getBoundsCountEntry, .getBoundsPoint = &SessionProvider::getBoundsPointEntry, .getInputCount = &SessionProvider::getInputCountEntry, .getInputSource = &SessionProvider::getInputSourceEntry, .getInputProfile = &SessionProvider::getInputProfileEntry, .pulse = &SessionProvider::pulseEntry, .endFrame = &SessionProvider::endFrameEntry, .getFrameRateCount = &SessionProvider::getFrameRateCountEntry, .getOfferedFrameRate = &SessionProvider::getOfferedFrameRateEntry, .getFrameRate = &SessionProvider::getFrameRateEntry, .requestFrameRate = &SessionProvider::requestFrameRateEntry, .requestViewScale = &SessionProvider::requestViewScaleEntry, .getFoveation = &SessionProvider::getFoveationEntry, .setFoveation = &SessionProvider::setFoveationEntry, .close = &SessionProvider::closeEntry, .release = &SessionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::xr
