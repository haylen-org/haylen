// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `c2fd040221933e25078c84ee0d9471531c8946a8beca977141a9fceb0ad96a97`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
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
    virtual void requestModels(std::span<const HaylenString> extensions) = 0;
    [[nodiscard]] virtual std::uint32_t getModelCount() noexcept = 0;
    [[nodiscard]] virtual SessionClient::Model getModel(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::span<const std::byte> getModelData(std::uint64_t model) = 0;
    [[nodiscard]] virtual std::string_view getModelNodeName(std::uint64_t model, std::uint32_t node) = 0;
    [[nodiscard]] virtual SessionClient::ModelNode getModelNode(std::uint64_t model, std::uint32_t node) = 0;
    [[nodiscard]] virtual std::uint32_t getActionCount() noexcept = 0;
    [[nodiscard]] virtual std::string_view getActionName(std::uint32_t index) = 0;
    [[nodiscard]] virtual SessionClient::ActionState getActionState(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::uint32_t getFeatureCount() noexcept = 0;
    [[nodiscard]] virtual std::string_view getFeature(std::uint32_t index) = 0;
    [[nodiscard]] virtual std::uint32_t getBlendModeCount() noexcept = 0;
    [[nodiscard]] virtual SessionClient::BlendMode getOfferedBlendMode(std::uint32_t index) = 0;
    [[nodiscard]] virtual SessionClient::BlendMode getBlendMode() noexcept = 0;
    virtual void setBlendMode(SessionClient::BlendMode mode) = 0;
    [[nodiscard]] virtual std::uint64_t addAnchor(const SessionClient::Pose& pose) = 0;
    virtual void removeAnchor(std::uint64_t anchor) = 0;
    [[nodiscard]] virtual std::uint64_t addHitTest(const SessionClient::HitTest& test) = 0;
    virtual void removeHitTest(std::uint64_t test) = 0;
    [[nodiscard]] virtual std::uint64_t getNative(std::string_view name) = 0;
    virtual void endFrame() = 0;
    [[nodiscard]] virtual std::uint32_t getFrameRateCount() noexcept = 0;
    [[nodiscard]] virtual float getOfferedFrameRate(std::uint32_t index) = 0;
    [[nodiscard]] virtual float getFrameRate() noexcept = 0;
    virtual void requestFrameRate(float rate) = 0;
    virtual void requestViewScale(float scale) = 0;
    [[nodiscard]] virtual float getFoveation() noexcept = 0;
    virtual void setFoveation(float level) = 0;
    virtual void setDepthRange(float nearPlane, float farPlane) noexcept = 0;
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

    static HaylenResult requestModelsEntry(void* self, const HaylenString* extensions, size_t extensionsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "requestModels", {}}, [&] { static_cast<SessionProvider*>(self)->requestModels(extensionsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(extensions, extensionsCount)); });
    }

    static uint32_t getModelCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getModelCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getModelCount(); });
    }

    static HaylenResult getModelEntry(void* self, uint32_t index, HaylenXrSessionModel* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getModel", {}}, [&] { *result = SessionClient::Model::toC(static_cast<SessionProvider*>(self)->getModel(index)); });
    }

    static HaylenResult getModelDataEntry(void* self, uint64_t model, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getModelData", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getModelData(model)); });
    }

    static HaylenResult getModelNodeNameEntry(void* self, uint64_t model, uint32_t node, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getModelNodeName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getModelNodeName(model, node)); });
    }

    static HaylenResult getModelNodeEntry(void* self, uint64_t model, uint32_t node, HaylenXrSessionModelNode* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getModelNode", {}}, [&] { *result = SessionClient::ModelNode::toC(static_cast<SessionProvider*>(self)->getModelNode(model, node)); });
    }

    static uint32_t getActionCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getActionCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getActionCount(); });
    }

    static HaylenResult getActionNameEntry(void* self, uint32_t index, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getActionName", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getActionName(index)); });
    }

    static HaylenResult getActionStateEntry(void* self, uint32_t index, HaylenXrSessionActionState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getActionState", {}}, [&] { *result = SessionClient::ActionState::toC(static_cast<SessionProvider*>(self)->getActionState(index)); });
    }

    static uint32_t getFeatureCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getFeatureCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getFeatureCount(); });
    }

    static HaylenResult getFeatureEntry(void* self, uint32_t index, HaylenString* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getFeature", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionProvider*>(self)->getFeature(index)); });
    }

    static uint32_t getBlendModeCountEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getBlendModeCount", {}}, [&]() noexcept { return static_cast<SessionProvider*>(self)->getBlendModeCount(); });
    }

    static HaylenResult getOfferedBlendModeEntry(void* self, uint32_t index, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getOfferedBlendMode", {}}, [&] { *result = static_cast<std::uint32_t>(static_cast<SessionProvider*>(self)->getOfferedBlendMode(index)); });
    }

    static uint32_t getBlendModeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getBlendMode", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<SessionProvider*>(self)->getBlendMode()); });
    }

    static HaylenResult setBlendModeEntry(void* self, uint32_t mode, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "setBlendMode", {}}, [&] { static_cast<SessionProvider*>(self)->setBlendMode(static_cast<SessionClient::BlendMode>(mode)); });
    }

    static HaylenResult addAnchorEntry(void* self, const HaylenXrSessionPose* pose, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "addAnchor", {{pose == nullptr ? nullptr : &pose->header, HAYLEN_XR_SESSION_POSE_TYPE, "haylen.xr.Session.Pose"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pose->header.next, static_cast<SessionProvider*>(self)->getKnownChains(), SessionClient::kName, "addAnchor");
            *result = static_cast<SessionProvider*>(self)->addAnchor(SessionClient::Pose::fromC(*pose));
        });
        // clang-format on
    }

    static HaylenResult removeAnchorEntry(void* self, uint64_t anchor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "removeAnchor", {}}, [&] { static_cast<SessionProvider*>(self)->removeAnchor(anchor); });
    }

    static HaylenResult addHitTestEntry(void* self, const HaylenXrSessionHitTest* test, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "addHitTest", {{test == nullptr ? nullptr : &test->header, HAYLEN_XR_SESSION_HIT_TEST_TYPE, "haylen.xr.Session.HitTest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(test->header.next, static_cast<SessionProvider*>(self)->getKnownChains(), SessionClient::kName, "addHitTest");
            *result = static_cast<SessionProvider*>(self)->addHitTest(SessionClient::HitTest::fromC(*test));
        });
        // clang-format on
    }

    static HaylenResult removeHitTestEntry(void* self, uint64_t test, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "removeHitTest", {}}, [&] { static_cast<SessionProvider*>(self)->removeHitTest(test); });
    }

    static HaylenResult getNativeEntry(void* self, HaylenString name, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "getNative", {}}, [&] { *result = static_cast<SessionProvider*>(self)->getNative(haylen::core::ContractValues::fromC(name)); });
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

    static void setDepthRangeEntry(void* self, float nearPlane, float farPlane) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "setDepthRange", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->setDepthRange(nearPlane, farPlane); });
    }

    static void closeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "close", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->close(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionClient::kName, "release", {}}, [&]() noexcept { static_cast<SessionProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenXrSessionTable& getTable() noexcept {
        static constexpr HaylenXrSessionTable table{.getState = &SessionProvider::getStateEntry, .beginFrame = &SessionProvider::beginFrameEntry, .getView = &SessionProvider::getViewEntry, .getTarget = &SessionProvider::getTargetEntry, .addLayer = &SessionProvider::addLayerEntry, .updateLayer = &SessionProvider::updateLayerEntry, .getLayerTarget = &SessionProvider::getLayerTargetEntry, .removeLayer = &SessionProvider::removeLayerEntry, .locate = &SessionProvider::locateEntry, .getBoundsCount = &SessionProvider::getBoundsCountEntry, .getBoundsPoint = &SessionProvider::getBoundsPointEntry, .getInputCount = &SessionProvider::getInputCountEntry, .getInputSource = &SessionProvider::getInputSourceEntry, .getInputProfile = &SessionProvider::getInputProfileEntry, .pulse = &SessionProvider::pulseEntry, .requestModels = &SessionProvider::requestModelsEntry, .getModelCount = &SessionProvider::getModelCountEntry, .getModel = &SessionProvider::getModelEntry, .getModelData = &SessionProvider::getModelDataEntry, .getModelNodeName = &SessionProvider::getModelNodeNameEntry, .getModelNode = &SessionProvider::getModelNodeEntry, .getActionCount = &SessionProvider::getActionCountEntry, .getActionName = &SessionProvider::getActionNameEntry, .getActionState = &SessionProvider::getActionStateEntry, .getFeatureCount = &SessionProvider::getFeatureCountEntry, .getFeature = &SessionProvider::getFeatureEntry, .getBlendModeCount = &SessionProvider::getBlendModeCountEntry, .getOfferedBlendMode = &SessionProvider::getOfferedBlendModeEntry, .getBlendMode = &SessionProvider::getBlendModeEntry, .setBlendMode = &SessionProvider::setBlendModeEntry, .addAnchor = &SessionProvider::addAnchorEntry, .removeAnchor = &SessionProvider::removeAnchorEntry, .addHitTest = &SessionProvider::addHitTestEntry, .removeHitTest = &SessionProvider::removeHitTestEntry, .getNative = &SessionProvider::getNativeEntry, .endFrame = &SessionProvider::endFrameEntry, .getFrameRateCount = &SessionProvider::getFrameRateCountEntry, .getOfferedFrameRate = &SessionProvider::getOfferedFrameRateEntry, .getFrameRate = &SessionProvider::getFrameRateEntry, .requestFrameRate = &SessionProvider::requestFrameRateEntry, .requestViewScale = &SessionProvider::requestViewScaleEntry, .getFoveation = &SessionProvider::getFoveationEntry, .setFoveation = &SessionProvider::setFoveationEntry, .setDepthRange = &SessionProvider::setDepthRangeEntry, .close = &SessionProvider::closeEntry, .release = &SessionProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::xr
