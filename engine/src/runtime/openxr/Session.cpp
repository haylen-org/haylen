#include "runtime/openxr/Session.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <exception>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Rect2D.hpp"
#include "runtime/openxr/Conversions.hpp"
#include "runtime/openxr/Runtime.hpp"

namespace haylen::platform::openxr {

Session::Session(Runtime& owner, const Start& start, const haylen::xr::RuntimeClient::Request& request, core::ContractCallback callback, haylen::xr::TrackingClient published) : runtime(owner), instance(start.instance), system(start.system), binding(start.binding), events(std::move(callback)), tracking(published), space(request.space) {
    const XrSessionCreateInfoSpatialContainersEXT containers{.type = XR_TYPE_SESSION_CREATE_INFO_SPATIAL_CONTAINERS_EXT, .next = nullptr};
    session = Handle<XrSession, &xrDestroySession>(binding.createSession(instance.get(), system, start.handles, start.panel ? &containers : nullptr));
    readSpaces();
    grantFeatures(request);
    readBlendModes(request.mode);
    const bool foveated = Foveation::isOffered(instance, binding, start.foveatedImages);
    makeSwapchains(foveated && Foveation::hasMaps(binding), start.multiview);
    readFrameRates();
    std::vector<haylen::xr::RuntimeClient::ActionBinding> appBindings;
    for (const HaylenXrRuntimeActionBinding& entry : request.actions) {
        appBindings.push_back(haylen::xr::RuntimeClient::ActionBinding::fromC(entry));
    }

    actions = std::make_unique<Actions>(instance, session.get(), appBindings);
    if (hasFeature(kHandTracking)) {
        hands = std::make_unique<Hands>(instance, session.get());
    }

    trackedBody = startTracker<Body>(kBodyTracking, request);
    trackedFace = startTracker<Face>(kFaceTracking, request);

    if (Models::isOffered(instance)) {
        models = std::make_unique<Models>(instance, session.get());
    }

    layers = std::make_unique<Layers>(instance, Layers::Start{.session = session.get(), .binding = binding, .format = format, .maxLayers = readMaxLayers()});
    anchors = Anchors::make(instance, system, session.get());
    if (foveated) {
        foveation = std::make_unique<Foveation>(instance, session.get());
    }

    if (start.panel) {
        container = std::make_unique<Container>(instance, session.get(), kViews);
    }
}

std::uint32_t Session::readMaxLayers() const {
    XrSystemProperties properties{.type = XR_TYPE_SYSTEM_PROPERTIES, .next = nullptr, .systemId = XR_NULL_SYSTEM_ID, .vendorId = 0, .systemName = {}, .graphicsProperties = {}, .trackingProperties = {}};
    gpu::openxr::Results::check(xrGetSystemProperties(instance.get(), system, &properties), "describe its headset");
    return properties.graphicsProperties.maxLayerCount;
}

void Session::readSpaces() {
    std::uint32_t count = 0;
    gpu::openxr::Results::check(xrEnumerateReferenceSpaces(session.get(), 0, &count, nullptr), "list its spaces");
    offeredSpaces.resize(count);
    gpu::openxr::Results::check(xrEnumerateReferenceSpaces(session.get(), count, &count, offeredSpaces.data()), "list its spaces");

    if (std::ranges::find(offeredSpaces, Conversions::toReferenceSpace(space)) == offeredSpaces.end()) {
        const std::string name(core::EnumNames<haylen::xr::SessionClient::Space>::name(space));
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" has no space \"" + name + "\" for this headset. Ask for another space.");
    }
}

void Session::grantFeatures(const haylen::xr::RuntimeClient::Request& request) {
    for (const HaylenString& feature : request.required) {
        const std::string name(core::ContractValues::fromC(feature));
        if (!grants(name)) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" has no feature \"" + name + "\" for this headset, which the session requires.");
        }

        features.push_back(name);
    }

    for (const HaylenString& feature : request.optional) {
        const std::string name(core::ContractValues::fromC(feature));
        if (grants(name) && !hasFeature(name)) {
            features.push_back(name);
        }
    }
}

// A space is a feature that the session grants where the runtime has it, as the spaces of WebXR are, so an app asks for the same features on every runtime.
bool Session::grants(std::string_view name) const {
    if (name == kHandTracking) {
        return tracksHands();
    }

    if (name == kBodyTracking) {
        return Body::isOffered(instance, system);
    }

    if (name == kFaceTracking) {
        return Face::isOffered(instance, system);
    }

    const std::optional<haylen::xr::SessionClient::Space> named = core::EnumNames<haylen::xr::SessionClient::Space>::fromName(name);
    return named && std::ranges::find(offeredSpaces, Conversions::toReferenceSpace(*named)) != offeredSpaces.end();
}

bool Session::tracksHands() const {
    if (!instance.hasExtension(XR_EXT_HAND_TRACKING_EXTENSION_NAME)) {
        return false;
    }

    return instance.readProperties<XrSystemHandTrackingPropertiesEXT>(system, XR_TYPE_SYSTEM_HAND_TRACKING_PROPERTIES_EXT).supportsHandTracking == XR_TRUE;
}

bool Session::hasFeature(std::string_view name) const noexcept {
    return std::ranges::find(features, name) != features.end();
}

void Session::withdrawFeature(std::string_view feature, const haylen::xr::RuntimeClient::Request& request, std::string_view reason) {
    const bool required = std::ranges::any_of(request.required, [feature](const HaylenString& name) { return core::ContractValues::fromC(name) == feature; });
    if (required) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The session requires the feature \"{}\", which the runtime refused. {}", feature, reason));
    }

    std::erase(features, feature);
    core::Log::warning("The session of OpenXR runs without the feature \"{}\". {}", feature, reason);
}

void Session::dropPerson() noexcept {
    if (hands) {
        hands->drop(tracking);
    }

    if (trackedBody) {
        trackedBody->drop(tracking);
    }

    if (trackedFace) {
        trackedFace->drop(tracking);
    }
}

// A session of `immersiveAr` shows the world through the views, so it starts in a blend mode that mixes them with it, and a session of `immersiveVr` covers the world where the headset can.
void Session::readBlendModes(haylen::xr::RuntimeClient::Mode value) {
    std::uint32_t count = 0;
    gpu::openxr::Results::check(xrEnumerateEnvironmentBlendModes(instance.get(), system, kViews, 0, &count, nullptr), "list the blend modes of its headset");
    std::vector<XrEnvironmentBlendMode> offered(count);
    gpu::openxr::Results::check(xrEnumerateEnvironmentBlendModes(instance.get(), system, kViews, count, &count, offered.data()), "list the blend modes of its headset");
    std::ranges::copy_if(offered, std::back_inserter(blendModes), [](XrEnvironmentBlendMode offeredMode) { return Conversions::toBlendMode(offeredMode).has_value(); });
    if (blendModes.empty()) {
        throw std::runtime_error("The headset of the OpenXR runtime \"" + instance.getRuntimeName() + "\" offers no blend mode that the engine knows.");
    }

    const bool world = value == haylen::xr::RuntimeClient::Mode::ImmersiveAr;
    const auto mixes = [world](XrEnvironmentBlendMode offeredMode) { return (offeredMode != XR_ENVIRONMENT_BLEND_MODE_OPAQUE) == world; };
    const auto chosen = std::ranges::find_if(blendModes, mixes);
    if (world && chosen == blendModes.end()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The headset of the OpenXR runtime \"" + instance.getRuntimeName() + "\" shows no world through its views, so it runs only the mode \"immersiveVr\".");
    }

    blendMode = chosen == blendModes.end() ? blendModes.front() : *chosen;
}

// The eyes take swapchains of the size that the runtime recommends, in the first format of the engine that the runtime offers, which the device draws into as color targets.
// Two eyes of one size on a device that draws passes of two views share one swapchain of two layers, the left eye in the first, and every other eye takes a swapchain of its own.
// The swapchains of a graphics API whose foveation comes as maps of density ask for those maps, which the images of the eyes then draw by.
void Session::makeSwapchains(bool densityMaps, bool multiview) {
    std::uint32_t count = 0;
    gpu::openxr::Results::check(xrEnumerateViewConfigurationViews(instance.get(), system, kViews, 0, &count, nullptr), "list the views of its headset");
    std::vector<XrViewConfigurationView> configurations(count, XrViewConfigurationView{.type = XR_TYPE_VIEW_CONFIGURATION_VIEW, .next = nullptr, .recommendedImageRectWidth = 0, .maxImageRectWidth = 0, .recommendedImageRectHeight = 0, .maxImageRectHeight = 0, .recommendedSwapchainSampleCount = 0, .maxSwapchainSampleCount = 0});
    gpu::openxr::Results::check(xrEnumerateViewConfigurationViews(instance.get(), system, kViews, count, &count, configurations.data()), "list the views of its headset");

    std::uint32_t formatCount = 0;
    gpu::openxr::Results::check(xrEnumerateSwapchainFormats(session.get(), 0, &formatCount, nullptr), "list the formats of its swapchains");
    std::vector<std::int64_t> offered(formatCount);
    gpu::openxr::Results::check(xrEnumerateSwapchainFormats(session.get(), formatCount, &formatCount, offered.data()), "list the formats of its swapchains");
    const auto isOffered = [this, &offered](gpu::Device::PixelFormat candidate) { return std::ranges::find(offered, binding.toFormat(candidate)) != offered.end(); };
    const auto chosen = std::ranges::find_if(kFormats, isOffered);
    if (chosen == kFormats.end()) {
        throw std::runtime_error("The OpenXR runtime \"" + instance.getRuntimeName() + "\" offers no format of swapchains that the engine draws the views in.");
    }

    format = *chosen;
    views.assign(configurations.size(), XrView{.type = XR_TYPE_VIEW, .next = nullptr, .pose = Conversions::kIdentity, .fov = {}});
    projected.assign(configurations.size(), XrCompositionLayerProjectionView{.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, .next = nullptr, .pose = Conversions::kIdentity, .fov = {}, .subImage = {}});
    const auto multiviewViews = static_cast<std::uint32_t>(gpu::Device::kMultiviewViews);
    const bool pair = configurations.size() == multiviewViews;
    const bool sameSize = pair && configurations[0].recommendedImageRectWidth == configurations[1].recommendedImageRectWidth && configurations[0].recommendedImageRectHeight == configurations[1].recommendedImageRectHeight;
    if (multiview && sameSize) {
        makeSwapchain(configurations[0], multiviewViews, densityMaps);
        for (std::uint32_t layer = 0; layer < multiviewViews; ++layer) {
            places.push_back({.chain = 0, .layer = layer});
        }

        return;
    }

    for (std::size_t index = 0; index < configurations.size(); ++index) {
        makeSwapchain(configurations[index], 1, densityMaps);
        places.push_back({.chain = index, .layer = 0});
    }
}

void Session::makeSwapchain(const XrViewConfigurationView& configuration, std::uint32_t arraySize, bool densityMaps) {
    const XrSwapchainCreateInfoFoveationFB foveated{.type = XR_TYPE_SWAPCHAIN_CREATE_INFO_FOVEATION_FB, .next = nullptr, .flags = XR_SWAPCHAIN_CREATE_FOVEATION_FRAGMENT_DENSITY_MAP_BIT_FB};
    const XrSwapchainCreateInfo info{
        .type = XR_TYPE_SWAPCHAIN_CREATE_INFO,
        .next = densityMaps ? &foveated : nullptr,
        .createFlags = 0,
        .usageFlags = XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT,
        .format = binding.toFormat(format),
        .sampleCount = 1,
        .width = configuration.recommendedImageRectWidth,
        .height = configuration.recommendedImageRectHeight,
        .faceCount = 1,
        .arraySize = arraySize,
        .mipCount = 1,
    };
    XrSwapchain made = XR_NULL_HANDLE;
    gpu::openxr::Results::check(xrCreateSwapchain(session.get(), &info, &made), "make the swapchain of the eyes");

    Chain& chain = chains.emplace_back();
    chain.swapchain = Handle<XrSwapchain, &xrDestroySwapchain>(made);
    chain.images = binding.readImages(made);
    if (densityMaps) {
        chain.foveations = binding.readFoveation(made);
    }

    chain.width = info.width;
    chain.height = info.height;
    chain.layers = arraySize;
}

void Session::readFrameRates() {
    if (!instance.hasExtension(XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME)) {
        return;
    }

    PFN_xrEnumerateDisplayRefreshRatesFB enumerate = nullptr;
    instance.findFunction("xrEnumerateDisplayRefreshRatesFB", enumerate, "find a function of its extensions");
    instance.findFunction("xrGetDisplayRefreshRateFB", getRefreshRate, "find a function of its extensions");
    instance.findFunction("xrRequestDisplayRefreshRateFB", requestRefreshRate, "find a function of its extensions");
    std::uint32_t count = 0;
    gpu::openxr::Results::check(enumerate(session.get(), 0, &count, nullptr), "list the refresh rates of its display");
    frameRates.resize(count);
    gpu::openxr::Results::check(enumerate(session.get(), count, &count, frameRates.data()), "list the refresh rates of its display");
}

// The spaces of a session last as long as it, made the first time that something locates in them.
XrSpace Session::findSpace(haylen::xr::SessionClient::Space value) {
    Handle<XrSpace, &xrDestroySpace>& found = spaces[static_cast<std::size_t>(value)];
    if (found.isPresent()) {
        return found.get();
    }

    const XrReferenceSpaceType type = Conversions::toReferenceSpace(value);
    if (std::ranges::find(offeredSpaces, type) == offeredSpaces.end()) {
        const std::string name(core::EnumNames<haylen::xr::SessionClient::Space>::name(value));
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" has no space \"" + name + "\" for this headset.");
    }

    const XrReferenceSpaceCreateInfo info{.type = XR_TYPE_REFERENCE_SPACE_CREATE_INFO, .next = nullptr, .referenceSpaceType = type, .poseInReferenceSpace = Conversions::kIdentity};
    XrSpace made = XR_NULL_HANDLE;
    gpu::openxr::Results::check(xrCreateReferenceSpace(session.get(), &info, &made), "make a space");
    found = Handle<XrSpace, &xrDestroySpace>(made);
    return made;
}

// The engine plays frames only while the session runs, so a session that the runtime made ready runs at once, and the runtime moves it on once its frames come. A session with a container stays idle while it runs, and its container tells the rest.
void Session::changeState(XrSessionState value) noexcept {
    if (state == haylen::xr::SessionClient::State::Ended || (container && value != XR_SESSION_STATE_LOSS_PENDING)) {
        return;
    }

    try {
        switch (value) {
        case XR_SESSION_STATE_IDLE:
            report(haylen::xr::SessionClient::State::Idle);
            break;
        case XR_SESSION_STATE_READY:
            begin();
            report(haylen::xr::SessionClient::State::Ready);
            report(haylen::xr::SessionClient::State::Running);
            break;
        case XR_SESSION_STATE_SYNCHRONIZED:
            report(haylen::xr::SessionClient::State::Running);
            break;
        case XR_SESSION_STATE_VISIBLE:
            report(haylen::xr::SessionClient::State::Visible);
            break;
        case XR_SESSION_STATE_FOCUSED:
            report(haylen::xr::SessionClient::State::Focused);
            break;
        case XR_SESSION_STATE_STOPPING:
            report(haylen::xr::SessionClient::State::Stopping);
            finish();
            break;
        case XR_SESSION_STATE_LOSS_PENDING:
            lose();
            break;
        case XR_SESSION_STATE_EXITING:
            report(haylen::xr::SessionClient::State::Ended);
            break;
        default:
            break;
        }
    } catch (const std::exception& error) {
        fail(error.what());
    }
}

void Session::begin() {
    const XrSessionBeginInfo info{.type = XR_TYPE_SESSION_BEGIN_INFO, .next = nullptr, .primaryViewConfigurationType = kViews};
    gpu::openxr::Results::check(xrBeginSession(session.get(), &info), "start the session");
    running = true;
    readBounds();
}

// A frame that the engine left open ends before the session ends, so the runtime holds no image of the session.
void Session::finish() {
    if (frameOpen) {
        endFrame();
    }

    dropPerson();
    if (models) {
        models->drop();
    }

    running = false;
    gpu::openxr::Results::check(xrEndSession(session.get()), "end the session");
}

// The frames of the container start the first time it shows, outside a frame of the runtime, so a frame that the engine left open ends first. A container that the runtime hides while the app keeps it keeps its frames, whose layers the runtime then does not ask for.
void Session::changeVisible(bool visible) noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    shown = visible;
    try {
        if (visible && !running) {
            if (frameOpen) {
                endFrame();
            }

            container->begin();
            running = true;
            readBounds();
            report(haylen::xr::SessionClient::State::Ready);
            report(haylen::xr::SessionClient::State::Running);
        }

        if (visible) {
            report(haylen::xr::SessionClient::State::Visible);
            return;
        }

        if (!closing) {
            report(haylen::xr::SessionClient::State::Running);
            return;
        }

        stopContainer();
    } catch (const std::exception& error) {
        fail(error.what());
    }
}

void Session::changeInteractable(bool interactable) noexcept {
    if (state == haylen::xr::SessionClient::State::Ended || !running) {
        return;
    }

    if (interactable) {
        report(haylen::xr::SessionClient::State::Focused);
        return;
    }

    report(shown ? haylen::xr::SessionClient::State::Visible : haylen::xr::SessionClient::State::Running);
}

void Session::closeContainer() noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    try {
        stopContainer();
    } catch (const std::exception& error) {
        fail(error.what());
    }
}

void Session::refuseContainer() noexcept {
    fail("The OpenXR runtime \"" + instance.getRuntimeName() + "\" refused to show the immersive view of the app.");
}

void Session::stopContainer() {
    if (frameOpen) {
        endFrame();
    }

    dropPerson();
    if (models) {
        models->drop();
    }

    running = false;
    container->end();
    report(haylen::xr::SessionClient::State::Stopping);
    report(haylen::xr::SessionClient::State::Ended);
}

void Session::lose() noexcept {
    report(haylen::xr::SessionClient::State::Lost);
    report(haylen::xr::SessionClient::State::Ended);
}

void Session::changeBounds() noexcept {
    if (state == haylen::xr::SessionClient::State::Ended || space != haylen::xr::SessionClient::Space::Stage) {
        return;
    }

    try {
        readBounds();
    } catch (const std::exception& error) {
        fail(error.what());
        return;
    }

    send({.kind = haylen::xr::SessionClient::EventKind::BoundsChanged, .state = state});
}

void Session::changeProfiles() noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    try {
        actions->readProfiles(instance, session.get());
    } catch (const std::exception& error) {
        fail(error.what());
    }
}

void Session::changeModels() noexcept {
    if (models) {
        models->change();
    }
}

// The runtime tells the bounds of the space `stage` as a rectangle around its origin, whose corners the bounds of the engine take.
void Session::readBounds() {
    bounds.clear();
    if (space != haylen::xr::SessionClient::Space::Stage) {
        return;
    }

    XrExtent2Df extent{};
    const XrResult result = xrGetReferenceSpaceBoundsRect(session.get(), XR_REFERENCE_SPACE_TYPE_STAGE, &extent);
    gpu::openxr::Results::check(result, "tell the bounds of the space \"stage\"");
    if (result == XR_SPACE_BOUNDS_UNAVAILABLE) {
        return;
    }

    const float x = extent.width / 2.0F;
    const float z = extent.height / 2.0F;
    bounds = {{-x, -z}, {x, -z}, {x, z}, {-x, z}};
}

// The wait of the frame holds the frame thread until the runtime wants the next frame, which paces the frames of the app at the refresh of the headset.
haylen::xr::SessionClient::Frame Session::beginFrame() {
    if (frameOpen) {
        endFrame();
    }

    const XrFrameWaitInfo wait{.type = XR_TYPE_FRAME_WAIT_INFO, .next = nullptr};
    frame = {.type = XR_TYPE_FRAME_STATE, .next = nullptr, .predictedDisplayTime = 0, .predictedDisplayPeriod = 0, .shouldRender = XR_FALSE};
    gpu::openxr::Results::check(xrWaitFrame(session.get(), &wait, &frame), "wait for the next frame");
    const XrFrameBeginInfo begun{.type = XR_TYPE_FRAME_BEGIN_INFO, .next = nullptr};
    gpu::openxr::Results::check(xrBeginFrame(session.get(), &begun), "begin a frame");
    frameOpen = true;

    locateViews();
    const bool wanted = container != nullptr || frame.shouldRender == XR_TRUE;
    rendering = wanted && viewCount > 0;
    if (rendering) {
        acquireImages();
    }

    const XrSpace base = findSpace(space);
    const bool focused = state == haylen::xr::SessionClient::State::Focused;
    actions->read(session.get(), base, frame.predictedDisplayTime, focused);
    if (models && focused) {
        models->read(base, frame.predictedDisplayTime);
    }
    if (hands) {
        hands->publish(tracking, base, frame.predictedDisplayTime, actions->getAims());
    }

    if (trackedBody) {
        trackedBody->publish(tracking, base, frame.predictedDisplayTime);
    }

    if (trackedFace) {
        trackedFace->publish(tracking, locate(haylen::xr::SessionClient::Space::Viewer, space), frame.predictedDisplayTime);
    }

    if (anchors) {
        anchors->publish(tracking, base, frame.predictedDisplayTime);
    }

    return {.displayTime = Conversions::toSeconds(frame.predictedDisplayTime), .shouldRender = rendering, .viewCount = viewCount};
}

// A frame whose head the runtime does not know has no views, and neither has a frame of a container whose layers the runtime does not want.
void Session::locateViews() {
    if (container) {
        viewCount = container->locate(frame.predictedDisplayTime, findSpace(space), views) ? static_cast<std::uint32_t>(views.size()) : 0;
        return;
    }

    const XrViewLocateInfo info{.type = XR_TYPE_VIEW_LOCATE_INFO, .next = nullptr, .viewConfigurationType = kViews, .displayTime = frame.predictedDisplayTime, .space = findSpace(space)};
    XrViewState viewState{.type = XR_TYPE_VIEW_STATE, .next = nullptr, .viewStateFlags = 0};
    std::uint32_t count = 0;
    gpu::openxr::Results::check(xrLocateViews(session.get(), &info, &viewState, static_cast<std::uint32_t>(views.size()), &count, views.data()), "locate the eyes");
    const bool located = (viewState.viewStateFlags & XR_VIEW_STATE_ORIENTATION_VALID_BIT) != 0;
    viewCount = located ? count : 0;
}

void Session::acquireImages() {
    for (Chain& chain : chains) {
        const XrSwapchainImageAcquireInfo acquire{.type = XR_TYPE_SWAPCHAIN_IMAGE_ACQUIRE_INFO, .next = nullptr};
        gpu::openxr::Results::check(xrAcquireSwapchainImage(chain.swapchain.get(), &acquire, &chain.acquired), "hand out the image of an eye");
        chain.held = true;
        const XrSwapchainImageWaitInfo wait{.type = XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO, .next = nullptr, .timeout = XR_INFINITE_DURATION};
        gpu::openxr::Results::check(xrWaitSwapchainImage(chain.swapchain.get(), &wait), "wait for the image of an eye");
    }
}

void Session::releaseImages() {
    for (Chain& chain : chains) {
        if (std::exchange(chain.held, false)) {
            const XrSwapchainImageReleaseInfo release{.type = XR_TYPE_SWAPCHAIN_IMAGE_RELEASE_INFO, .next = nullptr};
            gpu::openxr::Results::check(xrReleaseSwapchainImage(chain.swapchain.get(), &release), "take back the image of an eye");
        }
    }
}

// The engine ends the frame once it submitted what it drew, so the runtime composes the views, and the layers over them, from images whose drawing the GPU has.
void Session::endFrame() {
    if (!std::exchange(frameOpen, false)) {
        return;
    }

    releaseImages();
    layers->release();
    const void* chained = container ? container->describeProjection() : nullptr;
    XrCompositionLayerProjection projection{.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION, .next = chained, .layerFlags = 0, .space = findSpace(space), .viewCount = viewCount, .views = projected.data()};
    frameLayers.clear();
    if (rendering) {
        frameLayers.push_back(reinterpret_cast<const XrCompositionLayerBaseHeader*>(&projection));
        layers->compose(frameLayers);
    }

    for (std::uint32_t index = 0; index < viewCount && rendering; ++index) {
        const Place& place = places[index];
        const Chain& chain = chains[place.chain];
        const XrRect2Di rect{.offset = {.x = 0, .y = 0}, .extent = {.width = static_cast<std::int32_t>(getScaled(chain.width)), .height = static_cast<std::int32_t>(getScaled(chain.height))}};
        projected[index] = {.type = XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW, .next = nullptr, .pose = views[index].pose, .fov = views[index].fov, .subImage = {.swapchain = chain.swapchain.get(), .imageRect = rect, .imageArrayIndex = place.layer}};
    }

    // The layers of a session with a container go to the container, and the frame itself holds none.
    const bool contained = container && container->isRendering();
    const XrFrameEndInfo info{
        .type = XR_TYPE_FRAME_END_INFO,
        .next = contained ? container->describeFrame(frameLayers) : nullptr,
        .displayTime = frame.predictedDisplayTime,
        .environmentBlendMode = blendMode,
        .layerCount = container ? 0 : static_cast<std::uint32_t>(frameLayers.size()),
        .layers = container || frameLayers.empty() ? nullptr : frameLayers.data(),
    };
    rendering = false;
    gpu::openxr::Results::check(xrEndFrame(session.get(), &info), "show a frame");
}

std::uint32_t Session::getScaled(std::uint32_t size) const noexcept {
    return std::max(1U, static_cast<std::uint32_t>(std::lround(static_cast<float>(size) * viewScale)));
}

haylen::xr::SessionClient::View Session::getView(std::uint32_t index) {
    if (index >= viewCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of OpenXR has no view " + std::to_string(index) + ".");
    }

    const XrView& view = views[index];
    const Chain& chain = chains[places[index].chain];
    return {.pose = Conversions::toPose(view.pose), .fov = Conversions::toFov(view.fov), .width = getScaled(chain.width), .height = getScaled(chain.height), .scale = viewScale};
}

haylen::xr::SessionClient::Target Session::getTarget(std::uint32_t index) {
    if (!rendering || index >= viewCount) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of OpenXR has images only inside its frames, while the person sees them.");
    }

    const Place& place = places[index];
    const Chain& chain = chains[place.chain];
    const auto colorFormat = format == gpu::Device::PixelFormat::Rgba16Float ? haylen::xr::SessionClient::ColorFormat::Rgba16Float : haylen::xr::SessionClient::ColorFormat::Rgba8Srgb;
    const math::Rect2D viewport{0.0F, 0.0F, static_cast<float>(getScaled(chain.width)), static_cast<float>(getScaled(chain.height))};
    return {
        .kind = haylen::xr::SessionClient::TargetKind::Texture,
        .api = binding.getApi(),
        .color = chain.images[chain.acquired],
        .depth = 0,
        .colorFormat = colorFormat,
        .depthFormat = haylen::xr::SessionClient::DepthFormat::None,
        .width = static_cast<std::int32_t>(chain.width),
        .height = static_cast<std::int32_t>(chain.height),
        .layer = place.layer,
        .layers = chain.layers,
        .viewport = viewport,
        .foveation = chain.foveations.empty() ? 0 : chain.foveations[chain.acquired],
    };
}

std::uint64_t Session::addLayer(const haylen::xr::SessionClient::LayerShape& shape) {
    return layers->add(shape, findSpace(shape.space));
}

void Session::updateLayer(std::uint64_t layer, const haylen::xr::SessionClient::LayerShape& shape) {
    layers->update(layer, shape);
}

haylen::xr::SessionClient::Target Session::getLayerTarget(std::uint64_t layer, std::uint32_t face) {
    if (!rendering) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of OpenXR has images only inside its frames, while the person sees them.");
    }

    return layers->getTarget(layer, face);
}

void Session::removeLayer(std::uint64_t layer) {
    layers->remove(layer);
}

haylen::xr::SessionClient::Location Session::locate(haylen::xr::SessionClient::Space target, haylen::xr::SessionClient::Space base) {
    if (frame.predictedDisplayTime == 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of OpenXR locates spaces only once its frames began.");
    }

    XrSpaceLocation location{.type = XR_TYPE_SPACE_LOCATION, .next = nullptr, .locationFlags = 0, .pose = Conversions::kIdentity};
    gpu::openxr::Results::check(xrLocateSpace(findSpace(target), findSpace(base), frame.predictedDisplayTime, &location), "locate a space");
    return Conversions::toLocation(location.locationFlags, location.pose);
}

haylen::math::Vec2 Session::getBoundsPoint(std::uint32_t index) {
    if (index >= bounds.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The bounds of the session of OpenXR have " + std::to_string(bounds.size()) + " points, so they have no point " + std::to_string(index) + ".");
    }

    return bounds[index];
}

std::uint32_t Session::getInputCount() noexcept {
    return static_cast<std::uint32_t>(actions->getSources().size());
}

haylen::xr::SessionClient::InputSource Session::getInputSource(std::uint32_t index) {
    const std::span<const haylen::xr::SessionClient::InputSource> sources = actions->getSources();
    if (index >= sources.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame of the session of OpenXR has no source of input " + std::to_string(index) + ".");
    }

    return sources[index];
}

std::string_view Session::getInputProfile(std::uint32_t index) {
    return actions->getProfile(index);
}

void Session::pulse(std::uint64_t input, float strength, float seconds) {
    actions->pulse(session.get(), input, strength, seconds);
}

std::uint32_t Session::getActionCount() noexcept {
    return actions->getAppActionCount();
}

std::string_view Session::getActionName(std::uint32_t index) {
    return actions->getAppActionName(index);
}

haylen::xr::SessionClient::ActionState Session::getActionState(std::uint32_t index) {
    return actions->getAppActionState(index);
}

// A runtime without the extensions of models reports none, so the controllers show the model of the engine.
void Session::requestModels(std::span<const HaylenString> extensions) {
    if (!models) {
        return;
    }

    std::vector<std::string> names;
    for (const HaylenString extension : extensions) {
        names.emplace_back(core::ContractValues::fromC(extension));
    }

    models->request(std::move(names));
}

std::uint32_t Session::getModelCount() noexcept {
    return models ? models->getCount() : 0;
}

haylen::xr::SessionClient::Model Session::getModel(std::uint32_t index) {
    if (!models) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The OpenXR runtime has no models of controllers.");
    }

    return models->getModel(index);
}

std::span<const std::byte> Session::getModelData(std::uint64_t model) {
    if (!models) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The OpenXR runtime has no models of controllers.");
    }

    return models->getData(model);
}

std::string_view Session::getModelNodeName(std::uint64_t model, std::uint32_t node) {
    if (!models) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The OpenXR runtime has no models of controllers.");
    }

    return models->getNodeName(model, node);
}

haylen::xr::SessionClient::ModelNode Session::getModelNode(std::uint64_t model, std::uint32_t node) {
    if (!models) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The OpenXR runtime has no models of controllers.");
    }

    return models->getNode(model, node);
}

std::string_view Session::getFeature(std::uint32_t index) {
    if (index >= features.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no feature " + std::to_string(index) + ".");
    }

    return features[index];
}

haylen::xr::SessionClient::BlendMode Session::getOfferedBlendMode(std::uint32_t index) {
    if (index >= blendModes.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The headset of the session of OpenXR offers " + std::to_string(blendModes.size()) + " blend modes, so it has no blend mode " + std::to_string(index) + ".");
    }

    return *Conversions::toBlendMode(blendModes[index]);
}

haylen::xr::SessionClient::BlendMode Session::getBlendMode() noexcept {
    return *Conversions::toBlendMode(blendMode);
}

void Session::setBlendMode(haylen::xr::SessionClient::BlendMode value) {
    const XrEnvironmentBlendMode wanted = Conversions::toXrBlendMode(value);
    if (std::ranges::find(blendModes, wanted) == blendModes.end()) {
        const std::string name(core::EnumNames<haylen::xr::SessionClient::BlendMode>::name(value));
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The headset of the session of OpenXR offers no blend mode \"" + name + "\".");
    }

    blendMode = wanted;
}

std::uint64_t Session::addAnchor(const haylen::xr::SessionClient::Pose& pose) {
    if (!anchors) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" keeps no anchors for this headset, so the engine keeps them where the app put them.");
    }

    if (frame.predictedDisplayTime == 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, "The session of OpenXR fixes anchors only once its frames began.");
    }

    return anchors->add(pose, findSpace(space), frame.predictedDisplayTime);
}

void Session::removeAnchor(std::uint64_t anchor) {
    if (!anchors) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR has no anchor " + std::to_string(anchor) + ".");
    }

    anchors->remove(anchor);
}

std::uint64_t Session::addHitTest(const haylen::xr::SessionClient::HitTest&) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The runtime \"openXr\" casts no rays into the world around the person, so it finds no surfaces for hit tests.");
}

void Session::removeHitTest(std::uint64_t) {
    throw core::ContractError(HAYLEN_RESULT_INVALID, "The runtime \"openXr\" holds no hit tests.");
}

// A plugin reaches the objects of OpenXR of the session by these names, and the functions of its extensions through the function that finds them.
std::uint64_t Session::getNative(std::string_view name) {
    if (name == "openXr.instance") {
        return std::bit_cast<std::uint64_t>(instance.get());
    }

    if (name == "openXr.session") {
        return std::bit_cast<std::uint64_t>(session.get());
    }

    if (name == "openXr.systemId") {
        return system;
    }

    if (name == "openXr.space") {
        return std::bit_cast<std::uint64_t>(findSpace(space));
    }

    if (name == "openXr.getInstanceProcAddr") {
        return reinterpret_cast<std::uintptr_t>(&xrGetInstanceProcAddr);
    }

    if (name == "openXr.spatialContainer") {
        return std::bit_cast<std::uint64_t>(getContainer());
    }

    throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The session of OpenXR has no native object \"" + std::string(name) + "\". It names \"openXr.instance\", \"openXr.session\", \"openXr.systemId\", \"openXr.space\", \"openXr.spatialContainer\" and \"openXr.getInstanceProcAddr\".");
}

float Session::getOfferedFrameRate(std::uint32_t index) {
    if (index >= frameRates.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR offers " + std::to_string(frameRates.size()) + " frame rates, so it has no frame rate " + std::to_string(index) + ".");
    }

    return frameRates[index];
}

float Session::getFrameRate() noexcept {
    float rate = 0.0F;
    if (getRefreshRate == nullptr || XR_FAILED(getRefreshRate(session.get(), &rate))) {
        return 0.0F;
    }

    return rate;
}

void Session::requestFrameRate(float rate) {
    if (frameRates.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" offers no frame rates for the session, so the headset keeps its own.");
    }

    if (std::ranges::find(frameRates, rate) == frameRates.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The session of OpenXR does not offer the frame rate " + std::to_string(rate) + ". Pick one of the frame rates that the session offers.");
    }

    gpu::openxr::Results::check(requestRefreshRate(session.get(), rate), "take the frame rate");
}

// The views draw into a share of their images, which the projection layer of each frame shows.
void Session::requestViewScale(float scale) {
    if (!(scale > 0.0F && scale <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The scale of the views of a session is above 0 and at most 1.");
    }

    viewScale = scale;
}

void Session::setFoveation(float level) {
    if (!(level >= 0.0F && level <= 1.0F)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The foveation of a session is from 0 to 1.");
    }

    if (!foveation) {
        const std::string api(core::EnumNames<gpu::Api>::name(binding.getApi()));
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The OpenXR runtime \"" + instance.getRuntimeName() + "\" foveates no views that the graphics API \"" + api + "\" draws, so the views keep their whole resolution.");
    }

    std::vector<XrSwapchain> swapchains;
    std::ranges::transform(chains, std::back_inserter(swapchains), [](const Chain& chain) { return chain.swapchain.get(); });
    foveation->apply(level, swapchains);
}

// The views hand the runtime no depth, so it reprojects nothing by it.
void Session::setDepthRange(float, float) noexcept {}

// A session that never began has nothing for the runtime to stop, so it ends at once, and a running one ends once the runtime stopped it.
void Session::close() noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    if (!running) {
        report(haylen::xr::SessionClient::State::Stopping);
        report(haylen::xr::SessionClient::State::Ended);
        return;
    }

    if (container) {
        closing = true;
        try {
            container->hide();
        } catch (const std::exception& error) {
            fail(error.what());
        }

        return;
    }

    const XrResult result = xrRequestExitSession(session.get());
    if (XR_FAILED(result)) {
        fail("The OpenXR runtime could not end the session, with the error " + std::to_string(static_cast<int>(result)) + " of OpenXR.");
    }
}

// The runtime destroys the session with everything it holds, so this object goes last.
void Session::release() noexcept {
    runtime.forget();
}

void Session::report(haylen::xr::SessionClient::State value) noexcept {
    if (state == value || state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    state = value;
    send({.kind = haylen::xr::SessionClient::EventKind::StateChanged, .state = value});
}

void Session::fail(std::string_view message) noexcept {
    if (state == haylen::xr::SessionClient::State::Ended) {
        return;
    }

    state = haylen::xr::SessionClient::State::Ended;
    send({.kind = haylen::xr::SessionClient::EventKind::Failed, .state = state, .message = message});
}

// The engine hears the events of the session from the events of the runtime, outside any call of the engine, so a listener that fails reaches the log.
void Session::send(const haylen::xr::SessionClient::Event& event) noexcept {
    try {
        events.invoke(haylen::xr::SessionClient::Event::toC(event).header);
    } catch (const std::exception& error) {
        core::Log::error("A listener of the session of OpenXR failed: {}", error.what());
    }
}

} // namespace haylen::platform::openxr
