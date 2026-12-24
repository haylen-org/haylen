#import "runtime/apple/xr/Session.hpp"

#if TARGET_OS_VISION
#include <algorithm>
#include <cmath>
#include <exception>
#include <string>
#include <utility>
#include <uuid/uuid.h>

#include "gpu/compositor/Drawables.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/apple/xr/Runtime.hpp"

namespace haylen::platform::apple::xr {

Session::Session(Runtime& owner, const haylen::xr::RuntimeClient::Request& request, core::ContractCallback callback, haylen::xr::TrackingClient published, gpu::NativeHandles handles) : runtime(owner), events(std::move(callback)), tracking(published), device(handles), mode(request.mode), space(request.space) {
    grantFeatures(request);
}

// The handler of the world anchors runs on the main thread, as the session ends, so no report reaches a session that is gone.
Session::~Session() {
    if (worldTracking != nil) {
        ar_world_tracking_provider_set_anchor_update_handler(worldTracking, nil, nil);
    }

    if (arSession != nil) {
        ar_session_stop(arSession);
    }
}

// The spaces that the session has are its features, and a required feature that it lacks refuses the session.
void Session::grantFeatures(const haylen::xr::RuntimeClient::Request& request) {
    const auto offered = [](std::string_view name) { return std::ranges::any_of(kSpaces, [name](haylen::xr::SessionClient::Space value) { return core::EnumNames<haylen::xr::SessionClient::Space>::name(value) == name; }); };
    if (std::ranges::find(kSpaces, request.space) == kSpaces.end()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The immersive spaces of visionOS have no space \"" + std::string(core::EnumNames<haylen::xr::SessionClient::Space>::name(request.space)) + "\", since the system shows no bounds of the room. Use \"localFloor\" or \"unbounded\".");
    }

    for (const HaylenString& feature : request.required) {
        const std::string_view name = core::ContractValues::fromC(feature);
        if (!offered(name)) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The immersive spaces of visionOS have no feature \"" + std::string(name) + "\".");
        }

        features.emplace_back(name);
    }

    for (const HaylenString& feature : request.optional) {
        const std::string_view name = core::ContractValues::fromC(feature);
        if (offered(name)) {
            features.emplace_back(name);
        }
    }
}

// The layer reaches the session once its space shows, and the device of the app draws into its drawables only where it is the device of the compositor, which visionOS gives every app.
void Session::attach(cp_layer_renderer_t value) {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    if (!gpu::compositor::Drawables::isDeviceOf(device, value)) {
        fail("The immersive space of visionOS draws with another GPU device than the app, so the session ends. Draw the app with Metal.");
        return;
    }

    renderer = value;
    const cp_layer_renderer_configuration_t configuration = cp_layer_renderer_get_configuration(renderer);
    foveated = cp_layer_renderer_configuration_get_foveation_enabled(configuration);
    startTracking();
    runtime.setShown(true);
    report(haylen::xr::SessionClient::State::Ready);
    follow();
}

// World tracking places the head and keeps the world anchors, and needs no permission of the person.
void Session::startTracking() {
    worldTracking = ar_world_tracking_provider_create(ar_world_tracking_configuration_create());
    deviceAnchor = ar_device_anchor_create();
    // clang-format off
    ar_world_tracking_provider_set_anchor_update_handler(worldTracking, dispatch_get_main_queue(), ^(ar_world_anchors_t added, ar_world_anchors_t updated, ar_world_anchors_t removed) {
        BoundaryGuard::run("the world anchors of an immersive space", [&] {
            followAnchors(added, false);
            followAnchors(updated, false);
            followAnchors(removed, true);
        });
    });
    // clang-format on
    arSession = ar_session_create();
    ar_session_run(arSession, ar_data_providers_create_with_data_providers(worldTracking, nil));
}

// The layer pauses while the system hides the space, such as while the person opens the menu of the system, runs again once it shows, and ends once the space closed, until when a session that the app closed stays the stopping one.
void Session::follow() noexcept {
    if (renderer == nil || state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    switch (cp_layer_renderer_get_state(renderer)) {
    case cp_layer_renderer_state_paused:
        if (!closing) {
            report(haylen::xr::SessionClient::State::Running);
        }
        break;
    case cp_layer_renderer_state_running:
        if (!closing) {
            report(haylen::xr::SessionClient::State::Focused);
        }
        break;
    case cp_layer_renderer_state_invalidated:
        runtime.setShown(false);
        renderer = nil;
        report(haylen::xr::SessionClient::State::Stopping);
        report(haylen::xr::SessionClient::State::Ended);
        break;
    }
}

// The frame waits for the moment that the compositor gives it to read the input, so the views are placed as late as the frame allows, and takes the drawables whose textures its views draw into: the one of the display of the device first, and one of a capture of the space, such as a recording or a stream to another screen, while one runs.
haylen::xr::SessionClient::Frame Session::beginFrame() {
    views.clear();
    drawables.clear();
    if (renderer == nil || cp_layer_renderer_get_state(renderer) != cp_layer_renderer_state_running) {
        return {.displayTime = displayTime, .shouldRender = false, .viewCount = 0};
    }

    frame = cp_layer_renderer_query_next_frame(renderer);
    const cp_frame_timing_t timing = frame != nil ? cp_frame_predict_timing(frame) : nil;
    if (timing == nil) {
        frame = nil;
        return {.displayTime = displayTime, .shouldRender = false, .viewCount = 0};
    }

    cp_frame_start_update(frame);
    cp_frame_end_update(frame);
    cp_time_wait_until(cp_frame_timing_get_optimal_input_time(timing));
    cp_frame_start_submission(frame);
    const cp_drawable_array_t queried = cp_frame_query_drawables(frame);
    const std::size_t count = cp_drawable_array_get_count(queried);
    for (const cp_drawable_target target : {cp_drawable_target_built_in, cp_drawable_target_capture}) {
        for (std::size_t index = 0; index < count; ++index) {
            const cp_drawable_t current = cp_drawable_array_get_drawable(queried, index);
            if (cp_drawable_get_target(current) == target) {
                drawables.push_back(current);
            }
        }
    }

    if (drawables.empty()) {
        frame = nil;
        return {.displayTime = displayTime, .shouldRender = false, .viewCount = 0};
    }

    displayTime = cp_time_to_cf_time_interval(cp_frame_timing_get_presentation_time(cp_drawable_get_frame_timing(drawables.front())));
    headTracked = readDevice();
    for (const cp_drawable_t current : drawables) {
        readViews(current);
    }

    publishAnchors();
    return {.displayTime = displayTime, .shouldRender = true, .viewCount = static_cast<std::uint32_t>(views.size())};
}

// The compositor reprojects the frame from the pose of the head that the drawables name, so the head is the one that world tracking predicts for the moment the frame shows.
bool Session::readDevice() {
    const bool found = ar_world_tracking_provider_query_device_anchor_at_timestamp(worldTracking, displayTime, deviceAnchor) == ar_device_anchor_query_status_success;
    for (const cp_drawable_t current : drawables) {
        cp_drawable_set_device_anchor(current, found ? deviceAnchor : nil);
    }

    if (!found) {
        return false;
    }

    head = ar_anchor_get_origin_from_anchor_transform(deviceAnchor);
    if (!local) {
        const simd_float3 forward = -simd_make_float3(head.columns[2]);
        const float yaw = std::atan2(-forward.x, -forward.z);
        local = simd_matrix4x4(simd_quaternion(yaw, simd_make_float3(0.0F, 1.0F, 0.0F)));
        local->columns[3] = head.columns[3];
    }

    return true;
}

// Each view draws into its own textures, with the rate map of its foveation where the layer has one, whose screen is the size the view draws at.
void Session::readViews(cp_drawable_t current) {
    const std::size_t count = cp_drawable_get_view_count(current);
    for (std::size_t index = 0; index < count; ++index) {
        const cp_view_t view = cp_drawable_get_view(current, index);
        const cp_view_texture_map_t map = cp_view_get_view_texture_map(view);
        const std::size_t texture = cp_view_texture_map_get_texture_index(map);
        const auto viewport = cp_view_texture_map_get_viewport(map);

        haylen::xr::SessionClient::Target target{.kind = haylen::xr::SessionClient::TargetKind::Texture, .api = gpu::Api::Metal, .colorFormat = haylen::xr::SessionClient::ColorFormat::Rgba16Float, .depthFormat = haylen::xr::SessionClient::DepthFormat::Depth32Float, .layers = 1};
        target.color = reinterpret_cast<std::uintptr_t>((__bridge void*)cp_drawable_get_color_texture(current, texture));
        target.depth = reinterpret_cast<std::uintptr_t>((__bridge void*)cp_drawable_get_depth_texture(current, texture));
        target.layer = static_cast<std::uint32_t>(cp_view_texture_map_get_slice_index(map));
        gpu::compositor::Drawables::Size size = gpu::compositor::Drawables::getTextureSize(target.color);
        if (foveated && texture < cp_drawable_get_rasterization_rate_map_count(current)) {
            target.foveation = reinterpret_cast<std::uintptr_t>((__bridge void*)cp_drawable_get_rasterization_rate_map(current, texture));
            size = gpu::compositor::Drawables::getScreenSize(target.foveation);
        }

        target.width = size.width;
        target.height = size.height;
        target.viewport = {static_cast<float>(viewport.originX), static_cast<float>(viewport.originY), static_cast<float>(viewport.width), static_cast<float>(viewport.height)};
        views.push_back({.pose = simd_mul(head, cp_view_get_transform(view)), .fov = findFov(cp_drawable_compute_projection(current, cp_axis_direction_convention_right_up_back, index)), .target = target});
    }
}

// The edges of a view are where its projection takes points one meter ahead to the edges of clip space, whose depth leaves them alone.
haylen::math::Vec4 Session::findFov(const simd_float4x4& projection) noexcept {
    const float ahead = -projection.columns[2].w;
    const float left = (projection.columns[2].x - ahead) / projection.columns[0].x;
    const float right = (projection.columns[2].x + ahead) / projection.columns[0].x;
    const float down = (projection.columns[2].y - ahead) / projection.columns[1].y;
    const float up = (projection.columns[2].y + ahead) / projection.columns[1].y;
    return {std::atan(left), std::atan(right), std::atan(up), std::atan(down)};
}

// Every space lies on the origin of the immersive space, the floor under the person as it opened, besides the head and the place where the head first was, turned only about the vertical.
simd_float4x4 Session::findSpace(haylen::xr::SessionClient::Space value) const {
    switch (value) {
    case haylen::xr::SessionClient::Space::Viewer:
        return head;
    case haylen::xr::SessionClient::Space::Local:
        return local.value_or(matrix_identity_float4x4);
    case haylen::xr::SessionClient::Space::LocalFloor:
    case haylen::xr::SessionClient::Space::Unbounded:
        return matrix_identity_float4x4;
    case haylen::xr::SessionClient::Space::Stage:
        break;
    }

    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The immersive spaces of visionOS have no space \"stage\", since the system shows no bounds of the room.");
}

haylen::xr::SessionClient::Pose Session::toSessionPose(const simd_float4x4& pose) const {
    return toPose(simd_mul(simd_inverse(findSpace(space)), pose));
}

haylen::xr::SessionClient::Pose Session::toPose(const simd_float4x4& pose) noexcept {
    const simd_quatf orientation = simd_normalize(simd_quaternion(pose));
    return {.position = {pose.columns[3].x, pose.columns[3].y, pose.columns[3].z}, .orientation = {orientation.vector.x, orientation.vector.y, orientation.vector.z, orientation.vector.w}};
}

// A ray looks along negative z, so the pose of an aim turns that axis onto the direction of the ray.
simd_float4x4 Session::aimAlong(simd_float3 origin, simd_float3 direction) noexcept {
    simd_float4x4 pose = simd_matrix4x4(simd_quaternion(simd_make_float3(0.0F, 0.0F, -1.0F), simd_normalize(direction)));
    pose.columns[3] = simd_make_float4(origin, 1.0F);
    return pose;
}

haylen::xr::SessionClient::View Session::getView(std::uint32_t index) {
    if (index >= views.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the immersive space of visionOS has no view " + std::to_string(index) + ".");
    }

    const View& view = views[index];
    return {.pose = toSessionPose(view.pose), .fov = view.fov, .width = static_cast<std::uint32_t>(view.target.width), .height = static_cast<std::uint32_t>(view.target.height), .scale = 1.0F};
}

haylen::xr::SessionClient::Target Session::getTarget(std::uint32_t index) {
    if (index >= views.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the immersive space of visionOS has no view " + std::to_string(index) + ".");
    }

    return views[index].target;
}

std::uint64_t Session::addLayer(const haylen::xr::SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor layer of visionOS composes no layers of its own, so the 3D renderer draws them into its views.");
}

void Session::updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape&) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no layer " + std::to_string(layer) + ".");
}

haylen::xr::SessionClient::Target Session::getLayerTarget(std::uint64_t layer, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no layer " + std::to_string(layer) + ".");
}

void Session::removeLayer(std::uint64_t layer) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no layer " + std::to_string(layer) + ".");
}

haylen::xr::SessionClient::Location Session::locate(haylen::xr::SessionClient::Space target, haylen::xr::SessionClient::Space base) {
    const bool tracked = headTracked || (target != haylen::xr::SessionClient::Space::Viewer && base != haylen::xr::SessionClient::Space::Viewer);
    return {.tracked = tracked, .pose = toPose(simd_mul(simd_inverse(findSpace(base)), findSpace(target)))};
}

haylen::math::Vec2 Session::getBoundsPoint(std::uint32_t index) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no bounds, so it has no point " + std::to_string(index) + " of them.");
}

// The person acts on the space by pinches that the eyes aim and by touches of the hands, which the space reports as they start, move and end.
void Session::receive(const SpatialEvent& event) {
    const auto found = std::ranges::find_if(inputs, [&](const Input& input) { return input.event.id == event.id; });
    if (found == inputs.end()) {
        if (event.active) {
            inputs.push_back({.event = event});
        }

        return;
    }

    found->event = event;
    found->released = !event.active;
}

haylen::xr::SessionClient::InputSource Session::getInputSource(std::uint32_t index) {
    if (index >= inputs.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no source of input " + std::to_string(index) + ".");
    }

    const SpatialEvent& event = inputs[index].event;
    haylen::xr::SessionClient::InputSource source{.id = event.id, .handedness = event.handedness, .targetRayMode = haylen::xr::SessionClient::TargetRayMode::TransientPointer, .trigger = event.active ? 1.0F : 0.0F, .buttons = event.active ? 1U : 0U};
    if (event.rayOrigin) {
        source.aim = {.tracked = true, .pose = toSessionPose(aimAlong(*event.rayOrigin, event.rayDirection))};
    }

    if (event.devicePose) {
        source.hasGrip = true;
        source.grip = {.tracked = true, .pose = toSessionPose(*event.devicePose)};
        if (!event.rayOrigin) {
            source.aim = source.grip;
        }
    }

    return source;
}

std::string_view Session::getInputProfile(std::uint32_t index) {
    if (index >= inputs.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no source of input " + std::to_string(index) + ".");
    }

    return kProfile;
}

void Session::pulse(std::uint64_t, float, float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The pinches and touches of visionOS have no motor to pulse.");
}

std::string_view Session::getFeature(std::uint32_t index) {
    if (index >= features.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no feature " + std::to_string(index) + ".");
    }

    return features[index];
}

// A space of full immersion covers the room, and a mixed space shows the room around the app.
haylen::xr::SessionClient::BlendMode Session::getOfferedBlendMode(std::uint32_t index) {
    if (index != 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS offers one blend mode, so it has no blend mode " + std::to_string(index) + ".");
    }

    return getBlendMode();
}

haylen::xr::SessionClient::BlendMode Session::getBlendMode() noexcept {
    return mode == haylen::xr::RuntimeClient::Mode::ImmersiveAr ? haylen::xr::SessionClient::BlendMode::AlphaBlend : haylen::xr::SessionClient::BlendMode::Opaque;
}

void Session::setBlendMode(haylen::xr::SessionClient::BlendMode value) {
    if (value != getBlendMode()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The immersive space of visionOS keeps the blend mode of its kind of session, \"immersiveVr\" opaque and \"immersiveAr\" over the room.");
    }
}

// The anchor joins world tracking at the place of the pose in the space of the session, and the session publishes it with the other world anchors once ARKit added it.
std::uint64_t Session::addAnchor(const haylen::xr::SessionClient::Pose& pose) {
    if (worldTracking == nil) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The immersive space of visionOS keeps anchors only once it shows.");
    }

    const simd_quatf orientation = simd_quaternion(pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w);
    simd_float4x4 placed = simd_matrix4x4(orientation);
    placed.columns[3] = simd_make_float4(pose.position.x, pose.position.y, pose.position.z, 1.0F);
    const simd_float4x4 transform = simd_mul(findSpace(space), placed);
    const ar_world_anchor_t anchor = ar_world_anchor_create_with_origin_from_anchor_transform(transform);
    uuid_t identifier;
    ar_world_anchor_get_identifier(anchor, identifier);
    std::string text(36, '\0');
    uuid_unparse_lower(identifier, text.data());

    const std::uint64_t id = nextAnchor++;
    anchors.push_back({.id = id, .persistentId = std::move(text), .transform = transform, .tracked = false});
    // clang-format off
    ar_world_tracking_provider_add_anchor(worldTracking, anchor, ^(ar_world_anchor_t, bool successful, ar_error_t error) {
        if (!successful) {
            core::Log::error("ARKit could not keep an anchor of the immersive space, with the error {}.", error != nil ? static_cast<long>(ar_error_get_error_code(error)) : 0L);
        }
    });
    // clang-format on
    return id;
}

void Session::removeAnchor(std::uint64_t anchor) {
    const auto found = std::ranges::find_if(anchors, [anchor](const Anchor& entry) { return entry.id == anchor; });
    if (found == anchors.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS has no anchor " + std::to_string(anchor) + ".");
    }

    uuid_t identifier;
    uuid_parse(found->persistentId.c_str(), identifier);
    ar_world_tracking_provider_remove_anchor_with_identifier(worldTracking, identifier, ^(ar_world_anchor_t, bool, ar_error_t){});
    anchors.erase(found);
    tracking.removeAnchor(anchor);
}

// World tracking reports the anchors that the app added, and those that the device kept from earlier runs of the app, which get an id as they first arrive.
void Session::followAnchors(ar_world_anchors_t changed, bool removed) {
    // clang-format off
    ar_world_anchors_enumerate_anchors(changed, ^bool(ar_world_anchor_t anchor) {
        uuid_t identifier;
        ar_world_anchor_get_identifier(anchor, identifier);
        std::string text(36, '\0');
        uuid_unparse_lower(identifier, text.data());
        auto found = std::ranges::find_if(anchors, [&](const Anchor& entry) { return entry.persistentId == text; });
        if (removed) {
            if (found != anchors.end()) {
                const std::uint64_t id = found->id;
                anchors.erase(found);
                tracking.removeAnchor(id);
            }

            return true;
        }

        if (found == anchors.end()) {
            anchors.push_back({.id = nextAnchor++, .persistentId = std::move(text)});
            found = std::prev(anchors.end());
        }

        found->transform = ar_world_anchor_get_origin_from_anchor_transform(anchor);
        found->tracked = ar_world_anchor_is_tracked(anchor);
        return true;
    });
    // clang-format on
}

// The anchors lie in the space of the session, which follows the head for a session of the space `viewer`, so they publish in every frame.
void Session::publishAnchors() const {
    for (const Anchor& anchor : anchors) {
        tracking.setAnchor({.id = anchor.id, .location = {.tracked = anchor.tracked, .pose = toSessionPose(anchor.transform)}, .persistentId = anchor.persistentId});
    }
}

std::uint64_t Session::addHitTest(const haylen::xr::SessionClient::HitTest&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "ARKit of visionOS casts no rays into the world around the person, so the immersive space finds no surfaces for hit tests.");
}

void Session::removeHitTest(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive space of visionOS holds no hit tests.");
}

// A plugin reaches the objects of the compositor and of ARKit of the session by these names.
std::uint64_t Session::getNative(std::string_view name) {
    if (name == "compositorServices.layerRenderer") {
        return reinterpret_cast<std::uintptr_t>((__bridge void*)renderer);
    }

    if (name == "compositorServices.drawable") {
        return reinterpret_cast<std::uintptr_t>(drawables.empty() ? nullptr : drawables.front());
    }

    if (name == "arKit.session") {
        return reinterpret_cast<std::uintptr_t>((__bridge void*)arSession);
    }

    if (name == "arKit.worldTracking") {
        return reinterpret_cast<std::uintptr_t>((__bridge void*)worldTracking);
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The immersive space of visionOS has no object \"" + std::string(name) + "\". It has \"compositorServices.layerRenderer\", \"compositorServices.drawable\", \"arKit.session\" and \"arKit.worldTracking\".");
}

// The engine ends the frame once it committed what it drew, so the drawable presents after it, and the pointers that the person let go leave once the app heard them end.
void Session::endFrame() {
    std::erase_if(inputs, [](const Input& input) { return input.released; });
    for (Input& input : inputs) {
        input.released = !input.event.active;
    }

    if (frame == nil) {
        return;
    }

    for (const cp_drawable_t current : drawables) {
        gpu::compositor::Drawables::present(device, current);
    }

    cp_frame_end_submission(frame);
    frame = nil;
    drawables.clear();
}

// The compositor reads the depth of the views between the planes that the camera of the views spans, in reversed depth as the engine draws it.
void Session::setDepthRange(float nearPlane, float farPlane) noexcept {
    for (const cp_drawable_t current : drawables) {
        cp_drawable_set_depth_range(current, simd_make_float2(farPlane, nearPlane));
    }
}

float Session::getOfferedFrameRate(std::uint32_t index) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The compositor of visionOS paces the immersive space itself, so it offers no frame rate " + std::to_string(index) + ".");
}

void Session::requestFrameRate(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor of visionOS paces the immersive space at the refresh of the display.");
}

void Session::requestViewScale(float) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor of visionOS gives the views their size, which its foveation already spends where the person looks.");
}

float Session::getFoveation() noexcept {
    return foveated ? 1.0F : 0.0F;
}

void Session::setFoveation(float level) {
    if (!(level >= 0.0F && level <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The foveation of a session is from 0 to 1.");
    }

    if (level != getFoveation()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The compositor of visionOS keeps the foveation that the immersive space opened with, which is on wherever the device has it.");
    }
}

// A session whose space never showed ends at once, and a shown one ends once the system closed its space.
void Session::close() noexcept {
    if (state == haylen::xr::SessionClient::State::Ended || closing) {
        return;
    }

    closing = true;
    if (renderer == nil) {
        report(haylen::xr::SessionClient::State::Stopping);
        report(haylen::xr::SessionClient::State::Ended);
        return;
    }

    report(haylen::xr::SessionClient::State::Stopping);
    runtime.closeSpace();
}

void Session::release() noexcept {
    runtime.forget();
}

void Session::fail(std::string_view message) noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    state = haylen::xr::SessionClient::State::Ended;
    send({.kind = haylen::xr::SessionClient::EventKind::Failed, .state = state, .message = message});
}

void Session::report(haylen::xr::SessionClient::State value) noexcept {
    if (state == value || state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    state = value;
    send({.kind = haylen::xr::SessionClient::EventKind::StateChanged, .state = value});
}

void Session::send(const haylen::xr::SessionClient::Event& event) noexcept {
    try {
        events.invoke(haylen::xr::SessionClient::Event::toC(event).header);
    } catch (const std::exception& error) {
        core::Log::error("A listener of the immersive space of visionOS failed: {}", haylen::core::ExceptionText::describe(error));
    }
}

// The immersive spaces of visionOS track no controllers of their own, so they draw no models of them.
void Session::requestModels(std::span<const HaylenString>) noexcept {}

std::uint32_t Session::getModelCount() noexcept {
    return 0;
}

haylen::xr::SessionClient::Model Session::getModel(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive spaces of visionOS have no models of controllers.");
}

std::span<const std::byte> Session::getModelData(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The immersive spaces of visionOS have no models of controllers.");
}

std::string_view Session::getModelNodeName(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The immersive spaces of visionOS have no models of controllers.");
}

haylen::xr::SessionClient::ModelNode Session::getModelNode(std::uint64_t, std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The immersive spaces of visionOS have no models of controllers.");
}

// The immersive spaces of visionOS have no actions of their own, so their sources of input reach the actions through their controls.
std::uint32_t Session::getActionCount() noexcept {
    return 0;
}

std::string_view Session::getActionName(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive spaces of visionOS read no actions of the app themselves.");
}

haylen::xr::SessionClient::ActionState Session::getActionState(std::uint32_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The immersive spaces of visionOS read no actions of the app themselves.");
}

} // namespace haylen::platform::apple::xr
#endif
