#include "xr/SessionsService.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/xr/Anchor.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/Plane.hpp"
#include "haylen/xr/SceneMesh.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "xr/TrackedMemory.hpp"

namespace haylen::xr {

void SessionsService::start(Xr& owner, core::Engine& app) noexcept {
    xr = &owner;
    engine = &app;
    lifetimes = &app.getKernel().getLifetimes();
}

void SessionsService::stop() {
    callbacks.clear();
    hitTests.clear();
    handles.clear();
}

void SessionsService::getSupport(RuntimeClient::Mode mode, HaylenOwner owner, HaylenCallback answered) {
    // clang-format off
    callbacks.begin(answered, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto done = [this, pending](const platform::SystemAnswer& answer) {
            const auto state = core::ContractEnums::convert<RuntimeClient::SupportState>(answer.state, "answer");
            callbacks.answer(pending, RuntimeClient::Support{.state = state, .reason = answer.message});
        };
        xr->getSupport(core::ContractEnums::check(mode, "mode"), lifetimes->toLifetime(owner), done);
    });
    // clang-format on
}

void SessionsService::open(const SessionsClient::Options& options, HaylenOwner owner, HaylenCallback opened) {
    const auto copy = [](HaylenString feature) { return std::string(core::ContractValues::fromC(feature)); };
    // clang-format off
    callbacks.begin(opened, *lifetimes, owner, [&](HaylenHandle pending) {
        Session::Options wanted{.mode = core::ContractEnums::check(options.mode, "mode")};
        if (options.hasSpace) {
            wanted.space = core::ContractEnums::check(options.space, "space");
        }

        std::ranges::transform(options.required, std::back_inserter(wanted.required), copy);
        std::ranges::transform(options.optional, std::back_inserter(wanted.optional), copy);
        const auto done = [this, pending](const Xr::Opening& opening) {
            const auto refusal = core::ContractEnums::convert<SessionsClient::Outcome>(opening.refusal.value_or(Xr::Refusal::Failed), "refusal");
            const SessionsClient::Outcome outcome = opening.session ? SessionsClient::Outcome::Opened : refusal;
            const HaylenHandle session = opening.session ? getHandle(opening.session) : 0;
            callbacks.answer(pending, SessionsClient::Opened{.outcome = outcome, .session = session, .message = opening.message});
        };
        core::ContractError::asInvalidResult([&] { xr->requestSession(std::move(wanted), lifetimes->toLifetime(owner), done); });
    });
    // clang-format on
}

// The plugin may open or close sessions while it receives them, so the list is read by index up to the count it had.
void SessionsService::list(HaylenSink sessions) noexcept {
    const std::size_t count = xr->getSessions().size();
    for (std::size_t index = 0; index < count; ++index) {
        const std::shared_ptr<Session> session = xr->getSessions()[index];
        if (session->getState() != Session::State::Ended) {
            const HaylenXrSessionsInfo info = SessionsClient::Info::toC(describe(getHandle(session), *session));
            sessions.write(sessions.user, &info);
        }
    }
}

SessionsClient::Info SessionsService::getInfo(HaylenHandle session) {
    return describe(session, *get(session));
}

SessionClient::Frame SessionsService::getFrame(HaylenHandle session) {
    const std::shared_ptr<Session> found = get(session);
    return {.displayTime = found->getDisplayTime(), .shouldRender = found->isShown(), .viewCount = static_cast<std::uint32_t>(found->getViews().size())};
}

SessionClient::View SessionsService::getView(HaylenHandle session, std::uint32_t index) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const Session::View> views = found->getViews();
    if (index >= views.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The frame of the session of XR has {} views, so it has none at the place {}.", views.size(), index));
    }

    return views[index];
}

SessionClient::Location SessionsService::locate(HaylenHandle session, SessionClient::Space space) {
    const std::shared_ptr<Session> found = get(session);
    if (!found->isRunning()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The session of XR does not run, so it locates no space. Locate spaces while its state is \"running\", \"visible\" or \"focused\".");
    }

    return found->locate(core::ContractEnums::check(space, "space"));
}

void SessionsService::listInputs(HaylenHandle session, HaylenSink inputs) {
    const std::shared_ptr<Session> found = get(session);
    for (const Session::InputSource& source : found->getInputSources()) {
        const HaylenXrSessionsInput input = SessionsClient::Input::toC({.source = source.state, .profile = source.profile, .device = source.device});
        inputs.write(inputs.user, &input);
    }
}

std::uint32_t SessionsService::readBounds(HaylenHandle session, varn_dataview* points) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const math::Vec2> bounds = found->getBounds();
    if (points != nullptr) {
        TrackedMemory memory(points, bounds.size() * 2, "points of the bounds");
        for (const math::Vec2 point : bounds) {
            memory.write(point);
        }
    }

    return static_cast<std::uint32_t>(bounds.size());
}

SessionsClient::Hands SessionsService::readHands(HaylenHandle session, varn_dataview* joints) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const Hand> hands = found->getHands();
    requireTracked(session, *found, kHands, std::ranges::any_of(hands, &Hand::tracked), "handTracking", "hands of the person");
    if (joints != nullptr) {
        TrackedMemory memory(joints, hands.size() * Hand::kJoints * TrackedMemory::kJointFloats, "joints of both hands");
        for (const Hand& hand : hands) {
            for (const TrackingClient::Joint& joint : hand.joints) {
                memory.write(joint.location, joint.radius);
            }
        }
    }

    const auto describeHand = [](const Hand& hand) { return SessionsClient::Hand{.handedness = hand.handedness, .tracked = hand.tracked, .pinch = hand.pinch, .aim = hand.aim}; };
    return {.left = describeHand(hands[0]), .right = describeHand(hands[1])};
}

SessionsClient::Body SessionsService::readBody(HaylenHandle session, varn_dataview* joints) {
    const std::shared_ptr<Session> found = get(session);
    const Body& body = found->getBody();
    requireTracked(session, *found, kBody, body.tracked, "bodyTracking", "body of the person");
    if (joints != nullptr) {
        TrackedMemory memory(joints, Body::kJoints * TrackedMemory::kJointFloats, "joints of the body");
        for (const TrackingClient::BodyJoint& joint : body.joints) {
            memory.write(joint.location, joint.confidence);
        }
    }

    return {.tracked = body.tracked};
}

SessionsClient::Face SessionsService::readFace(HaylenHandle session, varn_dataview* expressions) {
    const std::shared_ptr<Session> found = get(session);
    const Face& face = found->getFace();
    requireTracked(session, *found, kFace, face.tracked, "faceTracking", "face of the person");
    if (expressions != nullptr) {
        TrackedMemory memory(expressions, face.weights.size(), "expressions of the face");
        for (const float weight : face.weights) {
            memory.write(weight);
        }
    }

    return {.tracked = face.tracked, .face = {.location = face.location, .upperConfidence = face.upperConfidence, .lowerConfidence = face.lowerConfidence}};
}

void SessionsService::listPlanes(HaylenHandle session, HaylenSink planes) {
    const std::shared_ptr<Session> found = get(session);
    requireTracked(session, *found, kPlanes, !found->getPlanes().empty(), "planeDetection", "planes of the world");
    for (const Plane& plane : found->getPlanes()) {
        outline.clear();
        std::ranges::transform(plane.polygon, std::back_inserter(outline), [](math::Vec2 point) { return core::ContractValues::toC(point); });
        const HaylenXrSessionsPlane written = SessionsClient::Plane::toC({.plane = {.id = plane.id, .pose = plane.pose, .alignment = plane.alignment, .label = plane.label}, .polygon = outline});
        planes.write(planes.user, &written);
    }
}

void SessionsService::listSceneMeshes(HaylenHandle session, HaylenSink meshes) {
    const std::shared_ptr<Session> found = get(session);
    requireTracked(session, *found, kMeshes, !found->getSceneMeshes().empty(), "meshDetection", "meshes of the world");
    for (const SceneMesh& mesh : found->getSceneMeshes()) {
        const HaylenXrSessionsSceneMesh written = SessionsClient::SceneMesh::toC({
            .mesh = {.id = mesh.id, .pose = mesh.pose, .label = mesh.label},
            .revision = mesh.revision,
            .vertexCount = static_cast<std::uint32_t>(mesh.vertices.size()),
            .indexCount = static_cast<std::uint32_t>(mesh.indices.size()),
        });
        meshes.write(meshes.user, &written);
    }
}

// Both views are checked before either is written, so a call that fails changes nothing.
void SessionsService::readSceneMesh(HaylenHandle session, std::uint64_t mesh, varn_dataview* vertices, varn_dataview* indices) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const SceneMesh> meshes = found->getSceneMeshes();
    const auto read = std::ranges::find(meshes, mesh, &SceneMesh::id);
    if (read == meshes.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The session of XR tracks no mesh {}.", mesh));
    }

    TrackedMemory positions(vertices, read->vertices.size() * 3, "vertices of the mesh");
    TrackedMemory corners(indices, read->indices.size(), "indices of the mesh");
    for (const math::Vec3 vertex : read->vertices) {
        positions.write(vertex);
    }

    for (const std::uint32_t index : read->indices) {
        corners.write(index);
    }
}

// The plugin may add and remove anchors while it receives them, so the list is read from a copy.
void SessionsService::listAnchors(HaylenHandle session, HaylenSink anchors) {
    const std::shared_ptr<Session> found = get(session);
    std::vector<std::shared_ptr<Anchor>> known = std::exchange(listedAnchors, {});
    known.assign(found->getAnchors().begin(), found->getAnchors().end());
    for (const std::shared_ptr<Anchor>& anchor : known) {
        if (anchor->isRemoved()) {
            continue;
        }

        const TrackingClient::Anchor facts{.id = anchor->getId(), .location = anchor->getLocation(), .persistentId = anchor->getPersistentId(), .label = anchor->getLabel()};
        const HaylenXrSessionsAnchor written = SessionsClient::Anchor::toC({.anchor = facts, .addedByApp = anchor->isAddedByApp()});
        anchors.write(anchors.user, &written);
    }

    known.clear();
    listedAnchors = std::move(known);
}

template <typename Call> decltype(auto) SessionsService::answer(const Call& call) {
    try {
        return call();
    } catch (const std::invalid_argument& refusal) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, refusal.what());
    } catch (const std::logic_error& refusal) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, refusal.what());
    }
}

std::uint64_t SessionsService::addAnchor(HaylenHandle session, const SessionClient::Pose& pose, HaylenOwner owner) {
    const std::shared_ptr<Session> found = get(session);
    return answer([&] { return found->addAnchor(pose, lifetimes->toLifetime(owner))->getId(); });
}

void SessionsService::removeAnchor(HaylenHandle session, std::uint64_t anchor) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const std::shared_ptr<Anchor>> anchors = found->getAnchors();
    const auto known = std::ranges::find(anchors, anchor, [](const std::shared_ptr<Anchor>& entry) { return entry->getId(); });
    if (known == anchors.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The session of XR has no anchor {}.", anchor));
    }

    const std::shared_ptr<Anchor> removed = *known;
    if (!removed->isAddedByApp()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The runtime of XR or an extension of a plugin published the anchor {}, and takes it out itself.", anchor));
    }

    removed->remove();
}

HaylenHandle SessionsService::addHitTest(HaylenHandle session, const SessionClient::HitTest& test, HaylenOwner owner) {
    const std::shared_ptr<Session> found = get(session);
    static_cast<void>(core::ContractEnums::check(test.space, "space"));
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);
    return hitTests.add(answer([&] { return found->addHitTest(test, lifetime); }), lifetime);
}

// The plugin may remove the hit test while it receives its hits, which empties them.
void SessionsService::readHits(HaylenHandle test, HaylenSink hits) {
    const std::shared_ptr<const HitTest> found = getHitTest(test);
    for (std::size_t index = 0; index < found->getHits().size(); ++index) {
        const HitTest::Hit hit = found->getHits()[index];
        const HaylenXrTrackingHit written = TrackingClient::Hit::toC({.pose = hit.pose, .distance = hit.distance, .kind = hit.kind, .plane = hit.plane});
        hits.write(hits.user, &written);
    }
}

void SessionsService::removeHitTest(HaylenHandle test) {
    hitTests.remove(test, std::format("The hit test {} of XR", test));
}

void SessionsService::listCameras(HaylenHandle session, HaylenSink cameras) {
    const std::shared_ptr<Session> found = get(session);
    requireTracked(session, *found, kCameras, !found->getCameras().empty(), "cameraAccess", "images of a camera");
    for (const Session::Camera& camera : found->getCameras()) {
        const HaylenXrSessionsCamera written = SessionsClient::Camera::toC({
            .image = {.view = camera.view, .u = camera.u, .v = camera.v},
            .width = static_cast<std::uint32_t>(camera.texture->getWidth()),
            .height = static_cast<std::uint32_t>(camera.texture->getHeight()),
        });
        cameras.write(cameras.user, &written);
    }
}

HaylenHandle SessionsService::getCameraTexture(HaylenHandle session, std::uint32_t view, HaylenOwner owner) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const Session::Camera> cameras = found->getCameras();
    const auto camera = std::ranges::find(cameras, view, &Session::Camera::view);
    if (camera == cameras.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The view {} of the session of XR has no camera.", view));
    }

    return graphics::ContractTextures::share(*engine, camera->texture->getTexture(engine->getGraphics()), owner);
}

SessionsClient::Light SessionsService::getLight(HaylenHandle session) {
    const std::shared_ptr<Session> found = get(session);
    const std::optional<Session::Light>& light = found->getLight();
    requireTracked(session, *found, kLight, light.has_value(), "lightEstimation", "light around the person");
    if (!light) {
        return {};
    }

    SessionsClient::Light result{.estimated = true, .light = {.ambientIntensity = light->ambientIntensity, .ambientColor = light->ambientColor, .mainIntensity = light->mainIntensity, .mainColor = light->mainColor, .mainDirection = light->mainDirection}};
    if (light->harmonics) {
        std::ranges::transform(*light->harmonics, harmonics.begin(), [](math::Vec3 value) { return core::ContractValues::toC(value); });
        result.harmonics = harmonics;
    }

    return result;
}

void SessionsService::listDepths(HaylenHandle session, HaylenSink depths) {
    const std::shared_ptr<Session> found = get(session);
    requireTracked(session, *found, kDepths, !found->getDepths().empty(), "depthSensing", "depth of the room");
    for (const Session::Depth& depth : found->getDepths()) {
        const HaylenXrSessionsDepth written = SessionsClient::Depth::toC({
            .view = depth.view,
            .width = static_cast<std::uint32_t>(depth.width),
            .height = static_cast<std::uint32_t>(depth.height),
            .u = depth.u,
            .v = depth.v,
            .revision = depth.revision,
        });
        depths.write(depths.user, &written);
    }
}

void SessionsService::readDepth(HaylenHandle session, std::uint32_t view, varn_dataview* meters) {
    const std::shared_ptr<Session> found = get(session);
    const Session::Depth& depth = findDepth(*found, view);
    TrackedMemory memory(meters, depth.meters.size(), "distances of the depth");
    for (const float distance : depth.meters) {
        memory.write(distance);
    }
}

float SessionsService::getDistance(HaylenHandle session, std::uint32_t view, math::Vec2 point) {
    const std::shared_ptr<Session> found = get(session);
    return findDepth(*found, view).getDistance(point);
}

void SessionsService::requestModels(HaylenHandle session, std::span<const HaylenString> extensions) {
    const std::shared_ptr<Session> found = get(session);
    std::vector<std::string_view> names;
    std::ranges::transform(extensions, std::back_inserter(names), [](HaylenString name) { return core::ContractValues::fromC(name); });
    found->requestModels(names);
}

void SessionsService::listModels(HaylenHandle session, HaylenSink models) {
    const std::shared_ptr<Session> found = get(session);
    for (const Session::Model& model : found->getModels()) {
        const HaylenXrSessionModel written = SessionClient::Model::toC(model.state);
        models.write(models.user, &written);
    }
}

void SessionsService::listModelNodes(HaylenHandle session, std::uint64_t model, HaylenSink nodes) {
    const std::shared_ptr<Session> found = get(session);
    const std::span<const Session::Model> models = found->getModels();
    const auto known = std::ranges::find(models, model, [](const Session::Model& entry) { return entry.state.id; });
    if (known == models.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The runtime of XR offers no model {}.", model));
    }

    for (std::size_t index = 0; index < known->nodes.size(); ++index) {
        const HaylenXrSessionsModelNode written = SessionsClient::ModelNode::toC({.name = known->nodeNames[index], .node = known->nodes[index]});
        nodes.write(nodes.user, &written);
    }
}

std::span<const std::byte> SessionsService::getModelData(HaylenHandle session, std::uint64_t model) {
    const std::shared_ptr<Session> found = get(session);
    modelData = found->readModelData(model);
    return std::as_bytes(std::span(modelData));
}

std::shared_ptr<const HitTest> SessionsService::getHitTest(HaylenHandle test) const {
    const std::shared_ptr<HitTest>* found = hitTests.find(test);
    if (found == nullptr || (*found)->isRemoved()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The hit test {} of XR was removed, or its owner or its session ended.", test));
    }

    return *found;
}

const Session::Depth& SessionsService::findDepth(const Session& session, std::uint32_t view) {
    const std::span<const Session::Depth> depths = session.getDepths();
    const auto depth = std::ranges::find(depths, view, &Session::Depth::view);
    if (depth == depths.end()) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The view {} of the session of XR has no depth.", view));
    }

    return *depth;
}

void SessionsService::requireTracked(HaylenHandle handle, const Session& session, std::uint8_t kind, bool found, std::string_view feature, std::string_view what) {
    Entry& entry = *handles.find(handle);
    if (!found && (entry.tracked & kind) == 0) {
        const std::vector<std::string> features = session.getFeatures();
        if (std::ranges::find(features, feature) == features.end()) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("Neither the runtime \"{}\" of this session of XR nor an extension of a plugin tracks the {}. Name the feature \"{}\" when you open the session, on a runtime that has it.", session.getRuntime(), what, feature));
        }
    }

    entry.tracked |= kind;
}

void SessionsService::close(HaylenHandle session) {
    get(session)->close();
}

std::shared_ptr<Session> SessionsService::get(HaylenHandle session) const {
    const Entry* entry = handles.find(session);
    std::shared_ptr<Session> found = entry == nullptr ? nullptr : entry->session.lock();
    if (found == nullptr || found->getState() == Session::State::Ended) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The session {} of XR ended.", session));
    }

    return found;
}

HaylenHandle SessionsService::getHandle(const std::shared_ptr<Session>& session) {
    // clang-format off
    handles.removeIf([](const Entry& entry) {
        const std::shared_ptr<Session> known = entry.session.lock();
        return known == nullptr || known->getState() == Session::State::Ended;
    });

    HaylenHandle found = 0;
    handles.forEach([&](HaylenHandle handle, const Entry& entry) {
        if (entry.session.lock() == session) {
            found = handle;
        }
    });
    // clang-format on
    return found != 0 ? found : handles.add({.session = session});
}

SessionsClient::Info SessionsService::describe(HaylenHandle handle, const Session& session) {
    return {.session = handle, .mode = session.getMode(), .space = session.getSpace(), .state = session.getState(), .runtime = session.getRuntime()};
}

} // namespace haylen::xr
