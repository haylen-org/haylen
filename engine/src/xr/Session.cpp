#include "haylen/xr/Session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "xr/InputDevice.hpp"

namespace haylen::xr {

Session::Session(Mode value, Space place, std::string name, core::Lifetime holder, graphics::Device& device, input::DevicesClient registry) : mode(value), space(place), runtime(std::move(name)), owner(std::move(holder)), graphics(device), images(device), devices(registry) {}

Session::~Session() {
    release();
}

std::string_view Session::getInputLayout(Handedness handedness) noexcept {
    switch (handedness) {
    case Handedness::Left:
        return "xrLeftHand";
    case Handedness::Right:
        return "xrRightHand";
    case Handedness::None:
        break;
    }

    return "xrPointer";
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

std::optional<Session::Pose> Session::getViewerPose() const noexcept {
    if (views.empty()) {
        return std::nullopt;
    }

    math::Vec3 middle;
    for (const View& view : views) {
        middle = middle + view.pose.position;
    }

    return Pose{.position = middle / static_cast<float>(views.size()), .orientation = views.front().pose.orientation};
}

// The point lies on the floor of the space `stage`, where the bounds are, and a point inside them takes the distance to their nearest edge as it is.
float Session::getBoundsDistance(math::Vec3 point) const {
    if (bounds.empty()) {
        throw std::logic_error("The session of XR has no bounds. Ask for the space \"stage\" when the session opens, on a runtime that knows the area that the person walks in.");
    }

    math::Vec3 local = point;
    if (space != Space::Stage) {
        const Location stage = locate(Space::Stage);
        local = stage.pose.orientation.getInverse().rotate(point - stage.pose.position);
    }

    const math::Vec2 floor{local.x, local.z};
    float nearest = std::numeric_limits<float>::infinity();
    for (std::size_t index = 0; index < bounds.size(); ++index) {
        const math::Segment2D edge{.start = bounds[index], .end = bounds[(index + 1) % bounds.size()]};
        nearest = std::min(nearest, math::Geometry2D::distanceToSegment(edge, floor));
    }

    return math::Geometry2D::contains(bounds, floor) ? nearest : -nearest;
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

// A runtime that composes no layers answers `unsupported`, and the layer then draws into images of the engine that the 3D renderer lays into the views.
std::shared_ptr<Layer> Session::addLayer(const Layer::Shape& shape, core::Lifetime holder) {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no layer.");
    }

    Layer::check(shape);
    if (layers.size() >= Layer::kMaxLayers) {
        throw std::invalid_argument("An XR session holds at most 16 layers. Remove a layer before adding another.");
    }

    std::shared_ptr<Layer> layer(new Layer(*this, shape, std::move(holder)));
    try {
        layer->id = client.addLayer(shape);
        layer->composed = true;
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
            throw;
        }

        for (std::size_t face = 0; face < layer->getImageCount(); ++face) {
            layer->targets[face] = graphics.createRenderTarget(static_cast<int>(shape.pixelWidth), static_cast<int>(shape.pixelHeight));
        }
    }

    layers.push_back(layer);
    return layer;
}

void Session::updateLayer(const Layer& layer, const Layer::Shape& shape) const {
    if (layer.composed) {
        client.updateLayer(layer.id, shape);
    }
}

// The runtime forgets a composed layer at once, while the app may still hold the layer, which keeps no image from then on.
void Session::removeLayer(Layer& layer) noexcept {
    if (layer.composed && client.isPresent()) {
        client.removeLayer(layer.id);
    }

    layer.session = nullptr;
    layer.targets = {};
    std::erase_if(layers, [&layer](const std::shared_ptr<Layer>& entry) { return entry.get() == &layer; });
}

void Session::collectLayers() noexcept {
    for (std::size_t index = layers.size(); index > 0; --index) {
        const std::shared_ptr<Layer> layer = layers[index - 1];
        if (layer->owner.isEnded()) {
            removeLayer(*layer);
        }
    }
}

void Session::dropLayers() noexcept {
    while (!layers.empty()) {
        removeLayer(*layers.back());
    }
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

    if (event.kind == SessionClient::EventKind::BoundsChanged) {
        readBounds();
    } else if (event.kind == SessionClient::EventKind::StateChanged) {
        state = event.state;
    } else {
        state = State::Ended;
    }

    if (!isRunning()) {
        views.clear();
        targets.clear();
        shown = false;
        insideBounds.reset();
        readLayers();
        dropInputs();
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

    readLayers();
    readInputs();
    followBounds();
    begun = true;
}

// The bounds take the storage of the bounds before them, and a head inside the old bounds tells again where it is in the new ones.
void Session::readBounds() {
    const std::uint32_t count = client.getBoundsCount();
    bounds.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        bounds[index] = client.getBoundsPoint(index);
    }

    insideBounds.reset();
}

// The head crosses the bounds once the session first knows on which side it is, and whenever it goes to the other side.
void Session::followBounds() {
    const std::optional<Pose> viewer = getViewerPose();
    if (bounds.empty() || !viewer) {
        insideBounds.reset();
        return;
    }

    const bool inside = getBoundsDistance(viewer->position) >= 0.0F;
    if (insideBounds != inside) {
        crossing = inside;
    }

    insideBounds = inside;
}

// Each source keeps its profile and its input device while the runtime lists it, so a frame reads the profile and adds a device only for a source that arrived, and reuses the storage of the frame before.
void Session::readInputs() {
    const std::uint32_t count = client.getInputCount();
    arriving.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        InputSource& source = arriving[index];
        source.state = client.getInputSource(index);
        const auto known = std::ranges::find(inputs, source.state.id, [](const InputSource& entry) { return entry.state.id; });
        if (known != inputs.end()) {
            source.profile.swap(known->profile);
            source.device = std::exchange(known->device, 0);
        } else {
            source.profile.assign(client.getInputProfile(index));
            source.device = 0;
            addInputDevice(source);
        }

        writeInputDevice(source);
    }

    for (const InputSource& gone : inputs) {
        removeInputDevice(gone.device);
    }

    inputs.swap(arriving);
}

// The controls follow the standard mapping of XR controllers, so the action map binds `<xrRightHand>/trigger` on every runtime.
void Session::addInputDevice(InputSource& source) {
    if (!devices.isPresent()) {
        return;
    }

    using Control = input::DevicesClient::Control;
    using Kind = input::ControlKind;
    const std::array<HaylenInputDevicesControl, kInputControls> controls{
        Control::toC({.name = "trigger", .kind = Kind::Button}), Control::toC({.name = "squeeze", .kind = Kind::Button}), Control::toC({.name = "thumbstick", .kind = Kind::Vector2}), Control::toC({.name = "touchpad", .kind = Kind::Vector2}), Control::toC({.name = "thumbstickPress", .kind = Kind::Button}), Control::toC({.name = "touchpadPress", .kind = Kind::Button}), Control::toC({.name = "primary", .kind = Kind::Button}), Control::toC({.name = "secondary", .kind = Kind::Button}), Control::toC({.name = "menu", .kind = Kind::Button}), Control::toC({.name = "triggerTouch", .kind = Kind::Button}), Control::toC({.name = "thumbstickTouch", .kind = Kind::Button}), Control::toC({.name = "touchpadTouch", .kind = Kind::Button}), Control::toC({.name = "primaryTouch", .kind = Kind::Button}), Control::toC({.name = "secondaryTouch", .kind = Kind::Button}),
    };

    auto device = std::make_unique<InputDevice>(client, source.state.id);
    const std::string_view name = source.profile.empty() ? getInputLayout(source.state.handedness) : std::string_view(source.profile);
    source.device = devices.add(device->getClient(), {.layout = getInputLayout(source.state.handedness), .name = name, .controls = controls}, 0);
    inputDevices.emplace(source.device, std::move(device));
}

void Session::writeInputDevice(const InputSource& source) {
    if (source.device == 0) {
        return;
    }

    const SessionClient::InputSource& reported = source.state;
    const auto bit = [](std::uint32_t bits, std::uint32_t button) { return (bits & button) != 0 ? 1.0F : 0.0F; };
    const auto value = [](std::uint32_t control, math::Vec4 numbers) { return input::DevicesClient::Value::toC({.control = control, .value = numbers}); };
    const std::array<HaylenInputDevicesValue, kInputControls> values{
        value(0, {reported.trigger, 0.0F, 0.0F, 0.0F}), value(1, {reported.squeeze, 0.0F, 0.0F, 0.0F}), value(2, {reported.thumbstick.x, reported.thumbstick.y, 0.0F, 0.0F}), value(3, {reported.touchpad.x, reported.touchpad.y, 0.0F, 0.0F}), value(4, {bit(reported.buttons, kThumbstick), 0.0F, 0.0F, 0.0F}), value(5, {bit(reported.buttons, kTouchpad), 0.0F, 0.0F, 0.0F}), value(6, {bit(reported.buttons, kPrimary), 0.0F, 0.0F, 0.0F}), value(7, {bit(reported.buttons, kSecondary), 0.0F, 0.0F, 0.0F}), value(8, {bit(reported.buttons, kMenu), 0.0F, 0.0F, 0.0F}), value(9, {bit(reported.touches, kTrigger), 0.0F, 0.0F, 0.0F}), value(10, {bit(reported.touches, kThumbstick), 0.0F, 0.0F, 0.0F}), value(11, {bit(reported.touches, kTouchpad), 0.0F, 0.0F, 0.0F}), value(12, {bit(reported.touches, kPrimary), 0.0F, 0.0F, 0.0F}), value(13, {bit(reported.touches, kSecondary), 0.0F, 0.0F, 0.0F}),
    };
    devices.write(source.device, values);
}

void Session::removeInputDevice(HaylenHandle device) noexcept {
    if (device == 0) {
        return;
    }

    devices.remove(device);
    inputDevices.erase(device);
}

void Session::dropInputs() noexcept {
    for (const InputSource& source : inputs) {
        removeInputDevice(source.device);
    }

    inputs.clear();
}

// A composed layer draws into the image that the runtime hands out for the frame, and into none while the person sees nothing of it.
void Session::readLayers() {
    for (const std::shared_ptr<Layer>& layer : layers) {
        if (!layer->composed) {
            continue;
        }

        for (std::size_t face = 0; face < layer->getImageCount(); ++face) {
            layer->targets[face] = shown ? images.find(client.getLayerTarget(layer->id, static_cast<std::uint32_t>(face)), stats.frames) : graphics::RenderTarget{};
        }
    }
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
    images.endFrame(stats.frames);
}

void Session::release() noexcept {
    if (!client.isPresent()) {
        return;
    }

    dropLayers();
    dropInputs();
    images.clear();
    std::exchange(client, {}).release();
    listener = {};
    state = State::Ended;
    bounds.clear();
    insideBounds.reset();
    crossing.reset();
    views.clear();
    targets.clear();
    shown = false;
    begun = false;
}

} // namespace haylen::xr
