#include "ArRuntime.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <string>

#include <haylen/contract/c/HaylenPlatform.h>

#include "Contract.hpp"

namespace native_demo_plugin {

const HaylenXrRuntimeTable ArRuntime::kTable{&ArRuntime::getName, &ArRuntime::getSupport, &ArRuntime::open};

// A session that the update ends is released by the engine after the update, so the list keeps its size while it runs.
void ArRuntime::update(double delta) {
    const std::size_t count = sessions.size();
    for (std::size_t index = 0; index < count && index < sessions.size(); ++index) {
        sessions[index]->update(delta);
    }
}

HaylenVec2 ArRuntime::getWindowSize() const {
    return static_cast<const HaylenPlatformWindowTable*>(window.table)->getFramebufferSize(window.self);
}

void ArRuntime::forget(const ArSession& session) noexcept {
    std::erase_if(sessions, [&session](const std::unique_ptr<ArSession>& entry) { return entry.get() == &session; });
}

HaylenString ArRuntime::getName(void*) noexcept {
    return Contract::text(kName);
}

HaylenResult ArRuntime::getSupport(void*, std::uint32_t mode, HaylenCallback done, HaylenError* error) noexcept {
    const haylen::core::ContractCallback answer(done);
    HaylenXrRuntimeSupport support{};
    support.header.type = HAYLEN_XR_RUNTIME_SUPPORT_TYPE;
    support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_GRANTED;
    if (mode != HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR) {
        support.state = HAYLEN_XR_RUNTIME_SUPPORT_STATE_UNSUPPORTED;
        support.reason = Contract::text("The runtime \"nativeDemo\" of the Native Demo plugin runs only sessions of augmented reality.");
    }

    // clang-format off
    return Contract::guard(error, [&] {
        answer.invoke(support.header);
        return HAYLEN_RESULT_OK;
    });
    // clang-format on
}

HaylenResult ArRuntime::open(void* self, const HaylenXrRuntimeRequest* request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) noexcept {
    auto* runtime = static_cast<ArRuntime*>(self);
    return Contract::guard(error, [&] { return runtime->openSession(*request, events, tracking, result, error); });
}

// The room has no bounds that a person set up, so the session takes every space but `stage`, and a required feature that the room does not have refuses it.
HaylenResult ArRuntime::openSession(const HaylenXrRuntimeRequest& request, HaylenCallback events, HaylenObject tracking, HaylenObject* result, HaylenError* error) {
    haylen::core::ContractCallback reports(events);
    if (request.mode != HAYLEN_XR_RUNTIME_MODE_IMMERSIVE_AR) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" of the Native Demo plugin runs only sessions of augmented reality.");
    }

    if (request.space == HAYLEN_XR_SESSION_SPACE_STAGE || request.space == HAYLEN_XR_SESSION_SPACE_VIEWER) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" follows a phone in a room without bounds, so its sessions take the spaces \"local\", \"localFloor\" and \"unbounded\".");
    }

    std::vector<std::string_view> enabled;
    for (const HaylenString feature : std::span(request.required, request.requiredCount)) {
        if (!enable(enabled, feature)) {
            const std::string message = std::format("The runtime \"nativeDemo\" of the Native Demo plugin has no feature \"{}\", which the session needs.", Contract::view(feature));
            return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, message);
        }
    }

    for (const HaylenString feature : std::span(request.optional, request.optionalCount)) {
        enable(enabled, feature);
    }

    sessions.push_back(std::make_unique<ArSession>(*this, std::move(reports), tracking, request.space, std::move(enabled)));
    *result = sessions.back()->getObject();
    return HAYLEN_RESULT_OK;
}

// Enables a feature that the session knows once, and tells whether it knows it.
bool ArRuntime::enable(std::vector<std::string_view>& enabled, HaylenString name) {
    const auto known = std::ranges::find(ArSession::kFeatures, Contract::view(name));
    if (known == ArSession::kFeatures.end()) {
        return false;
    }

    if (std::ranges::find(enabled, *known) == enabled.end()) {
        enabled.push_back(*known);
    }

    return true;
}

} // namespace native_demo_plugin
