#include "xr/WindowSessionStates.hpp"

namespace haylen::xr {

bool WindowSessionStates::isRunning() const noexcept {
    return state == SessionClient::State::Running || state == SessionClient::State::Visible || state == SessionClient::State::Focused;
}

bool WindowSessionStates::isShown() const noexcept {
    return state == SessionClient::State::Visible || state == SessionClient::State::Focused;
}

bool WindowSessionStates::update(core::Engine::AppState app) {
    if (state == SessionClient::State::Ended) {
        return false;
    }

    if (state == SessionClient::State::Stopping) {
        reportState(SessionClient::State::Ended);
        return false;
    }

    if (closing) {
        reportState(SessionClient::State::Stopping);
        return false;
    }

    if (state == SessionClient::State::Idle) {
        reportState(SessionClient::State::Ready);
        return false;
    }

    SessionClient::State following = SessionClient::State::Running;
    if (app == core::Engine::AppState::Active) {
        following = SessionClient::State::Focused;
    } else if (app == core::Engine::AppState::Inactive) {
        following = SessionClient::State::Visible;
    }

    if (following != state) {
        reportState(following);
    }

    return true;
}

void WindowSessionStates::report(const SessionClient::Event& event) {
    events.invoke(SessionClient::Event::toC(event).header);
}

void WindowSessionStates::reportState(SessionClient::State value) {
    state = value;
    report({.kind = SessionClient::EventKind::StateChanged, .state = value});
}

} // namespace haylen::xr
