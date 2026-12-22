#include "xr/SimulatorRuntime.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::xr {

std::string_view SimulatorRuntime::getName() noexcept {
    return kName;
}

void SimulatorRuntime::getSupport(RuntimeClient::Mode mode, HaylenCallback done) {
    const core::ContractCallback answer(done);
    if (mode == RuntimeClient::Mode::ImmersiveVr) {
        answer.invoke(RuntimeClient::Support::toC({.state = RuntimeClient::SupportState::Granted}).header);
        return;
    }

    const std::string_view reason = mode == RuntimeClient::Mode::Inline ? "The runtime \"simulator\" runs only \"immersiveVr\", while the runtime \"inline\" runs the sessions in the window." : "The runtime \"simulator\" shows no room around the person, so it runs only \"immersiveVr\".";
    answer.invoke(RuntimeClient::Support::toC({.state = RuntimeClient::SupportState::Unsupported, .reason = reason}).header);
}

SessionClient SimulatorRuntime::open(const RuntimeClient::Request& request, HaylenCallback events, TrackingClient) {
    core::ContractCallback holder(events);
    if (request.mode != RuntimeClient::Mode::ImmersiveVr) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"simulator\" runs only \"immersiveVr\".");
    }

    if (!request.required.empty()) {
        const std::string_view feature = core::ContractValues::fromC(request.required.front());
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The runtime \"simulator\" has no feature \"{}\", which the session needs.", feature));
    }

    sessions.push_back(std::make_unique<SimulatorSession>(*this, engine, request.space, std::move(holder)));
    return sessions.back()->getClient();
}

// A session that the update ends is released by the engine after the update, so the list keeps its size while it runs.
void SimulatorRuntime::update(float delta) {
    const core::Engine::AppState app = engine.getAppState();
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count && index < sessions.size(); ++index) {
        sessions[index]->update(app, delta);
    }
}

void SimulatorRuntime::forget(const SimulatorSession& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<SimulatorSession>& entry) { return entry.get() == &session; });
}

} // namespace haylen::xr
