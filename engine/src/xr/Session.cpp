#include "haylen/xr/Session.hpp"

#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"

namespace haylen::xr {

Session::~Session() {
    release();
}

bool Session::isRunning() const noexcept {
    return state == State::Running || state == State::Visible || state == State::Focused;
}

Session::Location Session::locate(Space target) const {
    if (!client.isPresent() || !isRunning()) {
        throw std::logic_error("The session of XR does not run, so it locates no space. Locate spaces while its state is \"running\", \"visible\" or \"focused\".");
    }

    return client.locate(target, space);
}

std::vector<float> Session::getFrameRates() const {
    std::vector<float> rates;
    if (!client.isPresent()) {
        return rates;
    }

    const std::uint32_t count = client.getFrameRateCount();
    rates.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        rates.push_back(client.getOfferedFrameRate(index));
    }

    return rates;
}

float Session::getFrameRate() const noexcept {
    return client.isPresent() ? client.getFrameRate() : 0.0F;
}

void Session::requestFrameRate(float rate) const {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no frame rate.");
    }

    client.requestFrameRate(rate);
}

void Session::requestViewScale(float scale) const {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no scale of its views.");
    }

    client.requestViewScale(scale);
}

float Session::getFoveation() const noexcept {
    return client.isPresent() ? client.getFoveation() : 0.0F;
}

void Session::setFoveation(float level) const {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no foveation.");
    }

    client.setFoveation(level);
}

void Session::close() noexcept {
    if (client.isPresent() && state != State::Stopping) {
        client.close();
    }
}

// The callback reaches the session only while it lives, so a runtime that reports after the session was destroyed changes nothing.
HaylenCallback Session::makeEvents(const std::shared_ptr<Session>& session) {
    // clang-format off
    std::function<void(const SessionClient::Event&)> report = [living = std::weak_ptr<Session>(session)](const SessionClient::Event& event) {
        if (const std::shared_ptr<Session> target = living.lock()) {
            target->apply(event);
        }
    };
    // clang-format on
    return core::ContractCallback::make(std::move(report));
}

// The runtime may report the first states while it opens the session, which the session applies before it holds its client.
void Session::open(const std::shared_ptr<Session>& session, const RuntimeClient& source, const RuntimeClient::Request& request, Listener value) {
    session->listener = std::move(value);
    session->client = source.open(request, makeEvents(session));
}

// A session that ended reports nothing more, so what its runtime sends after that is dropped.
void Session::apply(const SessionClient::Event& event) {
    if (state == State::Ended) {
        return;
    }

    if (event.kind == SessionClient::EventKind::StateChanged) {
        state = event.state;
    } else {
        state = State::Ended;
    }

    if (!isRunning()) {
        views.clear();
        targets.clear();
        shown = false;
    }

    if (listener) {
        listener(*this, event);
    }
}

// The views and their images are read into storage that the next frames reuse, so a frame allocates nothing once the session drew its first one, and a frame that nobody sees asks for no image.
void Session::beginFrame() {
    const SessionClient::Frame frame = client.beginFrame();
    countFrame(frame.displayTime);
    displayTime = frame.displayTime;
    shown = frame.shouldRender;
    views.resize(frame.viewCount);
    for (std::uint32_t index = 0; index < frame.viewCount; ++index) {
        views[index] = client.getView(index);
    }

    const std::uint32_t drawn = shown ? frame.viewCount : 0;
    targets.resize(drawn);
    for (std::uint32_t index = 0; index < drawn; ++index) {
        targets[index] = client.getTarget(index);
    }

    begun = true;
}

// A frame that shows later than one period of the frame rate after the frame before it missed the periods between them, which the person saw as the frame before reprojected.
void Session::countFrame(double shownAt) noexcept {
    ++stats.frames;
    if (displayTime <= 0.0 || shownAt <= displayTime) {
        return;
    }

    stats.frameSeconds = shownAt - displayTime;
    const float rate = client.getFrameRate();
    if (rate <= 0.0F) {
        return;
    }

    const double periods = std::round(stats.frameSeconds * static_cast<double>(rate));
    stats.missedFrames += periods > 1.0 ? static_cast<std::uint64_t>(periods) - 1 : 0;
}

void Session::endFrame() {
    if (!std::exchange(begun, false)) {
        return;
    }

    client.endFrame();
}

void Session::release() noexcept {
    if (!client.isPresent()) {
        return;
    }

    std::exchange(client, {}).release();
    listener = {};
    state = State::Ended;
    views.clear();
    targets.clear();
    shown = false;
    begun = false;
}

} // namespace haylen::xr
