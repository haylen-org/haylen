#include "xr/InlineRuntime.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::xr {

std::string_view InlineRuntime::getName() noexcept {
    return kName;
}

void InlineRuntime::getSupport(RuntimeClient::Mode mode, HaylenCallback done) {
    const core::ContractCallback answer(done);
    if (mode == RuntimeClient::Mode::Inline) {
        answer.invoke(RuntimeClient::Support::toC({.state = RuntimeClient::SupportState::Granted}).header);
        return;
    }

    const RuntimeClient::Support support{.state = RuntimeClient::SupportState::Unsupported, .reason = "The runtime \"inline\" draws inside the window and has no immersive sessions, which the runtime of XR of a headset, a phone or a browser brings."};
    answer.invoke(RuntimeClient::Support::toC(support).header);
}

SessionClient InlineRuntime::open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient) {
    core::ContractCallback holder(events);
    if (request.mode != RuntimeClient::Mode::Inline) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" has no immersive sessions.");
    }

    if (!InlineSession::isKnownSpace(request.space)) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"inline\" tracks nothing, so its sessions take only the spaces \"viewer\" and \"local\".");
    }

    if (!request.required.empty()) {
        const std::string_view feature = core::ContractValues::fromC(request.required.front());
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The runtime \"inline\" has no feature \"{}\", which the session needs.", feature));
    }

    sessions.push_back(std::make_unique<InlineSession>(*this, engine, std::move(holder)));
    return sessions.back()->getClient();
}

// A session that the update ends is released by the engine after the update, so the list keeps its size while it runs.
void InlineRuntime::update(float delta) {
    const core::Engine::AppState app = engine.getAppState();
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count && index < sessions.size(); ++index) {
        sessions[index]->update(app, delta);
    }
}

void InlineRuntime::forget(const InlineSession& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<InlineSession>& entry) { return entry.get() == &session; });
}

} // namespace haylen::xr
