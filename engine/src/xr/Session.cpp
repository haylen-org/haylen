#include "haylen/xr/Session.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include "gpu/PlatformFrames.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Segment2D.hpp"
#include "haylen/platform/VideoStream.hpp"
#include "platform/PushedFrames.hpp"
#include "xr/InputDevice.hpp"
#include "xr/TrackingSource.hpp"

namespace haylen::xr {

Session::Session(Mode value, Space place, HaylenHandle handle, std::string name, core::Lifetime holder, graphics::Device& device, const InputDevices& inputRegistry, input::ActionSources* sources) : mode(value), space(place), runtimeHandle(handle), runtime(std::move(name)), owner(std::move(holder)), graphics(device), images(device), devices(inputRegistry.registry), devicesOwner(inputRegistry.owner), actionSources(sources) {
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

float Session::getBoundsDistance(math::Vec3 point) const {
    if (bounds.empty()) {
        throw std::logic_error("The session of XR has no bounds. Ask for the space \"stage\" when the session opens, on a runtime that knows the area that the person walks in.");
    }

    return measureBounds(locateStage().pose, point);
}

Session::Location Session::locateStage() const {
    return space == Space::Stage ? Location{.tracked = true, .pose = {}} : locate(Space::Stage);
}

// The point lies on the floor of the space `stage`, where the bounds are, and a point inside them takes the distance to their nearest edge as it is.
float Session::measureBounds(const Pose& stage, math::Vec3 point) const {
    const math::Vec3 local = stage.orientation.getInverse().rotate(point - stage.position);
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

    if (!pose.position.isFinite() || !(std::abs(pose.orientation.getLength() - 1.0F) < 1e-3F)) {
        throw std::invalid_argument("The pose of an anchor of XR needs a finite position and a normalized orientation.");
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
        try {
            client.removeAnchor(anchor.origin.key);
        } catch (const core::ContractError& error) {
            reportFailure(error.what());
        }
    }

    anchor.session = nullptr;
    changes.push_back({.kind = TrackingChange::Kind::Anchor, .change = Change::Removed, .id = anchor.id});
    std::erase_if(anchors, [&anchor](const std::shared_ptr<Anchor>& entry) { return entry.get() == &anchor; });
}

// A runtime that fails to take something out, such as one that lost its headset, keeps nothing for the app, which hears why as an error of the engine unless the session ended.
void Session::reportFailure(const std::string& message) const noexcept {
    if (state == State::Ended) {
        core::Log::warning("{}", message);
        return;
    }

    if (reporter) {
        reporter(message);
    }
}

void Session::collectAnchors() noexcept {
    for (std::size_t index = anchors.size(); index > 0; --index) {
        const std::shared_ptr<Anchor> anchor = anchors[index - 1];
        if (anchor->addedByApp && anchor->owner.isEnded()) {
            removeAnchor(*anchor);
        }
    }
}

// The runtime casts the ray from its next frame on under the number that it returns, which its hits come under.
std::shared_ptr<HitTest> Session::addHitTest(const HitTest::Options& options, core::Lifetime holder) {
    if (!client.isPresent() || !isRunning()) {
        throw std::logic_error("The session of XR does not run, so it takes no hit test. Add hit tests while its state is \"running\", \"visible\" or \"focused\".");
    }

    if (options.direction.isZero() || !options.direction.isFinite() || !options.origin.isFinite()) {
        throw std::invalid_argument("A hit test of XR needs a finite origin and a direction with a length.");
    }

    if ((options.kinds & kHitKinds) == 0) {
        throw std::invalid_argument("A hit test of XR meets at least one of planes, points, meshes and depth.");
    }

    if (hitTests.size() >= kMaxHitTests) {
        throw std::invalid_argument("An XR session holds at most 64 hit tests. Remove a hit test before adding another.");
    }

    const std::uint64_t key = client.addHitTest(options);
    std::shared_ptr<HitTest> test(new HitTest(*this, key, options, std::move(holder)));
    hitTests.push_back(test);
    return test;
}

void Session::removeHitTest(HitTest& test) noexcept {
    if (client.isPresent()) {
        try {
            client.removeHitTest(test.key);
        } catch (const core::ContractError& error) {
            reportFailure(error.what());
        }
    }

    test.session = nullptr;
    test.hits.clear();
    std::erase_if(hitTests, [&test](const std::shared_ptr<HitTest>& entry) { return entry.get() == &test; });
}

void Session::collectHitTests() noexcept {
    for (std::size_t index = hitTests.size(); index > 0; --index) {
        const std::shared_ptr<HitTest> test = hitTests[index - 1];
        if (test->owner.isEnded()) {
            removeHitTest(*test);
        }
    }
}

void Session::attach(HaylenHandle handle, const ExtensionClient& extension) {
    const std::uint32_t source = nextSource++;
    const Attachment& attachment = attachments.emplace_back(Attachment{.handle = handle, .client = extension, .tracking = std::make_unique<TrackingSource>(*this, source)});
    try {
        extension.start(client, attachment.tracking->getClient());
    } catch (...) {
        std::erase_if(attachments, [handle](const Attachment& entry) { return entry.handle == handle; });
        dropSource(source);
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

// An extension that fails a frame leaves the session with what it published, and its failure reaches the app as an error of the engine, while the other extensions go on. An extension may also leave the registry while it updates, which takes it out of the list that this walks.
void Session::updateExtensions(const SessionClient::Frame& frame) {
    for (std::size_t index = 0; index < attachments.size();) {
        const HaylenHandle handle = attachments[index].handle;
        const ExtensionClient extension = attachments[index].client;
        try {
            extension.update(client, frame);
        } catch (const core::ContractError& error) {
            const std::string message = std::format("The extension \"{}\" of XR failed a frame and left the session. {}", extension.getName(), error.what());
            detach(handle);
            if (reporter) {
                reporter(message);
            }
        }

        if (index < attachments.size() && attachments[index].handle == handle) {
            ++index;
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

// A body that the runtime and an extension both publish takes what came last, as a hand does, and only the source that published it last loses it.
void Session::trackBody(std::uint32_t source, std::span<const HaylenXrTrackingBodyJoint> joints) {
    if (joints.size() != Body::kJoints) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A body of XR has 22 joints in the order of the humanoid profile, while {} came.", joints.size()));
    }

    for (const HaylenXrTrackingBodyJoint& joint : joints) {
        if (!(joint.confidence >= 0.0F && joint.confidence <= 1.0F)) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The confidence of a joint of a body of XR runs from 0 to 1.");
        }
    }

    for (std::size_t index = 0; index < Body::kJoints; ++index) {
        body.joints[index] = TrackingClient::BodyJoint::fromC(joints[index]);
    }

    bodySource = source;
    if (!body.tracked) {
        body.tracked = true;
        changes.push_back({.kind = TrackingChange::Kind::Body, .change = Change::Added});
    }
}

void Session::loseBody(std::uint32_t source) noexcept {
    if (!body.tracked || bodySource != source) {
        return;
    }

    body.tracked = false;
    changes.push_back({.kind = TrackingChange::Kind::Body, .change = Change::Removed});
}

void Session::trackFace(std::uint32_t source, const TrackingClient::Face& published, std::span<const float> weights) {
    if (weights.size() != Face::kExpressions) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A face of XR has the weights of 52 expressions, while {} came.", weights.size()));
    }

    const auto inRange = [](float value) { return value >= 0.0F && value <= 1.0F; };
    if (!inRange(published.upperConfidence) || !inRange(published.lowerConfidence)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The confidence of a face of XR runs from 0 to 1.");
    }

    if (!std::ranges::all_of(weights, inRange)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The weight of an expression of a face of XR runs from 0 to 1.");
    }

    face.location = published.location;
    face.upperConfidence = published.upperConfidence;
    face.lowerConfidence = published.lowerConfidence;
    std::ranges::copy(weights, face.weights.begin());

    faceSource = source;
    if (!face.tracked) {
        face.tracked = true;
        changes.push_back({.kind = TrackingChange::Kind::Face, .change = Change::Added});
    }
}

void Session::loseFace(std::uint32_t source) noexcept {
    if (!face.tracked || faceSource != source) {
        return;
    }

    face.tracked = false;
    changes.push_back({.kind = TrackingChange::Kind::Face, .change = Change::Removed});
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

// The hits of a hit test take the storage of the hits before them, and a hit names the plane that the app knows under its own number.
void Session::trackHits(std::uint32_t source, std::uint64_t key, std::span<const HaylenXrTrackingHit> published) {
    const auto known = std::ranges::find(hitTests, key, [](const std::shared_ptr<HitTest>& entry) { return entry->key; });
    if (source != 0 || known == hitTests.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The hit test of XR was never added to the runtime, or it was removed.");
    }

    HitTest& test = **known;
    test.hits.resize(published.size());
    for (std::size_t index = 0; index < published.size(); ++index) {
        const TrackingClient::Hit hit = TrackingClient::Hit::fromC(published[index]);
        if (!std::isfinite(hit.distance) || hit.distance < 0.0F) {
            test.hits.clear();
            throw core::ContractError(HAYLEN_RESULT_INVALID, "The distance of a hit of XR is a finite number of at least 0.");
        }

        const auto plane = std::ranges::find(planeOrigins, Origin{.source = source, .key = hit.plane});
        const std::uint64_t number = hit.plane != 0 && plane != planeOrigins.end() ? planes[static_cast<std::size_t>(plane - planeOrigins.begin())].id : 0;
        test.hits[index] = {.pose = hit.pose, .distance = hit.distance, .kind = hit.kind, .plane = number};
    }
}

// The camera of a view keeps one stream while a source publishes it, whose texture the device made at once, so the stream refuses a buffer that the graphics API does not import while the runtime still hears it.
void Session::trackCamera(std::uint32_t source, const TrackingClient::CameraImage& image, const gpu::PlatformFrame& frame, double timestamp, HaylenCallback released) {
    const std::uint32_t view = image.view;
    // clang-format off
    gpu::Device::ExternalFrame made = gpu::PlatformFrames::make(frame, [callback = core::ContractCallback(released), view, timestamp]() {
        const HaylenXrTrackingCameraReleased arguments = TrackingClient::CameraReleased::toC({.view = view, .timestamp = timestamp});
        callback.invoke(arguments.header);
    });
    // clang-format on

    platform::VideoStream& stream = findCamera(source, image);
    try {
        stream.push(std::move(made), timestamp);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, failure.what());
    }
}

void Session::trackCameraPixels(std::uint32_t source, const TrackingClient::CameraImage& image, const TrackingClient::CameraPixels& pixels) {
    platform::PushedFrames::checkPixels(pixels.pixels, pixels.width, pixels.height, pixels.stride);
    platform::VideoStream& stream = findCamera(source, image);
    stream.push(pixels.pixels.data(), static_cast<int>(pixels.width), static_cast<int>(pixels.height), pixels.stride, pixels.timestamp);
}

// The camera of a view belongs to the source that published it first, until that source removes it.
platform::VideoStream& Session::findCamera(std::uint32_t source, const TrackingClient::CameraImage& image) {
    const auto known = std::ranges::find(cameras, image.view, &Camera::view);
    if (known != cameras.end()) {
        const auto index = static_cast<std::size_t>(known - cameras.begin());
        if (cameraFeeds[index].source != source) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The camera of view {} of the XR session comes from another source, which removes it first.", image.view));
        }

        known->u = image.u;
        known->v = image.v;
        return *cameraFeeds[index].stream;
    }

    auto stream = std::make_shared<platform::VideoStream>(platform::VideoStream::Format::Rgba8, 0, 0);
    static_cast<void>(stream->getExternalTexture()->getTexture(graphics));
    cameras.push_back({.view = image.view, .texture = stream->getExternalTexture(), .u = image.u, .v = image.v});
    cameraFeeds.push_back({.source = source, .stream = std::move(stream)});
    return *cameraFeeds.back().stream;
}

void Session::loseCamera(std::uint32_t source, std::uint32_t view) {
    const auto known = std::ranges::find(cameras, view, &Camera::view);
    const auto index = static_cast<std::size_t>(known - cameras.begin());
    if (known == cameras.end() || cameraFeeds[index].source != source) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The camera of the view of XR was never published, or it was removed.");
    }

    known->texture->detach();
    cameras.erase(known);
    cameraFeeds.erase(cameraFeeds.begin() + static_cast<std::ptrdiff_t>(index));
}

// The newest image of every camera reaches its texture once every source published the frame.
void Session::updateCameras() {
    for (const Camera& camera : cameras) {
        static_cast<void>(camera.texture->update(graphics));
    }
}

void Session::trackLight(std::uint32_t source, const TrackingClient::Light& estimate, std::span<const HaylenVec3> harmonics) {
    const bool finite = std::isfinite(estimate.ambientIntensity) && std::isfinite(estimate.mainIntensity);
    if (!finite || estimate.ambientIntensity < 0.0F || estimate.mainIntensity < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The intensities of the light of XR are finite numbers of at least 0.");
    }

    if (estimate.mainIntensity > 0.0F && (estimate.mainDirection.isZero() || !estimate.mainDirection.isFinite())) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The strongest light of XR travels along a direction with a length.");
    }

    if (!harmonics.empty() && harmonics.size() != 9) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The light of XR takes nine spherical harmonics, or none.");
    }

    if (light && lightSource != source) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The light of the XR session comes from another source, which removes it first.");
    }

    Light& target = light.emplace();
    target.ambientIntensity = estimate.ambientIntensity;
    target.ambientColor = estimate.ambientColor;
    target.mainIntensity = estimate.mainIntensity;
    target.mainColor = estimate.mainColor;
    target.mainDirection = estimate.mainIntensity > 0.0F ? estimate.mainDirection.getNormalized() : math::Vec3{0.0F, -1.0F, 0.0F};
    if (!harmonics.empty()) {
        std::array<math::Vec3, 9>& bands = target.harmonics.emplace();
        std::ranges::transform(harmonics, bands.begin(), [](HaylenVec3 value) { return core::ContractValues::fromC(value); });
    }

    lightSource = source;
}

void Session::loseLight(std::uint32_t source) {
    if (!light || lightSource != source) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The light of XR was never published, or it was removed.");
    }

    light.reset();
}

// The depth of a view takes the storage of the depth before it, in meters whatever unit the runtime gives.
void Session::trackDepth(std::uint32_t source, const TrackingClient::Depth& depth) {
    const std::size_t size = depth.unit == TrackingClient::DepthUnit::Millimeters ? sizeof(std::uint16_t) : sizeof(float);
    const std::size_t row = std::size_t{depth.width} * size;
    if (depth.unit > TrackingClient::DepthUnit::Meters || depth.width == 0 || depth.height == 0 || depth.stride < row) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The depth of XR needs a known unit, a size of at least one pixel and a stride of at least the bytes of a row.");
    }

    if (depth.pixels.size() < std::size_t{depth.stride} * (depth.height - 1) + row) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pixels of the depth of XR end before its last row.");
    }

    auto known = std::ranges::find(depths, depth.view, &Depth::view);
    if (known == depths.end()) {
        depths.push_back({.view = depth.view});
        depthSources.push_back(source);
        known = depths.end() - 1;
    } else if (depthSources[static_cast<std::size_t>(known - depths.begin())] != source) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The depth of view {} of the XR session comes from another source, which removes it first.", depth.view));
    }

    Depth& target = *known;
    target.width = static_cast<int>(depth.width);
    target.height = static_cast<int>(depth.height);
    target.u = depth.u;
    target.v = depth.v;
    target.revision = ++depthRevision;
    target.meters.resize(std::size_t{depth.width} * depth.height);
    for (std::size_t line = 0; line < depth.height; ++line) {
        const std::byte* read = depth.pixels.data() + line * depth.stride;
        float* written = target.meters.data() + line * depth.width;
        for (std::size_t column = 0; column < depth.width; ++column) {
            written[column] = readDepth(read + column * size, depth.unit);
        }
    }
}

float Session::readDepth(const std::byte* pixel, TrackingClient::DepthUnit unit) noexcept {
    if (unit == TrackingClient::DepthUnit::Millimeters) {
        std::uint16_t millimeters = 0;
        std::memcpy(&millimeters, pixel, sizeof(millimeters));
        return static_cast<float>(millimeters) * 0.001F;
    }

    float meters = 0.0F;
    std::memcpy(&meters, pixel, sizeof(meters));
    return std::isfinite(meters) && meters > 0.0F ? meters : 0.0F;
}

float Session::Depth::getDistance(math::Vec2 point) const noexcept {
    const float across = u.x * point.x + u.y * point.y + u.z;
    const float down = v.x * point.x + v.y * point.y + v.z;
    if (!(across >= 0.0F && across <= 1.0F && down >= 0.0F && down <= 1.0F) || width <= 0 || height <= 0) {
        return 0.0F;
    }

    const int column = std::min(static_cast<int>(across * static_cast<float>(width)), width - 1);
    const int line = std::min(static_cast<int>(down * static_cast<float>(height)), height - 1);
    return meters[static_cast<std::size_t>(line) * static_cast<std::size_t>(width) + static_cast<std::size_t>(column)];
}

void Session::loseDepth(std::uint32_t source, std::uint32_t view) {
    const auto known = std::ranges::find(depths, view, &Depth::view);
    const auto index = static_cast<std::size_t>(known - depths.begin());
    if (known == depths.end() || depthSources[index] != source) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The depth of the view of XR was never published, or it was removed.");
    }

    depths.erase(known);
    depthSources.erase(depthSources.begin() + static_cast<std::ptrdiff_t>(index));
}

// What a source published leaves with it, while the anchors that the app added through the runtime stay with the app.
void Session::dropSource(std::uint32_t source) noexcept {
    for (std::size_t side = 0; side < hands.size(); ++side) {
        loseHand(source, hands[side].handedness);
    }

    loseBody(source);
    loseFace(source);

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

    for (std::size_t index = cameras.size(); index > 0; --index) {
        if (cameraFeeds[index - 1].source == source) {
            cameras[index - 1].texture->detach();
            cameras.erase(cameras.begin() + static_cast<std::ptrdiff_t>(index - 1));
            cameraFeeds.erase(cameraFeeds.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }

    for (std::size_t index = depths.size(); index > 0; --index) {
        if (depthSources[index - 1] == source) {
            depths.erase(depths.begin() + static_cast<std::ptrdiff_t>(index - 1));
            depthSources.erase(depthSources.begin() + static_cast<std::ptrdiff_t>(index - 1));
        }
    }

    if (light && lightSource == source) {
        light.reset();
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
    for (const std::shared_ptr<HitTest>& test : hitTests) {
        test->session = nullptr;
        test->hits.clear();
    }

    hitTests.clear();
    for (const Camera& camera : cameras) {
        camera.texture->detach();
    }

    cameras.clear();
    cameraFeeds.clear();
    depths.clear();
    depthSources.clear();
    light.reset();
    planes.clear();
    planeOrigins.clear();
    meshes.clear();
    meshOrigins.clear();
    hands[0].tracked = false;
    hands[1].tracked = false;
    body.tracked = false;
    face.tracked = false;
    changes.clear();
}

// A runtime that composes no layers answers `unsupported`, and the layer then draws into images of the engine that the 3D renderer lays into the views.
std::shared_ptr<Layer> Session::addLayer(const Layer::Shape& asked, core::Lifetime holder) {
    if (!client.isPresent()) {
        throw std::logic_error("The session of XR ended, so it takes no layer.");
    }

    Layer::check(asked);
    const Layer::Shape shape = Layer::toExact(asked);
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

        for (std::size_t index = 0; index < layer->getImageCount(); ++index) {
            layer->targets[index] = graphics.createRenderTarget(static_cast<int>(shape.pixelWidth), static_cast<int>(shape.pixelHeight));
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
        try {
            client.removeLayer(layer.id);
        } catch (const core::ContractError& error) {
            reportFailure(error.what());
        }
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

// The runtime may report the first states while it opens the session, which the session applies before it holds its client, while the bounds that it reports there wait for the client that reads them.
void Session::open(const std::shared_ptr<Session>& session, const RuntimeClient& source, const RuntimeClient::Request& request, Listener value, Reporter failures) {
    session->listener = std::move(value);
    session->reporter = std::move(failures);
    session->runtimeTracking = std::make_unique<TrackingSource>(*session, 0);
    session->client = source.open(request, makeEvents(session), session->runtimeTracking->getClient());
    if (std::exchange(session->boundsWaiting, false)) {
        session->apply({.kind = SessionClient::EventKind::BoundsChanged, .state = session->state});
    }
}

// A session that ended reports nothing more, so what its runtime sends after that is dropped.
void Session::apply(const SessionClient::Event& event) {
    if (state == State::Ended) {
        return;
    }

    if (event.kind == SessionClient::EventKind::BoundsChanged) {
        if (!client.isPresent()) {
            boundsWaiting = true;
            return;
        }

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
        displayTime = 0.0;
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
    updateCameras();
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

// The head crosses the bounds once the session first knows on which side it is, and whenever it goes to the other side. A frame in which the runtime does not know where the stage is tells nothing, so the head stays on the side where it was.
void Session::followBounds() {
    const std::optional<Pose> viewer = getViewerPose();
    if (bounds.empty() || !viewer) {
        insideBounds.reset();
        return;
    }

    const Location stage = locateStage();
    if (!stage.tracked) {
        return;
    }

    const bool inside = measureBounds(stage.pose, viewer->position) >= 0.0F;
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
    source.device = devices.add(device->getClient(), {.layout = getInputLayout(source.state.handedness), .name = name, .controls = controls}, devicesOwner);
    inputDevices.emplace(source.device, std::move(device));
}

// The runtimes of XR report their sticks with y up, and every control and every action of the input has y down, as the sticks of gamepads do, so this is the one place that turns them.
math::Vec2 Session::toInput(math::Vec2 stick) noexcept {
    return {stick.x, stick.y != 0.0F ? -stick.y : 0.0F};
}

void Session::writeInputDevice(const InputSource& source) {
    if (source.device == 0) {
        return;
    }

    const SessionClient::InputSource& reported = source.state;
    const math::Vec2 thumbstick = toInput(reported.thumbstick);
    const math::Vec2 touchpad = toInput(reported.touchpad);
    const auto bit = [](std::uint32_t bits, std::uint32_t button) { return (bits & button) != 0 ? 1.0F : 0.0F; };
    const auto value = [](std::uint32_t control, math::Vec4 numbers) { return input::DevicesClient::Value::toC({.control = control, .value = numbers}); };
    const std::array<HaylenInputDevicesValue, kInputControls> values{
        value(0, {reported.trigger, 0.0F, 0.0F, 0.0F}), value(1, {reported.squeeze, 0.0F, 0.0F, 0.0F}), value(2, {thumbstick.x, thumbstick.y, 0.0F, 0.0F}), value(3, {touchpad.x, touchpad.y, 0.0F, 0.0F}), value(4, {bit(reported.buttons, kThumbstick), 0.0F, 0.0F, 0.0F}), value(5, {bit(reported.buttons, kTouchpad), 0.0F, 0.0F, 0.0F}), value(6, {bit(reported.buttons, kPrimary), 0.0F, 0.0F, 0.0F}), value(7, {bit(reported.buttons, kSecondary), 0.0F, 0.0F, 0.0F}), value(8, {bit(reported.buttons, kMenu), 0.0F, 0.0F, 0.0F}), value(9, {bit(reported.touches, kTrigger), 0.0F, 0.0F, 0.0F}), value(10, {bit(reported.touches, kThumbstick), 0.0F, 0.0F, 0.0F}), value(11, {bit(reported.touches, kTouchpad), 0.0F, 0.0F, 0.0F}), value(12, {bit(reported.touches, kPrimary), 0.0F, 0.0F, 0.0F}), value(13, {bit(reported.touches, kSecondary), 0.0F, 0.0F, 0.0F}),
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
        actionSources->update(actions[index], read.value, toInput(read.vector));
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

        for (std::size_t index = 0; index < layer->getImageCount(); ++index) {
            layer->targets[index] = shown ? images.find(client.getLayerTarget(layer->id, static_cast<std::uint32_t>(index)), stats.frames) : graphics::RenderTarget{};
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

// The runtime goes before anyone hears of it, so no listener of the app reaches a runtime that left.
void Session::dismiss() {
    if (state == State::Ended) {
        release();
        return;
    }

    const Listener told = listener;
    release();
    if (told) {
        told(*this, {.kind = SessionClient::EventKind::StateChanged, .state = State::Ended});
    }
}

} // namespace haylen::xr
