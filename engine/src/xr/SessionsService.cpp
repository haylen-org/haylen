#include "xr/SessionsService.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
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

void SessionsService::start(Xr& owner, const core::LifetimesService& owners) noexcept {
    xr = &owner;
    lifetimes = &owners;
}

void SessionsService::stop() {
    callbacks.clear();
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

void SessionsService::listAnchors(HaylenHandle session, HaylenSink anchors) {
    const std::shared_ptr<Session> found = get(session);
    for (const std::shared_ptr<Anchor>& anchor : found->getAnchors()) {
        const TrackingClient::Anchor facts{.id = anchor->getId(), .location = anchor->getLocation(), .persistentId = anchor->getPersistentId(), .label = anchor->getLabel()};
        const HaylenXrSessionsAnchor written = SessionsClient::Anchor::toC({.anchor = facts, .addedByApp = anchor->isAddedByApp()});
        anchors.write(anchors.user, &written);
    }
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
