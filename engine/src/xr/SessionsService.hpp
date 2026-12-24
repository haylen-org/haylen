#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/SlotMap.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/xr/HitTest.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionsClient.hpp"
#include "haylen/xr/SessionsProvider.hpp"

namespace haylen::core {
class Engine;
class LifetimesService;
} // namespace haylen::core

namespace haylen::xr {

class Xr;

// The provider of `haylen.xr.Sessions`, through which plugins of every language open the sessions of the app, follow where the person is and end them.
class SessionsService final : public SessionsProvider {
  public:
    void start(Xr& owner, core::Engine& app) noexcept;
    void stop();

    void getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) override;
    void open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) override;
    void list(HaylenSink sessions) noexcept override;
    [[nodiscard]] SessionsClient::Info getInfo(HaylenHandle session) override;
    [[nodiscard]] SessionClient::Frame getFrame(HaylenHandle session) override;
    [[nodiscard]] SessionClient::View getView(HaylenHandle session, std::uint32_t index) override;
    [[nodiscard]] SessionClient::Location locate(HaylenHandle session, SessionClient::Space space) override;
    void listInputs(HaylenHandle session, HaylenSink inputs) override;
    [[nodiscard]] std::uint32_t readBounds(HaylenHandle session, varn_dataview* points) override;
    [[nodiscard]] SessionsClient::Hands readHands(HaylenHandle session, varn_dataview* joints) override;
    [[nodiscard]] SessionsClient::Body readBody(HaylenHandle session, varn_dataview* joints) override;
    [[nodiscard]] SessionsClient::Face readFace(HaylenHandle session, varn_dataview* expressions) override;
    void listPlanes(HaylenHandle session, HaylenSink planes) override;
    void listSceneMeshes(HaylenHandle session, HaylenSink meshes) override;
    void readSceneMesh(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices) override;
    void listAnchors(HaylenHandle session, HaylenSink anchors) override;
    [[nodiscard]] std::uint64_t addAnchor(HaylenHandle session, const SessionClient::Pose& pose, HaylenOwner owner) override;
    void removeAnchor(HaylenHandle session, std::uint64_t anchor) override;
    [[nodiscard]] HaylenHandle addHitTest(HaylenHandle session, const SessionClient::HitTest& test, HaylenOwner owner) override;
    void readHits(HaylenHandle test, HaylenSink hits) override;
    void removeHitTest(HaylenHandle test) override;
    void listCameras(HaylenHandle session, HaylenSink cameras) override;
    [[nodiscard]] HaylenHandle getCameraTexture(HaylenHandle session, std::uint32_t view, HaylenOwner owner) override;
    [[nodiscard]] SessionsClient::Light getLight(HaylenHandle session) override;
    void listDepths(HaylenHandle session, HaylenSink depths) override;
    void readDepth(HaylenHandle session, std::uint32_t view, varn_dataview* meters) override;
    [[nodiscard]] float getDistance(HaylenHandle session, std::uint32_t view, math::Vec2 point) override;
    void requestModels(HaylenHandle session, std::span<const HaylenString> extensions) override;
    void listModels(HaylenHandle session, HaylenSink models) override;
    void listModelNodes(HaylenHandle session, std::uint64_t model, HaylenSink nodes) override;
    [[nodiscard]] std::span<const std::byte> getModelData(HaylenHandle session, std::uint64_t model) override;
    void close(HaylenHandle session) override;

  private:
    // The bits of what a session may track.
    static constexpr std::uint8_t kHands = 1U << 0U;
    static constexpr std::uint8_t kBody = 1U << 1U;
    static constexpr std::uint8_t kFace = 1U << 2U;
    static constexpr std::uint8_t kPlanes = 1U << 3U;
    static constexpr std::uint8_t kMeshes = 1U << 4U;
    static constexpr std::uint8_t kCameras = 1U << 5U;
    static constexpr std::uint8_t kLight = 1U << 6U;
    static constexpr std::uint8_t kDepths = 1U << 7U;

    // A session with the bits of what its runtime or an extension tracks, which stay set once one of them did.
    struct Entry {
        std::weak_ptr<Session> session;
        std::uint8_t tracked = 0;
    };

    // Returns the session of a handle, and throws `core::ContractError` with `stale` for one that ended.
    [[nodiscard]] std::shared_ptr<Session> get(HaylenHandle session) const;

    // Runs a call of a session and answers `invalid` for a value that it refuses and `unsupported` for a session that does not run.
    template <typename Call> static decltype(auto) answer(const Call& call);

    // Returns the hit test of a handle, and throws `core::ContractError` with `stale` for one that was removed or whose session ended.
    [[nodiscard]] std::shared_ptr<const HitTest> getHitTest(HaylenHandle test) const;

    // Returns the depth of a view, and throws `core::ContractError` with `notFound` for a view without one.
    [[nodiscard]] static const Session::Depth& findDepth(const Session& session, std::uint32_t view);

    // Throws `core::ContractError` with `unsupported` for something that neither the runtime nor an extension of the session tracks: nothing of it was found yet, and the runtime did not enable its feature.
    void requireTracked(HaylenHandle handle, const Session& session, std::uint8_t kind, bool found, std::string_view feature, std::string_view what);

    // The handle of a session, which every plugin that asks for it gets the same.
    [[nodiscard]] HaylenHandle getHandle(const std::shared_ptr<Session>& session);
    [[nodiscard]] static SessionsClient::Info describe(HaylenHandle handle, const Session& session);

    Xr* xr = nullptr;
    core::Engine* engine = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::SlotMap<Entry> handles;
    core::PendingCallbacks callbacks;

    // The outline of the plane that a sink receives, whose storage stays between the calls.
    std::vector<HaylenVec2> outline;

    // The anchors that a list hands a sink, whose storage stays between the calls.
    std::vector<std::shared_ptr<Anchor>> listedAnchors;

    // The hit tests that plugins added, the harmonics of the light and the file of the model that the last call returned.
    core::OwnedEntries<std::shared_ptr<HitTest>> hitTests{[](const std::shared_ptr<HitTest>& test) { test->remove(); }};
    std::array<HaylenVec3, 9> harmonics{};
    std::vector<std::uint8_t> modelData;
};

} // namespace haylen::xr
