#include "content/UpdateScreensService.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/content/ContentManager.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/Window.hpp"

namespace haylen::content {

// A screen that leaves while it shows hands the wait to the screen added before it.
void UpdateScreensService::start(core::Engine& owner, core::LifetimesClient lifetimes) {
    engine = &owner;
    registry = std::make_unique<core::ContractRegistry<UpdateScreenClient>>(UpdateScreensClient::kName, lifetimes);
    registry->setLeaving([this](HaylenHandle handle) { forget(handle); });
}

void UpdateScreensService::stop() noexcept {
    hide();
    registry.reset();
    order.clear();
    engine = nullptr;
}

core::ContractRegistry<UpdateScreenClient>& UpdateScreensService::require() const {
    if (!registry) {
        throw std::logic_error("The content plugin has not started.");
    }

    return *registry;
}

HaylenHandle UpdateScreensService::add(UpdateScreenClient screen, HaylenOwner owner) {
    const HaylenHandle handle = require().add(screen, owner);
    order.push_back(handle);
    return handle;
}

void UpdateScreensService::remove(HaylenHandle screen) {
    core::ContractRegistry<UpdateScreenClient>& entries = require();
    if (showing == screen) {
        showing.reset();
        entries.get(screen).hide();
    }

    entries.remove(screen);
}

void UpdateScreensService::forget(HaylenHandle screen) {
    std::erase(order, screen);
    if (showing == screen) {
        showing.reset();
    }

    if (waiting && !showing && !failed) {
        pick();
    }
}

void UpdateScreensService::perform(UpdateScreensClient::Action action) {
    static_cast<void>(require());
    ContentManager& content = engine->getContent();
    if (content.getStatus() != ContentManager::Status::Failed) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "No download of the content failed, so the update screen has nothing to try again or to quit for.");
    }

    switch (action) {
    case UpdateScreensClient::Action::Retry:
        content.retry();
        return;
    case UpdateScreensClient::Action::Quit:
        if (!engine->getWindow().canQuit()) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The platform keeps apps from closing themselves, so the update screen cannot quit the app. Offer to try again instead.");
        }

        engine->quit(1);
        return;
    }
}

void UpdateScreensService::show() {
    hide();
    waiting = true;
    pick();
}

void UpdateScreensService::pick() {
    if (order.empty()) {
        return;
    }

    const HaylenHandle last = order.back();
    try {
        require().get(last).show();
        showing = last;
    } catch (const std::exception& exception) {
        fail(last, exception);
    }
}

// The screen that failed hides, so it draws nothing over the screen of the engine.
void UpdateScreensService::fail(HaylenHandle screen, const std::exception& exception) noexcept {
    core::Log::error("The update screen of a plugin failed, so the engine shows the wait for the content itself. {}", exception.what());
    failed = true;
    showing.reset();
    if (const std::optional<UpdateScreenClient> failing = registry->find(screen)) {
        failing->hide();
    }
}

void UpdateScreensService::update(const UpdateScreenClient::Progress& progress) {
    if (!showing) {
        return;
    }

    const HaylenHandle screen = *showing;
    try {
        require().get(screen).update(progress);
    } catch (const std::exception& exception) {
        fail(screen, exception);
    }
}

void UpdateScreensService::render() {
    if (!showing) {
        return;
    }

    const HaylenHandle screen = *showing;
    try {
        require().get(screen).render();
    } catch (const std::exception& exception) {
        fail(screen, exception);
    }
}

void UpdateScreensService::hide() noexcept {
    if (const std::optional<HaylenHandle> screen = std::exchange(showing, std::nullopt)) {
        if (const std::optional<UpdateScreenClient> showed = registry->find(*screen)) {
            showed->hide();
        }
    }

    waiting = false;
    failed = false;
}

} // namespace haylen::content
