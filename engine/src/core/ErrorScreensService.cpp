#include "core/ErrorScreensService.hpp"

#include <algorithm>
#include <exception>
#include <string>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::core {

// A screen that leaves while it shows hands the error to the screen added before it.
ErrorScreensService::ErrorScreensService(Engine& owner, LifetimesClient lifetimes) : engine(owner), entries(ErrorScreensClient::kName, lifetimes) {
    entries.setLeaving([this](HaylenHandle handle) { forget(handle); });
}

HaylenHandle ErrorScreensService::add(ErrorScreenClient screen, HaylenOwner owner) {
    const HaylenHandle handle = entries.add(screen, owner);
    order.push_back(handle);
    return handle;
}

void ErrorScreensService::remove(HaylenHandle screen) {
    if (showing == screen) {
        showing.reset();
        entries.get(screen).hide();
    }

    entries.remove(screen);
}

void ErrorScreensService::forget(HaylenHandle screen) {
    std::erase(order, screen);
    if (showing == screen) {
        showing.reset();
    }

    if (shown && !showing && !failed) {
        pick();
    }
}

void ErrorScreensService::perform(ErrorScreensClient::Action action) {
    if (engine.getError() == nullptr) {
        throw ContractError(HAYLEN_RESULT_UNSUPPORTED, "No error shows, so the error screen has nothing to do.");
    }

    switch (action) {
    case ErrorScreensClient::Action::Restart:
        engine.requestRestart();
        return;
    case ErrorScreensClient::Action::Back:
        if (!engine.isRecoverable()) {
            throw ContractError(HAYLEN_RESULT_UNSUPPORTED, "The app does not recover from its errors, so the error screen cannot go back to it. Restart the app instead.");
        }

        engine.recover();
        return;
    case ErrorScreensClient::Action::Close:
        if (!engine.isLaunched()) {
            throw ContractError(HAYLEN_RESULT_UNSUPPORTED, "No other app launched the app, so the error screen cannot close it. Restart the app instead.");
        }

        engine.quit();
        return;
    }
}

void ErrorScreensService::show(const AppError& error, std::string_view report, std::string_view phase, bool resumable) {
    hide();
    shown = Shown{.message = error.getMessage(), .file = error.getFile(), .line = error.getLine(), .stack = error.getTraceback(), .report = std::string(report), .phase = std::string(phase), .resumable = resumable};
    pick();
}

ErrorScreenClient::Error ErrorScreensService::describe() const noexcept {
    return {.message = shown->message, .file = shown->file, .line = shown->line, .stack = shown->stack, .report = shown->report, .phase = shown->phase, .resumable = shown->resumable, .canGoBack = engine.isRecoverable(), .canClose = engine.isLaunched()};
}

void ErrorScreensService::pick() {
    if (order.empty()) {
        return;
    }

    const HaylenHandle last = order.back();
    try {
        entries.get(last).show(describe());
        showing = last;
    } catch (const std::exception& exception) {
        fail(last, exception);
    }
}

// The screen that failed hides, so it draws nothing over the screen of the engine.
void ErrorScreensService::fail(HaylenHandle screen, const std::exception& exception) noexcept {
    Log::error("The error screen of a plugin failed, so the engine shows the error itself. {}", exception.what());
    failed = true;
    showing.reset();
    if (const std::optional<ErrorScreenClient> failing = entries.find(screen)) {
        failing->hide();
    }
}

void ErrorScreensService::update() {
    if (!showing) {
        return;
    }

    const HaylenHandle screen = *showing;
    try {
        entries.get(screen).update();
    } catch (const std::exception& exception) {
        fail(screen, exception);
    }
}

void ErrorScreensService::render() {
    if (!showing) {
        return;
    }

    const HaylenHandle screen = *showing;
    try {
        entries.get(screen).render();
    } catch (const std::exception& exception) {
        fail(screen, exception);
    }
}

void ErrorScreensService::hide() noexcept {
    if (const std::optional<HaylenHandle> screen = std::exchange(showing, std::nullopt)) {
        if (const std::optional<ErrorScreenClient> showed = entries.find(*screen)) {
            showed->hide();
        }
    }

    shown.reset();
    failed = false;
}

} // namespace haylen::core
