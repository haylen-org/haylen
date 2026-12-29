#include "runtime/web/xr/Runtime.hpp"

#include <emscripten/em_macros.h>
#include <emscripten/emscripten.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "runtime/sdl/Runtime.hpp"
#include "runtime/web/Page.hpp"
#include "runtime/web/Services.hpp"

// clang-format off
EM_JS_DEPS(haylen_web_xr, "$GL");

EM_JS(void, haylen_js_xr_support, (double question, const char* mode, const char* api), {
    Module.haylenRuntime.page.xr.support(question, UTF8ToString(mode), UTF8ToString(api));
});

// The session binds to the WebGL2 context that the window draws with, or to the WebGPU device of the canvas, which a WebGPU device leaves without a WebGL2 context.
EM_JS(void, haylen_js_xr_open, (double id, const char* mode, const char* space, const char* required, const char* optional, const char* api), {
    const context = GL.currentContext ? GL.currentContext.GLctx : null;
    Module.haylenRuntime.page.xr.open(id, UTF8ToString(mode), UTF8ToString(space), UTF8ToString(required), UTF8ToString(optional), context, UTF8ToString(api));
});
// clang-format on

namespace haylen::platform::web::xr {

// The page and the engine name the values of the contract alike, so a name that the engine does not know is a defect of the page.
template <typename T> T Runtime::readName(std::string_view name) {
    const std::optional<T> value = core::EnumNames<T>::fromName(name);
    if (!value) {
        throw std::logic_error("The page of the runtime named the value \"" + std::string(name) + "\" of XR, which the engine does not know.");
    }

    return *value;
}

void Runtime::getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) {
    core::ContractCallback answer(done);
    if (!onPage) {
        const haylen::xr::RuntimeClient::Support support{.state = haylen::xr::RuntimeClient::SupportState::Unsupported, .reason = kWorkerReason};
        answer.invoke(haylen::xr::RuntimeClient::Support::toC(support).header);
        return;
    }

    const std::uint64_t question = nextQuestion++;
    questions.emplace(question, std::move(answer));
    const std::string name(core::EnumNames<haylen::xr::RuntimeClient::Mode>::name(mode));
    const std::string api(core::EnumNames<gpu::Api>::name(getApi()));
    haylen_js_xr_support(static_cast<double>(question), name.c_str(), api.c_str());
}

// The page answers the request of the session later, since browsers ask the person and start the session asynchronously, so every state and every refusal reaches the session through its events.
haylen::xr::SessionClient Runtime::open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) {
    core::ContractCallback callback(events);
    if (!onPage) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kWorkerReason));
    }

    const std::uint64_t id = nextSession++;
    auto session = std::make_unique<Session>(*this, id, std::move(callback), tracking);
    haylen::xr::SessionClient client = session->getClient();
    sessions.emplace(id, std::move(session));

    const std::string mode(core::EnumNames<haylen::xr::RuntimeClient::Mode>::name(request.mode));
    const std::string space(core::EnumNames<haylen::xr::SessionClient::Space>::name(request.space));
    const std::string required = joinFeatures(request.required);
    const std::string optional = joinFeatures(request.optional);
    const std::string api(core::EnumNames<gpu::Api>::name(getApi()));
    haylen_js_xr_open(static_cast<double>(id), mode.c_str(), space.c_str(), required.c_str(), optional.c_str(), api.c_str());
    return client;
}

void Runtime::answer(std::uint64_t question, std::string_view state, std::string_view reason) {
    const auto found = questions.find(question);
    if (found == questions.end()) {
        throw std::logic_error("The page answered a question of XR that the runtime did not ask.");
    }

    const core::ContractCallback done = std::move(found->second);
    questions.erase(found);
    const haylen::xr::RuntimeClient::Support support{.state = readName<haylen::xr::RuntimeClient::SupportState>(state), .reason = reason};
    done.invoke(haylen::xr::RuntimeClient::Support::toC(support).header);
}

// The page may still report a session that the engine released, whose end the page hears after the release.
void Runtime::report(std::uint64_t session, std::string_view kind, std::string_view state, std::string_view message) const {
    const auto found = sessions.find(session);
    if (found == sessions.end()) {
        return;
    }

    const haylen::xr::SessionClient::Event event{.kind = readName<haylen::xr::SessionClient::EventKind>(kind), .state = readName<haylen::xr::SessionClient::State>(state), .message = message};
    found->second->report(event);
}

void Runtime::forget(std::uint64_t session) noexcept {
    sessions.erase(session);
}

void Runtime::holdFrames(bool held) {
    Page::holdFrameTimes(held);
    if (held) {
        emscripten_pause_main_loop();
        return;
    }

    emscripten_resume_main_loop();
}

// A frame that asks the app to quit gives the frames back to the main callbacks, which end the app as they do on every frame.
void Runtime::playFrame() {
    sdl::Runtime* running = sdl::Runtime::find();
    if (running == nullptr) {
        return;
    }

    if (!running->playFrame()) {
        holdFrames(false);
    }
}

// The contract names the graphics APIs with the names of the device, so a name that it lacks is a defect of the engine.
gpu::Api Runtime::getApi() {
    const std::optional<gpu::Api> api = core::EnumNames<gpu::Api>::fromName(core::EnumNames<gpu::Api>::name(Services::getGraphicsApi()));
    if (!api) {
        throw std::logic_error("The plugin contract has no name for the graphics API of the device.");
    }

    return *api;
}

// The page names the features of WebXR in its own words, which it takes from the names of the engine, so the list crosses as one line.
std::string Runtime::joinFeatures(std::span<const HaylenString> features) {
    std::string line;
    for (const HaylenString& feature : features) {
        if (!line.empty()) {
            line += ',';
        }

        line += core::ContractValues::fromC(feature);
    }

    return line;
}

} // namespace haylen::platform::web::xr
