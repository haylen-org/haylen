#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/SlotMap.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionsClient.hpp"
#include "haylen/xr/SessionsProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::xr {

class Session;
class Xr;

// The provider of `haylen.xr.Sessions`, through which plugins of every language open the sessions of the app, follow where the person is and end them.
class SessionsService final : public SessionsProvider {
  public:
    void start(Xr& owner, const core::LifetimesService& owners) noexcept;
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
    void close(HaylenHandle session) override;

  private:
    // The bits of what a session may track.
    static constexpr std::uint8_t kHands = 1U << 0U;
    static constexpr std::uint8_t kBody = 1U << 1U;
    static constexpr std::uint8_t kFace = 1U << 2U;
    static constexpr std::uint8_t kPlanes = 1U << 3U;
    static constexpr std::uint8_t kMeshes = 1U << 4U;

    // A session with the bits of what its runtime or an extension tracks, which stay set once one of them did.
    struct Entry {
        std::weak_ptr<Session> session;
        std::uint8_t tracked = 0;
    };

    // Returns the session of a handle, and throws `core::ContractError` with `stale` for one that ended.
    [[nodiscard]] std::shared_ptr<Session> get(HaylenHandle session) const;

    // Throws `core::ContractError` with `unsupported` for something that neither the runtime nor an extension of the session tracks: nothing of it was found yet, and the runtime did not enable its feature.
    void requireTracked(HaylenHandle handle, const Session& session, std::uint8_t kind, bool found, std::string_view feature, std::string_view what);

    // The handle of a session, which every plugin that asks for it gets the same.
    [[nodiscard]] HaylenHandle getHandle(const std::shared_ptr<Session>& session);
    [[nodiscard]] static SessionsClient::Info describe(HaylenHandle handle, const Session& session);

    Xr* xr = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::SlotMap<Entry> handles;
    core::PendingCallbacks callbacks;

    // The outline of the plane that a sink receives, whose storage stays between the calls.
    std::vector<HaylenVec2> outline;
};

} // namespace haylen::xr
