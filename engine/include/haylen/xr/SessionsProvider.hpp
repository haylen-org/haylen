// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `2be3722a2baa70ea47a71f38979f003f2959555aab00b2d144ca3ec50dce3337`.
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
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionsClient.hpp"

namespace haylen::xr {

// The base of an implementation of `haylen.xr.Sessions`, whose object fills the table of the contract with the functions of the class.
class SessionsProvider {
  public:
    virtual ~SessionsProvider() = default;

    SessionsProvider(const SessionsProvider&) = delete;
    SessionsProvider& operator=(const SessionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SessionsClient getClient() noexcept {
        return SessionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SessionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SessionsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SessionsClient getInner() const noexcept {
        return SessionsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) = 0;
    virtual void open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) = 0;
    virtual void list(HaylenSink sessions) noexcept = 0;
    [[nodiscard]] virtual SessionsClient::Info getInfo(HaylenHandle session) = 0;
    [[nodiscard]] virtual SessionClient::Frame getFrame(HaylenHandle session) = 0;
    [[nodiscard]] virtual SessionClient::View getView(HaylenHandle session, std::uint32_t index) = 0;
    [[nodiscard]] virtual SessionClient::Location locate(HaylenHandle session, SessionClient::Space space) = 0;
    virtual void listInputs(HaylenHandle session, HaylenSink inputs) = 0;
    [[nodiscard]] virtual std::uint32_t readBounds(HaylenHandle session, varn_dataview* points) = 0;
    [[nodiscard]] virtual SessionsClient::Hands readHands(HaylenHandle session, varn_dataview* joints) = 0;
    [[nodiscard]] virtual SessionsClient::Body readBody(HaylenHandle session, varn_dataview* joints) = 0;
    [[nodiscard]] virtual SessionsClient::Face readFace(HaylenHandle session, varn_dataview* expressions) = 0;
    virtual void listPlanes(HaylenHandle session, HaylenSink planes) = 0;
    virtual void listSceneMeshes(HaylenHandle session, HaylenSink meshes) = 0;
    virtual void readSceneMesh(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices) = 0;
    virtual void listAnchors(HaylenHandle session, HaylenSink anchors) = 0;
    virtual std::uint64_t addAnchor(HaylenHandle session, const SessionClient::Pose& pose, HaylenOwner owner) = 0;
    virtual void removeAnchor(HaylenHandle session, std::uint64_t anchor) = 0;
    virtual HaylenHandle addHitTest(HaylenHandle session, const SessionClient::HitTest& test, HaylenOwner owner) = 0;
    virtual void readHits(HaylenHandle test, HaylenSink hits) = 0;
    virtual void removeHitTest(HaylenHandle test) = 0;
    virtual void listCameras(HaylenHandle session, HaylenSink cameras) = 0;
    [[nodiscard]] virtual HaylenHandle getCameraTexture(HaylenHandle session, std::uint32_t view, HaylenOwner owner) = 0;
    [[nodiscard]] virtual SessionsClient::Light getLight(HaylenHandle session) = 0;
    virtual void listDepths(HaylenHandle session, HaylenSink depths) = 0;
    virtual void readDepth(HaylenHandle session, std::uint32_t view, varn_dataview* meters) = 0;
    [[nodiscard]] virtual float getDistance(HaylenHandle session, std::uint32_t view, haylen::math::Vec2 point) = 0;
    virtual void requestModels(HaylenHandle session, std::span<const HaylenString> extensions) = 0;
    virtual void listModels(HaylenHandle session, HaylenSink models) = 0;
    virtual void listModelNodes(HaylenHandle session, std::uint64_t model, HaylenSink nodes) = 0;
    [[nodiscard]] virtual std::span<const std::byte> getModelData(HaylenHandle session, std::uint64_t model) = 0;
    virtual void close(HaylenHandle session) = 0;

  protected:
    SessionsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult getSupportEntry(void* self, uint32_t mode, HaylenOwner owner, HaylenCallback answered, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getSupport", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(answered);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SessionsProvider*>(self)->getSupport(static_cast<RuntimeClient::Mode>(mode), owner, answered);
        });
        // clang-format on
    }

    static HaylenResult openEntry(void* self, const HaylenXrSessionsOptions* options, HaylenOwner owner, HaylenCallback opened, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_XR_SESSIONS_OPTIONS_TYPE, "haylen.xr.Sessions.Options"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_XR_SESSIONS_OPTIONS_TYPE) {
                static_cast<SessionsProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(opened);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "open");
            const auto optionsValue = SessionsClient::Options::fromC(*options);
            handed.pass();
            static_cast<SessionsProvider*>(self)->open(optionsValue, owner, opened);
        });
        // clang-format on
    }

    static void listEntry(void* self, HaylenSink sessions) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "list", {}}, [&]() noexcept { static_cast<SessionsProvider*>(self)->list(sessions); });
    }

    static HaylenResult getInfoEntry(void* self, HaylenHandle session, HaylenXrSessionsInfo* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getInfo", {}}, [&] { *result = SessionsClient::Info::toC(static_cast<SessionsProvider*>(self)->getInfo(session)); });
    }

    static HaylenResult getFrameEntry(void* self, HaylenHandle session, HaylenXrSessionFrame* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getFrame", {}}, [&] { *result = SessionClient::Frame::toC(static_cast<SessionsProvider*>(self)->getFrame(session)); });
    }

    static HaylenResult getViewEntry(void* self, HaylenHandle session, uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getView", {}}, [&] { *result = SessionClient::View::toC(static_cast<SessionsProvider*>(self)->getView(session, index)); });
    }

    static HaylenResult locateEntry(void* self, HaylenHandle session, uint32_t space, HaylenXrSessionLocation* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "locate", {}}, [&] { *result = SessionClient::Location::toC(static_cast<SessionsProvider*>(self)->locate(session, static_cast<SessionClient::Space>(space))); });
    }

    static HaylenResult listInputsEntry(void* self, HaylenHandle session, HaylenSink inputs, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listInputs", {}}, [&] { static_cast<SessionsProvider*>(self)->listInputs(session, inputs); });
    }

    static HaylenResult readBoundsEntry(void* self, HaylenHandle session, varn_dataview* points, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readBounds", {}}, [&] { *result = static_cast<SessionsProvider*>(self)->readBounds(session, points); });
    }

    static HaylenResult readHandsEntry(void* self, HaylenHandle session, varn_dataview* joints, HaylenXrSessionsHands* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readHands", {}}, [&] { *result = SessionsClient::Hands::toC(static_cast<SessionsProvider*>(self)->readHands(session, joints)); });
    }

    static HaylenResult readBodyEntry(void* self, HaylenHandle session, varn_dataview* joints, HaylenXrSessionsBody* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readBody", {}}, [&] { *result = SessionsClient::Body::toC(static_cast<SessionsProvider*>(self)->readBody(session, joints)); });
    }

    static HaylenResult readFaceEntry(void* self, HaylenHandle session, varn_dataview* expressions, HaylenXrSessionsFace* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readFace", {}}, [&] { *result = SessionsClient::Face::toC(static_cast<SessionsProvider*>(self)->readFace(session, expressions)); });
    }

    static HaylenResult listPlanesEntry(void* self, HaylenHandle session, HaylenSink planes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listPlanes", {}}, [&] { static_cast<SessionsProvider*>(self)->listPlanes(session, planes); });
    }

    static HaylenResult listSceneMeshesEntry(void* self, HaylenHandle session, HaylenSink meshes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listSceneMeshes", {}}, [&] { static_cast<SessionsProvider*>(self)->listSceneMeshes(session, meshes); });
    }

    static HaylenResult readSceneMeshEntry(void* self, HaylenHandle session, uint64_t mesh, varn_dataview* vertices, varn_dataview* indices, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readSceneMesh", {}}, [&] { static_cast<SessionsProvider*>(self)->readSceneMesh(session, mesh, vertices, indices); });
    }

    static HaylenResult listAnchorsEntry(void* self, HaylenHandle session, HaylenSink anchors, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listAnchors", {}}, [&] { static_cast<SessionsProvider*>(self)->listAnchors(session, anchors); });
    }

    static HaylenResult addAnchorEntry(void* self, HaylenHandle session, const HaylenXrSessionPose* pose, HaylenOwner owner, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "addAnchor", {{pose == nullptr ? nullptr : &pose->header, HAYLEN_XR_SESSION_POSE_TYPE, "haylen.xr.Session.Pose"}}}, [&] {
            haylen::core::ContractChain::requireKnown(pose->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "addAnchor");
            *result = static_cast<SessionsProvider*>(self)->addAnchor(session, SessionClient::Pose::fromC(*pose), owner);
        });
        // clang-format on
    }

    static HaylenResult removeAnchorEntry(void* self, HaylenHandle session, uint64_t anchor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "removeAnchor", {}}, [&] { static_cast<SessionsProvider*>(self)->removeAnchor(session, anchor); });
    }

    static HaylenResult addHitTestEntry(void* self, HaylenHandle session, const HaylenXrSessionHitTest* test, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "addHitTest", {{test == nullptr ? nullptr : &test->header, HAYLEN_XR_SESSION_HIT_TEST_TYPE, "haylen.xr.Session.HitTest"}}}, [&] {
            haylen::core::ContractChain::requireKnown(test->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "addHitTest");
            *result = static_cast<SessionsProvider*>(self)->addHitTest(session, SessionClient::HitTest::fromC(*test), owner);
        });
        // clang-format on
    }

    static HaylenResult readHitsEntry(void* self, HaylenHandle test, HaylenSink hits, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readHits", {}}, [&] { static_cast<SessionsProvider*>(self)->readHits(test, hits); });
    }

    static HaylenResult removeHitTestEntry(void* self, HaylenHandle test, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "removeHitTest", {}}, [&] { static_cast<SessionsProvider*>(self)->removeHitTest(test); });
    }

    static HaylenResult listCamerasEntry(void* self, HaylenHandle session, HaylenSink cameras, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listCameras", {}}, [&] { static_cast<SessionsProvider*>(self)->listCameras(session, cameras); });
    }

    static HaylenResult getCameraTextureEntry(void* self, HaylenHandle session, uint32_t view, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getCameraTexture", {}}, [&] { *result = static_cast<SessionsProvider*>(self)->getCameraTexture(session, view, owner); });
    }

    static HaylenResult getLightEntry(void* self, HaylenHandle session, HaylenXrSessionsLight* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getLight", {}}, [&] { *result = SessionsClient::Light::toC(static_cast<SessionsProvider*>(self)->getLight(session)); });
    }

    static HaylenResult listDepthsEntry(void* self, HaylenHandle session, HaylenSink depths, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listDepths", {}}, [&] { static_cast<SessionsProvider*>(self)->listDepths(session, depths); });
    }

    static HaylenResult readDepthEntry(void* self, HaylenHandle session, uint32_t view, varn_dataview* meters, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "readDepth", {}}, [&] { static_cast<SessionsProvider*>(self)->readDepth(session, view, meters); });
    }

    static HaylenResult getDistanceEntry(void* self, HaylenHandle session, uint32_t view, HaylenVec2 point, float* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getDistance", {}}, [&] { *result = static_cast<SessionsProvider*>(self)->getDistance(session, view, haylen::core::ContractValues::fromC(point)); });
    }

    static HaylenResult requestModelsEntry(void* self, HaylenHandle session, const HaylenString* extensions, size_t extensionsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "requestModels", {}}, [&] { static_cast<SessionsProvider*>(self)->requestModels(session, extensionsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(extensions, extensionsCount)); });
    }

    static HaylenResult listModelsEntry(void* self, HaylenHandle session, HaylenSink models, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listModels", {}}, [&] { static_cast<SessionsProvider*>(self)->listModels(session, models); });
    }

    static HaylenResult listModelNodesEntry(void* self, HaylenHandle session, uint64_t model, HaylenSink nodes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "listModelNodes", {}}, [&] { static_cast<SessionsProvider*>(self)->listModelNodes(session, model, nodes); });
    }

    static HaylenResult getModelDataEntry(void* self, HaylenHandle session, uint64_t model, HaylenBytes* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getModelData", {}}, [&] { *result = haylen::core::ContractValues::toC(static_cast<SessionsProvider*>(self)->getModelData(session, model)); });
    }

    static HaylenResult closeEntry(void* self, HaylenHandle session, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "close", {}}, [&] { static_cast<SessionsProvider*>(self)->close(session); });
    }

    [[nodiscard]] static const HaylenXrSessionsTable& getTable() noexcept {
        static constexpr HaylenXrSessionsTable table{.getSupport = &SessionsProvider::getSupportEntry, .open = &SessionsProvider::openEntry, .list = &SessionsProvider::listEntry, .getInfo = &SessionsProvider::getInfoEntry, .getFrame = &SessionsProvider::getFrameEntry, .getView = &SessionsProvider::getViewEntry, .locate = &SessionsProvider::locateEntry, .listInputs = &SessionsProvider::listInputsEntry, .readBounds = &SessionsProvider::readBoundsEntry, .readHands = &SessionsProvider::readHandsEntry, .readBody = &SessionsProvider::readBodyEntry, .readFace = &SessionsProvider::readFaceEntry, .listPlanes = &SessionsProvider::listPlanesEntry, .listSceneMeshes = &SessionsProvider::listSceneMeshesEntry, .readSceneMesh = &SessionsProvider::readSceneMeshEntry, .listAnchors = &SessionsProvider::listAnchorsEntry, .addAnchor = &SessionsProvider::addAnchorEntry, .removeAnchor = &SessionsProvider::removeAnchorEntry, .addHitTest = &SessionsProvider::addHitTestEntry, .readHits = &SessionsProvider::readHitsEntry, .removeHitTest = &SessionsProvider::removeHitTestEntry, .listCameras = &SessionsProvider::listCamerasEntry, .getCameraTexture = &SessionsProvider::getCameraTextureEntry, .getLight = &SessionsProvider::getLightEntry, .listDepths = &SessionsProvider::listDepthsEntry, .readDepth = &SessionsProvider::readDepthEntry, .getDistance = &SessionsProvider::getDistanceEntry, .requestModels = &SessionsProvider::requestModelsEntry, .listModels = &SessionsProvider::listModelsEntry, .listModelNodes = &SessionsProvider::listModelNodesEntry, .getModelData = &SessionsProvider::getModelDataEntry, .close = &SessionsProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::xr
