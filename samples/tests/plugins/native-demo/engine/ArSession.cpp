#include "ArSession.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>

#include "ArRuntime.hpp"
#include "Contract.hpp"

namespace native_demo {

const HaylenXrSessionTable ArSession::kTable{
    &ArSession::getState, &ArSession::beginFrame, &ArSession::getView, &ArSession::getTarget, &ArSession::addLayer, &ArSession::updateLayer, &ArSession::getLayerTarget, &ArSession::removeLayer, &ArSession::locate, &ArSession::getBoundsCount, &ArSession::getBoundsPoint, &ArSession::getInputCount, &ArSession::getInputSource, &ArSession::getInputProfile, &ArSession::pulse, &ArSession::requestModels, &ArSession::getModelCount, &ArSession::getModel, &ArSession::getModelData, &ArSession::getModelNodeName, &ArSession::getModelNode, &ArSession::getActionCount, &ArSession::getActionName, &ArSession::getActionState, &ArSession::getFeatureCount, &ArSession::getFeature, &ArSession::getBlendModeCount, &ArSession::getOfferedBlendMode, &ArSession::getBlendMode, &ArSession::setBlendMode, &ArSession::addAnchor, &ArSession::removeAnchor, &ArSession::addHitTest, &ArSession::removeHitTest, &ArSession::getNative, &ArSession::endFrame, &ArSession::getFrameRateCount, &ArSession::getOfferedFrameRate, &ArSession::getFrameRate, &ArSession::requestFrameRate, &ArSession::requestViewScale, &ArSession::getFoveation, &ArSession::setFoveation, &ArSession::setDepthRange, &ArSession::close, &ArSession::release,
};

ArSession::ArSession(ArRuntime& owner, HeldCallback reports, HaylenObject published, std::uint32_t frame, std::vector<std::string_view> enabled) : runtime(owner), events(std::move(reports)), tracking(published), sessionSpace(frame), features(std::move(enabled)) {}

// The session becomes ready in the frame after it opened and focused in the next one, and a session that closes stops in one frame and ends in the next.
void ArSession::update(double delta) {
    if (state == HAYLEN_XR_SESSION_STATE_ENDED) {
        return;
    }

    if (state == HAYLEN_XR_SESSION_STATE_STOPPING) {
        report(HAYLEN_XR_SESSION_STATE_ENDED);
        return;
    }

    if (closing) {
        report(HAYLEN_XR_SESSION_STATE_STOPPING);
        return;
    }

    if (state == HAYLEN_XR_SESSION_STATE_IDLE) {
        report(HAYLEN_XR_SESSION_STATE_READY);
        return;
    }

    if (state != HAYLEN_XR_SESSION_STATE_FOCUSED) {
        report(HAYLEN_XR_SESSION_STATE_FOCUSED);
    }

    clock += delta;
}

bool ArSession::isRunning() const noexcept {
    return state == HAYLEN_XR_SESSION_STATE_FOCUSED;
}

void ArSession::report(std::uint32_t value) {
    state = value;
    HaylenXrSessionEvent event{};
    event.header.type = HAYLEN_XR_SESSION_EVENT_TYPE;
    event.kind = HAYLEN_XR_SESSION_EVENT_KIND_STATE_CHANGED;
    event.state = value;
    events.invoke(event.header);
}

// Where each space lies on the floor of the room: `local` at the eyes where the session started, `localFloor` and `unbounded` on the floor under them, and `viewer` with the phone.
ArPose ArSession::getSpace(std::uint32_t space) const noexcept {
    const HaylenQuat level{0.0F, 0.0F, 0.0F, 1.0F};
    switch (space) {
    case HAYLEN_XR_SESSION_SPACE_LOCAL:
        return {{0.0F, kEyeHeight, kStartZ}, level};
    case HAYLEN_XR_SESSION_SPACE_VIEWER:
        return viewer;
    default:
        return {{0.0F, 0.0F, kStartZ}, level};
    }
}

// The view keeps the vertical field of view of the camera of a phone, 60 degrees, and takes the shape of the window across.
ArSession::Lens ArSession::getLens() const noexcept {
    const HaylenVec2 size = runtime.getWindowSize();
    const float aspect = size.x > 0.0F && size.y > 0.0F ? size.x / size.y : 1.0F;
    return {.left = -kVerticalTangent * aspect, .right = kVerticalTangent * aspect, .top = kVerticalTangent, .bottom = -kVerticalTangent};
}

// The light of the window and the brightness of the room drift slowly, as clouds pass the sun, so the estimate of the light changes while the app shows it.
ArRoom::Light ArSession::getRoomLight() const noexcept {
    const auto time = static_cast<float>(clock);
    const HaylenVec3 direction = ArPose::normalize({0.45F, -0.75F, -0.35F});
    return {.direction = direction, .sun = 1.0F + 0.25F * std::sin(time * 0.21F + 1.0F), .brightness = 1.0F + 0.18F * std::sin(time * 0.35F)};
}

// The direction in the room of the ray of the camera through a point of the view, from 0 at its top left to 1 at its bottom right.
HaylenVec3 ArSession::getRay(const Lens& lens, float x, float y) const noexcept {
    const HaylenVec3 local{lens.left + (lens.right - lens.left) * x, lens.top + (lens.bottom - lens.top) * y, -1.0F};
    return viewer.rotate(ArPose::normalize(local));
}

// The phone sways in the hands of the person around the place where the session started, and looks down at the sideboard, so what the app fixes to the room holds still while the view moves.
HaylenResult ArSession::begin(HaylenXrSessionFrame& result, HaylenError* error) {
    if (!isRunning()) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The session of the runtime \"nativeDemo\" does not run, so it has no frame.");
    }

    const auto time = static_cast<float>(clock);
    const HaylenVec3 place{0.12F * std::sin(time * 0.31F), kEyeHeight + 0.015F * std::sin(time * 1.1F), kStartZ + 0.06F * std::sin(time * 0.23F)};
    viewer = ArPose::fromYawPitch(place, 0.14F * std::sin(time * 0.17F), -0.33F + 0.05F * std::sin(time * 0.27F));
    const HaylenResult published = publish(error);
    if (published != HAYLEN_RESULT_OK) {
        return published;
    }

    result.displayTime = clock;
    result.shouldRender = true;
    result.viewCount = 1;
    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::track(const HaylenXrSessionHitTest& test, std::uint64_t& result, HaylenError* error) {
    if (hitTests.size() == kMostHitTests) {
        return Contract::fail(error, HAYLEN_RESULT_FAILED, "The session of the runtime \"nativeDemo\" holds 64 hit tests already. Remove one first.");
    }

    if (test.space == HAYLEN_XR_SESSION_SPACE_STAGE) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" knows no bounds of the room, so it has no space \"stage\".");
    }

    const std::uint64_t id = nextHitTest++;
    hitTests.push_back({.id = id, .space = test.space, .origin = test.origin, .direction = test.direction, .kinds = test.kinds});
    result = id;
    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::publish(HaylenError* error) {
    const ArRoom::Light light = getRoomLight();
    const HaylenResult planes = publishPlanes(error);
    if (planes != HAYLEN_RESULT_OK) {
        return planes;
    }

    const HaylenResult lit = publishLight(light, error);
    if (lit != HAYLEN_RESULT_OK) {
        return lit;
    }

    const HaylenResult hit = publishHits(error);
    if (hit != HAYLEN_RESULT_OK) {
        return hit;
    }

    const HaylenResult camera = publishCamera(light, error);
    if (camera != HAYLEN_RESULT_OK) {
        return camera;
    }

    return publishDepth(error);
}

// The planes of the room never move, so the session publishes them once, in the space of the session.
HaylenResult ArSession::publishPlanes(HaylenError* error) {
    if (planesPublished) {
        return HAYLEN_RESULT_OK;
    }

    const auto* table = static_cast<const HaylenXrTrackingTable*>(tracking.table);
    const ArPose toSession = getSpace(sessionSpace).inverse();
    for (const ArRoom::Plane& plane : ArRoom::getPlanes()) {
        HaylenXrTrackingPlane published{};
        published.header.type = HAYLEN_XR_TRACKING_PLANE_TYPE;
        published.id = static_cast<std::uint64_t>(plane.surface);
        published.pose = toSession.compose(plane.pose).toPose();
        published.alignment = plane.horizontal ? HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_HORIZONTAL : HAYLEN_XR_TRACKING_PLANE_ALIGNMENT_VERTICAL;
        published.label = Contract::text(plane.label);
        const std::array<HaylenVec2, 4> polygon{{{-plane.halfWidth, -plane.halfDepth}, {plane.halfWidth, -plane.halfDepth}, {plane.halfWidth, plane.halfDepth}, {-plane.halfWidth, plane.halfDepth}}};
        const HaylenResult set = table->setPlane(tracking.self, &published, polygon.data(), polygon.size(), error);
        if (set != HAYLEN_RESULT_OK) {
            return set;
        }
    }

    planesPublished = true;
    return HAYLEN_RESULT_OK;
}

// The estimate gives the illuminance of the light from every side, its harmonics of a brighter ceiling over a warmer floor, and the light of the window, in the measure that the camera paints the room in, which shows a surface white under 516 lux. Light of one radiance from every side gives the illuminance of pi times that radiance, and the constant harmonic and the harmonic along the up axis hold a sky of two halves exactly.
HaylenResult ArSession::publishLight(const ArRoom::Light& light, HaylenError* error) const {
    constexpr float kPi = 3.14159265F;
    constexpr float kConstantHarmonic = 0.282095F;
    constexpr float kUpHarmonic = 0.488603F;
    const float illuminance = 320.0F * light.brightness;
    const HaylenColor warm{1.0F, 0.95F, 0.88F, 1.0F};
    const HaylenVec3 linear{std::pow(warm.r, 2.2F), std::pow(warm.g, 2.2F), std::pow(warm.b, 2.2F)};
    const float above = illuminance / kPi * 1.2F;
    const float below = illuminance / kPi * 0.8F;
    std::array<HaylenVec3, 9> harmonics{};
    harmonics[0] = ArPose::scale(linear, (above + below) * 0.5F / kConstantHarmonic);
    harmonics[1] = ArPose::scale(linear, (above - below) * 0.75F / kUpHarmonic);

    HaylenXrTrackingLight estimate{};
    estimate.header.type = HAYLEN_XR_TRACKING_LIGHT_TYPE;
    estimate.ambientIntensity = illuminance;
    estimate.ambientColor = warm;
    estimate.mainIntensity = 260.0F * light.sun * light.brightness;
    estimate.mainColor = {1.0F, 0.97F, 0.92F, 1.0F};
    estimate.mainDirection = getSpace(sessionSpace).inverse().rotate(light.direction);
    const auto* table = static_cast<const HaylenXrTrackingTable*>(tracking.table);
    return table->setLight(tracking.self, &estimate, harmonics.data(), harmonics.size(), error);
}

// Each ray meets the nearest surface of the room: a plane of the room where the ray asks for planes, depth or surfaces, and a point of the depth on the ceiling, the wall behind the phone and the sides of the sideboard where it asks for depth.
HaylenResult ArSession::publishHits(HaylenError* error) {
    constexpr std::uint32_t kPlanes = (1U << HAYLEN_XR_SESSION_HIT_KIND_PLANE) | (1U << HAYLEN_XR_SESSION_HIT_KIND_SURFACE);
    constexpr std::uint32_t kDepth = 1U << HAYLEN_XR_SESSION_HIT_KIND_DEPTH;
    const auto* table = static_cast<const HaylenXrTrackingTable*>(tracking.table);
    const ArPose toSession = getSpace(sessionSpace).inverse();
    for (const HitTest& test : hitTests) {
        const ArPose from = getSpace(test.space);
        const HaylenVec3 origin = from.apply(test.origin);
        const HaylenVec3 direction = ArPose::normalize(from.rotate(test.direction));
        const ArRoom::Hit hit = ArRoom::cast(origin, direction);
        const bool plane = std::ranges::any_of(ArRoom::getPlanes(), [&hit](const ArRoom::Plane& each) { return each.surface == hit.surface; });
        hits.clear();
        if ((plane && (test.kinds & (kPlanes | kDepth)) != 0) || (!plane && (test.kinds & kDepth) != 0)) {
            HaylenXrTrackingHit found{};
            found.header.type = HAYLEN_XR_TRACKING_HIT_TYPE;
            found.pose = toSession.compose(ArPose(hit.point, ArPose::alongNormal(hit.normal))).toPose();
            found.distance = hit.distance;
            found.kind = plane && (test.kinds & kPlanes) != 0 ? HAYLEN_XR_SESSION_HIT_KIND_PLANE : HAYLEN_XR_SESSION_HIT_KIND_DEPTH;
            found.plane = found.kind == HAYLEN_XR_SESSION_HIT_KIND_PLANE ? static_cast<std::uint64_t>(hit.surface) : 0;
            hits.push_back(found);
        }

        const HaylenResult set = table->setHits(tracking.self, test.id, hits.data(), hits.size(), error);
        if (set != HAYLEN_RESULT_OK) {
            return set;
        }
    }

    return HAYLEN_RESULT_OK;
}

// The camera sees the room through the lens of the view in an image of 180 rows in the shape of the window, which fills the view as it is.
HaylenResult ArSession::publishCamera(const ArRoom::Light& light, HaylenError* error) {
    const Lens lens = getLens();
    const auto columns = std::clamp(static_cast<std::uint32_t>(std::lround(static_cast<float>(kCameraRows) * lens.right / lens.top)), 1U, kMostColumns);
    pixels.resize(static_cast<std::size_t>(columns) * kCameraRows * 4);
    const HaylenVec3 eye = viewer.getPosition();
    for (std::uint32_t row = 0; row < kCameraRows; ++row) {
        const float y = (static_cast<float>(row) + 0.5F) / static_cast<float>(kCameraRows);
        for (std::uint32_t column = 0; column < columns; ++column) {
            const float x = (static_cast<float>(column) + 0.5F) / static_cast<float>(columns);
            const HaylenVec3 color = ArRoom::shade(ArRoom::cast(eye, getRay(lens, x, y)), light);
            const std::size_t at = (static_cast<std::size_t>(row) * columns + column) * 4;
            pixels[at] = static_cast<std::uint8_t>(std::lround(color.x * 255.0F));
            pixels[at + 1] = static_cast<std::uint8_t>(std::lround(color.y * 255.0F));
            pixels[at + 2] = static_cast<std::uint8_t>(std::lround(color.z * 255.0F));
            pixels[at + 3] = 255;
        }
    }

    HaylenXrTrackingCameraImage image{};
    image.header.type = HAYLEN_XR_TRACKING_CAMERA_IMAGE_TYPE;
    image.view = 0;
    image.u = {1.0F, 0.0F, 0.0F};
    image.v = {0.0F, 1.0F, 0.0F};
    HaylenXrTrackingCameraPixels frame{};
    frame.header.type = HAYLEN_XR_TRACKING_CAMERA_PIXELS_TYPE;
    frame.pixels = {.data = pixels.data(), .size = pixels.size()};
    frame.width = columns;
    frame.height = kCameraRows;
    frame.stride = columns * 4;
    frame.timestamp = clock;
    const auto* table = static_cast<const HaylenXrTrackingTable*>(tracking.table);
    return table->setCameraPixels(tracking.self, &image, &frame, error);
}

// The depth measures the distance along the axis of the view in a coarser image of meters, as the sensor of a phone does.
HaylenResult ArSession::publishDepth(HaylenError* error) {
    const Lens lens = getLens();
    const auto columns = std::clamp(static_cast<std::uint32_t>(std::lround(static_cast<float>(kDepthRows) * lens.right / lens.top)), 1U, kMostColumns / 4);
    depth.resize(static_cast<std::size_t>(columns) * kDepthRows);
    const HaylenVec3 eye = viewer.getPosition();
    const HaylenVec3 forward = viewer.rotate({0.0F, 0.0F, -1.0F});
    for (std::uint32_t row = 0; row < kDepthRows; ++row) {
        const float y = (static_cast<float>(row) + 0.5F) / static_cast<float>(kDepthRows);
        for (std::uint32_t column = 0; column < columns; ++column) {
            const float x = (static_cast<float>(column) + 0.5F) / static_cast<float>(columns);
            const HaylenVec3 ray = getRay(lens, x, y);
            depth[static_cast<std::size_t>(row) * columns + column] = ArRoom::cast(eye, ray).distance * ArPose::dot(ray, forward);
        }
    }

    HaylenXrTrackingDepth measured{};
    measured.header.type = HAYLEN_XR_TRACKING_DEPTH_TYPE;
    measured.view = 0;
    measured.pixels = {.data = depth.data(), .size = depth.size() * sizeof(float)};
    measured.width = columns;
    measured.height = kDepthRows;
    measured.stride = columns * static_cast<std::uint32_t>(sizeof(float));
    measured.unit = HAYLEN_XR_TRACKING_DEPTH_UNIT_METERS;
    measured.u = {1.0F, 0.0F, 0.0F};
    measured.v = {0.0F, 1.0F, 0.0F};
    const auto* table = static_cast<const HaylenXrTrackingTable*>(tracking.table);
    return table->setDepth(tracking.self, &measured, error);
}

std::uint32_t ArSession::getState(void* self) noexcept {
    return static_cast<ArSession*>(self)->state;
}

HaylenResult ArSession::beginFrame(void* self, HaylenXrSessionFrame* result, HaylenError* error) noexcept {
    auto* session = static_cast<ArSession*>(self);
    return Contract::guard(error, [&] { return session->begin(*result, error); });
}

HaylenResult ArSession::getView(void* self, std::uint32_t index, HaylenXrSessionView* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    if (index != 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the runtime \"nativeDemo\" has one view, the view 0.");
    }

    const HaylenVec2 size = session->runtime.getWindowSize();
    const Lens lens = session->getLens();
    result->pose = session->getSpace(session->sessionSpace).inverse().compose(session->viewer).toPose();
    result->fov = {std::atan(lens.left), std::atan(lens.right), std::atan(lens.top), std::atan(lens.bottom)};
    result->width = static_cast<std::uint32_t>(std::max(size.x, 0.0F));
    result->height = static_cast<std::uint32_t>(std::max(size.y, 0.0F));
    result->scale = 1.0F;
    return HAYLEN_RESULT_OK;
}

// The one view draws into the whole window, as the screen of a phone shows it.
HaylenResult ArSession::getTarget(void* self, std::uint32_t index, HaylenXrSessionTarget* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    if (index != 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the runtime \"nativeDemo\" has one view, the view 0.");
    }

    const HaylenVec2 size = session->runtime.getWindowSize();
    result->kind = HAYLEN_XR_SESSION_TARGET_KIND_WINDOW;
    result->width = static_cast<std::int32_t>(std::max(size.x, 0.0F));
    result->height = static_cast<std::int32_t>(std::max(size.y, 0.0F));
    result->layer = 0;
    result->layers = 1;
    result->viewport = {0.0F, 0.0F, size.x, size.y};
    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::addLayer(void* self, const HaylenXrSessionLayerShape* shape, std::uint64_t* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(shape);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" composes no layers, so the 3D renderer draws them into its view.");
}

HaylenResult ArSession::updateLayer(void* self, std::uint64_t layer, const HaylenXrSessionLayerShape* shape, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(layer);
    static_cast<void>(shape);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" holds no layers.");
}

HaylenResult ArSession::getLayerTarget(void* self, std::uint64_t layer, std::uint32_t face, HaylenXrSessionTarget* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(layer);
    static_cast<void>(face);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" holds no layers.");
}

HaylenResult ArSession::removeLayer(void* self, std::uint64_t layer, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(layer);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" holds no layers.");
}

// The room keeps the phone in view at every moment, so every space is tracked, while the room has no bounds for `stage`.
HaylenResult ArSession::locate(void* self, std::uint32_t space, std::uint32_t base, HaylenXrSessionLocation* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    if (space == HAYLEN_XR_SESSION_SPACE_STAGE || base == HAYLEN_XR_SESSION_SPACE_STAGE) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" knows no bounds of the room, so it has no space \"stage\".");
    }

    result->tracked = true;
    result->pose = session->getSpace(base).inverse().compose(session->getSpace(space)).toPose();
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getBoundsCount(void* self) noexcept {
    static_cast<void>(self);
    return 0;
}

HaylenResult ArSession::getBoundsPoint(void* self, std::uint32_t index, HaylenVec2* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" has no bounds.");
}

// The person touches the screen of the phone, which reaches the app as touches of the window, so the session has no sources of input of its own.
std::uint32_t ArSession::getInputCount(void* self) noexcept {
    static_cast<void>(self);
    return 0;
}

HaylenResult ArSession::getInputSource(void* self, std::uint32_t index, HaylenXrSessionInputSource* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" has no sources of input.");
}

HaylenResult ArSession::getInputProfile(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" has no sources of input.");
}

HaylenResult ArSession::pulse(void* self, std::uint64_t input, float strength, float seconds, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(input);
    static_cast<void>(strength);
    static_cast<void>(seconds);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" has no sources of input.");
}

// The session has no controllers, so it draws no models of them.
HaylenResult ArSession::requestModels(void* self, const HaylenString* extensions, std::size_t extensionsCount, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(extensions);
    static_cast<void>(extensionsCount);
    static_cast<void>(error);
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getModelCount(void* self) noexcept {
    static_cast<void>(self);
    return 0;
}

HaylenResult ArSession::getModel(void* self, std::uint32_t index, HaylenXrSessionModel* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" has no models of controllers.");
}

HaylenResult ArSession::getModelData(void* self, std::uint64_t model, HaylenBytes* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(model);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The runtime \"nativeDemo\" has no models of controllers.");
}

HaylenResult ArSession::getModelNodeName(void* self, std::uint64_t model, std::uint32_t node, HaylenString* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(model);
    static_cast<void>(node);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The runtime \"nativeDemo\" has no models of controllers.");
}

HaylenResult ArSession::getModelNode(void* self, std::uint64_t model, std::uint32_t node, HaylenXrSessionModelNode* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(model);
    static_cast<void>(node);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The runtime \"nativeDemo\" has no models of controllers.");
}

// The session has no controllers, so the action map reads no action through it.
std::uint32_t ArSession::getActionCount(void* self) noexcept {
    static_cast<void>(self);
    return 0;
}

HaylenResult ArSession::getActionName(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" reads no actions of the app itself.");
}

HaylenResult ArSession::getActionState(void* self, std::uint32_t index, HaylenXrSessionActionState* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" reads no actions of the app itself.");
}

std::uint32_t ArSession::getFeatureCount(void* self) noexcept {
    return static_cast<std::uint32_t>(static_cast<const ArSession*>(self)->features.size());
}

HaylenResult ArSession::getFeature(void* self, std::uint32_t index, HaylenString* result, HaylenError* error) noexcept {
    const auto* session = static_cast<const ArSession*>(self);
    if (index >= session->features.size()) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the runtime \"nativeDemo\" enabled fewer features.");
    }

    *result = Contract::text(session->features[index]);
    return HAYLEN_RESULT_OK;
}

// The engine draws the image of the camera into the view behind the world, so the screen shows the view as it is drawn.
std::uint32_t ArSession::getBlendModeCount(void* self) noexcept {
    static_cast<void>(self);
    return 1;
}

HaylenResult ArSession::getOfferedBlendMode(void* self, std::uint32_t index, std::uint32_t* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    if (index != 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" offers one blend mode, \"opaque\".");
    }

    *result = HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE;
    return HAYLEN_RESULT_OK;
}

std::uint32_t ArSession::getBlendMode(void* self) noexcept {
    static_cast<void>(self);
    return HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE;
}

HaylenResult ArSession::setBlendMode(void* self, std::uint32_t mode, HaylenError* error) noexcept {
    static_cast<void>(self);
    if (mode != HAYLEN_XR_SESSION_BLEND_MODE_OPAQUE) {
        return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" shows the image of its camera in the view, so its blend mode is \"opaque\".");
    }

    return HAYLEN_RESULT_OK;
}

// The room never moves, so the engine keeps the anchors of the app where the app put them.
HaylenResult ArSession::addAnchor(void* self, const HaylenXrSessionPose* pose, std::uint64_t* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(pose);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" keeps its room still, so the engine keeps its anchors where the app put them.");
}

HaylenResult ArSession::removeAnchor(void* self, std::uint64_t anchor, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(anchor);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" holds no anchors.");
}

HaylenResult ArSession::addHitTest(void* self, const HaylenXrSessionHitTest* test, std::uint64_t* result, HaylenError* error) noexcept {
    auto* session = static_cast<ArSession*>(self);
    return Contract::guard(error, [&] { return session->track(*test, *result, error); });
}

HaylenResult ArSession::removeHitTest(void* self, std::uint64_t test, HaylenError* error) noexcept {
    auto* session = static_cast<ArSession*>(self);
    if (std::erase_if(session->hitTests, [test](const HitTest& each) { return each.id == test; }) == 0) {
        return Contract::fail(error, HAYLEN_RESULT_INVALID, "The session of the runtime \"nativeDemo\" holds no such hit test.");
    }

    return HAYLEN_RESULT_OK;
}

HaylenResult ArSession::getNative(void* self, HaylenString name, std::uint64_t* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(name);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_NOT_FOUND, "The runtime \"nativeDemo\" makes up its room, so it has no handles of the system.");
}

// The window shows the frame as the engine drew it.
HaylenResult ArSession::endFrame(void* self, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(error);
    return HAYLEN_RESULT_OK;
}

// The window paces the session, as it paces every frame of the app.
std::uint32_t ArSession::getFrameRateCount(void* self) noexcept {
    static_cast<void>(self);
    return 0;
}

HaylenResult ArSession::getOfferedFrameRate(void* self, std::uint32_t index, float* result, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(index);
    static_cast<void>(result);
    return Contract::fail(error, HAYLEN_RESULT_INVALID, "The runtime \"nativeDemo\" offers no frame rates, since the window paces its sessions.");
}

float ArSession::getFrameRate(void* self) noexcept {
    static_cast<void>(self);
    return 0.0F;
}

HaylenResult ArSession::requestFrameRate(void* self, float rate, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(rate);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" takes no frame rate, since the window paces its sessions. Set the frame rate of the window instead.");
}

HaylenResult ArSession::requestViewScale(void* self, float scale, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(scale);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" draws its view at the size of the window. Set the pixel density of the window instead.");
}

float ArSession::getFoveation(void* self) noexcept {
    static_cast<void>(self);
    return 0.0F;
}

HaylenResult ArSession::setFoveation(void* self, float level, HaylenError* error) noexcept {
    static_cast<void>(self);
    static_cast<void>(level);
    return Contract::fail(error, HAYLEN_RESULT_UNSUPPORTED, "The runtime \"nativeDemo\" draws into the window, which no lens blurs, so it has no foveation.");
}

// The window shows the view as it is drawn, so the session takes no depth of it.
void ArSession::setDepthRange(void* self, float nearPlane, float farPlane) noexcept {
    static_cast<void>(self);
    static_cast<void>(nearPlane);
    static_cast<void>(farPlane);
}

void ArSession::close(void* self) noexcept {
    static_cast<ArSession*>(self)->closing = true;
}

void ArSession::release(void* self) noexcept {
    auto* session = static_cast<ArSession*>(self);
    session->runtime.forget(*session);
}

} // namespace native_demo
