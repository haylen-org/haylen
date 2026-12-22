#pragma once

#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The states of a session that draws into the window of the app, which the runtimes `inline` and `simulator` share. The session reports `ready` in the update after it opened, then follows the app, `focused` while it is active, `visible` while it shows without the focus and `running` in the background, and once the app closed it, `stopping` and `ended` in the updates that follow, so the app hears every state on the frame thread outside its own call.
class WindowSessionStates final {
  public:
    explicit WindowSessionStates(core::ContractCallback callback) : events(std::move(callback)) {}

    [[nodiscard]] SessionClient::State getState() const noexcept {
        return state;
    }

    [[nodiscard]] bool isRunning() const noexcept;

    // Tells whether the person sees the frames of the session.
    [[nodiscard]] bool isShown() const noexcept;

    void close() noexcept {
        closing = true;
    }

    // Moves the session one step toward the state of the app, and tells whether it runs after the step, so its clock moves on.
    bool update(core::Engine::AppState app);

    // Reports an event of the session that keeps its state, such as other bounds.
    void report(const SessionClient::Event& event);

  private:
    void reportState(SessionClient::State value);

    core::ContractCallback events;
    SessionClient::State state = SessionClient::State::Idle;
    bool closing = false;
};

} // namespace haylen::xr
