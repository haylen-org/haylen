#include "haylen/xr/Session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "xr/InputDevice.hpp"
#include "xr/TrackingSource.hpp"

namespace haylen::xr {

Session::Session(Mode value, Space place, std::string name, core::Lifetime holder, graphics::Device& device, input::DevicesClient registry, input::ActionSources* sources) : mode(value), space(place), runtime(std::move(name)), owner(std::move(holder)), graphics(device), images(device), devices(registry), actionSources(sources) {
    hands[0].handedness = Handedness::Left;
    hands[1].handedness = Handedness::Right;
}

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

void Session::requestModels(std::span<const std::string_view> extensions) {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it has no models of controllers.");
    }

    if (modelExtensions && std::ranges::equal(*modelExtensions, extensions)) {
        return;
    }

    std::vector<HaylenString> names;
    names.reserve(extensions.size());
    for (const std::string_view extension : extensions) {
        names.push_back(core::ContractValues::toC(extension));
    }

    client.requestModels(names);
    modelExtensions.emplace(extensions.begin(), extensions.end());
}

std::vector<std::uint8_t> Session::readModelData(std::uint64_t model) const {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it has no models of controllers.");
    }

    const std::span<const std::byte> data = client.getModelData(model);
    std::vector<std::uint8_t> bytes(data.size());
    std::ranges::transform(data, bytes.begin(), [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return bytes;
}

void Session::setDepthRange(float nearPlane, float farPlane) const noexcept {
    if (client.isPresent()) {
        client.setDepthRange(nearPlane, farPlane);
    }
}

std::vector<std::string> Session::getFeatures() const {
    std::vector<std::string> features;
    if (!client.isPresent()) {
        return features;
    }

    const std::uint32_t count = client.getFeatureCount();
    features.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        features.emplace_back(client.getFeature(index));
    }

    return features;
}

std::vector<Session::BlendMode> Session::getBlendModes() const {
    std::vector<BlendMode> modes;
    if (!client.isPresent()) {
        return modes;
    }

    const std::uint32_t count = client.getBlendModeCount();
    modes.reserve(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        modes.push_back(client.getOfferedBlendMode(index));
    }

    return modes;
}

Session::BlendMode Session::getBlendMode() const noexcept {
    return client.isPresent() ? client.getBlendMode() : BlendMode::Opaque;
}

void Session::setBlendMode(BlendMode value) const {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no blend mode.");
    }

    client.setBlendMode(value);
}

// A runtime that tracks no anchors answers `unsupported`, and the anchor then keeps the pose that the app gave it, which is where the app saw it in this frame.
std::shared_ptr<Anchor> Session::addAnchor(const Pose& pose, core::Lifetime holder) {
    if (!client.isPresent() || !isRunning()) {
        throw std::logic_error("The session of XR does not run, so it takes no anchor. Add anchors while its state is \"running\", \"visible\" or \"focused\".");
    }

    if (anchors.size() >= kMaxAnchors) {
        throw std::invalid_argument("An XR session holds at most 256 anchors. Remove an anchor before adding another.");
    }

    const std::uint64_t id = nextId++;
    Origin origin{.source = Anchor::kKeptSource, .key = id};
    try {
        origin = {.source = 0, .key = client.addAnchor(pose)};
    } catch (const core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_UNSUPPORTED) {
            throw;
        }
    }

    std::shared_ptr<Anchor> anchor(new Anchor(*this, id, origin, true, std::move(holder)));
    anchor->location = {.tracked = true, .pose = pose};
    anchors.push_back(anchor);
    changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Added, .id = id});
    return anchor;
}

// The runtime forgets an anchor of its own at once, while the app may still hold the anchor, which stays where it was last.
void Session::removeAnchor(Anchor& anchor) noexcept {
    if (anchor.origin.source == 0 && anchor.addedByApp && client.isPresent()) {
        client.removeAnchor(anchor.origin.key);
    }

    anchor.session = nullptr;
    changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Removed, .id = anchor.id});
    std::erase_if(anchors, [&anchor](const std::shared_ptr<Anchor>& entry) { return entry.get() == &anchor; });
}

void Session::collectAnchors() noexcept {
    for (std::size_t index = anchors.size(); index > 0; --index) {
        const std::shared_ptr<Anchor> anchor = anchors[index - 1];
        if (anchor->addedByApp && anchor->owner.isEnded()) {
            removeAnchor(*anchor);
        }
    }
}

void Session::attach(HaylenHandle handle, const ExtensionClient& extension) {
    Attachment& attachment = attachments.emplace_back(Attachment{.handle = handle, .client = extension, .tracking = std::make_unique<TrackingSource>(*this, nextSource++)});
    try {
        extension.start(client, attachment.tracking->getClient());
    } catch (...) {
        attachments.pop_back();
        throw;
    }
}

void Session::detach(HaylenHandle handle) noexcept {
    const auto found = std::ranges::find(attachments, handle, &Attachment::handle);
    if (found == attachments.end()) {
        return;
    }

    const Attachment attachment = std::move(*found);
    attachments.erase(found);
    attachment.client.stop(client);
    dropSource(attachment.tracking->getSource());
}

// An extension that fails a frame leaves the session with what it published, and its failure reaches the app as an error of the engine, while the other extensions go on.
void Session::updateExtensions(const SessionClient::Frame& frame) {
    for (std::size_t index = 0; index < attachments.size();) {
        const Attachment& attachment = attachments[index];
        try {
            attachment.client.update(client, frame);
            ++index;
        } catch (const core::ContractError& error) {
            const std::string message = std::format("The extension \"{}\" of XR failed a frame and left the session. {}", attachment.client.getName(), error.what());
            detach(attachment.handle);
            if (reporter) {
                reporter(message);
            }
        }
    }
}

// A hand that the runtime and an extension both publish takes what came last, and only the source that published it last loses it.
void Session::trackHand(std::uint32_t source, const TrackingClient::Hand& hand, std::span<const HaylenXrTrackingJoint> joints) {
    if (hand.handedness == Handedness::None) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A hand of XR is the left or the right hand.");
    }

    if (joints.size() != Hand::kJoints) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A hand of XR has 26 joints in the order of the hand skeleton of XR, while {} came.", joints.size()));
    }

    if (!std::isfinite(hand.pinch) || hand.pinch < 0.0F || hand.pinch > 1.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pinch of a hand of XR runs from 0 to 1.");
    }

    const std::size_t side = hand.handedness == Handedness::Left ? 0 : 1;
    Hand& target = hands[side];
    target.pinch = hand.pinch;
    target.aim = hand.aim;
    for (std::size_t index = 0; index < Hand::kJoints; ++index) {
        target.joints[index] = TrackingClient::Joint::fromC(joints[index]);
    }

    handSources[side] = source;
    if (!target.tracked) {
        target.tracked = true;
        changes.push_back({.kind = TrackingChange::Kind::Hand, .change = Change::Added, .handedness = hand.handedness});
    }
}

void Session::loseHand(std::uint32_t source, Handedness handedness) noexcept {
    if (handedness == Handedness::None) {
        return;
    }

    const std::size_t side = handedness == Handedness::Left ? 0 : 1;
    Hand& target = hands[side];
    if (!target.tracked || handSources[side] != source) {
        return;
    }

    target.tracked = false;
    changes.push_back({.kind = TrackingChange::Kind::Hand, .change = Change::Removed, .handedness = handedness});
}

// A plane changes for the app when its outline, its alignment or its label change, while its pose follows the tracking in every frame.
void Session::trackPlane(std::uint32_t source, const TrackingClient::Plane& plane, std::span<const HaylenVec2> polygon) {
    if (polygon.size() < 3) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The outline of a plane of XR needs at least three points.");
    }

    const Origin origin{.source = source, .key = plane.id};
    const auto known = std::ranges::find(planeOrigins, origin);
    const bool added = known == planeOrigins.end();
    if (added) {
        planes.emplace_back().id = nextId++;
        planeOrigins.push_back(origin);
    }

    Plane& target = added ? planes.back() : planes[static_cast<std::size_t>(known - planeOrigins.begin())];
    const auto same = [](math::Vec2 kept, HaylenVec2 given) { return kept == core::ContractValues::fromC(given); };
    const bool changed = target.alignment != plane.alignment || target.label != plane.label || !std::ranges::equal(target.polygon, polygon, same);
    target.pose = plane.pose;
    if (!added && !changed) {
        return;
    }

    target.alignment = plane.alignment;
    target.label.assign(plane.label);
    target.polygon.resize(polygon.size());
    std::ranges::transform(polygon, target.polygon.begin(), [](HaylenVec2 point) { return core::ContractValues::fromC(point); });
    changes.push_back({.kind = TrackingChange::Kind::Plane, .change = added ? Change::Added : Change::Changed, .id = target.id});
}

void Session::losePlane(std::uint32_t source, std::uint64_t key) {
    const auto known = std::ranges::find(planeOrigins, Origin{.source = source, .key = key});
    if (known == planeOrigins.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The plane of XR was never published, or it was removed.");
    }

    const auto index = known - planeOrigins.begin();
    changes.push_back({.kind = TrackingChange::Kind::Plane, .change = Change::Removed, .id = planes[static_cast<std::size_t>(index)].id});
    planes.erase(planes.begin() + index);
    planeOrigins.erase(known);
}

// Every mesh that a source publishes again is a mesh that changed, with a revision of its own.
void Session::trackMesh(std::uint32_t source, const TrackingClient::SceneMesh& mesh, std::span<const HaylenVec3> vertices, std::span<const std::uint32_t> indices) {
    if (indices.size() % 3 != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A mesh of XR takes three indices for each triangle.");
    }

    if (std::ranges::any_of(indices, [&vertices](std::uint32_t index) { return index >= vertices.size(); })) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An index of a mesh of XR names a vertex that the mesh does not have.");
    }

    const Origin origin{.source = source, .key = mesh.id};
    const auto known = std::ranges::find(meshOrigins, origin);
    const bool added = known == meshOrigins.end();
    if (added) {
        meshes.emplace_back().id = nextId++;
        meshOrigins.push_back(origin);
    }

    SceneMesh& target = added ? meshes.back() : meshes[static_cast<std::size_t>(known - meshOrigins.begin())];
    ++target.revision;
    target.pose = mesh.pose;
    target.label.assign(mesh.label);
    target.vertices.resize(vertices.size());
    std::ranges::transform(vertices, target.vertices.begin(), [](HaylenVec3 point) { return core::ContractValues::fromC(point); });
    target.indices.assign(indices.begin(), indices.end());
    changes.push_back({.kind = TrackingChange::Kind::SceneMesh, .change = added ? Change::Added : Change::Changed, .id = target.id});
}

void Session::loseMesh(std::uint32_t source, std::uint64_t key) {
    const auto known = std::ranges::find(meshOrigins, Origin{.source = source, .key = key});
    if (known == meshOrigins.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The mesh of XR was never published, or it was removed.");
    }

    const auto index = known - meshOrigins.begin();
    changes.push_back({.kind = TrackingChange::Kind::SceneMesh, .change = Change::Removed, .id = meshes[static_cast<std::size_t>(index)].id});
    meshes.erase(meshes.begin() + index);
    meshOrigins.erase(known);
}

// An anchor that the runtime follows for the app arrives under the number that the runtime gave it, and every other one is an anchor of the runtime or an extension, which changes for the app when the runtime loses it or finds it again.
void Session::trackAnchor(std::uint32_t source, const TrackingClient::Anchor& anchor) {
    const Origin origin{.source = source, .key = anchor.id};
    const auto known = std::ranges::find(anchors, origin, [](const std::shared_ptr<Anchor>& entry) { return entry->origin; });
    if (known == anchors.end()) {
        if (anchors.size() >= kMaxAnchors) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "An XR session holds at most 256 anchors, so it takes no other one.");
        }

        std::shared_ptr<Anchor> added(new Anchor(*this, nextId++, origin, false, {}));
        added->location = anchor.location;
        added->persistentId.assign(anchor.persistentId);
        added->label.assign(anchor.label);
        anchors.push_back(added);
        changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Added, .id = added->id});
        return;
    }

    Anchor& target = **known;
    const bool changed = target.location.tracked != anchor.location.tracked || target.persistentId != anchor.persistentId || target.label != anchor.label;
    target.location = anchor.location;
    if (changed) {
        target.persistentId.assign(anchor.persistentId);
        target.label.assign(anchor.label);
        changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Changed, .id = target.id});
    }
}

// An anchor that the runtime took out for the app is gone for the app too.
void Session::loseAnchor(std::uint32_t source, std::uint64_t key) {
    const auto known = std::ranges::find(anchors, Origin{.source = source, .key = key}, [](const std::shared_ptr<Anchor>& entry) { return entry->origin; });
    if (known == anchors.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The anchor of XR was never published, or it was removed.");
    }

    const std::shared_ptr<Anchor> anchor = *known;
    anchor->session = nullptr;
    anchors.erase(known);
    changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Removed, .id = anchor->id});
}

// What a source published leaves with it, while the anchors that the app added through the runtime stay with the app.
void Session::dropSource(std::uint32_t source) noexcept {
    for (std::size_t side = 0; side < hands.size(); ++side) {
        loseHand(source, hands[side].handedness);
    }

    for (std::size_t index = planeOrigins.size(); index > 0; --index) {
        if (planeOrigins[index - 1].source == source) {
            changes.push_back({.kind = TrackingChange::Kind::Plane, .change = Change::Removed, .id = planes[index - 1].id});
            planes.erase(planes.begin() + static_cast<std::ptrdiff_t>(index - 1));
            planeOrigins.erase(planeOrigins.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }

    for (std::size_t index = meshOrigins.size(); index > 0; --index) {
        if (meshOrigins[index - 1].source == source) {
            changes.push_back({.kind = TrackingChange::Kind::SceneMesh, .change = Change::Removed, .id = meshes[index - 1].id});
            meshes.erase(meshes.begin() + static_cast<std::ptrdiff_t>(index - 1));
            meshOrigins.erase(meshOrigins.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }

    for (std::size_t index = anchors.size(); index > 0; --index) {
        const std::shared_ptr<Anchor> anchor = anchors[index - 1];
        if (anchor->origin.source == source && !anchor->addedByApp) {
            anchor->session = nullptr;
            changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Removed, .id = anchor->id});
            anchors.erase(anchors.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }
}

// The session tells every extension that it ended and forgets all it tracked, without changes for the app, which hears that the session ended.
void Session::dropTracking() noexcept {
    while (!attachments.empty()) {
        const Attachment attachment = std::move(attachments.back());
        attachments.pop_back();
        attachment.client.stop(client);
    }

    for (const std::shared_ptr<Anchor>& anchor : anchors) {
        anchor->session = nullptr;
    }

    anchors.clear();
    planes.clear();
    planeOrigins.clear();
    meshes.clear();
    meshOrigins.clear();
    hands[0].tracked = false;
    hands[1].tracked = false;
    changes.clear();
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
void Session::open(const std::shared_ptr<Session>& session, const RuntimeClient& source, const RuntimeClient::Request& request, Listener value, Reporter failures) {
    session->listener = std::move(value);
    session->reporter = std::move(failures);
    session->runtimeTracking = std::make_unique<TrackingSource>(*session, 0);
    session->client = source.open(request, makeEvents(session), session->runtimeTracking->getClient());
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
        models.clear();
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
    readActions();
    readModels();
    followBounds();
    updateExtensions(frame);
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

// A model keeps the names of its nodes while the runtime offers it, so a frame reads only the states of its nodes and allocates nothing once the models stay.
void Session::readModels() {
    const std::uint32_t count = client.getModelCount();
    arrivingModels.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        Model& model = arrivingModels[index];
        model.state = client.getModel(index);
        const std::uint64_t id = model.state.id;
        const auto known = std::ranges::find(models, id, [](const Model& entry) { return entry.state.id; });
        if (known != models.end() && known->nodeNames.size() == model.state.nodeCount) {
            model.nodeNames.swap(known->nodeNames);
        } else {
            model.nodeNames.resize(model.state.nodeCount);
            for (std::uint32_t node = 0; node < model.state.nodeCount; ++node) {
                model.nodeNames[node].assign(client.getModelNodeName(id, node));
            }
        }

        model.nodes.resize(model.state.nodeCount);
        for (std::uint32_t node = 0; node < model.state.nodeCount; ++node) {
            model.nodes[node] = client.getModelNode(id, node);
        }
    }

    models.swap(arrivingModels);
}

// The controls follow the standard mapping of XR controllers, so the action map binds `<xrRightHand>/trigger` on every runtime.
void Session::addInputDevice(InputSource& source) {
    if (!devices.isPresent()) {
        return;
    }

    std::array<HaylenInputDevicesControl, kInputControls> controls{};
    for (std::size_t index = 0; index < kControls.size(); ++index) {
        controls[index] = input::DevicesClient::Control::toC({.name = kControls[index].name, .kind = kControls[index].kind});
    }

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
    dropActions();
}

// The actions that the runtime reads itself take the place of their bindings to the controls of the hands, as sources of the action map that the session keeps while it runs.
void Session::readActions() {
    if (actionSources == nullptr) {
        return;
    }

    const std::uint32_t count = client.getActionCount();
    if (actions.size() != count) {
        dropActions();
        const std::vector<std::string> layouts{std::string(getInputLayout(Handedness::Left)), std::string(getInputLayout(Handedness::Right))};
        for (std::uint32_t index = 0; index < count; ++index) {
            actions.push_back(actionSources->add(std::string(client.getActionName(index)), layouts, owner));
        }
    }

    for (std::uint32_t index = 0; index < count; ++index) {
        const SessionClient::ActionState read = client.getActionState(index);
        actionSources->update(actions[index], read.value, read.vector);
    }
}

void Session::dropActions() noexcept {
    if (actionSources == nullptr) {
        return;
    }

    for (const std::uint64_t source : actions) {
        actionSources->remove(source);
    }

    actions.clear();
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
    models.clear();
    dropTracking();
    images.clear();
    std::exchange(client, {}).release();
    runtimeTracking.reset();
    listener = {};
    reporter = {};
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
