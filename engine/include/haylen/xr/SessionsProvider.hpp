// The command "haylen engine contract" generates this file from `engine/contract/xr.json`, and the digest of the rest of the file is `3088b2b221fd72401122d2ecb399f0e2f2cb00d23ae7f5b0f4e5a45d2a42b13d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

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
    virtual void close(HaylenHandle session) = 0;

  protected:
    SessionsProvider() = default;

  private:
    static HaylenResult getSupportEntry(void* self, uint32_t mode, HaylenOwner owner, HaylenCallback answered, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "getSupport", {}}, [&] { static_cast<SessionsProvider*>(self)->getSupport(static_cast<RuntimeClient::Mode>(mode), owner, answered); });
    }

    static HaylenResult openEntry(void* self, const HaylenXrSessionsOptions* options, HaylenOwner owner, HaylenCallback opened, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "open", {{options == nullptr ? nullptr : &options->header, HAYLEN_XR_SESSIONS_OPTIONS_TYPE, "haylen.xr.Sessions.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SessionsProvider*>(self)->getKnownChains(), SessionsClient::kName, "open");
            static_cast<SessionsProvider*>(self)->open(SessionsClient::Options::fromC(*options), owner, opened);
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

    static HaylenResult closeEntry(void* self, HaylenHandle session, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SessionsClient::kName, "close", {}}, [&] { static_cast<SessionsProvider*>(self)->close(session); });
    }

    [[nodiscard]] static const HaylenXrSessionsTable& getTable() noexcept {
        static constexpr HaylenXrSessionsTable table{.getSupport = &SessionsProvider::getSupportEntry, .open = &SessionsProvider::openEntry, .list = &SessionsProvider::listEntry, .getInfo = &SessionsProvider::getInfoEntry, .getFrame = &SessionsProvider::getFrameEntry, .getView = &SessionsProvider::getViewEntry, .locate = &SessionsProvider::locateEntry, .listInputs = &SessionsProvider::listInputsEntry, .readBounds = &SessionsProvider::readBoundsEntry, .readHands = &SessionsProvider::readHandsEntry, .readBody = &SessionsProvider::readBodyEntry, .readFace = &SessionsProvider::readFaceEntry, .listPlanes = &SessionsProvider::listPlanesEntry, .listSceneMeshes = &SessionsProvider::listSceneMeshesEntry, .readSceneMesh = &SessionsProvider::readSceneMeshEntry, .listAnchors = &SessionsProvider::listAnchorsEntry, .close = &SessionsProvider::closeEntry};
        return table;
    }
};

} // namespace haylen::xr
