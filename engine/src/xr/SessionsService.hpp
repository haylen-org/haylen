#pragma once

#include <cstdint>
#include <memory>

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
    void close(HaylenHandle session) override;

  private:
    // Returns the session of a handle, and throws `core::ContractError` with `stale` for one that ended.
    [[nodiscard]] std::shared_ptr<Session> get(HaylenHandle session) const;

    // The handle of a session, which every plugin that asks for it gets the same.
    [[nodiscard]] HaylenHandle getHandle(const std::shared_ptr<Session>& session);
    [[nodiscard]] static SessionsClient::Info describe(HaylenHandle handle, const Session& session);

    Xr* xr = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    core::SlotMap<std::weak_ptr<Session>> handles;
    core::PendingCallbacks callbacks;
};

} // namespace haylen::xr
