#include "runtime/openxr/Runtime.hpp"

#include <algorithm>
#include <exception>
#include <vector>

#include "gpu/openxr/Bindings.hpp"
#include "gpu/openxr/Results.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/port/Provision.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/openxr/Container.hpp"
#include "runtime/openxr/DeviceProvider.hpp"

namespace haylen::platform::openxr {

void Runtime::provide(RuntimePlugin& plugin, Instance::Platform platform) {
    const auto runtime = std::make_shared<Runtime>(std::move(platform));
    plugin.addCapability(runtime);
    plugin.provide(port::Provision::of(std::make_shared<System>(runtime)));
    for (const gpu::Api api : gpu::Devices::getApis()) {
        std::unique_ptr<gpu::openxr::Binding> binding = gpu::openxr::Bindings::make(api);
        if (binding == nullptr) {
            continue;
        }

        runtime->bindings.emplace(api, std::move(binding));
        gpu::Devices::add(api, std::make_unique<DeviceProvider>(*runtime, api), runtime->devices.getLifetime());
    }
}

// The instance starts once, the first time the app needs it, so an app that never reaches OpenXR never starts the runtime of a headset.
Instance* Runtime::reach() {
    if (instance != nullptr || attempted) {
        return instance.get();
    }

    attempted = true;
    const core::AppConfig& config = Player::getOpeningConfig();
    std::vector<const char*> graphics;
    std::vector<const char*> graphicsOptional;
    for (const auto& [api, binding] : bindings) {
        graphics.push_back(binding->getExtension());
        if (const char* foveation = binding->getFoveationExtension(); foveation != nullptr) {
            graphicsOptional.push_back(foveation);
        }
    }

    try {
        instance = std::make_unique<Instance>(platform, Instance::App{.name = config.name, .build = config.build, .extensions = config.xr.openXrExtensions}, graphics, graphicsOptional);
        core::Log::info("The app reaches the OpenXR runtime \"{}\".", instance->getRuntimeName());
    } catch (const std::exception& error) {
        failure = core::ExceptionText::describe(error);
        core::Log::warning("{}", failure);
    }

    return instance.get();
}

std::shared_ptr<const gpu::DeviceRequest> Runtime::require(gpu::Api api) {
    deviceFailure.clear();
    if (!Player::getOpeningConfig().xr.openXr) {
        return nullptr;
    }

    const Instance* reached = reach();
    if (reached == nullptr) {
        return nullptr;
    }

    gpu::openxr::Binding& binding = *bindings.at(api);
    const std::string_view name = core::EnumNames<gpu::Api>::name(api);
    if (!reached->hasExtension(binding.getExtension())) {
        deviceFailure = "The OpenXR runtime \"" + reached->getRuntimeName() + "\" draws with no device of the graphics API \"" + std::string(name) + "\" that the app draws through.";
        core::Log::warning("{}", deviceFailure);
        return nullptr;
    }

    try {
        system = reached->findSystem();
        if (!system) {
            deviceFailure = "No headset was connected to the OpenXR runtime \"" + reached->getRuntimeName() + "\" when the app started. Connect the headset and start the app again.";
            core::Log::info("{}", deviceFailure);
            return nullptr;
        }

        return std::make_shared<const gpu::DeviceRequest>(binding.require(reached->get(), *system));
    } catch (const std::exception& error) {
        deviceFailure = core::ExceptionText::describe(error);
        core::Log::warning("{}", deviceFailure);
        return nullptr;
    }
}

// Every reason that a mode does not run is a sentence for the app, since the runtime asks the person nothing.
std::optional<std::string> Runtime::findRefusal(haylen::xr::RuntimeClient::Mode mode) {
    if (mode == haylen::xr::RuntimeClient::Mode::Inline) {
        return "The OpenXR runtime shows sessions only in the headset, and the runtime \"inline\" of the engine shows the inline ones.";
    }

    if (!Player::getOpeningConfig().xr.openXr) {
        return "The app does not reach the OpenXR runtime of the system. Set \"xr.openXr\" of \"haylen.json\" to true to show it in a headset.";
    }

    if (lost) {
        return "The OpenXR runtime stopped. Start the app again to show it in a headset.";
    }

    const Instance* reached = reach();
    if (reached == nullptr) {
        return failure;
    }

    const std::optional<XrSystemId> found = reached->findSystem();
    if (!found) {
        return "No headset is connected to the OpenXR runtime \"" + reached->getRuntimeName() + "\". Connect the headset and ask again.";
    }

    if (mode == haylen::xr::RuntimeClient::Mode::ImmersiveAr && !mixesWorld(*reached, *found)) {
        return "The headset of the OpenXR runtime \"" + reached->getRuntimeName() + "\" shows no world through its views, so it runs only the mode \"immersiveVr\".";
    }

    if (startsAsPanel() && !Container::isOffered(*reached, *found)) {
        return "The OpenXR runtime \"" + reached->getRuntimeName() + "\" shows no immersive view beside the panel of the app, which needs its spatial containers. Set \"platforms.android.xrStart\" of \"haylen.json\" to \"immersive\" to start the app immersive on this headset.";
    }

    const gpu::Device* device = Player::getGpuDevice();
    if (device == nullptr || !deviceApi || *deviceApi != device->getApi()) {
        return deviceFailure.empty() ? "The graphics device of the app started without the OpenXR runtime. Connect the headset and start the app again." : deviceFailure;
    }

    if (session != nullptr) {
        return "The OpenXR runtime runs one session at a time, and the app has one already.";
    }

    return std::nullopt;
}

void Runtime::getSupport(haylen::xr::RuntimeClient::Mode mode, HaylenCallback done) {
    const core::ContractCallback answer(done);
    const std::optional<std::string> refusal = findRefusal(mode);
    const haylen::xr::RuntimeClient::SupportState state = refusal ? haylen::xr::RuntimeClient::SupportState::Unsupported : haylen::xr::RuntimeClient::SupportState::Granted;
    const std::string_view reason = refusal ? std::string_view(*refusal) : std::string_view();
    const haylen::xr::RuntimeClient::Support support{.state = state, .reason = reason};
    answer.invoke(haylen::xr::RuntimeClient::Support::toC(support).header);
}

// The runtime reports the states of the session through its events, which the runtime hears once every frame of the player finished.
haylen::xr::SessionClient Runtime::open(const haylen::xr::RuntimeClient::Request& request, HaylenCallback events, haylen::xr::TrackingClient tracking) {
    core::ContractCallback callback(events);
    if (const std::optional<std::string> refusal = findRefusal(request.mode)) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, *refusal);
    }

    const gpu::Device& device = *Player::getGpuDevice();
    const Session::Start start{.instance = *instance, .system = *system, .binding = *bindings.at(device.getApi()), .handles = device.getNativeHandles(), .panel = startsAsPanel(), .foveatedImages = device.getCapabilities().foveatedImages, .multiview = device.getCapabilities().multiview};
    session = std::make_unique<Session>(*this, start, request, std::move(callback), tracking);
    listen();
    return session->getClient();
}

bool Runtime::mixesWorld(const Instance& reached, XrSystemId headset) {
    const std::vector<XrEnvironmentBlendMode> modes = reached.listBlendModes(headset);
    return std::ranges::any_of(modes, [](XrEnvironmentBlendMode mode) { return mode != XR_ENVIRONMENT_BLEND_MODE_OPAQUE; });
}

bool Runtime::startsAsPanel() const {
    return platform.startsAsPanel && platform.startsAsPanel();
}

void Runtime::forget() noexcept {
    session.reset();
}

void Runtime::listen() {
    if (!listening) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&Runtime::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
        listening = true;
    }
}

void Runtime::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind != core::EmbeddingClient::ReportKind::FrameFinished) {
        return;
    }

    if (Runtime* runtime = Process::getCurrent().getCapabilities().find<Runtime>()) {
        runtime->pollEvents();
    }
}

// The instance answers nothing more once the runtime said that it goes, so the events end there.
void Runtime::pollEvents() {
    if (instance == nullptr || lost) {
        return;
    }

    XrEventDataBuffer event{.type = XR_TYPE_EVENT_DATA_BUFFER, .next = nullptr, .varying = {}};
    XrResult result = xrPollEvent(instance->get(), &event);
    while (result == XR_SUCCESS) {
        handle(event);
        if (lost) {
            return;
        }

        event = {.type = XR_TYPE_EVENT_DATA_BUFFER, .next = nullptr, .varying = {}};
        result = xrPollEvent(instance->get(), &event);
    }

    if (result == XR_ERROR_INSTANCE_LOST) {
        lose();
        return;
    }

    gpu::openxr::Results::check(result, "report its events");
}

Session* Runtime::findSession(XrSpatialContainerEXT container) const noexcept {
    return session != nullptr && container != XR_NULL_HANDLE && session->getContainer() == container ? session.get() : nullptr;
}

void Runtime::lose() noexcept {
    lost = true;
    if (session != nullptr) {
        session->lose();
    }
}

// The events of a session that the engine already released find no session, since the runtime may report them after the release.
void Runtime::handle(const XrEventDataBuffer& event) {
    switch (event.type) {
    case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED: {
        const auto& changed = reinterpret_cast<const XrEventDataSessionStateChanged&>(event);
        if (session != nullptr && session->getHandle() == changed.session) {
            session->changeState(changed.state);
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING: {
        const auto& changed = reinterpret_cast<const XrEventDataReferenceSpaceChangePending&>(event);
        if (session != nullptr && session->getHandle() == changed.session && changed.referenceSpaceType == XR_REFERENCE_SPACE_TYPE_STAGE) {
            session->changeBounds();
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_INTERACTION_PROFILE_CHANGED: {
        const auto& changed = reinterpret_cast<const XrEventDataInteractionProfileChanged&>(event);
        if (session != nullptr && session->getHandle() == changed.session) {
            session->changeProfiles();
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_INTERACTION_RENDER_MODELS_CHANGED_EXT:
        if (session != nullptr) {
            session->changeModels();
        }

        break;
    case XR_TYPE_EVENT_DATA_SPATIAL_CONTAINER_VISIBLE_CHANGED_EXT: {
        const auto& changed = reinterpret_cast<const XrEventDataSpatialContainerVisibleChangedEXT&>(event);
        if (Session* found = findSession(changed.spatialContainer)) {
            found->changeVisible(changed.visible == XR_TRUE);
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_SPATIAL_CONTAINER_INTERACTABLE_CHANGED_EXT: {
        const auto& changed = reinterpret_cast<const XrEventDataSpatialContainerInteractableChangedEXT&>(event);
        if (Session* found = findSession(changed.spatialContainer)) {
            found->changeInteractable(changed.interactable == XR_TRUE);
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_SPATIAL_CONTAINER_CLOSED_EXT: {
        const auto& closed = reinterpret_cast<const XrEventDataSpatialContainerClosedEXT&>(event);
        if (Session* found = findSession(closed.spatialContainer)) {
            found->closeContainer();
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_SPATIAL_CONTAINER_VISIBLE_REQUEST_DENIED_EXT: {
        const auto& denied = reinterpret_cast<const XrEventDataSpatialContainerVisibleRequestDeniedEXT&>(event);
        if (Session* found = findSession(denied.spatialContainer)) {
            found->refuseContainer();
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_SPATIAL_CONTAINER_BOUNDS_MODE_REQUEST_DENIED_EXT: {
        const auto& denied = reinterpret_cast<const XrEventDataSpatialContainerBoundsModeRequestDeniedEXT&>(event);
        if (Session* found = findSession(denied.spatialContainer)) {
            found->refuseContainer();
        }

        break;
    }
    case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
        lose();
        break;
    case XR_TYPE_EVENT_DATA_EVENTS_LOST:
        core::Log::warning("The OpenXR runtime dropped {} of its events, since the app heard them too late.", reinterpret_cast<const XrEventDataEventsLost&>(event).lostEventCount);
        break;
    default:
        break;
    }
}

} // namespace haylen::platform::openxr
